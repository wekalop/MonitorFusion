#include "Canvas/LayoutProfile.h"
#include "Core/Logger.h"
#include <fstream>
#include <sstream>

namespace monitorfusion {

bool LayoutProfile::Save(const std::wstring& path) {
    std::ofstream file(path);
    if (!file.is_open()) {
        MF_LOG_ERROR("Failed to save layout profile: %ls", path.c_str());
        return false;
    }
    
    file << "[MonitorFusion Layout Profile v1.0]\n";
    file << "Name=" << std::string(name.begin(), name.end()) << "\n";
    file << "Description=" << std::string(description.begin(), description.end()) << "\n";
    file << "CanvasWidth=" << canvasWidth << "\n";
    file << "CanvasHeight=" << canvasHeight << "\n";
    file << "ArrangementType=" << arrangementType << "\n";
    file << "MonitorCount=" << monitors.size() << "\n";
    
    for (const auto& entry : monitors) {
        file << "Monitor="
             << entry.id << ","
             << entry.outputIndex << ","
             << entry.x << ","
             << entry.y << ","
             << entry.width << ","
             << entry.height << ","
             << (entry.visible ? 1 : 0) << ","
             << entry.opacity << ","
             << entry.rotation << ","
             << std::string(entry.label.begin(), entry.label.end())
             << "\n";
    }
    
    return true;
}

bool LayoutProfile::Load(const std::wstring& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        MF_LOG_ERROR("Failed to load layout profile: %ls", path.c_str());
        return false;
    }
    
    std::string line;
    std::string nameStr, descStr;
    
    monitors.clear();
    
    while (std::getline(file, line)) {
        if (line.find("Name=") == 0) {
            nameStr = line.substr(5);
            name = std::wstring(nameStr.begin(), nameStr.end());
        } else if (line.find("Description=") == 0) {
            descStr = line.substr(12);
            description = std::wstring(descStr.begin(), descStr.end());
        } else if (line.find("CanvasWidth=") == 0) {
            canvasWidth = static_cast<uint32_t>(std::stoul(line.substr(12)));
        } else if (line.find("CanvasHeight=") == 0) {
            canvasHeight = static_cast<uint32_t>(std::stoul(line.substr(13)));
        } else if (line.find("ArrangementType=") == 0) {
            arrangementType = static_cast<uint32_t>(std::stoul(line.substr(16)));
        } else if (line.find("Monitor=") == 0) {
            MonitorProfileEntry entry;
            std::string data = line.substr(8);
            std::stringstream ss(data);
            std::string token;
            
            std::getline(ss, token, ','); entry.id = static_cast<uint32_t>(std::stoul(token));
            std::getline(ss, token, ','); entry.outputIndex = static_cast<uint32_t>(std::stoul(token));
            std::getline(ss, token, ','); entry.x = std::stoi(token);
            std::getline(ss, token, ','); entry.y = std::stoi(token);
            std::getline(ss, token, ','); entry.width = static_cast<uint32_t>(std::stoul(token));
            std::getline(ss, token, ','); entry.height = static_cast<uint32_t>(std::stoul(token));
            std::getline(ss, token, ','); entry.visible = (std::stoi(token) != 0);
            std::getline(ss, token, ','); entry.opacity = std::stof(token);
            std::getline(ss, token, ','); entry.rotation = std::stof(token);
            std::getline(ss, token, ','); entry.label = std::wstring(token.begin(), token.end());
            
            monitors.push_back(entry);
        }
    }
    
    return true;
}

std::vector<MonitorProfileEntry> LayoutProfile::GetVisibleMonitors() const {
    std::vector<MonitorProfileEntry> visible;
    for (const auto& m : monitors) {
        if (m.visible) {
            visible.push_back(m);
        }
    }
    return visible;
}

} // namespace monitorfusion
