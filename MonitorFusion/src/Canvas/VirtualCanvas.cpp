#include "Canvas/VirtualCanvas.h"
#include "Canvas/CanvasMonitor.h"
#include "Rendering/D3D11Device.h"
#include "Rendering/ShaderManager.h"
#include "Capture/DesktopDuplicator.h"
#include "Core/Logger.h"

#include <fstream>
#include <sstream>

namespace monitorfusion {

VirtualCanvas::VirtualCanvas(D3D11Device* device, DesktopDuplicatorManager* captureManager)
    : m_device(device)
    , m_captureManager(captureManager) {
}

VirtualCanvas::~VirtualCanvas() {
    Shutdown();
}

bool VirtualCanvas::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_captureManager) {
        MF_LOG_ERROR("VirtualCanvas: Invalid device or capture manager");
        return false;
    }
    
    // Initialize shader manager
    m_shaderManager = std::make_unique<ShaderManager>(m_device);
    if (!m_shaderManager->Initialize()) {
        MF_LOG_ERROR("VirtualCanvas: Failed to initialize shader manager");
        return false;
    }
    
    // Create initial canvas texture
    if (!CreateCanvasTexture(m_canvasWidth, m_canvasHeight)) {
        MF_LOG_ERROR("VirtualCanvas: Failed to create canvas texture");
        return false;
    }
    
    // Build initial monitors from capture manager
    const auto& currentMonitors = m_captureManager->GetCurrentMonitors();
    for (const auto& mon : currentMonitors) {
        AddMonitor(mon.outputIndex, mon.width, mon.height);
    }
    
    if (m_monitors.empty()) {
        MF_LOG_WARN("No monitors detected, creating default canvas");
    } else {
        AutoLayout(CanvasLayout{ CanvasLayout::Arrangement::WindowsLayout });
    }
    
    m_initialized = true;
    MF_LOG_INFO("VirtualCanvas initialized with %llu monitors", m_monitors.size());
    return true;
}

uint32_t VirtualCanvas::AddMonitor(uint32_t outputIndex, uint32_t width, uint32_t height) {
    uint32_t id = GetNextMonitorId();
    auto monitor = std::make_shared<CanvasMonitor>(id, outputIndex, width, height);
    monitor->SetLabel(L"Monitor " + std::to_wstring(id));
    m_monitors.push_back(monitor);
    
    MF_LOG_INFO("Added monitor %u: output %u, %ux%u", id, outputIndex, width, height);
    m_needsRebuild = true;
    return id;
}

void VirtualCanvas::RemoveMonitor(uint32_t monitorId) {
    auto it = std::find_if(m_monitors.begin(), m_monitors.end(),
        [monitorId](const auto& m) { return m->GetId() == monitorId; });
    
    if (it != m_monitors.end()) {
        MF_LOG_INFO("Removed monitor %u", monitorId);
        m_monitors.erase(it);
        m_needsRebuild = true;
    }
}

void VirtualCanvas::ClearMonitors() {
    m_monitors.clear();
    m_needsRebuild = true;
}

uint32_t VirtualCanvas::GetMonitorCount() const {
    return static_cast<uint32_t>(m_monitors.size());
}

bool VirtualCanvas::Update() {
    bool changed = false;
    
    // Check if capture manager reported changes
    if (m_captureManager && m_captureManager->HasMonitorsChanged()) {
        MF_LOG_INFO("VirtualCanvas: Monitors changed, rebuilding");
        HandleMonitorChange();
        m_captureManager->ResetChangedFlag();
        changed = true;
    }
    
    // Update each monitor's frame from the capture manager
    for (size_t i = 0; i < m_monitors.size(); i++) {
        if (!m_monitors[i]->IsVisible()) continue;
        
        auto frame = m_captureManager->GetLatestFrame(static_cast<UINT>(i));
        if (frame && frame->valid) {
            m_monitors[i]->SetFrame(frame);
        } else {
            static bool warned[8] = {};
            if (!warned[i] && i < 8) {
                warned[i] = true;
                MF_LOG_WARN("VirtualCanvas: no valid frame for monitor %zu", i);
            }
        }
    }
    
    // Rebuild canvas if needed
    if (m_needsRebuild) {
        RecalculateCanvas();
        m_needsRebuild = false;
        changed = true;
    }
    
    return changed;
}

