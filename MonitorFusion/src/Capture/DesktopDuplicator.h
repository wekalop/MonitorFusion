#pragma once

#include "Core/Platform.h"
#include "Capture/MonitorEnum.h"
#include <mutex>

namespace monitorfusion {

class D3D11Device;

struct CapturedFrame {
    ComPtr<ID3D11Texture2D> texture;
    UINT width = 0;
    UINT height = 0;
    UINT monitorIndex = 0;
    UINT outputIndex = 0;
    LARGE_INTEGER timestamp = {};
    bool hasCursor = false;
    POINT cursorPosition = {};
    UINT cursorShapeId = 0;
    bool valid = false;
    bool frameDropped = false;
};

class DesktopDuplicator {
public:
    DesktopDuplicator(D3D11Device* device, UINT outputIndex, UINT monitorIndex, HMONITOR hMonitor);
    ~DesktopDuplicator();

    bool Initialize();
    void Shutdown();
    std::shared_ptr<CapturedFrame> CaptureFrame();
    bool IsValid() const { return m_duplication != nullptr; }
    UINT GetOutputIndex() const { return m_outputIndex; }
    UINT GetMonitorIndex() const { return m_monitorIndex; }
    UINT GetWidth() const { return m_width; }
    UINT GetHeight() const { return m_height; }
    void HandleDeviceReset();

private:
    bool CreateDuplicationInterface();
    bool FindOutputAndDuplicate(ID3D11Device* device);
    void ProcessCursor(const DXGI_OUTDUPL_FRAME_INFO& frameInfo, std::shared_ptr<CapturedFrame> frame);
    void CopyCursorShape(const DXGI_OUTDUPL_POINTER_SHAPE_INFO& shapeInfo, const void* srcData);
    void ReleaseFrame();

    D3D11Device* m_device = nullptr;
    ComPtr<IDXGIOutputDuplication> m_duplication;
    ComPtr<IDXGIResource> m_deskResource;
    ComPtr<ID3D11Texture2D> m_cursorTexture;
    ComPtr<ID3D11Buffer> m_cursorVertexBuffer;
    
    UINT m_outputIndex = 0;
    UINT m_monitorIndex = 0;
    HMONITOR m_hMonitor = nullptr;
    UINT m_width = 0;
    UINT m_height = 0;
    UINT m_cursorShapeId = 0;
    
    DXGI_OUTDUPL_FRAME_INFO m_lastFrameInfo = {};
    bool m_firstFrame = true;
    bool m_initialized = false;
    
    static constexpr UINT MAX_RETRIES = 3;
};

class DesktopDuplicatorManager {
public:
    explicit DesktopDuplicatorManager(D3D11Device* device);
    ~DesktopDuplicatorManager();

    void CheckForChanges();
    void CaptureAllFrames();
    std::shared_ptr<CapturedFrame> GetLatestFrame(UINT monitorIndex);
    std::vector<MonitorInfo> GetCurrentMonitors() const { return m_currentMonitors; }
    UINT GetMonitorCount() const { return static_cast<UINT>(m_duplicators.size()); }
    bool HasMonitorsChanged() const { return m_monitorsChanged; }
    void ResetChangedFlag() { m_monitorsChanged = false; }

    using OnMonitorChangedCallback = std::function<void()>;
    void SetMonitorChangedCallback(OnMonitorChangedCallback callback) { m_callback = callback; }

private:
    void RebuildDuplicators();
    void ProcessLostMonitor(UINT outputIndex);

    D3D11Device* m_device = nullptr;
    std::vector<UniquePtr<DesktopDuplicator>> m_duplicators;
    std::vector<MonitorInfo> m_currentMonitors;
    std::vector<std::shared_ptr<CapturedFrame>> m_latestFrames;
    std::mutex m_frameMutex;
    std::atomic<bool> m_monitorsChanged{ false };
    OnMonitorChangedCallback m_callback;
    static constexpr UINT POLL_INTERVAL_MS = 1000;
    std::chrono::steady_clock::time_point m_lastPollTime;
};

} // namespace monitorfusion
