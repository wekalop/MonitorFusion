#include "Capture/DesktopDuplicator.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

DesktopDuplicator::DesktopDuplicator(D3D11Device* device, UINT outputIndex, UINT monitorIndex, HMONITOR hMonitor)
    : m_device(device)
    , m_outputIndex(outputIndex)
    , m_monitorIndex(monitorIndex)
    , m_hMonitor(hMonitor) {
}

DesktopDuplicator::~DesktopDuplicator() {
    Shutdown();
}

bool DesktopDuplicator::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_device->GetDevice()) {
        MF_LOG_ERROR("DesktopDuplicator: Invalid device");
        return false;
    }
    
    bool result = CreateDuplicationInterface();
    if (result) {
        m_initialized = true;
        MF_LOG_INFO("DesktopDuplicator initialized for output %u: %ux%u", 
                     m_outputIndex, m_width, m_height);
    }
    
    return result;
}

void DesktopDuplicator::Shutdown() {
    ReleaseFrame();
    m_cursorTexture.Reset();
    m_cursorVertexBuffer.Reset();
    m_duplication.Reset();
    m_initialized = false;
}

bool DesktopDuplicator::CreateDuplicationInterface() {
    ReleaseFrame();
    m_duplication.Reset();
    
    ID3D11Device* device = m_device->GetDevice();
    if (!FindOutputAndDuplicate(device)) {
        // Try all adapters if the device's adapter doesn't have this monitor
        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
            MF_LOG_ERROR("Failed to create DXGI factory for output %u", m_outputIndex);
            return false;
        }
        
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; i++) {
            ComPtr<IDXGIOutput> output;
            for (UINT j = 0; adapter->EnumOutputs(j, &output) != DXGI_ERROR_NOT_FOUND; j++) {
                DXGI_OUTPUT_DESC desc = {};
                output->GetDesc(&desc);
                if (m_hMonitor && desc.Monitor == m_hMonitor) {
                    ComPtr<IDXGIOutput1> output1;
                    if (SUCCEEDED(output.As(&output1))) {
                        HRESULT hr = output1->DuplicateOutput(device, &m_duplication);
                        if (SUCCEEDED(hr)) {
                            goto duplication_success;
                        }
                    }
                }
                output.Reset();
            }
            adapter.Reset();
        }
        
        MF_LOG_ERROR("Failed to find and duplicate output %u across all adapters", m_outputIndex);
        return false;
    }
    
duplication_success:
    DXGI_OUTDUPL_DESC desc = {};
    m_duplication->GetDesc(&desc);
    m_width = desc.ModeDesc.Width;
    m_height = desc.ModeDesc.Height;
    
    MF_LOG_INFO("Duplication created for output %u: %ux%u", 
                 m_outputIndex, m_width, m_height);
    
    return true;
}

bool DesktopDuplicator::FindOutputAndDuplicate(ID3D11Device* device) {
    ComPtr<IDXGIDevice> dxgiDevice;
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&dxgiDevice)))) return false;
    
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice->GetAdapter(&adapter))) return false;
    
    ComPtr<IDXGIOutput> output;
    // First try by the stored output index
    if (SUCCEEDED(adapter->EnumOutputs(m_outputIndex, &output))) {
        // Verify this is the right monitor
        DXGI_OUTPUT_DESC desc = {};
        output->GetDesc(&desc);
        if (!m_hMonitor || desc.Monitor == m_hMonitor) {
            ComPtr<IDXGIOutput1> output1;
            if (SUCCEEDED(output.As(&output1))) {
                if (SUCCEEDED(output1->DuplicateOutput(device, &m_duplication))) {
                    return true;
                }
            }
        }
    }
    
    // Fall back: search all outputs on this adapter for matching hMonitor
    output.Reset();
    for (UINT i = 0; adapter->EnumOutputs(i, &output) != DXGI_ERROR_NOT_FOUND; i++) {
        DXGI_OUTPUT_DESC desc = {};
        output->GetDesc(&desc);
        if (m_hMonitor && desc.Monitor == m_hMonitor) {
            ComPtr<IDXGIOutput1> output1;
            if (SUCCEEDED(output.As(&output1))) {
                m_outputIndex = i;
                if (SUCCEEDED(output1->DuplicateOutput(device, &m_duplication))) {
                    return true;
                }
            }
        }
        output.Reset();
    }
    
    return false;
}

