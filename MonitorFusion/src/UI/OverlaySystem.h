#pragma once

#include "Core/Platform.h"
#include <string>
#include <vector>

struct ImDrawList;

namespace monitorfusion {

class D3D11Device;

struct OverlayItem {
    enum class Type {
        Text,
        Image,
        Webcam,
        Browser,
        Countdown
    };
    
    Type type = Type::Text;
    std::string text;
    std::wstring imagePath;
    int x = 0, y = 0;
    int width = 320, height = 240;
    float opacity = 1.0f;
    bool visible = true;
    uint32_t zOrder = 0;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    float fontSize = 16.0f;
};

class OverlaySystem {
public:
    explicit OverlaySystem(D3D11Device* device);
    ~OverlaySystem();

    bool Initialize();
    void Shutdown();
    void Render();
    
    uint32_t AddOverlay(const OverlayItem& item);
    void RemoveOverlay(uint32_t id);
    void ClearOverlays();
    
    OverlayItem* GetOverlay(uint32_t id);
    const std::vector<std::pair<uint32_t, OverlayItem>>& GetOverlays() const { return m_overlays; }
    
    void ShowOverlayEditor(bool show) { m_showEditor = show; }
    bool IsEditorVisible() const { return m_showEditor; }
    
private:
    void RenderOverlayEditor();
    
    D3D11Device* m_device = nullptr;
    std::vector<std::pair<uint32_t, OverlayItem>> m_overlays;
    uint32_t m_nextId = 1;
    bool m_showEditor = false;
    bool m_initialized = false;
};

} // namespace monitorfusion
