#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

D3D11Device::~D3D11Device() {
    Shutdown();
}

bool D3D11Device::Initialize(HWND hwnd) {
    MF_LOG_INFO("Initializing D3D11 device");
    
    if (!CreateDeviceAndSwapChain(hwnd)) {
        return false;
    }
    
    CheckFeatureSupport();
    
    if (!CreateRenderTarget()) {
        return false;
    }
    
    if (!CreateDepthStencil()) {
        return false;
    }
    
    if (!CreateViewport()) {
        return false;
    }
    
    MF_LOG_INFO("D3D11 initialized: Feature Level %d.%d, HDR=%s, Tearing=%s",
                 (m_featureLevel >> 12) & 0xF, (m_featureLevel >> 8) & 0xF,
                 m_hdrSupported ? "yes" : "no", m_tearingSupported ? "yes" : "no");
    
    return true;
}

bool D3D11Device::CreateDeviceAndSwapChain(HWND hwnd) {
    RECT clientRect;
    GetClientRect(hwnd, &clientRect);
    m_width = clientRect.right - clientRect.left;
    m_height = clientRect.bottom - clientRect.top;
    
    if (m_width == 0) m_width = 1;
    if (m_height == 0) m_height = 1;
    
    UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    createFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    
    D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
    };
    
    HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&m_factory));
    if (FAILED(hr)) {
        ComPtr<IDXGIFactory4> factory4;
        hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory4));
        if (FAILED(hr)) {
            MF_LOG_ERROR("Failed to create DXGI factory: 0x%08X", hr);
            return false;
        }
        hr = factory4.As(&m_factory);
        if (FAILED(hr)) return false;
    }
    
    hr = D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        createFlags,
        featureLevels,
        ARRAYSIZE(featureLevels),
        D3D11_SDK_VERSION,
        &m_device,
        &m_featureLevel,
        &m_context
    );
    
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create D3D11 device: 0x%08X", hr);
        return false;
    }
    
    // Check for tearing support
    ComPtr<IDXGIFactory5> factory5;
    if (SUCCEEDED(m_factory.As(&factory5))) {
        BOOL allowTearing = FALSE;
        if (SUCCEEDED(factory5->CheckFeatureSupport(
                DXGI_FEATURE_PRESENT_ALLOW_TEARING,
                &allowTearing,
                sizeof(allowTearing)))) {
            m_tearingSupported = (allowTearing != FALSE);
        }
    }
    
    // Create swap chain
    DXGI_SWAP_CHAIN_DESC1 scd = {};
    scd.Width = m_width;
    scd.Height = m_height;
    scd.Format = m_backBufferFormat;
    scd.Stereo = FALSE;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 3;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    
    if (m_tearingSupported) {
        scd.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    }
    
    ComPtr<IDXGISwapChain1> swapChain1;
    hr = m_factory->CreateSwapChainForHwnd(
        m_device.Get(),
        hwnd,
        &scd,
        nullptr,
        nullptr,
        &swapChain1
    );
    
    if (FAILED(hr)) {
        // Fall back to non-FLIP mode
        scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        scd.BufferCount = 2;
        scd.Flags = 0;
        
        hr = m_factory->CreateSwapChainForHwnd(
            m_device.Get(),
            hwnd,
            &scd,
            nullptr,
            nullptr,
            &swapChain1
        );
    }
    
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create swap chain: 0x%08X", hr);
        return false;
    }
    
    hr = swapChain1.As(&m_swapChain);
    if (FAILED(hr)) {
        MF_LOG_WARN("Failed to get IDXGISwapChain4");
    }
    
    // Disable ALT+ENTER
    m_factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    
    // Set max frame latency
    ComPtr<IDXGIDevice2> dxgiDevice2;
    if (SUCCEEDED(m_device.As(&dxgiDevice2))) {
        dxgiDevice2->SetMaximumFrameLatency(1);
    }
    
    if (m_swapChain) {
        ComPtr<IDXGISwapChain2> swapChain2;
        if (SUCCEEDED(m_swapChain.As(&swapChain2))) {
            HANDLE waitableObject = swapChain2->GetFrameLatencyWaitableObject();
            if (waitableObject) {
                WaitForSingleObjectEx(waitableObject, 1000, TRUE);
            }
        }
    }
    
    return true;
}