void VirtualCanvas::AutoLayout(const CanvasLayout& layout) {
    if (m_monitors.empty()) return;
    
    m_currentLayout = layout;
    
    switch (layout.arrangement) {
    case CanvasLayout::Arrangement::Horizontal:
        {
            int xOffset = layout.padding;
            int maxHeight = 0;
            for (auto& mon : m_monitors) {
                maxHeight = std::max(maxHeight, static_cast<int>(mon->GetHeight()));
            }
            for (auto& mon : m_monitors) {
                int yOffset = layout.padding + (maxHeight - static_cast<int>(mon->GetHeight())) / 2;
                mon->SetCanvasPosition(xOffset, yOffset);
                xOffset += static_cast<int>(mon->GetWidth()) + layout.spacing;
            }
        }
        break;
        
    case CanvasLayout::Arrangement::Vertical:
        {
            int yOffset = layout.padding;
            int maxWidth = 0;
            for (auto& mon : m_monitors) {
                maxWidth = std::max(maxWidth, static_cast<int>(mon->GetWidth()));
            }
            for (auto& mon : m_monitors) {
                int xOffset = layout.padding + (maxWidth - static_cast<int>(mon->GetWidth())) / 2;
                mon->SetCanvasPosition(xOffset, yOffset);
                yOffset += static_cast<int>(mon->GetHeight()) + layout.spacing;
            }
        }
        break;
        
    case CanvasLayout::Arrangement::Grid:
        {
            int cols = static_cast<int>(std::ceil(std::sqrt(m_monitors.size())));
            int x = layout.padding, y = layout.padding;
            int maxH = 0, rowMaxH = 0;
            int col = 0;
            for (auto& mon : m_monitors) {
                mon->SetCanvasPosition(x, y);
                rowMaxH = std::max(rowMaxH, static_cast<int>(mon->GetHeight()));
                col++;
                if (col >= cols) {
                    col = 0;
                    x = layout.padding;
                    y += rowMaxH + layout.spacing;
                    rowMaxH = 0;
                } else {
                    x += static_cast<int>(mon->GetWidth()) + layout.spacing;
                }
            }
        }
        break;
        
    case CanvasLayout::Arrangement::WindowsLayout:
        {
            if (!m_captureManager) break;
            const auto& monitors = m_captureManager->GetCurrentMonitors();
            if (monitors.empty()) break;
            
            // Compute bounding box across all monitors using DesktopCoordinates
            LONG minLeft = LONG_MAX, minTop = LONG_MAX;
            for (const auto& mi : monitors) {
                minLeft = std::min(minLeft, mi.desktopRect.left);
                minTop = std::min(minTop, mi.desktopRect.top);
            }
            
            // Set each monitor's canvas position relative to the bounding box origin
            for (size_t i = 0; i < m_monitors.size() && i < monitors.size(); i++) {
                const auto& mi = monitors[i];
                int canvasX = mi.desktopRect.left - minLeft;
                int canvasY = mi.desktopRect.top - minTop;
                m_monitors[i]->SetCanvasPosition(canvasX, canvasY);
            }
        }
        break;
        
    case CanvasLayout::Arrangement::Custom:
    default:
        // Use absolute positions from capture manager
        if (m_captureManager) {
            const auto& monitors = m_captureManager->GetCurrentMonitors();
            for (size_t i = 0; i < m_monitors.size() && i < monitors.size(); i++) {
                const auto& mi = monitors[i];
                m_monitors[i]->SetCanvasPosition(
                    mi.desktopRect.left,
                    mi.desktopRect.top
                );
            }
        }
        break;
    }
    
    RecalculateCanvas();
}

void VirtualCanvas::SetMonitorPosition(uint32_t monitorId, int x, int y) {
    for (auto& mon : m_monitors) {
        if (mon->GetId() == monitorId) {
            mon->SetCanvasPosition(x, y);
            m_needsRebuild = true;
            m_currentLayout.arrangement = CanvasLayout::Arrangement::Custom;
            break;
        }
    }
}

void VirtualCanvas::SetMonitorVisibility(uint32_t monitorId, bool visible) {
    for (auto& mon : m_monitors) {
        if (mon->GetId() == monitorId) {
            mon->SetVisible(visible);
            break;
        }
    }
}

void VirtualCanvas::SetMonitorOpacity(uint32_t monitorId, float opacity) {
    for (auto& mon : m_monitors) {
        if (mon->GetId() == monitorId) {
            mon->SetOpacity(opacity);
            break;
        }
    }
}

void VirtualCanvas::RearrangeMonitors() {
    m_needsRebuild = true;
}

std::pair<uint32_t, uint32_t> VirtualCanvas::GetCanvasDimensions() const {
    return { m_canvasWidth, m_canvasHeight };
}

std::shared_ptr<CanvasMonitor> VirtualCanvas::GetMonitor(uint32_t monitorId) const {
    for (auto& mon : m_monitors) {
        if (mon->GetId() == monitorId) {
            return mon;
        }
    }
    return nullptr;
}

void VirtualCanvas::HandleMonitorChange() {
    if (!m_captureManager) return;
    
    const auto& currentMonitors = m_captureManager->GetCurrentMonitors();
    
    // Remove monitors that are no longer connected
    std::vector<uint32_t> toRemove;
    for (auto& mon : m_monitors) {
        bool found = false;
        for (const auto& cm : currentMonitors) {
            if (cm.outputIndex == mon->GetOutputIndex()) {
                found = true;
                break;
            }
        }
        if (!found) {
            toRemove.push_back(mon->GetId());
        }
    }
    
    for (auto id : toRemove) {
        RemoveMonitor(id);
    }
    
    // Add new monitors
    for (const auto& cm : currentMonitors) {
        bool found = false;
        for (auto& mon : m_monitors) {
            if (cm.outputIndex == mon->GetOutputIndex()) {
                found = true;
                break;
            }
        }
        if (!found) {
            AddMonitor(cm.outputIndex, cm.width, cm.height);
        }
    }
    
    AutoLayout(m_currentLayout);
}

