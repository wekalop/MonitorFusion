#include "MonitorEnum.h"
#include "Core/Logger.h"

namespace monitorfusion {

std::vector<AdapterInfo> MonitorEnumerator::EnumerateAdapters() {
    std::vector<AdapterInfo> adapters;
    
    ComPtr<IDXGIFactory6> factory;
    HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
    if (FAILED(hr)) {
        ComPtr<IDXGIFactory4> factory4;
        hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory4));
        if (FAILED(hr)) {
            MF_LOG_WARN("CreateDXGIFactory1 failed: 0x%08X", hr);
            return adapters;
        }
        factory4.As(&factory);
    }
    
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND; i++) {
        AdapterInfo info;
        info.adapter = adapter;
        adapter->GetDesc1(&info.desc);
        info.isSoftware = (info.desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
        info.monitors = EnumerateMonitorsFromDXGI(adapter.Get());
        adapters.push_back(std::move(info));
        adapter.Reset();
    }
    
    if (adapters.empty()) {
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; i++) {
            AdapterInfo info;
            info.adapter = adapter;
            adapter->GetDesc1(&info.desc);
            info.isSoftware = (info.desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
            info.monitors = EnumerateMonitorsFromDXGI(adapter.Get());
            adapters.push_back(std::move(info));
            adapter.Reset();
        }
    }
    
    return adapters;
}

std::vector<MonitorInfo> MonitorEnumerator::EnumerateMonitorsFromDXGI(IDXGIAdapter1* adapter) {
    std::vector<MonitorInfo> monitors;
    
    ComPtr<IDXGIOutput> output;
    for (UINT i = 0; adapter->EnumOutputs(i, &output) != DXGI_ERROR_NOT_FOUND; i++) {
        MonitorInfo info;
        info.outputIndex = i;
        
        DXGI_OUTPUT_DESC1 desc1 = {};
        ComPtr<IDXGIOutput6> output6;
        if (SUCCEEDED(output.As(&output6))) {
            output6->GetDesc1(&desc1);
            info.desktopRect = desc1.DesktopCoordinates;
            info.rotation = static_cast<UINT>(desc1.Rotation);
            info.rotationMode = desc1.Rotation;
            info.deviceName = desc1.DeviceName;
            info.isHDR = desc1.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
            info.width = static_cast<UINT>(desc1.DesktopCoordinates.right - desc1.DesktopCoordinates.left);
            info.height = static_cast<UINT>(desc1.DesktopCoordinates.bottom - desc1.DesktopCoordinates.top);
        } else {
            DXGI_OUTPUT_DESC desc = {};
            output->GetDesc(&desc);
            info.desktopRect = desc.DesktopCoordinates;
            info.deviceName = desc.DeviceName;
            info.width = static_cast<UINT>(desc.DesktopCoordinates.right - desc.DesktopCoordinates.left);
            info.height = static_cast<UINT>(desc.DesktopCoordinates.bottom - desc.DesktopCoordinates.top);
        }
        
        info.hMonitor = MonitorFromRect(&info.desktopRect, MONITOR_DEFAULTTONEAREST);
        
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(info.hMonitor, &mi)) {
            info.monitorRect = mi.rcMonitor;
            info.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        }
        
        UINT dpiX = 96, dpiY = 96;
        if (SUCCEEDED(GetDpiForMonitor(info.hMonitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) {
            info.dpiScale = dpiX / 96.0f;
        }
        
        DEVMODEW dm = {};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(info.deviceName.c_str(), ENUM_CURRENT_SETTINGS, &dm)) {
            if (dm.dmDisplayFrequency > 0) {
                info.refreshRate = static_cast<float>(dm.dmDisplayFrequency);
            }
        }
        
        monitors.push_back(std::move(info));
        output.Reset();
    }
    
    return monitors;
}

BOOL CALLBACK MonitorEnumerator::MonitorEnumProc(HMONITOR hMonitor, HDC hdc, LPRECT lprcMonitor, LPARAM dwData) {
    auto* monitors = reinterpret_cast<std::vector<MonitorInfo>*>(dwData);
    monitors->push_back(GetMonitorInfoFromHMONITOR(hMonitor));
    return TRUE;
}

MonitorInfo MonitorEnumerator::GetMonitorInfoFromHMONITOR(HMONITOR hMon) {
    MonitorInfo info;
    info.hMonitor = hMon;
    
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        info.monitorRect = mi.rcMonitor;
        info.desktopRect = mi.rcMonitor;
        info.deviceName = mi.szDevice;
        info.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    }
    
    info.width = static_cast<UINT>(info.desktopRect.right - info.desktopRect.left);
    info.height = static_cast<UINT>(info.desktopRect.bottom - info.desktopRect.top);
    
    UINT dpiX = 96, dpiY = 96;
    if (SUCCEEDED(GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) {
        info.dpiScale = dpiX / 96.0f;
    }
    
    DEVMODEW dm = {};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(info.deviceName.c_str(), ENUM_CURRENT_SETTINGS, &dm)) {
        if (dm.dmDisplayFrequency > 0) {
            info.refreshRate = static_cast<float>(dm.dmDisplayFrequency);
        }
    }
    
    return info;
}

std::vector<MonitorInfo> MonitorEnumerator::EnumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc, reinterpret_cast<LPARAM>(&monitors));
    return monitors;
}

bool MonitorEnumerator::IsMonitorStillConnected(HMONITOR hMon) {
    if (!hMon) return false;
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof(mi);
    return GetMonitorInfoW(hMon, &mi) != FALSE;
}

std::vector<MonitorInfo> MonitorEnumerator::EnumerateAllMonitorsDXGI() {
    std::vector<MonitorInfo> allMonitors;
    auto adapters = EnumerateAdapters();
    for (const auto& adapter : adapters) {
        for (const auto& mon : adapter.monitors) {
            allMonitors.push_back(mon);
        }
    }
    return allMonitors;
}

bool MonitorEnumerator::CompareMonitorLists(const std::vector<MonitorInfo>& oldList, const std::vector<MonitorInfo>& newList) {
    if (oldList.size() != newList.size()) return false;
    for (size_t i = 0; i < oldList.size(); i++) {
        if (oldList[i].hMonitor != newList[i].hMonitor) return false;
        if (oldList[i].width != newList[i].width || oldList[i].height != newList[i].height) return false;
    }
    return true;
}

} // namespace monitorfusion
