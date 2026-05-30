# MonitorFusion

Infinite Multi-Monitor Virtual Canvas Streamer

## Overview

MonitorFusion captures ALL connected monitors via the Desktop Duplication API and composites them onto a single GPU-rendered virtual canvas. The unified output is exposed as a shared DirectX texture for OBS, Streamlabs, and other streaming applications.

## Architecture

```
Desktop Duplication API (per-monitor)
       ↓
   Monitor Textures (GPU memory)
       ↓
   GPU Compositor (Vertex/Pixel Shaders)
       ↓
   Unified Canvas Texture
       ↓
   ┌──────┬──────┬──────────┐
   │ OBS  │Preview│ Shared   │
   │Plugin│Window │ Texture  │
   └──────┴──────┴──────────┘
```

## Directory Structure

```
MonitorFusion/
├── CMakeLists.txt
├── README.md
├── shaders/              # HLSL shader source files
├── src/
│   ├── main.cpp          # Entry point
│   ├── Core/             # Application framework, logging, platform
│   ├── Capture/          # Desktop Duplication capture backend
│   ├── Rendering/        # D3D11 device, compositor, shaders, renderer
│   ├── Canvas/           # Virtual canvas, monitor management, layout, profiles
│   ├── UI/               # ImGui preview, layout editor, overlays
│   ├── Sharing/          # Shared texture API (OBS/external access)
│   └── OBS/              # OBS plugin source
├── include/MonitorFusion/ # Public API headers
└── resources/            # Icons, manifests, version info
```

## Build Requirements

### Prerequisites
- Windows 10 1903+ (20H1 recommended for DXGI 1.6)
- Visual Studio 2022 with:
  - Desktop development with C++
  - Windows 10 SDK (10.0.20348.0+)
- CMake 3.22+
- Git

### Dependencies

| Dependency    | Version         | Required | Purpose                   |
|---------------|-----------------|----------|---------------------------|
| DirectX 11    | Windows SDK     | Yes      | D3D11 device and rendering|
| DXGI 1.6      | Windows SDK     | Yes      | Desktop Duplication API   |
| DirectXTK     | Latest          | Yes      | DirectX helper utilities  |
| ImGui         | v1.90+          | Yes      | UI framework              |
| libobs        | 29.0+           | No*      | OBS plugin                |
| NVENC SDK     | 12.0+           | No       | NVENC recording           |
| AMF SDK       | Latest          | No       | AMD encoding              |
| NDI SDK       | 5.6+            | No       | NDI output                |

*Required only for building the OBS plugin (MF_BUILD_OBS_PLUGIN=ON)

### Install Dependencies

```powershell
# Install vcpkg if not already present
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat
.\vcpkg integrate install

# Install required packages
.\vcpkg install directxtk imgui

# For OBS plugin support:
# Set OBS_PATH environment variable to OBS Studio installation directory
# e.g., $env:OBS_PATH = "C:\Program Files\obs-studio"
```

## Build Instructions

### Using CMake GUI
1. Open CMake GUI
2. Set source directory to `MonitorFusion/`
3. Set build directory to `MonitorFusion/build/`
4. Configure (select Visual Studio 2022, x64)
5. Set options:
   - `MF_BUILD_OBS_PLUGIN`=ON/OFF
   - `MF_ENABLE_NVENC`=ON/OFF
6. Generate
7. Open solution and build

### Command Line

```powershell
# Configure
cmake -B build -G "Visual Studio 17 2022" -A x64 `
    -DDirectXTK_DIR="path/to/directxtk" `
    -Dimgui_DIR="path/to/imgui" `
    -DMF_BUILD_OBS_PLUGIN=OFF `
    -DMF_ENABLE_NVENC=OFF

# Build
cmake --build build --config Release

# Build OBS plugin (if enabled)
cmake --build build --config Release --target obs-monitorfusion
```

### Quick Build (Developer)

```powershell
cd MonitorFusion
mkdir build; cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

## Usage

### Standalone Application
1. Launch MonitorFusion.exe
2. All connected monitors are automatically detected and composed
3. Use the preview window to view the unified canvas
4. Middle-mouse drag to pan, scroll to zoom
5. Layout Editor panel controls monitor arrangement

### OBS Integration
1. Build with MF_BUILD_OBS_PLUGIN=ON
2. Copy obs-monitorfusion.dll to OBS plugins directory:
   ```
   C:\Program Files\obs-studio\obs-plugins\64bit\
   ```
3. In OBS, add a new source → "MonitorFusion Canvas"
4. The shared texture is automatically picked up

### Shared Texture API
External applications can access the canvas via:
```cpp
#include <MonitorFusion/API.h>

HANDLE handle = MonitorFusion_GetSharedHandle();
ID3D11Texture2D* texture;
MonitorFusion_OpenSharedTexture(myDevice, &texture);
```

## Performance Targets

| Metric          | Target        | Notes                    |
|-----------------|---------------|--------------------------|
| 4× 1440p        | 60+ FPS       | GPU < 10%, CPU < 5%      |
| 2× 4K           | 30+ FPS       | GPU < 15%, CPU < 8%      |
| Memory          | < 500 MB      | Shared GPU memory         |
| Latency         | < 16ms        | End-to-end capture→render |
| Frame drops     | 0             | Under normal conditions   |

## Features

- [x] Desktop Duplication API capture (per-monitor)
- [x] GPU compositor with vertex/pixel shaders
- [x] Dynamic monitor hotplug detection
- [x] Mixed resolution/DPI support
- [x] ImGui-based preview window (pan/zoom)
- [x] Drag-and-drop layout editor
- [x] Smart layout generator (horizontal/vertical/grid)
- [x] Layout profiles (save/load)
- [x] Shared D3D11 texture for OBS integration
- [x] OBS plugin source type
- [x] Hardware cursor capture and rendering
- [x] Overlay system (text/images)
- [x] Canvas auto-sizing
- [ ] NDI output
- [ ] NVENC/AMF recording
- [ ] WebRTC streaming
- [ ] HDR support (10-bit color)
- [ ] Multi-GPU support
- [ ] Virtual monitor output

## License

Proprietary - All rights reserved.

## Credits

- Desktop Duplication API documentation: Microsoft
- ImGui: ocornut
- DirectXTK: Microsoft
- OBS Studio: obsproject
