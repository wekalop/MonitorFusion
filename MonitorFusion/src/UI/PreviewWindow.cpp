#include "UI/PreviewWindow.h"
#include "Rendering/D3D11Device.h"
#include "Rendering/Compositor.h"
#include "Canvas/VirtualCanvas.h"
#include "Canvas/CanvasMonitor.h"
#include "Core/Logger.h"

#include <imgui.h>

namespace monitorfusion {

PreviewWindow::PreviewWindow(D3D11Device* device, VirtualCanvas* canvas, Compositor* compositor)
    : m_device(device)
    , m_canvas(canvas)
    , m_compositor(compositor) {
}

PreviewWindow::~PreviewWindow() {
    Shutdown();
}

bool PreviewWindow::Initialize() {
    if (!m_device || !m_canvas || !m_compositor) {
        MF_LOG_ERROR("PreviewWindow: Invalid device, canvas, or compositor");
        return false;
    }
    
    MF_LOG_INFO("PreviewWindow initialized");
    return true;
}

void PreviewWindow::Render() {
    if (!m_open) return;
    
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    
    ImGui::Begin("Canvas Preview", &m_open, 
                 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                 ImGuiWindowFlags_NoCollapse);
    
    ImVec2 availSize = ImGui::GetContentRegionAvail();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 cursorPos = ImGui::GetCursorScreenPos();
    
    drawList->AddRectFilled(cursorPos, 
                             ImVec2(cursorPos.x + availSize.x, cursorPos.y + availSize.y),
                             IM_COL32(10, 10, 14, 255));
    
    ImGuiIO& io = ImGui::GetIO();
    auto [canvasWidth, canvasHeight] = m_canvas->GetCanvasDimensions();
    
    if (ImGui::IsWindowHovered()) {
        float wheel = io.MouseWheel;
        if (wheel != 0.0f) {
            float zoomFactor = (wheel > 0) ? 1.1f : (1.0f / 1.1f);
            m_zoom = std::clamp(m_zoom * zoomFactor, 0.01f, 100.0f);
        }
    }
    
    if (ImGui::IsWindowHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
        if (!m_isPanning) {
            m_isPanning = true;
            m_lastMouseX = static_cast<int>(io.MousePos.x);
            m_lastMouseY = static_cast<int>(io.MousePos.y);
        }
        m_panX += (io.MousePos.x - m_lastMouseX) / m_zoom;
        m_panY += (io.MousePos.y - m_lastMouseY) / m_zoom;
        m_lastMouseX = static_cast<int>(io.MousePos.x);
        m_lastMouseY = static_cast<int>(io.MousePos.y);
    } else {
        m_isPanning = false;
    }
    
    ImVec2 canvasPos = ImVec2(cursorPos.x + availSize.x * 0.5f + m_panX * m_zoom,
                               cursorPos.y + availSize.y * 0.5f + m_panY * m_zoom);
    
    float scaleX = availSize.x / (canvasWidth > 0 ? (float)canvasWidth : 1.0f);
    float scaleY = availSize.y / (canvasHeight > 0 ? (float)canvasHeight : 1.0f);
    float fitScale = std::min(scaleX, scaleY) * 0.9f;
    float displayScale = fitScale * m_zoom;
    
    ID3D11ShaderResourceView* outputSRV = m_compositor->GetOutputSRV();
    if (outputSRV) {
        ImVec2 imageSize(canvasWidth * displayScale, canvasHeight * displayScale);
        ImVec2 imagePos(canvasPos.x - imageSize.x * 0.5f, canvasPos.y - imageSize.y * 0.5f);
        
        ImTextureID texId = (ImTextureID)(intptr_t)outputSRV;
        drawList->AddImage(
            texId,
            imagePos,
            ImVec2(imagePos.x + imageSize.x, imagePos.y + imageSize.y),
            ImVec2(0, 0),
            ImVec2(1, 1)
        );
        
        if (m_showLabels) {
            char buf[128];
            for (const auto& monitor : m_canvas->GetMonitors()) {
                if (!monitor->IsVisible()) continue;
                
                auto [monX, monY] = monitor->GetCanvasPosition();
                float labelX = imagePos.x + monX * displayScale;
                float labelY = imagePos.y + monY * displayScale;
                
                snprintf(buf, sizeof(buf), "Monitor %u [%ux%u]", 
                         monitor->GetId(), monitor->GetWidth(), monitor->GetHeight());
                
                drawList->AddText(
                    ImVec2(labelX + 8, labelY + 8),
                    IM_COL32(255, 255, 255, 200),
                    buf
                );
            }
        }
    }
    
    ImGui::End();
    ImGui::PopStyleVar(2);
    
    if (m_showMinimap) {
        RenderMinimap();
    }
}

void PreviewWindow::RenderMinimap() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4);
    ImGui::Begin("Minimap", &m_showMinimap, 
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
    
    auto [canvasWidth, canvasHeight] = m_canvas->GetCanvasDimensions();
    
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float minimapSize = 150.0f;
    float minimapScale = minimapSize / (float)std::max(canvasWidth, canvasHeight);
    
    drawList->AddRectFilled(pos, ImVec2(pos.x + minimapSize, pos.y + minimapSize),
                             IM_COL32(10, 10, 14, 200));
    
    for (const auto& monitor : m_canvas->GetMonitors()) {
        if (!monitor->IsVisible()) continue;
        
        auto [monX, monY] = monitor->GetCanvasPosition();
        float rx = pos.x + monX * minimapScale;
        float ry = pos.y + monY * minimapScale;
        float rw = monitor->GetWidth() * minimapScale;
        float rh = monitor->GetHeight() * minimapScale;
        
        drawList->AddRect(ImVec2(rx, ry), ImVec2(rx + rw, ry + rh),
                           IM_COL32(100, 200, 255, 200));
    }
    
    float vx = pos.x + (-m_panX + (canvasWidth / m_zoom) * 0.5f - canvasWidth * 0.5f) * minimapScale;
    float vy = pos.y + (-m_panY + (canvasHeight / m_zoom) * 0.5f - canvasHeight * 0.5f) * minimapScale;
    float vw = (canvasWidth / m_zoom) * minimapScale;
    float vh = (canvasHeight / m_zoom) * minimapScale;
    
    drawList->AddRect(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh),
                       IM_COL32(255, 255, 255, 100));
    
    ImGui::Dummy(ImVec2(minimapSize, minimapSize));
    ImGui::End();
    ImGui::PopStyleVar();
}

void PreviewWindow::OnMouseWheel(int delta) {
    float zoomFactor = (delta > 0) ? 1.1f : (1.0f / 1.1f);
    m_zoom = std::clamp(m_zoom * zoomFactor, 0.01f, 100.0f);
}

void PreviewWindow::OnMiddleButtonDown(int x, int y) {
    m_isPanning = true;
    m_lastMouseX = x;
    m_lastMouseY = y;
}

void PreviewWindow::OnMiddleButtonUp() {
    m_isPanning = false;
}

void PreviewWindow::OnPan(int x, int y) {
    if (m_isPanning) {
        m_panX += (x - m_lastMouseX) / m_zoom;
        m_panY += (y - m_lastMouseY) / m_zoom;
        m_lastMouseX = x;
        m_lastMouseY = y;
    }
}

void PreviewWindow::OnLeftClick(int x, int y) {
}

void PreviewWindow::OnDrag(int x, int y) {
}

void PreviewWindow::ResetView() {
    m_zoom = 1.0f;
    m_panX = 0.0f;
    m_panY = 0.0f;
}

void PreviewWindow::FitToWindow() {
}

void PreviewWindow::Shutdown() {
}

} // namespace monitorfusion
