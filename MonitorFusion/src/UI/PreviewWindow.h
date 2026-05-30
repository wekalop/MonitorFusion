#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class D3D11Device;
class VirtualCanvas;
class Compositor;

class PreviewWindow {
public:
    PreviewWindow(D3D11Device* device, VirtualCanvas* canvas, Compositor* compositor);
    ~PreviewWindow();

    bool Initialize();
    void Shutdown();
    void Render();
    
    void OnMouseWheel(int delta);
    void OnMiddleButtonDown(int x, int y);
    void OnMiddleButtonUp();
    void OnPan(int x, int y);
    void OnLeftClick(int x, int y);
    void OnDrag(int x, int y);
    
    void SetZoom(float zoom) { m_zoom = std::clamp(zoom, 0.01f, 100.0f); }
    float GetZoom() const { return m_zoom; }
    
    void SetPanOffset(float x, float y) { m_panX = x; m_panY = y; }
    std::pair<float, float> GetPanOffset() const { return { m_panX, m_panY }; }
    
    void ResetView();
    void FitToWindow();
    
    bool IsOpen() const { return m_open; }
    void SetOpen(bool open) { m_open = open; }

private:
    void RenderCanvasPreview();
    void RenderMinimap();
    
    D3D11Device* m_device = nullptr;
    VirtualCanvas* m_canvas = nullptr;
    Compositor* m_compositor = nullptr;
    
    bool m_open = true;
    float m_zoom = 1.0f;
    float m_panX = 0.0f;
    float m_panY = 0.0f;
    bool m_isPanning = false;
    int m_lastMouseX = 0;
    int m_lastMouseY = 0;
    
    bool m_showMinimap = true;
    bool m_showLabels = true;
    bool m_showGrid = false;
};

} // namespace monitorfusion
