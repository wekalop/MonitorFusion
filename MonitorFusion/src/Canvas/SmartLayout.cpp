#include "Canvas/SmartLayout.h"
#include "Core/Logger.h"
#include <algorithm>
#include <numeric>

namespace monitorfusion {

std::vector<MonitorProfileEntry> SmartLayoutGenerator::GenerateHorizontal(
    const std::vector<MonitorProfileEntry>& monitors, int padding, int spacing) {
    auto result = monitors;
    if (result.empty()) return result;
    
    uint32_t maxHeight = 0;
    for (const auto& m : result) {
        maxHeight = std::max(maxHeight, m.height);
    }
    
    int xOffset = padding;
    for (auto& m : result) {
        int yOffset = padding + (static_cast<int>(maxHeight) - static_cast<int>(m.height)) / 2;
        m.x = xOffset;
        m.y = yOffset;
        xOffset += static_cast<int>(m.width) + spacing;
    }
    
    return result;
}

std::vector<MonitorProfileEntry> SmartLayoutGenerator::GenerateVertical(
    const std::vector<MonitorProfileEntry>& monitors, int padding, int spacing) {
    auto result = monitors;
    if (result.empty()) return result;
    
    uint32_t maxWidth = 0;
    for (const auto& m : result) {
        maxWidth = std::max(maxWidth, m.width);
    }
    
    int yOffset = padding;
    for (auto& m : result) {
        int xOffset = padding + (static_cast<int>(maxWidth) - static_cast<int>(m.width)) / 2;
        m.x = xOffset;
        m.y = yOffset;
        yOffset += static_cast<int>(m.height) + spacing;
    }
    
    return result;
}

std::vector<MonitorProfileEntry> SmartLayoutGenerator::GenerateGrid(
    const std::vector<MonitorProfileEntry>& monitors, int padding, int spacing) {
    auto result = monitors;
    if (result.empty()) return result;
    
    int cols = static_cast<int>(std::ceil(std::sqrt(result.size())));
    int x = padding, y = padding;
    int rowMaxH = 0;
    int col = 0;
    
    for (auto& m : result) {
        m.x = x;
        m.y = y;
        rowMaxH = std::max(rowMaxH, static_cast<int>(m.height));
        
        col++;
        if (col >= cols) {
            col = 0;
            x = padding;
            y += rowMaxH + spacing;
            rowMaxH = 0;
        } else {
            x += static_cast<int>(m.width) + spacing;
        }
    }
    
    return result;
}

std::vector<MonitorProfileEntry> SmartLayoutGenerator::GenerateWindowsLayout(
    const std::vector<MonitorProfileEntry>& monitors) {
    auto result = monitors;
    if (result.empty()) return result;
    
    // Try to mirror Windows display layout
    // This would use EnumDisplayMonitors to get actual positions
    // For now, use horizontal layout as fallback
    result = GenerateHorizontal(result, 0, 0);
    
    return result;
}

std::vector<MonitorProfileEntry> SmartLayoutGenerator::GenerateCustom(
    const std::vector<MonitorProfileEntry>& monitors) {
    // Return as-is (user-defined positions)
    return monitors;
}

std::pair<uint32_t, uint32_t> SmartLayoutGenerator::CalculateCanvasSize(
    const std::vector<MonitorProfileEntry>& monitors) {
    if (monitors.empty()) return { 1920, 1080 };
    
    uint32_t maxRight = 100;
    uint32_t maxBottom = 100;
    
    for (const auto& m : monitors) {
        uint32_t right = static_cast<uint32_t>(std::max(0, static_cast<int>(m.x) + static_cast<int>(m.width)));
        uint32_t bottom = static_cast<uint32_t>(std::max(0, static_cast<int>(m.y) + static_cast<int>(m.height)));
        maxRight = std::max(maxRight, right);
        maxBottom = std::max(maxBottom, bottom);
    }
    
    return { maxRight, maxBottom };
}

void SmartLayoutGenerator::OptimizePositions(std::vector<MonitorProfileEntry>& monitors) {
    // Remove negative offsets
    int minX = 0, minY = 0;
    for (const auto& m : monitors) {
        minX = std::min(minX, m.x);
        minY = std::min(minY, m.y);
    }
    
    if (minX < 0 || minY < 0) {
        for (auto& m : monitors) {
            m.x -= minX;
            m.y -= minY;
        }
    }
}

} // namespace monitorfusion
