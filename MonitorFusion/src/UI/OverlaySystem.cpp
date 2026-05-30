#include "UI/OverlaySystem.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

#include <imgui.h>

namespace monitorfusion {

OverlaySystem::OverlaySystem(D3D11Device* device)
    : m_device(device) {
}

OverlaySystem::~OverlaySystem() {
    Shutdown();
}

bool OverlaySystem::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device) {
        MF_LOG_ERROR("OverlaySystem: Invalid device");
        return false;
    }
    
    m_initialized = true;
    MF_LOG_INFO("OverlaySystem initialized");
    return true;
}

void OverlaySystem::Render() {
    if (!m_initialized) return;
    
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    
    for (const auto& [id, item] : m_overlays) {
        if (!item.visible) continue;
        
        if (item.type == OverlayItem::Type::Text && !item.text.empty()) {
            ImU32 color = IM_COL32(
                (int)(item.r * 255),
                (int)(item.g * 255),
                (int)(item.b * 255),
                (int)(item.opacity * 255)
            );
            drawList->AddText(
                ImVec2((float)item.x, (float)item.y),
                color,
                item.text.c_str()
            );
        }
    }
    
    if (m_showEditor) {
        RenderOverlayEditor();
    }
}

uint32_t OverlaySystem::AddOverlay(const OverlayItem& item) {
    uint32_t id = m_nextId++;
    m_overlays.emplace_back(id, item);
    
    std::sort(m_overlays.begin(), m_overlays.end(),
        [](const auto& a, const auto& b) {
            return a.second.zOrder < b.second.zOrder;
        });
    
    return id;
}

void OverlaySystem::RemoveOverlay(uint32_t id) {
    auto it = std::find_if(m_overlays.begin(), m_overlays.end(),
        [id](const auto& pair) { return pair.first == id; });
    if (it != m_overlays.end()) {
        m_overlays.erase(it);
    }
}

void OverlaySystem::ClearOverlays() {
    m_overlays.clear();
}

OverlayItem* OverlaySystem::GetOverlay(uint32_t id) {
    for (auto& [oid, item] : m_overlays) {
        if (oid == id) return &item;
    }
    return nullptr;
}

void OverlaySystem::RenderOverlayEditor() {
    ImGui::Begin("Overlay Editor", &m_showEditor);
    
    if (ImGui::Button("Add Text Overlay", ImVec2(-1, 0))) {
        OverlayItem item;
        item.type = OverlayItem::Type::Text;
        item.text = "New Text";
        item.x = 100;
        item.y = 100;
        AddOverlay(item);
    }
    
    if (ImGui::Button("Add Image Overlay", ImVec2(-1, 0))) {
        OverlayItem item;
        item.type = OverlayItem::Type::Image;
        item.x = 100;
        item.y = 100;
        AddOverlay(item);
    }
    
    ImGui::Separator();
    
    for (auto& [id, item] : m_overlays) {
        ImGui::PushID((int)id);
        
        ImGui::Checkbox("##vis", &item.visible);
        ImGui::SameLine();
        
        if (ImGui::CollapsingHeader(item.text.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragInt("X", &item.x, 1.0f);
            ImGui::DragInt("Y", &item.y, 1.0f);
            ImGui::DragInt("Width", &item.width, 1.0f, 1, 4096);
            ImGui::DragInt("Height", &item.height, 1.0f, 1, 4096);
            ImGui::SliderFloat("Opacity", &item.opacity, 0.0f, 1.0f);
            
            if (item.type == OverlayItem::Type::Text) {
                char buf[256];
                strncpy_s(buf, item.text.c_str(), sizeof(buf) - 1);
                if (ImGui::InputText("Text", buf, sizeof(buf))) {
                    item.text = buf;
                }
                ImGui::SliderFloat("Font Size", &item.fontSize, 8.0f, 128.0f);
            }
            
            if (ImGui::Button("Remove")) {
                RemoveOverlay(id);
            }
        }
        
        ImGui::PopID();
    }
    
    ImGui::End();
}

void OverlaySystem::Shutdown() {
    m_overlays.clear();
    m_initialized = false;
}

} // namespace monitorfusion
