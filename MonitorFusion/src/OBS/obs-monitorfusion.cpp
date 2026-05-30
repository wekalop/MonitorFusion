#include "obs-monitorfusion.h"
#include <algorithm>
#include <sstream>

// Module declaration
OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-monitorfusion", "en-US")

// Source info
struct obs_source_info monitor_fusion_source_info = {
    .id = "monitor_fusion_source",
    .type = OBS_SOURCE_TYPE_INPUT,
    .output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_DO_NOT_DUPLICATE,
    .get_name = mf_source_get_name,
    .create = mf_source_create,
    .destroy = mf_source_destroy,
    .update = mf_source_update,
    .activate = mf_source_activate,
    .deactivate = mf_source_deactivate,
    .video_render = mf_source_video_render,
    .video_tick = mf_source_video_tick,
    .get_width = mf_source_get_width,
    .get_height = mf_source_get_height,
    .get_defaults = mf_source_get_defaults,
    .get_properties = mf_source_get_properties,
    .icon_type = OBS_ICON_TYPE_DESKTOP_CAPTURE,
};

bool obs_module_load(void) {
    obs_register_source(&monitor_fusion_source_info);
    blog(LOG_INFO, "[MonitorFusion] OBS Plugin loaded");
    return true;
}

void obs_module_unload(void) {
    blog(LOG_INFO, "[MonitorFusion] OBS Plugin unloaded");
}

const char* mf_source_get_name(void*) {
    return "MonitorFusion Canvas";
}

void mf_source_get_defaults(obs_data_t* settings) {
    obs_data_set_default_string(settings, "shared_handle", L"MonitorFusionCanvas");
    obs_data_set_default_int(settings, "output_width", 0);
    obs_data_set_default_int(settings, "output_height", 0);
    obs_data_set_default_bool(settings, "custom_scale", false);
    obs_data_set_default_double(settings, "scale_x", 1.0);
    obs_data_set_default_double(settings, "scale_y", 1.0);
    obs_data_set_default_bool(settings, "vsync", true);
}

obs_properties_t* mf_source_get_properties(void* data) {
    obs_properties_t* props = obs_properties_create();
    
    obs_properties_add_text(props, "shared_handle", "Shared Handle Name", OBS_TEXT_DEFAULT);
    
    auto customScale = obs_properties_add_bool(props, "custom_scale", "Custom Output Size");
    
    obs_properties_add_int(props, "output_width", "Output Width", 1, 16384, 1);
    obs_properties_add_int(props, "output_height", "Output Height", 1, 16384, 1);
    
    obs_properties_add_float_slider(props, "scale_x", "Scale X", 0.01, 10.0, 0.01);
    obs_properties_add_float_slider(props, "scale_y", "Scale Y", 0.01, 10.0, 0.01);
    
    obs_properties_add_bool(props, "vsync", "VSync");
    
    obs_properties_add_button(props, "refresh", "Refresh Connection",
        [](obs_properties_t* props, obs_property_t* property, void* data) {
            MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
            if (s) {
                s->sharedHandle = nullptr;
                s->sharedTexture.Reset();
                s->obsTexture = nullptr;
            }
            return true;
        });
    
    return props;
}

void* mf_source_create(obs_data_t* settings, obs_source_t* source) {
    MonitorFusionSource* s = new MonitorFusionSource();
    s->source = source;
    s->lastFrameTime = std::chrono::steady_clock::now();
    
    // Get D3D11 device from OBS
    if (gs_get_device_type() == GS_DEVICE_DIRECT3D_11) {
        s->d3d11Device = reinterpret_cast<ID3D11Device*>(gs_get_device_obj());
        if (s->d3d11Device) {
            s->d3d11Device->GetImmediateContext(&s->d3d11Context);
        }
    }
    
    mf_source_update(s, settings);
    
    blog(LOG_INFO, "[MonitorFusion] Source created");
    return s;
}

void mf_source_destroy(void* data) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s) return;
    
    if (s->obsTexture) {
        gs_texture_destroy(s->obsTexture);
    }
    
    s->sharedSRV.Reset();
    s->sharedTexture.Reset();
    s->d3d11Context.Reset();
    s->d3d11Device.Reset();
    
    if (s->sharedHandle) {
        CloseHandle(s->sharedHandle);
    }
    
    delete s;
    blog(LOG_INFO, "[MonitorFusion] Source destroyed");
}