void D3D11Device::CheckFeatureSupport() {
    if (m_device) {
        D3D11_FEATURE_DATA_D3D11_OPTIONS2 options2 = {};
        if (SUCCEEDED(m_device->CheckFeatureSupport(
                D3D11_FEATURE_D3D11_OPTIONS2,
                &options2,
                sizeof(options2)))) {
            // Check for HDR support via swap chain
            ComPtr<IDXGISwapChain4> sc4;
            if (m_swapChain && SUCCEEDED(m_swapChain.As(&sc4))) {
                DXGI_SWAP_CHAIN_DESC1 desc;
                sc4->GetDesc1(&desc);
                ComPtr<IDXGIOutput> output;
                if (SUCCEEDED(sc4->GetContainingOutput(&output))) {
                    ComPtr<IDXGIOutput6> output6;
                    if (SUCCEEDED(output.As(&output6))) {
                        DXGI_OUTPUT_DESC1 outDesc;
                        output6->GetDesc1(&outDesc);
                        m_hdrSupported = (outDesc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020);
                    }
                }
            }
        }
    }
}

bool D3D11Device::CreateRenderTarget() {
    m_backBuffer.Reset();
    m_rtv.Reset();
    
    HRESULT hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&m_backBuffer));
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to get back buffer: 0x%08X", hr);
        return false;
    }
    
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
    rtvDesc.Format = m_backBufferFormat;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    
    hr = m_device->CreateRenderTargetView(m_backBuffer.Get(), &rtvDesc, &m_rtv);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create RTV: 0x%08X", hr);
        return false;
    }
    
    return true;
}

bool D3D11Device::CreateDepthStencil() {
    m_depthStencil.Reset();
    m_dsv.Reset();
    
    D3D11_TEXTURE2D_DESC dsd = {};
    dsd.Width = m_width;
    dsd.Height = m_height;
    dsd.MipLevels = 1;
    dsd.ArraySize = 1;
    dsd.Format = m_depthStencilFormat;
    dsd.SampleDesc.Count = 1;
    dsd.SampleDesc.Quality = 0;
    dsd.Usage = D3D11_USAGE_DEFAULT;
    dsd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    
    HRESULT hr = m_device->CreateTexture2D(&dsd, nullptr, &m_depthStencil);
    if (FAILED(hr)) {
        MF_LOG_WARN("Failed to create depth stencil texture: 0x%08X", hr);
        return false;
    }
    
    D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = m_depthStencilFormat;
    dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    dsvDesc.Flags = 0;
    
    hr = m_device->CreateDepthStencilView(m_depthStencil.Get(), &dsvDesc, &m_dsv);
    if (FAILED(hr)) {
        MF_LOG_WARN("Failed to create DSV: 0x%08X", hr);
        return false;
    }
    
    return true;
}

bool D3D11Device::CreateViewport() {
    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    vp.Width = static_cast<float>(m_width);
    vp.Height = static_cast<float>(m_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vp);
    return true;
}

void D3D11Device::Resize(UINT width, UINT height) {
    if (width == m_width && height == m_height) return;
    
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_rtv.Reset();
    m_dsv.Reset();
    m_backBuffer.Reset();
    m_depthStencil.Reset();
    
    m_width = std::max(width, 1u);
    m_height = std::max(height, 1u);
    
    DXGI_SWAP_CHAIN_DESC1 desc = {};
    m_swapChain->GetDesc1(&desc);
    
    HRESULT hr = m_swapChain->ResizeBuffers(
        desc.BufferCount,
        m_width,
        m_height,
        desc.Format,
        desc.Flags
    );
    
    if (FAILED(hr)) {
        MF_LOG_ERROR("ResizeBuffers failed: 0x%08X", hr);
    }
    
    CreateRenderTarget();
    CreateDepthStencil();
    CreateViewport();
}

