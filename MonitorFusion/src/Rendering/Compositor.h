#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class D3D11Device;
class VirtualCanvas;
class ShaderManager;
struct ShaderPair;

struct MonitorRenderInfo {
    XMMATRIX transform;
    XMFLOAT2 sourceOffset;
    XMFLOAT2 sourceScale;
    XMFLOAT4 borderColor;
    UINT monitorIndex;
    float opacity;
    bool visible;
};

class Compositor {
public:
    Compositor(D3D11Device* device, VirtualCanvas* canvas);
    ~Compositor();

    bool Initialize();
    void Shutdown();
    void Composite(ID3D11Texture2D* canvasTexture);
    void Resize(UINT width, UINT height);
    
    ID3D11Texture2D* GetOutputTexture() const { return m_outputTexture.Get(); }
    ID3D11ShaderResourceView* GetOutputSRV() const { return m_outputSRV.Get(); }
    ID3D11RenderTargetView* GetOutputRTV() const { return m_outputRTV.Get(); }
    
    void ClearOutput();
    void SetBackgroundColor(float r, float g, float b, float a) { 
        m_bgColor = XMFLOAT4(r, g, b, a); 
    }
    
    void SetGridVisible(bool visible) { m_showGrid = visible; }
    bool IsGridVisible() const { return m_showGrid; }

private:
    bool CreateOutputTexture(UINT width, UINT height);
    void RenderMonitor(ID3D11ShaderResourceView* monitorSRV, const MonitorRenderInfo& info);
    void RenderGrid();
    void RenderCursor();

    D3D11Device* m_device = nullptr;
    VirtualCanvas* m_canvas = nullptr;
    
    ComPtr<ID3D11Texture2D> m_outputTexture;
    ComPtr<ID3D11RenderTargetView> m_outputRTV;
    ComPtr<ID3D11ShaderResourceView> m_outputSRV;
    
    XMFLOAT4 m_bgColor = { 0.05f, 0.05f, 0.08f, 1.0f };
    
    UINT m_width = 0;
    UINT m_height = 0;
    bool m_showGrid = false;
    bool m_initialized = false;
};

} // namespace monitorfusion
