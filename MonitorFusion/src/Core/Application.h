#pragma once

#include "Core/Platform.h"
#include "Core/Logger.h"
#include "Rendering/D3D11Device.h"
#include "Rendering/Renderer.h"
#include "Rendering/Compositor.h"
#include "Canvas/VirtualCanvas.h"
#include "Capture/DesktopDuplicator.h"
#include "UI/PreviewWindow.h"
#include "UI/LayoutEditor.h"
#include "UI/ImGuiManager.h"
#include "UI/OverlaySystem.h"
#include "Sharing/SharedTexture.h"

#include <windows.h>
#include <memory>
#include <string>
#include <atomic>
#include <thread>

namespace monitorfusion {

class Application {
public:
    static Application& Instance() {
        static Application instance;
        return instance;
    }

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    bool Initialize(HINSTANCE hInstance, int nCmdShow);
    int Run();
    void Shutdown();

    ID3D11Device* GetDevice() const { return m_device ? m_device->GetDevice() : nullptr; }
    ID3D11DeviceContext* GetContext() const { return m_device ? m_device->GetContext() : nullptr; }
    
    VirtualCanvas* GetCanvas() const { return m_canvas.get(); }
    Renderer* GetRenderer() const { return m_renderer.get(); }
    Compositor* GetCompositor() const { return m_compositor.get(); }

private:
    Application() = default;
    ~Application();

    bool CreateMainWindow(HINSTANCE hInstance, int nCmdShow);
    bool InitializeComponents();
    void MessagePump();
    void RenderFrame();
    void HandleHotplug();
    void UpdateTitleBar();
    
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HINSTANCE m_hInstance = nullptr;
    HWND m_hwnd = nullptr;
    
    UniquePtr<D3D11Device> m_device;
    UniquePtr<Renderer> m_renderer;
    UniquePtr<Compositor> m_compositor;
    UniquePtr<VirtualCanvas> m_canvas;
    UniquePtr<DesktopDuplicatorManager> m_captureManager;
    UniquePtr<PreviewWindow> m_preview;
    UniquePtr<LayoutEditor> m_layoutEditor;
    UniquePtr<ImGuiManager> m_imgui;
    UniquePtr<OverlaySystem> m_overlays;
    UniquePtr<SharedTexture> m_sharedTexture;
    
    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_paused{ false };
    std::atomic<uint64_t> m_frameCount{ 0 };
    
    std::chrono::high_resolution_clock::time_point m_lastFrameTime;
    float m_fps = 0.0f;
    
    UINT m_adapterIndex = 0;
    UINT m_outputIndex = 0;
    
    bool m_showDebugOverlay = false;
};

} // namespace monitorfusion
