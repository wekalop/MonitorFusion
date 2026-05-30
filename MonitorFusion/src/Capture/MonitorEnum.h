#pragma once

#include "Core/Platform.h"
#include <dxgi1_6.h>
#include <vector>
#include <string>

namespace monitorfusion {

struct MonitorInfo {
    UINT outputIndex = 0;
    HMONITOR hMonitor = nullptr;
    RECT desktopRect = {};
    RECT monitorRect = {};
    UINT width = 0;
    UINT height = 0;
    UINT rotation = 0;
    BOOL isPrimary = FALSE;
    std::wstring deviceName;
    std::wstring adapterName;
    DXGI_MODE_ROTATION rotationMode = DXGI_MODE_ROTATION_UNSPECIFIED;
    float dpiScale = 1.0f;
    float refreshRate = 60.0f;
    BOOL isHDR = FALSE;
};

struct AdapterInfo {
    ComPtr<IDXGIAdapter1> adapter;
    DXGI_ADAPTER_DESC1 desc;
    std::vector<MonitorInfo> monitors;
    bool isSoftware = false;
};

class MonitorEnumerator {
public:
    static std::vector<AdapterInfo> EnumerateAdapters();
    static std::vector<MonitorInfo> EnumerateMonitors();
    static std::vector<MonitorInfo> EnumerateAllMonitorsDXGI();
    static MonitorInfo GetMonitorInfoFromHMONITOR(HMONITOR hMon);
    static bool IsMonitorStillConnected(HMONITOR hMon);
    static bool CompareMonitorLists(const std::vector<MonitorInfo>& oldList, const std::vector<MonitorInfo>& newList);
    
private:
    static BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdc, LPRECT lprcMonitor, LPARAM dwData);
    static std::vector<MonitorInfo> EnumerateMonitorsFromDXGI(IDXGIAdapter1* adapter);
};

} // namespace monitorfusion
