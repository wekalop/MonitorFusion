#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class D3D11Device;

class Renderer {
public:
    explicit Renderer(D3D11Device* device);
    ~Renderer();

    bool Initialize();
    void Shutdown();
    void Render(ID3D11Texture2D* source, UINT sourceWidth, UINT sourceHeight);
    void Resize(UINT width, UINT height);

    ID3D11RenderTargetView* GetMainRTV() const { return m_mainRTV.Get(); }
    
    void SetClearColor(float r, float g, float b, float a) {
        m_clearColor = XMFLOAT4(r, g, b, a);
    }

    void SetVSync(bool enabled) { m_vsync = enabled; }
    bool GetVSync() const { return m_vsync; }

private:
    bool CreateShaders();
    bool CreateVertexBuffer();

    D3D11Device* m_device = nullptr;
    
    ComPtr<ID3D11RenderTargetView> m_mainRTV;
    
    // Cached shader objects (compiled once, reused every frame)
    ComPtr<ID3D11VertexShader> m_vs;
    ComPtr<ID3D11PixelShader> m_ps;
    ComPtr<ID3D11InputLayout> m_inputLayout;
    ComPtr<ID3D11SamplerState> m_sampler;
    ComPtr<ID3D11Buffer> m_vertexBuffer;
    UINT m_vertexStride = 0;
    
    XMFLOAT4 m_clearColor = { 0.0f, 0.0f, 0.0f, 1.0f };
    bool m_vsync = true;
    bool m_initialized = false;
};

} // namespace monitorfusion
