#pragma once

#include <obs-module.h>
#include <obs-source.h>
#include <graphics/graphics.h>
#include <graphics/image-file.h>

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <thread>

using Microsoft::WRL::ComPtr;

struct MonitorFusionSource {
    obs_source_t* source = nullptr;
    
    // Shared texture handle
    HANDLE sharedHandle = nullptr;
    ComPtr<ID3D11Device> d3d11Device;
    ComPtr<ID3D11DeviceContext> d3d11Context;
    ComPtr<ID3D11Texture2D> sharedTexture;
    ComPtr<ID3D11ShaderResourceView> sharedSRV;
    
    // OBS texture
    gs_texture_t* obsTexture = nullptr;
    
    // Settings
    std::wstring sharedHandleName;
    bool isValid = false;
    uint32_t width = 0;
    uint32_t height = 0;
    
    // Performance
    std::atomic<uint64_t> frameCount{ 0 };
    std::chrono::steady_clock::time_point lastFrameTime;
    float fps = 0.0f;
    
    // Scaling
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    
    // Crop per monitor
    struct MonitorCrop {
        int x, y, w, h;
        bool enabled;
    };
    std::vector<MonitorCrop> crops;
};

// Forward declarations
static const char* mf_source_get_name(void* unused);
static void mf_source_get_defaults(obs_data_t* settings);
static obs_properties_t* mf_source_get_properties(void* data);
static void* mf_source_create(obs_data_t* settings, obs_source_t* source);
static void mf_source_destroy(void* data);
static void mf_source_update(void* data, obs_data_t* settings);
static void mf_source_activate(void* data);
static void mf_source_deactivate(void* data);
static void mf_source_video_render(void* data, gs_effect_t* effect);
static uint32_t mf_source_get_width(void* data);
static uint32_t mf_source_get_height(void* data);
static void mf_source_video_tick(void* data, float seconds);
