#pragma once

#include "Core/Platform.h"

struct ImGuiContext;

namespace monitorfusion {

class D3D11Device;

class ImGuiManager {
public:
    ImGuiManager(D3D11Device* device, HWND hwnd);
    ~ImGuiManager();

    bool Initialize();
    void Shutdown();
    
    void BeginFrame();
    void EndFrame();
    
    bool WantsCaptureMouse() const;
    bool WantsCaptureKeyboard() const;
    
    D3D11Device* GetDevice() const { return m_device; }
    HWND GetHwnd() const { return m_hwnd; }

private:
    void CreateFontsTexture();
    void CreateDeviceObjects();

    D3D11Device* m_device = nullptr;
    HWND m_hwnd = nullptr;
    
    ComPtr<ID3D11ShaderResourceView> m_fontSRV;
    ComPtr<ID3D11SamplerState> m_fontSampler;
    
    bool m_initialized = false;
};

} // namespace monitorfusion
