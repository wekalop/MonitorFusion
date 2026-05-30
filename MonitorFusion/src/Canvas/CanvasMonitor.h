#pragma once

#include "Core/Platform.h"
#include "Capture/DesktopDuplicator.h"

namespace monitorfusion {

class CanvasMonitor {
public:
    CanvasMonitor(uint32_t id, uint32_t outputIndex, uint32_t width, uint32_t height);
    ~CanvasMonitor() = default;

    uint32_t GetId() const { return m_id; }
    uint32_t GetOutputIndex() const { return m_outputIndex; }
    uint32_t GetWidth() const { return m_width; }
    uint32_t GetHeight() const { return m_height; }
    
    void SetCanvasPosition(int x, int y) { m_canvasX = x; m_canvasY = y; }
    std::pair<int, int> GetCanvasPosition() const { return { m_canvasX, m_canvasY }; }
    
    void SetVisible(bool visible) { m_visible = visible; }
    bool IsVisible() const { return m_visible; }
    bool& GetVisibilityRef() { return m_visible; }
    
    void SetOpacity(float opacity) { m_opacity = std::clamp(opacity, 0.0f, 1.0f); }
    float GetOpacity() const { return m_opacity; }
    
    void SetCropRect(const RECT& crop) { m_cropRect = crop; m_hasCrop = true; }
    void ClearCrop() { m_hasCrop = false; }
    bool HasCrop() const { return m_hasCrop; }
    RECT GetCropRect() const { return m_cropRect; }
    
    void SetFrame(std::shared_ptr<CapturedFrame> frame);
    std::shared_ptr<CapturedFrame> GetCurrentFrame() const { return m_currentFrame; }
    
    void SetLabel(const std::wstring& label) { m_label = label; }
    std::wstring GetLabel() const { return m_label; }
    
    float GetRotation() const { return m_rotation; }
    void SetRotation(float degrees) { m_rotation = degrees; }
    
    XMMATRIX GetTransformMatrix() const;

private:
    uint32_t m_id;
    uint32_t m_outputIndex;
    uint32_t m_width;
    uint32_t m_height;
    int m_canvasX = 0;
    int m_canvasY = 0;
    bool m_visible = true;
    float m_opacity = 1.0f;
    float m_rotation = 0.0f;
    bool m_hasCrop = false;
    RECT m_cropRect = {};
    std::wstring m_label;
    
    std::shared_ptr<CapturedFrame> m_currentFrame;
};

} // namespace monitorfusion
