#pragma once

#include "Core/Platform.h"
#include "Canvas/LayoutProfile.h"
#include <vector>

namespace monitorfusion {

class VirtualCanvas;

class SmartLayoutGenerator {
public:
    static std::vector<MonitorProfileEntry> GenerateHorizontal(const std::vector<MonitorProfileEntry>& monitors, int padding = 2, int spacing = 4);
    static std::vector<MonitorProfileEntry> GenerateVertical(const std::vector<MonitorProfileEntry>& monitors, int padding = 2, int spacing = 4);
    static std::vector<MonitorProfileEntry> GenerateGrid(const std::vector<MonitorProfileEntry>& monitors, int padding = 2, int spacing = 4);
    static std::vector<MonitorProfileEntry> GenerateWindowsLayout(const std::vector<MonitorProfileEntry>& monitors);
    static std::vector<MonitorProfileEntry> GenerateCustom(const std::vector<MonitorProfileEntry>& monitors);
    
    static std::pair<uint32_t, uint32_t> CalculateCanvasSize(const std::vector<MonitorProfileEntry>& monitors);
    static void OptimizePositions(std::vector<MonitorProfileEntry>& monitors);
};

} // namespace monitorfusion
