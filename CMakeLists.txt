cmake_minimum_required(VERSION 3.24)
project(NitrousEffectRemover VERSION 1.0.0 LANGUAGES CXX)

set(VISE_ROOT "" CACHE PATH "Path to VISE SDK install or checkout")
if(VISE_ROOT STREQUAL "")
    find_package(VISE 0.1 CONFIG QUIET)
endif()
if(NOT TARGET vise::sdk_cpp)
    if(EXISTS "${VISE_ROOT}/sdk/include/vise.hpp")
        set(_vise_include "${VISE_ROOT}/sdk/include")
    elseif(EXISTS "${VISE_ROOT}/include/vise.hpp")
        set(_vise_include "${VISE_ROOT}/include")
    else()
        message(FATAL_ERROR "VISE SDK not found. Pass -DCMAKE_PREFIX_PATH=<sdk-install> or -DVISE_ROOT=<VISE checkout>.")
    endif()
    add_library(vise_sdk_local INTERFACE)
    target_include_directories(vise_sdk_local INTERFACE "${_vise_include}")
    target_compile_features(vise_sdk_local INTERFACE cxx_std_20)
    add_library(vise::sdk_cpp ALIAS vise_sdk_local)
endif()

add_library(nitrous_effect_remover MODULE src/plugin.cpp)
target_link_libraries(nitrous_effect_remover PRIVATE vise::sdk_cpp)
target_compile_features(nitrous_effect_remover PRIVATE cxx_std_20)
target_compile_definitions(nitrous_effect_remover PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

set_target_properties(nitrous_effect_remover PROPERTIES
    CXX_EXTENSIONS OFF
    OUTPUT_NAME "Nitrous-Effect-Remover"
    PREFIX ""
    SUFFIX ".asi"
    MSVC_RUNTIME_LIBRARY "MultiThreaded"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
)

if(MSVC)
    target_compile_options(nitrous_effect_remover PRIVATE /W4 /WX /permissive- /utf-8)
else()
    target_compile_options(nitrous_effect_remover PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
