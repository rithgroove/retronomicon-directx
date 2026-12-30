cmake_minimum_required(VERSION 3.15)
project(retronomicon-directx VERSION 0.2 LANGUAGES CXX)

if(NOT TARGET retronomicon)
    message(FATAL_ERROR "retronomicon-directx must be built from the workspace after retronomicon")
endif()
if(NOT WIN32)
    message(FATAL_ERROR "The DirectX driver needs Windows. Build there, or cross-compile "
        "with ToolChain/TC-mingw.cmake. ./build-windows.sh does this in Docker.")
endif()

add_library(retronomicon-directx STATIC
    src/asset/directx_font_asset.cpp
    src/graphics/directx_texture.cpp
    src/graphics/directx_window.cpp
    src/graphics/renderer/directx_renderer.cpp
    src/input/win32_raw_input.cpp
    src/manager/directx_texture_manager.cpp
)
target_compile_features(retronomicon-directx PUBLIC cxx_std_17)
target_include_directories(retronomicon-directx
    PUBLIC include
    PRIVATE ${RETRO_DIR}/external/stb)
target_compile_definitions(retronomicon-directx
    PUBLIC RETRONOMICON_GRAPHICS_BACKEND_DIRECTX=1
    PRIVATE UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_link_libraries(retronomicon-directx
    PUBLIC retronomicon Retronomicon::Graphics Retronomicon::Input
    PRIVATE d3d11 dxgi d3dcompiler user32)

if(TARGET Catch2::Catch2WithMain)
    add_executable(retronomicon-directx-tests tests/test_directx.cpp)
    target_link_libraries(retronomicon-directx-tests PRIVATE retronomicon-directx Catch2::Catch2WithMain)
    target_compile_definitions(retronomicon-directx-tests PRIVATE UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    retronomicon_register_tests(retronomicon-directx-tests)
endif()
