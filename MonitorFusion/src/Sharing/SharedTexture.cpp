#include "Sharing/SharedTexture.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

SharedTexture::SharedTexture(D3D11Device* device)
    : m_device(device) {
}

SharedTexture::~SharedTexture() {
    Shutdown();
}

bool SharedTexture::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_device->GetDevice()) {
        MF_LOG_ERROR("SharedTexture: Invalid device");
        return false;
    }
    
    // Create initial shared texture (will be resized on first Update)
    if (!CreateSharedResource(1920, 1080)) {
        MF_LOG_WARN("SharedTexture: Initial creation deferred");
    }
    
    m_initialized = true;
    MF_LOG_INFO("SharedTexture initialized");
    return true;
}

bool SharedTexture::CreateSharedResource(uint32_t width, uint32_t height) {
    if (m_sharedHandle) {
        CloseHandle(m_sharedHandle);
        m_sharedHandle = nullptr;
    }
    m_sharedTexture.Reset();
    m_sharedSRV.Reset();
    
    m_width = width;
    m_height = height;
    
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
    
    ID3D11Device* device = m_device->GetDevice();
    
    ComPtr<ID3D11Texture2D> texture;
    HRESULT hr = device->CreateTexture2D(&desc, nullptr, &texture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("SharedTexture: CreateTexture2D failed: 0x%08X", hr);
        return false;
    }
    
    ComPtr<IDXGIResource1> dxgiResource;
    hr = texture.As(&dxgiResource);
    if (FAILED(hr)) {
        MF_LOG_ERROR("SharedTexture: QueryInterface IDXGIResource1 failed: 0x%08X", hr);
        return false;
    }
    
    hr = dxgiResource->CreateSharedHandle(
        nullptr,
        DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE,
        L"MonitorFusionCanvas",
        &m_sharedHandle
    );
    
    if (FAILED(hr)) {
        MF_LOG_ERROR("SharedTexture: CreateSharedHandle failed: 0x%08X", hr);
        return false;
    }
    
    m_sharedTexture = texture;
    
    // Create SRV
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    
    hr = device->CreateShaderResourceView(m_sharedTexture.Get(), &srvDesc, &m_sharedSRV);
    if (FAILED(hr)) {
        MF_LOG_WARN("SharedTexture: CreateSRV failed: 0x%08X", hr);
    }
    
    MF_LOG_INFO("SharedTexture created: %ux%u, handle=0x%p", width, height, m_sharedHandle);
    return true;
}

bool SharedTexture::Update(ID3D11Texture2D* sourceTexture) {
    if (!m_initialized || !sourceTexture) return false;
    
    D3D11_TEXTURE2D_DESC srcDesc = {};
    sourceTexture->GetDesc(&srcDesc);
    
    // Resize if needed
    if (!m_sharedTexture || srcDesc.Width != m_width || srcDesc.Height != m_height) {
        if (!CreateSharedResource(srcDesc.Width, srcDesc.Height)) {
            return false;
        }
    }
    
    ID3D11DeviceContext* context = m_device->GetContext();
    context->CopyResource(m_sharedTexture.Get(), sourceTexture);
    
    return true;
}

HANDLE SharedTexture::OpenSharedTexture(ID3D11Device* device, HANDLE handle,
                                          ID3D11Texture2D** outTexture) {
    if (!device || !handle || !outTexture) return nullptr;
    
    ComPtr<ID3D11Device1> device1;
    HRESULT hr = device->QueryInterface(IID_PPV_ARGS(&device1));
    if (FAILED(hr)) return nullptr;
    
    hr = device1->OpenSharedResource1(handle, IID_PPV_ARGS(outTexture));
    if (FAILED(hr)) {
        // Try legacy path
        ComPtr<ID3D11Device> dev = device;
        hr = dev->OpenSharedResource(handle, IID_PPV_ARGS(outTexture));
        if (FAILED(hr)) return nullptr;
    }
    
    return handle;
}

void SharedTexture::Shutdown() {
    if (m_sharedHandle) {
        CloseHandle(m_sharedHandle);
        m_sharedHandle = nullptr;
    }
    m_sharedSRV.Reset();
    m_sharedTexture.Reset();
    m_initialized = false;
}

} // namespace monitorfusion
