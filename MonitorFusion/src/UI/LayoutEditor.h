#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class VirtualCanvas;

class LayoutEditor {
public:
    explicit LayoutEditor(VirtualCanvas* canvas);
    ~LayoutEditor() = default;

    void Initialize();
    void Shutdown();
    void Render();
    
    bool IsOpen() const { return m_open; }
    void SetOpen(bool open) { m_open = open; }
    
    void SetActiveMonitor(uint32_t id) { m_activeMonitor = id; }
    uint32_t GetActiveMonitor() const { return m_activeMonitor; }

private:
    void RenderMonitorList();
    void RenderLayoutControls();
    void RenderMonitorProperties();
    void RenderProfileControls();

    VirtualCanvas* m_canvas = nullptr;
    bool m_open = true;
    uint32_t m_activeMonitor = 0;
    int m_selectedLayout = 4; // Custom
    int m_padding = 2;
    int m_spacing = 4;
    
    char m_profileName[128] = "Default";
    char m_profilePath[512] = "profiles/default.mf";
    
    bool m_showGrid = false;
    bool m_showLabels = true;
    bool m_lockMonitors = false;
};

} // namespace monitorfusion
