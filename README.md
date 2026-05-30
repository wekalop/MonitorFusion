# MonitorFusion

Captures all connected monitors via Desktop Duplication API and composites them onto a single GPU-rendered virtual canvas for streaming/OBS/Discord sharing.

## Quick Start (Build & Run)

### Prerequisites
- **Windows 10/11** with at least 2 monitors connected
- **Visual Studio 2022** with "Desktop development with C++" workload
- **CMake** 3.22+ (bundled with VS or from cmake.org)

### Build

```powershell
# From the project root (DiscordStream\)
cd MonitorFusion

# Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build
cmake --build build --config Release
```

### Run

```powershell
.\build\Release\MonitorFusion.exe
```

The window shows all your monitors composited side-by-side using the same layout as Windows Display Settings. Maximize the window (F11 to toggle fullscreen) for better readability.

### Controls
| Key | Action |
|-----|--------|
| F11 | Toggle fullscreen |
| F12 | Pause/resume capture |
| Esc | Exit |

## How It Works

- Each monitor is captured via `IDXGIOutputDuplication` (zero CPU readback)
- Captured frames stay in GPU memory as `ID3D11Texture2D`
- A compositor renders all monitor textures onto a single canvas texture using vertex/pixel shaders
- The canvas is rendered to the window and exposed as a shared D3D11 texture for OBS integration
- The window is excluded from Desktop Duplication (`WDA_EXCLUDEFROMCAPTURE`) to prevent recursion

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| Only one monitor shown | Check monitors are extended (not duplicated) in Windows Display Settings |
| Low quality / blurry text | Maximize the window or increase the desktop resolution |
| App crashes on launch | Delete `MonitorFusion.log` and check the new log for error messages |