bool VirtualCanvas::SaveProfile(const std::wstring& path) {
    std::ofstream file(path);
    if (!file.is_open()) {
        MF_LOG_ERROR("Failed to save profile to %ls", path.c_str());
        return false;
    }
    
    file << "MonitorFusionProfile v1.0\n";
    file << "Count=" << m_monitors.size() << "\n";
    
    for (const auto& mon : m_monitors) {
        auto [x, y] = mon->GetCanvasPosition();
        file << "Monitor=" << mon->GetId() << ","
             << mon->GetOutputIndex() << ","
             << x << "," << y << ","
             << mon->GetWidth() << "," << mon->GetHeight() << ","
             << (mon->IsVisible() ? "1" : "0") << ","
             << mon->GetOpacity() << "\n";
    }
    
    MF_LOG_INFO("Profile saved to %ls", path.c_str());
    return true;
}

bool VirtualCanvas::LoadProfile(const std::wstring& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        MF_LOG_ERROR("Failed to load profile from %ls", path.c_str());
        return false;
    }
    
    std::string line;
    std::getline(file, line); // Version
    
    ClearMonitors();
    
    while (std::getline(file, line)) {
        if (line.find("Monitor=") == 0) {
            std::string data = line.substr(8);
            std::stringstream ss(data);
            std::string token;
            
            uint32_t id, outputIndex, width, height;
            int x, y;
            bool visible;
            float opacity;
            
            std::getline(ss, token, ','); id = std::stoul(token);
            std::getline(ss, token, ','); outputIndex = std::stoul(token);
            std::getline(ss, token, ','); x = std::stoi(token);
            std::getline(ss, token, ','); y = std::stoi(token);
            std::getline(ss, token, ','); width = std::stoul(token);
            std::getline(ss, token, ','); height = std::stoul(token);
            std::getline(ss, token, ','); visible = token == "1";
            std::getline(ss, token, ','); opacity = std::stof(token);
            
            auto monitor = std::make_shared<CanvasMonitor>(id, outputIndex, width, height);
            monitor->SetCanvasPosition(x, y);
            monitor->SetVisible(visible);
            monitor->SetOpacity(opacity);
            m_monitors.push_back(monitor);
        }
    }
    
    RecalculateCanvas();
    MF_LOG_INFO("Profile loaded from %ls", path.c_str());
    return true;
}

bool VirtualCanvas::CreateCanvasTexture(uint32_t width, uint32_t height) {
    m_canvasTexture.Reset();
    
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    
    HRESULT hr = m_device->GetDevice()->CreateTexture2D(&desc, nullptr, &m_canvasTexture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create canvas texture: 0x%08X", hr);
        return false;
    }
    
    return true;
}

void VirtualCanvas::RecalculateCanvas() {
    if (m_monitors.empty()) {
        m_canvasWidth = 1920;
        m_canvasHeight = 1080;
        CreateCanvasTexture(m_canvasWidth, m_canvasHeight);
        return;
    }
    
    // Find bounding box of all visible monitors
    LONG minX = LONG_MAX, minY = LONG_MAX;
    LONG maxX = LONG_MIN, maxY = LONG_MIN;
    
    for (const auto& mon : m_monitors) {
        if (!mon->IsVisible()) continue;
        auto [x, y] = mon->GetCanvasPosition();
        minX = std::min(minX, static_cast<LONG>(x));
        minY = std::min(minY, static_cast<LONG>(y));
        maxX = std::max(maxX, static_cast<LONG>(x + static_cast<int>(mon->GetWidth())));
        maxY = std::max(maxY, static_cast<LONG>(y + static_cast<int>(mon->GetHeight())));
    }
    
    // If no visible monitors, use defaults
    if (minX == LONG_MAX) {
        m_canvasWidth = 1920;
        m_canvasHeight = 1080;
        CreateCanvasTexture(m_canvasWidth, m_canvasHeight);
        return;
    }
    
    // Ensure no negative dimensions
    uint32_t newWidth = static_cast<uint32_t>(std::max(maxX - minX, 1L));
    uint32_t newHeight = static_cast<uint32_t>(std::max(maxY - minY, 1L));
    
    // No padding - canvas bounds are exact from monitor positions
    
    if (newWidth != m_canvasWidth || newHeight != m_canvasHeight) {
        m_canvasWidth = newWidth;
        m_canvasHeight = newHeight;
        CreateCanvasTexture(m_canvasWidth, m_canvasHeight);
    }
}

void VirtualCanvas::Shutdown() {
    m_monitors.clear();
    m_canvasTexture.Reset();
    m_shaderManager.reset();
    m_initialized = false;
}

} // namespace monitorfusion
