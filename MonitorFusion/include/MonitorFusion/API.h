#pragma once

#include <Windows.h>
#include <d3d11.h>

extern "C" {

// Get the shared texture handle for the unified canvas
__declspec(dllexport) HANDLE WINAPI MonitorFusion_GetSharedHandle();

// Get the current canvas dimensions
__declspec(dllexport) BOOL WINAPI MonitorFusion_GetCanvasSize(UINT* outWidth, UINT* outHeight);

// Get the number of connected monitors
__declspec(dllexport) UINT WINAPI MonitorFusion_GetMonitorCount();

// Check if the canvas is actively capturing
__declspec(dllexport) BOOL WINAPI MonitorFusion_IsRunning();

// Get D3D11 device used by MonitorFusion (for shared resource access)
__declspec(dllexport) ID3D11Device* WINAPI MonitorFusion_GetD3D11Device();

// Open the shared texture on a given D3D11 device
__declspec(dllexport) HANDLE WINAPI MonitorFusion_OpenSharedTexture(ID3D11Device* device, ID3D11Texture2D** outTexture);

// Trigger a layout change
__declspec(dllexport) void WINAPI MonitorFusion_SetLayout(UINT arrangementType, int padding, int spacing);

// Save/Load profiles
__declspec(dllexport) BOOL WINAPI MonitorFusion_SaveProfile(const wchar_t* path);
__declspec(dllexport) BOOL WINAPI MonitorFusion_LoadProfile(const wchar_t* path);

}
