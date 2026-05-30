cmake_minimum_required(VERSION 3.22)
project(MonitorFusion VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

# Options
option(MF_BUILD_OBS_PLUGIN "Build OBS plugin" OFF)
option(MF_ENABLE_NDI "Enable NDI support" OFF)
option(MF_ENABLE_NVENC "Enable NVENC recording" OFF)
option(MF_ENABLE_AMF "Enable AMD AMF recording" OFF)

# Auto-fetch dependencies
include(FetchContent)

FetchContent_Declare(
    DirectXTK
    GIT_REPOSITORY https://github.com/microsoft/DirectXTK.git
    GIT_TAG main
)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.6
)

set(FETCHCONTENT_QUIET OFF)
set(DirectXTK_BUILD_DX11 ON CACHE BOOL "" FORCE)
set(DirectXTK_BUILD_DX12 OFF CACHE BOOL "" FORCE)
set(DirectXTK_BUILD_XAUDIO_WIN10 OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(DirectXTK imgui)

# Sources
set(MF_SOURCES
    src/main.cpp
    src/Core/Application.cpp
    src/Core/Logger.cpp
    src/Capture/MonitorEnum.cpp
    src/Capture/DesktopDuplicator.cpp
    src/Rendering/D3D11Device.cpp
    src/Rendering/ShaderManager.cpp
    src/Rendering/Compositor.cpp
    src/Rendering/Renderer.cpp
    src/Canvas/VirtualCanvas.cpp
    src/Canvas/CanvasMonitor.cpp
    src/Canvas/LayoutProfile.cpp
    src/Canvas/SmartLayout.cpp
    src/UI/ImGuiManager.cpp
    src/UI/PreviewWindow.cpp
    src/UI/LayoutEditor.cpp
    src/UI/OverlaySystem.cpp
    src/Sharing/SharedTexture.cpp
    # ImGui core + backends
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

set(MF_HEADERS
    src/Core/Application.h
    src/Core/Logger.h
    src/Core/Platform.h
    src/Capture/DesktopDuplicator.h
    src/Capture/MonitorEnum.h
    src/Rendering/D3D11Device.h
    src/Rendering/ShaderManager.h
    src/Rendering/Compositor.h
    src/Rendering/Renderer.h
    src/Canvas/VirtualCanvas.h
    src/Canvas/CanvasMonitor.h
    src/Canvas/LayoutProfile.h
    src/Canvas/SmartLayout.h
    src/UI/ImGuiManager.h
    src/UI/PreviewWindow.h
    src/UI/LayoutEditor.h
    src/UI/OverlaySystem.h
    src/Sharing/SharedTexture.h
    include/MonitorFusion/API.h
)

# Main executable
add_executable(MonitorFusion WIN32 ${MF_SOURCES} ${MF_HEADERS})

target_include_directories(MonitorFusion PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${DirectXTK_SOURCE_DIR}/Inc
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(MonitorFusion PRIVATE
    dxgi
    d3d11
    d3dcompiler
    DirectXTK
    dxguid
    windowsapp
    runtimeobject
    gdi32
    user32
    shell32
    ole32
    oleaut32
    Shcore
)

target_compile_definitions(MonitorFusion PRIVATE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS
)

# Shaders are embedded as C++ string literals in ShaderManager.cpp
# HLSL files are kept for reference; not compiled as part of the build
set(MF_SHADERS
    shaders/CompositorVertex.hlsl
    shaders/CompositorPixel.hlsl
    shaders/CursorVertex.hlsl
    shaders/CursorPixel.hlsl
)
source_group("Shaders" FILES ${MF_SHADERS})

# Resource file
if(WIN32)
    target_sources(MonitorFusion PRIVATE resources/MonitorFusion.rc)
endif()

# Install
install(TARGETS MonitorFusion RUNTIME DESTINATION bin)
install(FILES include/MonitorFusion/API.h DESTINATION include/MonitorFusion)
