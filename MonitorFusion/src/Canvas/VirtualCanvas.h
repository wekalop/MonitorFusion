#pragma once

#include "Core/Platform.h"
#include <memory>
#include <vector>
#include <utility>

namespace monitorfusion {

class D3D11Device;
class DesktopDuplicatorManager;
class CanvasMonitor;
class ShaderManager;

struct CanvasLayout {
    enum class Arrangement {
        Horizontal,
        Vertical,
        Grid,
        WindowsLayout,
        Custom
    };
    
    Arrangement arrangement = Arrangement::Custom;
    int padding = 2;
    int spacing = 4;
    XMFLOAT2 offset = { 0, 0 };
};

class VirtualCanvas {
public:
    VirtualCanvas(D3D11Device* device, DesktopDuplicatorManager* captureManager);
    ~VirtualCanvas();

    bool Initialize();
    void Shutdown();
    bool Update();
    
    // Monitor management
    uint32_t AddMonitor(uint32_t outputIndex, uint32_t width, uint32_t height);
    void RemoveMonitor(uint32_t monitorId);
    void ClearMonitors();
    uint32_t GetMonitorCount() const;
    
    // Layout
    void AutoLayout(const CanvasLayout& layout);
    void SetMonitorPosition(uint32_t monitorId, int x, int y);
    void SetMonitorVisibility(uint32_t monitorId, bool visible);
    void SetMonitorOpacity(uint32_t monitorId, float opacity);
    void RearrangeMonitors();
    
    // Canvas
    std::pair<uint32_t, uint32_t> GetCanvasDimensions() const;
    ID3D11Texture2D* GetCanvasTexture() const { return m_canvasTexture.Get(); }
    
    // Access
    const std::vector<std::shared_ptr<CanvasMonitor>>& GetMonitors() const { return m_monitors; }
    std::shared_ptr<CanvasMonitor> GetMonitor(uint32_t monitorId) const;
    ShaderManager* GetShaderManager() const { return m_shaderManager.get(); }
    
    // Hotplug
    void HandleMonitorChange();
    
    // Profiles
    bool SaveProfile(const std::wstring& path);
    bool LoadProfile(const std::wstring& path);
    
    // State
    uint32_t GetCanvasWidth() const { return m_canvasWidth; }
    uint32_t GetCanvasHeight() const { return m_canvasHeight; }
    uint32_t GetNextMonitorId() { return m_nextMonitorId++; }

private:
    bool CreateCanvasTexture(uint32_t width, uint32_t height);
    void RecalculateCanvas();

    D3D11Device* m_device = nullptr;
    DesktopDuplicatorManager* m_captureManager = nullptr;
    
    UniquePtr<ShaderManager> m_shaderManager;
    
    std::vector<std::shared_ptr<CanvasMonitor>> m_monitors;
    ComPtr<ID3D11Texture2D> m_canvasTexture;
    
    uint32_t m_canvasWidth = 1920;
    uint32_t m_canvasHeight = 1080;
    uint32_t m_nextMonitorId = 1;
    bool m_needsRebuild = false;
    bool m_initialized = false;
    
    CanvasLayout m_currentLayout;
};

} // namespace monitorfusion
