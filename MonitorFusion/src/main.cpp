#include "Core/Application.h"

#pragma comment(linker, "/SUBSYSTEM:WINDOWS")

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;
    
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        typedef HRESULT(WINAPI* SetProcessDpiAwarenessFunc)(PROCESS_DPI_AWARENESS);
        auto setDpiAwareness = (SetProcessDpiAwarenessFunc)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (setDpiAwareness) {
            setDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);
        }
        FreeLibrary(shcore);
    }
    
    auto& app = monitorfusion::Application::Instance();
    if (!app.Initialize(hInstance, nCmdShow)) {
        monitorfusion::Logger::Instance().Log(monitorfusion::LogLevel::Fatal, 
                                                "Failed to initialize MonitorFusion");
        return 1;
    }
    
    int result = app.Run();
    app.Shutdown();
    
    return result;
}