std::shared_ptr<CapturedFrame> DesktopDuplicator::CaptureFrame() {
    if (!m_duplication) {
        if (!CreateDuplicationInterface()) {
            return nullptr;
        }
    }
    
    auto frame = std::make_shared<CapturedFrame>();
    frame->outputIndex = m_outputIndex;
    frame->monitorIndex = m_monitorIndex;
    frame->width = m_width;
    frame->height = m_height;
    
    DXGI_OUTDUPL_FRAME_INFO frameInfo = {};
    ComPtr<IDXGIResource> desktopResource;
    
    HRESULT hr = m_duplication->AcquireNextFrame(0, &frameInfo, &desktopResource);
    
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        frame->valid = false;
        return frame;
    }
    
    if (hr == DXGI_ERROR_ACCESS_LOST) {
        MF_LOG_WARN("DesktopDuplicator access lost for output %u, reinitializing", m_outputIndex);
        ReleaseFrame();
        if (!CreateDuplicationInterface()) {
            frame->frameDropped = true;
            return frame;
        }
        return frame;
    }
    
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        MF_LOG_ERROR("DesktopDuplicator device removed/reset for output %u", m_outputIndex);
        HandleDeviceReset();
        frame->frameDropped = true;
        return frame;
    }
    
    if (FAILED(hr)) {
        frame->frameDropped = true;
        return frame;
    }
    
    if (frameInfo.LastPresentTime.QuadPart == 0) {
        m_duplication->ReleaseFrame();
        frame->valid = false;
        return frame;
    }
    
    ComPtr<ID3D11Texture2D> srcTexture;
    hr = desktopResource.As(&srcTexture);
    if (FAILED(hr)) {
        m_duplication->ReleaseFrame();
        frame->valid = false;
        return frame;
    }
    
    D3D11_TEXTURE2D_DESC srcDesc = {};
    srcTexture->GetDesc(&srcDesc);
    
    D3D11_TEXTURE2D_DESC stagingDesc = {};
    stagingDesc.Width = srcDesc.Width;
    stagingDesc.Height = srcDesc.Height;
    stagingDesc.MipLevels = 1;
    stagingDesc.ArraySize = 1;
    stagingDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    stagingDesc.SampleDesc.Count = 1;
    stagingDesc.Usage = D3D11_USAGE_DEFAULT;
    stagingDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    stagingDesc.CPUAccessFlags = 0;
    stagingDesc.MiscFlags = 0;
    
    ID3D11Device* device = m_device->GetDevice();
    ID3D11DeviceContext* context = m_device->GetContext();
    
    ComPtr<ID3D11Texture2D> captureTexture;
    hr = device->CreateTexture2D(&stagingDesc, nullptr, &captureTexture);
    if (FAILED(hr)) {
        m_duplication->ReleaseFrame();
        return nullptr;
    }
    
    context->CopyResource(captureTexture.Get(), srcTexture.Get());
    
    frame->texture = captureTexture;
    frame->valid = true;
    frame->timestamp = frameInfo.LastPresentTime;
    
    ProcessCursor(frameInfo, frame);
    
    m_duplication->ReleaseFrame();
    
    return frame;
}

void DesktopDuplicator::ProcessCursor(const DXGI_OUTDUPL_FRAME_INFO& frameInfo, std::shared_ptr<CapturedFrame> frame) {
    if (!frameInfo.PointerPosition.Visible) {
        frame->hasCursor = false;
        return;
    }
    
    frame->cursorPosition = frameInfo.PointerPosition.Position;
    
    if (frameInfo.PointerShapeBufferSize > 0) {
        std::vector<uint8_t> shapeBuffer(frameInfo.PointerShapeBufferSize);
        UINT shapeBufferSize = static_cast<UINT>(shapeBuffer.size());
        DXGI_OUTDUPL_POINTER_SHAPE_INFO shapeInfo = {};
        
        HRESULT hr = m_duplication->GetFramePointerShape(
            shapeBufferSize,
            shapeBuffer.data(),
            &shapeBufferSize,
            &shapeInfo
        );
        
        if (SUCCEEDED(hr)) {
            CopyCursorShape(shapeInfo, shapeBuffer.data());
            frame->cursorShapeId = m_cursorShapeId;
        }
        
        frame->hasCursor = true;
    }
}

void DesktopDuplicator::CopyCursorShape(const DXGI_OUTDUPL_POINTER_SHAPE_INFO& shapeInfo, const void* srcData) {
    if (shapeInfo.Width == 0 || shapeInfo.Height == 0) return;
    
    ID3D11Device* device = m_device->GetDevice();
    
    UINT width = shapeInfo.Width;
    UINT height = shapeInfo.Height;
    
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    
    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = srcData;
    initData.SysMemPitch = shapeInfo.Pitch;
    
    m_cursorTexture.Reset();
    HRESULT hr = device->CreateTexture2D(&desc, &initData, &m_cursorTexture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create cursor texture: 0x%08X", hr);
    }
}