void D3D11Device::Present(bool vsync) {
    UINT syncInterval = vsync ? 1 : 0;
    UINT flags = 0;
    
    if (!vsync && m_tearingSupported) {
        flags = DXGI_PRESENT_ALLOW_TEARING;
    }
    
    HRESULT hr = m_swapChain->Present(syncInterval, flags);
    
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        MF_LOG_ERROR("Device removed during present: 0x%08X", hr);
    }
}

void D3D11Device::Clear(float r, float g, float b, float a) {
    const float color[] = { r, g, b, a };
    m_context->ClearRenderTargetView(m_rtv.Get(), color);
    
    if (m_dsv) {
        m_context->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    }
}

ComPtr<ID3D11Texture2D> D3D11Device::CreateTexture2D(UINT width, UINT height,
                                                       DXGI_FORMAT format, UINT bindFlags, D3D11_USAGE usage) {
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Usage = usage;
    desc.BindFlags = bindFlags;
    desc.CPUAccessFlags = (usage == D3D11_USAGE_STAGING) ? D3D11_CPU_ACCESS_READ : 0;
    
    ComPtr<ID3D11Texture2D> texture;
    HRESULT hr = m_device->CreateTexture2D(&desc, nullptr, &texture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("CreateTexture2D failed (%ux%u, fmt:%d): 0x%08X", width, height, format, hr);
        return nullptr;
    }
    
    return texture;
}

ComPtr<ID3D11ShaderResourceView> D3D11Device::CreateSRV(ID3D11Texture2D* texture) {
    if (!texture) return nullptr;
    
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    
    ComPtr<ID3D11ShaderResourceView> srv;
    HRESULT hr = m_device->CreateShaderResourceView(texture, &srvDesc, &srv);
    if (FAILED(hr)) {
        return nullptr;
    }
    
    return srv;
}

ComPtr<ID3D11RenderTargetView> D3D11Device::CreateRTV(ID3D11Texture2D* texture) {
    if (!texture) return nullptr;
    
    D3D11_TEXTURE2D_DESC desc;
    texture->GetDesc(&desc);
    
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
    rtvDesc.Format = desc.Format;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    
    ComPtr<ID3D11RenderTargetView> rtv;
    HRESULT hr = m_device->CreateRenderTargetView(texture, &rtvDesc, &rtv);
    if (FAILED(hr)) {
        return nullptr;
    }
    
    return rtv;
}

bool D3D11Device::CreateSharedTexture(UINT width, UINT height, DXGI_FORMAT format,
                                       ID3D11Texture2D** outTexture, HANDLE* outHandle) {
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
    
    ComPtr<ID3D11Texture2D> texture;
    HRESULT hr = m_device->CreateTexture2D(&desc, nullptr, &texture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("CreateSharedTexture failed: 0x%08X", hr);
        return false;
    }
    
    ComPtr<IDXGIResource1> dxgiResource;
    hr = texture.As(&dxgiResource);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to get DXGI resource: 0x%08X", hr);
        return false;
    }
    
    HANDLE sharedHandle = nullptr;
    hr = dxgiResource->CreateSharedHandle(
        nullptr,
        DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE,
        L"MonitorFusionSharedTexture",
        &sharedHandle
    );
    
    if (FAILED(hr)) {
        MF_LOG_ERROR("CreateSharedHandle failed: 0x%08X", hr);
        return false;
    }
    
    *outTexture = texture.Detach();
    *outHandle = sharedHandle;
    
    return true;
}

void D3D11Device::Shutdown() {
    if (m_context) {
        m_context->ClearState();
        m_context->Flush();
    }
    
    m_dsv.Reset();
    m_rtv.Reset();
    m_backBuffer.Reset();
    m_depthStencil.Reset();
    m_swapChain.Reset();
    m_context.Reset();
    m_device.Reset();
}

} // namespace monitorfusion
