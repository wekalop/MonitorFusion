#include "UI/LayoutEditor.h"
#include "Canvas/VirtualCanvas.h"
#include "Canvas/CanvasMonitor.h"
#include "Canvas/LayoutProfile.h"
#include "Core/Logger.h"

#include <imgui.h>
#include <codecvt>
#include <locale>

namespace monitorfusion {

static std::string WidenToNarrow(const std::wstring& wstr) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.to_bytes(wstr);
}

static std::wstring NarrowToWiden(const std::string& str) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.from_bytes(str);
}

LayoutEditor::LayoutEditor(VirtualCanvas* canvas)
    : m_canvas(canvas) {
}

void LayoutEditor::Initialize() {
    MF_LOG_INFO("LayoutEditor initialized");
}

void LayoutEditor::Render() {
    if (!m_open || !m_canvas) return;
    
    ImGui::Begin("Layout Editor", &m_open);
    
    if (ImGui::BeginTabBar("LayoutTabs")) {
        if (ImGui::BeginTabItem("Monitors")) {
            RenderMonitorList();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Layout")) {
            RenderLayoutControls();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Properties")) {
            RenderMonitorProperties();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Profiles")) {
            RenderProfileControls();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    
    ImGui::End();
}

void LayoutEditor::RenderMonitorList() {
    ImGui::Text("Detected Monitors: %u", m_canvas->GetMonitorCount());
    ImGui::Separator();
    
    for (const auto& monitor : m_canvas->GetMonitors()) {
        if (!monitor) continue;
        
        ImGui::PushID((int)monitor->GetId());
        
        bool vis = monitor->IsVisible();
        ImGui::Checkbox("##visible", &vis);
        monitor->SetVisible(vis);
        ImGui::SameLine();
        
        bool selected = (m_activeMonitor == monitor->GetId());
        std::string label = WidenToNarrow(monitor->GetLabel());
        if (ImGui::Selectable(label.c_str(), &selected, ImGuiSelectableFlags_SpanAllColumns)) {
            m_activeMonitor = monitor->GetId();
        }
        
        auto [x, y] = monitor->GetCanvasPosition();
        ImGui::TextDisabled("Output %u | %ux%u @ (%d,%d)", 
                            monitor->GetOutputIndex(), monitor->GetWidth(), 
                            monitor->GetHeight(), x, y);
        
        ImGui::PopID();
    }
}

void LayoutEditor::RenderLayoutControls() {
    const char* layoutModes[] = { "Horizontal", "Vertical", "Grid", "Windows Layout", "Custom" };
    
    ImGui::Combo("Arrangement", &m_selectedLayout, layoutModes, IM_ARRAYSIZE(layoutModes));
    
    ImGui::SliderInt("Padding", &m_padding, 0, 50);
    ImGui::SliderInt("Spacing", &m_spacing, 0, 50);
    
    if (ImGui::Button("Apply Layout", ImVec2(-1, 0))) {
        CanvasLayout layout;
        layout.arrangement = static_cast<CanvasLayout::Arrangement>(m_selectedLayout);
        layout.padding = m_padding;
        layout.spacing = m_spacing;
        m_canvas->AutoLayout(layout);
    }
    
    ImGui::Separator();
    
    ImGui::Checkbox("Show Grid", &m_showGrid);
    ImGui::Checkbox("Show Labels", &m_showLabels);
    ImGui::Checkbox("Lock Monitor Positions", &m_lockMonitors);
    
    if (ImGui::Button("Reset View", ImVec2(-1, 0))) {
    }
}

void LayoutEditor::RenderMonitorProperties() {
    if (m_activeMonitor == 0) {
        ImGui::TextDisabled("Select a monitor to edit properties");
        return;
    }
    
    auto monitor = m_canvas->GetMonitor(m_activeMonitor);
    if (!monitor) {
        m_activeMonitor = 0;
        return;
    }
    
    ImGui::Text("Monitor %u Properties", m_activeMonitor);
    ImGui::Separator();
    
    auto [x, y] = monitor->GetCanvasPosition();
    int posX = x, posY = y;
    
    if (ImGui::DragInt("Position X", &posX, 1.0f, -10000, 10000)) {
        monitor->SetCanvasPosition(posX, posY);
        m_canvas->RearrangeMonitors();
    }
    if (ImGui::DragInt("Position Y", &posY, 1.0f, -10000, 10000)) {
        monitor->SetCanvasPosition(posX, posY);
        m_canvas->RearrangeMonitors();
    }
    
    bool visible = monitor->IsVisible();
    if (ImGui::Checkbox("Visible", &visible)) {
        monitor->SetVisible(visible);
    }
    
    float opacity = monitor->GetOpacity();
    if (ImGui::SliderFloat("Opacity", &opacity, 0.0f, 1.0f)) {
        monitor->SetOpacity(opacity);
    }
    
    float rotation = monitor->GetRotation();
    if (ImGui::SliderFloat("Rotation", &rotation, -180.0f, 180.0f)) {
        monitor->SetRotation(rotation);
    }
    
    ImGui::Text("Resolution: %ux%u", monitor->GetWidth(), monitor->GetHeight());
    ImGui::Text("Output Index: %u", monitor->GetOutputIndex());
}

void LayoutEditor::RenderProfileControls() {
    ImGui::InputText("Profile Name", m_profileName, IM_ARRAYSIZE(m_profileName));
    ImGui::InputText("Profile Path", m_profilePath, IM_ARRAYSIZE(m_profilePath));
    
    if (ImGui::Button("Save Profile", ImVec2(-1, 0))) {
        std::wstring path = NarrowToWiden(std::string(m_profilePath));
        m_canvas->SaveProfile(path);
    }
    
    if (ImGui::Button("Load Profile", ImVec2(-1, 0))) {
        std::wstring path = NarrowToWiden(std::string(m_profilePath));
        m_canvas->LoadProfile(path);
    }
    
    ImGui::Separator();
    
    if (ImGui::Button("Export as OBS Scene", ImVec2(-1, 0))) {
    }
}

void LayoutEditor::Shutdown() {
}

} // namespace monitorfusion
