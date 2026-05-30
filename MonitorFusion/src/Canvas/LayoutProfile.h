#pragma once

#include "Core/Platform.h"
#include <string>
#include <vector>

namespace monitorfusion {

struct MonitorProfileEntry {
    uint32_t id = 0;
    uint32_t outputIndex = 0;
    int x = 0;
    int y = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    bool visible = true;
    float opacity = 1.0f;
    float rotation = 0.0f;
    std::wstring label;
};

struct LayoutProfile {
    std::wstring name;
    std::wstring description;
    uint32_t canvasWidth = 1920;
    uint32_t canvasHeight = 1080;
    std::vector<MonitorProfileEntry> monitors;
    uint32_t arrangementType = 4; // Custom by default
    
    bool Save(const std::wstring& path);
    bool Load(const std::wstring& path);
    std::vector<MonitorProfileEntry> GetVisibleMonitors() const;
};

} // namespace monitorfusion