void DesktopDuplicator::ReleaseFrame() {
    m_deskResource.Reset();
}

void DesktopDuplicator::HandleDeviceReset() {
    Shutdown();
    CreateDuplicationInterface();
}

DesktopDuplicatorManager::DesktopDuplicatorManager(D3D11Device* device)
    : m_device(device)
    , m_lastPollTime(std::chrono::steady_clock::now() - std::chrono::milliseconds(POLL_INTERVAL_MS + 1)) {
}

DesktopDuplicatorManager::~DesktopDuplicatorManager() {
    m_duplicators.clear();
}

void DesktopDuplicatorManager::CheckForChanges() {
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastPollTime).count() < POLL_INTERVAL_MS) {
        return;
    }
    m_lastPollTime = now;
    
    // Use DXGI enumeration to get accurate output indices
    std::vector<MonitorInfo> newMonitors = MonitorEnumerator::EnumerateAllMonitorsDXGI();
    
    // Fall back to Win32 enumeration if DXGI returned nothing
    if (newMonitors.empty()) {
        MF_LOG_WARN("DXGI monitor enumeration returned 0 monitors, trying Win32 fallback");
        newMonitors = MonitorEnumerator::EnumerateMonitors();
    }
    
    if (newMonitors.size() != m_currentMonitors.size()) {
        MF_LOG_INFO("Monitor enumeration found %zu monitors", newMonitors.size());
    }
    
    if (newMonitors.size() != m_currentMonitors.size()) {
        MF_LOG_INFO("Monitor configuration changed: %zu -> %zu monitors", 
                     m_currentMonitors.size(), newMonitors.size());
        m_monitorsChanged = true;
        m_currentMonitors = std::move(newMonitors);
        RebuildDuplicators();
        if (m_callback) m_callback();
        return;
    }
    
    for (size_t i = 0; i < newMonitors.size(); i++) {
        if (newMonitors[i].hMonitor != m_currentMonitors[i].hMonitor ||
            newMonitors[i].width != m_currentMonitors[i].width ||
            newMonitors[i].height != m_currentMonitors[i].height) {
            m_monitorsChanged = true;
            m_currentMonitors = std::move(newMonitors);
            RebuildDuplicators();
            if (m_callback) m_callback();
            return;
        }
    }
}

void DesktopDuplicatorManager::CaptureAllFrames() {
    std::lock_guard<std::mutex> lock(m_frameMutex);
    for (auto& dup : m_duplicators) {
        if (dup && dup->IsValid()) {
            auto frame = dup->CaptureFrame();
            if (frame && frame->valid) {
                UINT idx = dup->GetMonitorIndex();
                if (idx >= m_latestFrames.size()) {
                    m_latestFrames.resize(idx + 1);
                }
                m_latestFrames[idx] = frame;
            }
        }
    }
}

void DesktopDuplicatorManager::RebuildDuplicators() {
    m_duplicators.clear();
    
    for (const auto& monitor : m_currentMonitors) {
        auto duplicator = std::make_unique<DesktopDuplicator>(
            m_device, monitor.outputIndex, static_cast<UINT>(m_duplicators.size()), monitor.hMonitor);
        
        if (duplicator->Initialize()) {
            m_duplicators.push_back(std::move(duplicator));
        } else {
            MF_LOG_ERROR("Failed to create duplicator for output %u", monitor.outputIndex);
        }
    }
    
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_latestFrames.resize(m_duplicators.size());
    }
    
    MF_LOG_INFO("Rebuilt %zu duplicators for %zu monitors", 
                 m_duplicators.size(), m_currentMonitors.size());
}

std::shared_ptr<CapturedFrame> DesktopDuplicatorManager::GetLatestFrame(UINT monitorIndex) {
    std::lock_guard<std::mutex> lock(m_frameMutex);
    if (monitorIndex < m_latestFrames.size()) {
        return m_latestFrames[monitorIndex];
    }
    return nullptr;
}

void DesktopDuplicatorManager::ProcessLostMonitor(UINT outputIndex) {
    for (auto& dup : m_duplicators) {
        if (dup && dup->GetOutputIndex() == outputIndex) {
            dup->Shutdown();
        }
    }
}

} // namespace monitorfusion
