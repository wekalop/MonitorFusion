#include "Canvas/CanvasMonitor.h"

namespace monitorfusion {

CanvasMonitor::CanvasMonitor(uint32_t id, uint32_t outputIndex, uint32_t width, uint32_t height)
    : m_id(id)
    , m_outputIndex(outputIndex)
    , m_width(width)
    , m_height(height) {
    m_label = L"Monitor " + std::to_wstring(id);
}

void CanvasMonitor::SetFrame(std::shared_ptr<CapturedFrame> frame) {
    if (frame) {
        m_currentFrame = frame;
    }
}

XMMATRIX CanvasMonitor::GetTransformMatrix() const {
    XMMATRIX transform = XMMatrixIdentity();
    
    // Translation
    transform *= XMMatrixTranslation(static_cast<float>(m_canvasX), static_cast<float>(m_canvasY), 0.0f);
    
    // Rotation (around center)
    if (m_rotation != 0.0f) {
        float cx = m_width / 2.0f;
        float cy = m_height / 2.0f;
        transform *= XMMatrixTranslation(-cx, -cy, 0.0f);
        transform *= XMMatrixRotationZ(XMConvertToRadians(m_rotation));
        transform *= XMMatrixTranslation(cx, cy, 0.0f);
    }
    
    return transform;
}

} // namespace monitorfusion
