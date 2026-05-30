#include "Application.h"

namespace monitorfusion {

Application::~Application() {
    Shutdown();
}

bool Application::Initialize(HINSTANCE hInstance, int nCmdShow) {
    Logger::Instance().Init();
    MF_LOG_INFO("MonitorFusion v1.0.0 initializing...");
    
    m_hInstance = hInstance;
    
    if (!CreateMainWindow(hInstance, nCmdShow)) {
        MF_LOG_ERROR("Failed to create main window");
        return false;
    }
    
    if (!InitializeComponents()) {
        MF_LOG_ERROR("Failed to initialize components");
        return false;
    }
    
    // Startup diagnostics
    {
        const auto& monitors = m_captureManager->GetCurrentMonitors();
        auto [cw, ch] = m_canvas->GetCanvasDimensions();
        
        MF_LOG_INFO("===== Monitor Enumeration =====");
        for (size_t i = 0; i < monitors.size(); i++) {
            const auto& mon = monitors[i];
            MF_LOG_INFO("Monitor %zu", i + 1);
            MF_LOG_INFO("  Name: %ls", mon.deviceName.c_str());
            MF_LOG_INFO("  Primary: %s", mon.isPrimary ? "YES" : "NO");
            MF_LOG_INFO("  Resolution: %ux%u", mon.width, mon.height);
            MF_LOG_INFO("  Desktop Rect: (%ld,%ld)-(%ld,%ld)",
                        mon.desktopRect.left, mon.desktopRect.top,
                        mon.desktopRect.right, mon.desktopRect.bottom);
            MF_LOG_INFO("  DPI Scale: %.1f", mon.dpiScale);
            MF_LOG_INFO("  Refresh Rate: %.1f Hz", mon.refreshRate);
        }
        MF_LOG_INFO("Canvas Size: %u x %u", cw, ch);
        MF_LOG_INFO("================================");
    }
    
    m_lastFrameTime = std::chrono::high_resolution_clock::now();
    m_running = true;
    
    MF_LOG_INFO("MonitorFusion initialized successfully");
    return true;
}

bool Application::CreateMainWindow(HINSTANCE hInstance, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"MonitorFusionWindowClass";
    
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = CLASS_NAME;
    
    if (!RegisterClassExW(&wc)) {
        MF_LOG_ERROR("Failed to register window class, error: %lu", GetLastError());
        return false;
    }
    
    RECT desktopRect = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &desktopRect, 0);
    
    int width = static_cast<int>(desktopRect.right * 0.8f);
    int height = static_cast<int>(desktopRect.bottom * 0.8f);
    
    m_hwnd = CreateWindowExW(
        WS_EX_APPWINDOW | WS_EX_WINDOWEDGE,
        CLASS_NAME,
        L"MonitorFusion - Virtual Canvas",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        CW_USEDEFAULT, CW_USEDEFAULT,
        width, height,
        nullptr, nullptr,
        hInstance,
        nullptr
    );
    
    if (!m_hwnd) {
        MF_LOG_ERROR("Failed to create window, error: %lu", GetLastError());
        return false;
    }
    
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    ShowWindow(m_hwnd, nCmdShow);
    UpdateWindow(m_hwnd);
    
    // Exclude this window from Desktop Duplication capture to prevent hall-of-mirrors recursion
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
    SetWindowDisplayAffinity(m_hwnd, WDA_EXCLUDEFROMCAPTURE);
    
    MF_LOG_INFO("Main window created: %dx%d", width, height);
    return true;
}

bool Application::InitializeComponents() {
    m_device = std::make_unique<D3D11Device>();
    if (!m_device->Initialize(m_hwnd)) {
        MF_LOG_ERROR("Failed to initialize D3D11 device");
        return false;
    }
    
    m_renderer = std::make_unique<Renderer>(m_device.get());
    if (!m_renderer->Initialize()) {
        MF_LOG_ERROR("Failed to initialize renderer");
        return false;
    }
    
    m_captureManager = std::make_unique<DesktopDuplicatorManager>(m_device.get());
    
    // Force initial monitor enumeration before canvas initialization
    m_captureManager->CheckForChanges();
    
    m_canvas = std::make_unique<VirtualCanvas>(m_device.get(), m_captureManager.get());
    if (!m_canvas->Initialize()) {
        MF_LOG_ERROR("Failed to initialize virtual canvas");
        return false;
    }
    // Clear the initial monitors-changed flag set during first enumeration
    m_captureManager->ResetChangedFlag();
    
    m_compositor = std::make_unique<Compositor>(m_device.get(), m_canvas.get());
    if (!m_compositor->Initialize()) {
        MF_LOG_ERROR("Failed to initialize compositor");
        return false;
    }
    
    m_imgui = std::make_unique<ImGuiManager>(m_device.get(), m_hwnd);
    if (!m_imgui->Initialize()) {
        MF_LOG_ERROR("Failed to initialize ImGui");
        return false;
    }
    
    m_overlays = std::make_unique<OverlaySystem>(m_device.get());
    if (!m_overlays->Initialize()) {
        MF_LOG_WARN("Overlay system initialization failed, continuing without overlays");
    }
    
    m_sharedTexture = std::make_unique<SharedTexture>(m_device.get());
    if (!m_sharedTexture->Initialize()) {
        MF_LOG_WARN("Shared texture initialization failed");
    }
    
    m_preview = std::make_unique<PreviewWindow>(m_device.get(), m_canvas.get(), m_compositor.get());
    if (!m_preview->Initialize()) {
        MF_LOG_WARN("Preview window initialization failed");
    }
    
    m_layoutEditor = std::make_unique<LayoutEditor>(m_canvas.get());
    m_layoutEditor->Initialize();
    
    MF_LOG_INFO("All components initialized");
    return true;
}