void mf_source_update(void* data, obs_data_t* settings) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s) return;
    
    s->sharedHandleName = obs_data_get_string(settings, "shared_handle");
    s->outputWidth = static_cast<uint32_t>(obs_data_get_int(settings, "output_width"));
    s->outputHeight = static_cast<uint32_t>(obs_data_get_int(settings, "output_height"));
    s->scaleX = static_cast<float>(obs_data_get_double(settings, "scale_x"));
    s->scaleY = static_cast<float>(obs_data_get_double(settings, "scale_y"));
    
    blog(LOG_INFO, "[MonitorFusion] Source updated, handle: %ls", s->sharedHandleName.c_str());
}

void mf_source_activate(void* data) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (s) {
        blog(LOG_INFO, "[MonitorFusion] Source activated");
    }
}

void mf_source_deactivate(void* data) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (s) {
        blog(LOG_INFO, "[MonitorFusion] Source deactivated");
    }
}

void mf_source_video_tick(void* data, float seconds) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s || !s->d3d11Device) return;
    
    // Try to open shared texture if not already done
    if (!s->sharedTexture && !s->sharedHandleName.empty()) {
        // Open named shared handle
        HANDLE handle = OpenEventLog(nullptr, L"");
        
        // The shared texture is accessed by opening the named handle
        // In practice, this uses the D3D11 OpenSharedResourceByName or similar
        // For simplicity, we'll attempt to open via a known file mapping
        HANDLE sharedHandle = nullptr;
        
        // Alternative: use a shared memory approach
        // The MonitorFusion process creates the shared texture with a known name
        // OBS accesses it via that name
        
        ComPtr<ID3D11Device1> device1;
        if (SUCCEEDED(s->d3d11Device.As(&device1))) {
            // Try to open shared resource by name
            // This is a simplified example - production code uses IPC to pass the handle
            s->isValid = false;
        }
    }
    
    // Copy shared texture to OBS texture
    if (s->sharedTexture && s->d3d11Context) {
        D3D11_TEXTURE2D_DESC desc;
        s->sharedTexture->GetDesc(&desc);
        
        if (!s->obsTexture || s->width != desc.Width || s->height != desc.Height) {
            s->width = desc.Width;
            s->height = desc.Height;
            
            if (s->obsTexture) {
                gs_texture_destroy(s->obsTexture);
            }
            
            uint32_t outW = s->outputWidth > 0 ? s->outputWidth : s->width;
            uint32_t outH = s->outputHeight > 0 ? s->outputHeight : s->height;
            
            s->obsTexture = gs_texture_create_gdi(
                static_cast<uint32_t>(outW * s->scaleX),
                static_cast<uint32_t>(outH * s->scaleY)
            );
        }
        
        s->isValid = (s->obsTexture != nullptr);
    }
    
    // Update FPS
    s->frameCount++;
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration<float>(now - s->lastFrameTime).count();
    if (elapsed >= 1.0f) {
        s->fps = static_cast<float>(s->frameCount) / elapsed;
        s->frameCount = 0;
        s->lastFrameTime = now;
    }
}

void mf_source_video_render(void* data, gs_effect_t* effect) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s || !s->obsTexture || !s->isValid) return;
    
    // Draw the shared texture using OBS rendering
    gs_eparam_t* param = gs_effect_get_param_by_name(effect, "image");
    if (param) {
        gs_effect_set_texture(param, s->obsTexture);
    }
    
    gs_draw_sprite(s->obsTexture, 0, s->width, s->height);
}

uint32_t mf_source_get_width(void* data) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s) return 0;
    
    if (s->outputWidth > 0) return s->outputWidth;
    return static_cast<uint32_t>(s->width * s->scaleX);
}

uint32_t mf_source_get_height(void* data) {
    MonitorFusionSource* s = static_cast<MonitorFusionSource*>(data);
    if (!s) return 0;
    
    if (s->outputHeight > 0) return s->outputHeight;
    return static_cast<uint32_t>(s->height * s->scaleY);
}
