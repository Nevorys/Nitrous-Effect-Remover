#include <vise.hpp>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <span>

namespace {

constexpr uint64_t kAnimPostFxStartRva = 0x00B2CB00u;
constexpr uint32_t kVehicleNitrousBoostHash = 0xB2DF0F32u;
constexpr uint32_t kNitrousPostFxLayer = 0x17u;

using AnimPostFxStartFn = void(uint32_t stack_hash, uint32_t layer, int32_t duration_ms,
                               float strength, bool flag);

constexpr uint8_t kAnimPostFxStartPrologue[] = {
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
    0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78,
    0xC5, 0xF8, 0x29, 0x74, 0x24, 0x60, 0xC5, 0xF8,
    0x28, 0xF3, 0x44, 0x89, 0xC5, 0x89, 0xD3, 0x89,
};

struct ModState {
    vise::Host host{nullptr};
    vise_handle_t hook{};
    vise_handle_t tick{};
    AnimPostFxStartFn* original_start = nullptr;
    std::atomic<uint64_t> suppressed{0};
    std::atomic<uint64_t> last_logged{0};
    bool logged_first = false;
};

ModState g_mod;

void on_anim_postfx_start(uint32_t stack_hash, uint32_t layer, int32_t duration_ms,
                          float strength, bool flag)
{
    if (stack_hash == kVehicleNitrousBoostHash && layer == kNitrousPostFxLayer) {
        g_mod.suppressed.fetch_add(1u, std::memory_order_relaxed);
        return;
    }
    g_mod.original_start(stack_hash, layer, duration_ms, strength, flag);
}

void VISE_CALL on_tick(void*, double)
{
    if (g_mod.logged_first)
        return;
    const uint64_t n = g_mod.suppressed.load(std::memory_order_relaxed);
    if (n == 0u || n == g_mod.last_logged.load(std::memory_order_relaxed))
        return;
    g_mod.last_logged.store(n, std::memory_order_relaxed);
    g_mod.logged_first = true;

    char line[160];
    std::snprintf(line, sizeof(line),
                  "Nitrous-Effect-Remover: nitrous screen effect suppressed (%llu start call(s))",
                  static_cast<unsigned long long>(n));
    g_mod.host.log(VISE_LOG_INFO, line);
}

const char* why(vise_status_t status)
{
    switch (status) {
    case VISE_ERR_NOT_FOUND:
        return "unexpected game build (function prologue differs)";
    case VISE_ERR_NOT_SUPPORTED:
        return "function cannot be hooked on this host (see VISE log)";
    case VISE_ERR_ALREADY_REGISTERED:
        return "another plugin already hooks AnimPostFX::Start";
    case VISE_ERR_UNAVAILABLE:
        return "function is currently busy; try again after a restart";
    case VISE_ERR_OUT_OF_MEMORY:
        return "no hook memory available";
    default:
        return "see VISE log";
    }
}

}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    const vise::Host api(host);
    if (const auto status = api.check(); status != VISE_OK)
        return status;
    if (g_mod.host)
        return VISE_ERR_ALREADY_REGISTERED;
    if (const auto status = vise::fill_info(info, "Nitrous-Effect-Remover", "1.0.0", "Amin");
        status != VISE_OK)
        return status;

    g_mod.host = api;
    g_mod.suppressed.store(0u, std::memory_order_relaxed);
    g_mod.last_logged.store(0u, std::memory_order_relaxed);
    g_mod.logged_first = false;

    if (!api.has_hooks()) {
        api.log(VISE_LOG_WARN, "Nitrous-Effect-Remover: this host has no function hooks; nothing to do");
        return VISE_OK;
    }

    const auto status = api.register_hook(
        kAnimPostFxStartRva, &on_anim_postfx_start, &g_mod.original_start, &g_mod.hook,
        std::span<const uint8_t>(kAnimPostFxStartPrologue));
    if (status != VISE_OK) {
        char line[192];
        std::snprintf(line, sizeof(line), "Nitrous-Effect-Remover: hook not installed, %s", why(status));
        api.log(VISE_LOG_WARN, line);
        return VISE_OK;
    }

    (void)api.register_tick(&on_tick, nullptr, &g_mod.tick);
    api.log(VISE_LOG_INFO,
            "Nitrous-Effect-Remover: ready (AnimPostFX::Start hook active; "
            "suppressing only Vehicle_NitrousBoost 0xB2DF0F32 on layer 0x17)");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host)
{
    if (g_mod.host.get() != host)
        return;
    (void)g_mod.host.unregister_tick(g_mod.tick);
    g_mod.host.log(VISE_LOG_INFO, "Nitrous-Effect-Remover: shutdown");
    g_mod.tick = {};
    g_mod.hook = {};
    g_mod.host = vise::Host(nullptr);
}