void Application::MessagePump() {
    MSG msg = {};
    while (m_running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                m_running = false;
                break;
            }
            
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        
        if (m_running && !m_paused) {
            RenderFrame();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void Application::RenderFrame() {
    auto now = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration<float, std::milli>(now - m_lastFrameTime).count();
    m_lastFrameTime = now;
    
    if (elapsed > 0.0f) {
        m_fps = 1000.0f / elapsed;
    }
    
    HandleHotplug();
    
    if (!m_paused) {
        m_captureManager->CaptureAllFrames();
        
        bool monitorsChanged = m_canvas->Update();
        
        ID3D11Texture2D* canvasTexture = m_canvas->GetCanvasTexture();
        if (canvasTexture) {
            m_compositor->Composite(canvasTexture);
            
            m_overlays->Render();
            
            m_imgui->BeginFrame();
            
            if (m_preview) {
                m_preview->Render();
            }
            
            if (m_layoutEditor) {
                m_layoutEditor->Render();
            }
            
            m_imgui->EndFrame();
            
            m_renderer->Render(m_compositor->GetOutputTexture(), m_canvas->GetCanvasWidth(), m_canvas->GetCanvasHeight());
            
            if (m_sharedTexture) {
                m_sharedTexture->Update(canvasTexture);
            }
        }
        
        m_frameCount++;
        
        if (m_frameCount % 60 == 0) {
            UpdateTitleBar();
        }
    }
}

void Application::HandleHotplug() {
    if (m_captureManager) {
        m_captureManager->CheckForChanges();
    }
}

void Application::UpdateTitleBar() {
    if (m_hwnd) {
        auto [width, height] = m_canvas->GetCanvasDimensions();
        auto monitorCount = m_canvas->GetMonitorCount();
        
        wchar_t title[256];
        swprintf_s(title, L"MonitorFusion - %d monitors | %dx%d canvas | %.1f FPS | Frame %llu",
                   monitorCount, width, height, m_fps, m_frameCount.load());
        SetWindowTextW(m_hwnd, title);
    }
}

int Application::Run() {
    MF_LOG_INFO("Application starting main loop");
    MessagePump();
    MF_LOG_INFO("Application main loop ended");
    return 0;
}

void Application::Shutdown() {
    MF_LOG_INFO("Application shutting down...");
    m_running = false;
    
    m_layoutEditor.reset();
    m_preview.reset();
    m_overlays.reset();
    m_sharedTexture.reset();
    m_imgui.reset();
    m_compositor.reset();
    m_canvas.reset();
    m_captureManager.reset();
    m_renderer.reset();
    m_device.reset();
    
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    
    MF_LOG_INFO("Application shutdown complete");
}

LRESULT CALLBACK Application::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Application* app = reinterpret_cast<Application*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (app) {
        return app->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Application::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_DESTROY:
        m_running = false;
        PostQuitMessage(0);
        return 0;
        
    case WM_SIZE:
        if (m_device && wParam != SIZE_MINIMIZED) {
            UINT width = LOWORD(lParam);
            UINT height = HIWORD(lParam);
            m_device->Resize(width, height);
            if (m_renderer) m_renderer->Resize(width, height);
        }
        return 0;
        
    case WM_DISPLAYCHANGE:
        MF_LOG_INFO("Display configuration changed");
        m_canvas->HandleMonitorChange();
        return 0;
        
    case WM_KEYDOWN:
        switch (wParam) {
        case VK_F11:
            m_showDebugOverlay = !m_showDebugOverlay;
            break;
        case VK_F12:
            m_paused = !m_paused;
            break;
        case VK_ESCAPE:
            DestroyWindow(m_hwnd);
            break;
        }
        return 0;
        
    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
        break;
    }
    
    return DefWindowProcW(m_hwnd, msg, wParam, lParam);
}

} // namespace monitorfusion
