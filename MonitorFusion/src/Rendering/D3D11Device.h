#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class D3D11Device {
public:
    D3D11Device() = default;
    ~D3D11Device();

    bool Initialize(HWND hwnd);
    void Shutdown();
    void Resize(UINT width, UINT height);
    void Present(bool vsync = true);
    void Clear(float r = 0.0f, float g = 0.0f, float b = 0.0f, float a = 0.0f);
    
    ID3D11Device* GetDevice() const { return m_device.Get(); }
    ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
    IDXGISwapChain* GetSwapChain() const { return m_swapChain.Get(); }
    ID3D11RenderTargetView* GetRenderTargetView() const { return m_rtv.Get(); }
    ID3D11DepthStencilView* GetDepthStencilView() const { return m_dsv.Get(); }
    ID3D11Texture2D* GetBackBuffer() const { return m_backBuffer.Get(); }
    
    UINT GetWidth() const { return m_width; }
    UINT GetHeight() const { return m_height; }
    float GetAspectRatio() const { return m_width / (float)m_height; }
    
    bool IsTearingSupported() const { return m_tearingSupported; }
    bool IsHDRSupported() const { return m_hdrSupported; }
    
    ComPtr<ID3D11Texture2D> CreateTexture2D(UINT width, UINT height, 
                                              DXGI_FORMAT format = DXGI_FORMAT_B8G8R8A8_UNORM,
                                              UINT bindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET,
                                              D3D11_USAGE usage = D3D11_USAGE_DEFAULT);
    
    ComPtr<ID3D11ShaderResourceView> CreateSRV(ID3D11Texture2D* texture);
    ComPtr<ID3D11RenderTargetView> CreateRTV(ID3D11Texture2D* texture);
    
    bool CreateSharedTexture(UINT width, UINT height, DXGI_FORMAT format, 
                              ID3D11Texture2D** outTexture, HANDLE* outHandle);

private:
    bool CreateDeviceAndSwapChain(HWND hwnd);
    bool CreateRenderTarget();
    bool CreateDepthStencil();
    bool CreateViewport();
    void CheckFeatureSupport();
    
    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<IDXGISwapChain4> m_swapChain;
    ComPtr<ID3D11RenderTargetView> m_rtv;
    ComPtr<ID3D11DepthStencilView> m_dsv;
    ComPtr<ID3D11Texture2D> m_backBuffer;
    ComPtr<ID3D11Texture2D> m_depthStencil;
    ComPtr<IDXGIFactory6> m_factory;
    
    DXGI_FORMAT m_backBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    DXGI_FORMAT m_depthStencilFormat = DXGI_FORMAT_D32_FLOAT;
    
    UINT m_width = 0;
    UINT m_height = 0;
    
    bool m_tearingSupported = false;
    bool m_hdrSupported = false;
    bool m_useHDR = false;
    bool m_vsyncEnabled = true;
    
    UINT m_deviceFlags = 0;
    D3D_FEATURE_LEVEL m_featureLevel = D3D_FEATURE_LEVEL_11_0;
};

} // namespace monitorfusion
