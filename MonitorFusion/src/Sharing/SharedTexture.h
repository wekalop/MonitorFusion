#pragma once

#include "Core/Platform.h"

namespace monitorfusion {

class D3D11Device;

class SharedTexture {
public:
    explicit SharedTexture(D3D11Device* device);
    ~SharedTexture();

    bool Initialize();
    void Shutdown();
    bool Update(ID3D11Texture2D* sourceTexture);
    
    HANDLE GetSharedHandle() const { return m_sharedHandle; }
    ID3D11Texture2D* GetSharedTexture() const { return m_sharedTexture.Get(); }
    ID3D11ShaderResourceView* GetSharedSRV() const { return m_sharedSRV.Get(); }
    
    uint32_t GetWidth() const { return m_width; }
    uint32_t GetHeight() const { return m_height; }
    bool IsValid() const { return m_sharedHandle != nullptr; }
    
    static HANDLE OpenSharedTexture(ID3D11Device* device, HANDLE handle, 
                                     ID3D11Texture2D** outTexture);

private:
    bool CreateSharedResource(uint32_t width, uint32_t height);

    D3D11Device* m_device = nullptr;
    ComPtr<ID3D11Texture2D> m_sharedTexture;
    ComPtr<ID3D11ShaderResourceView> m_sharedSRV;
    HANDLE m_sharedHandle = nullptr;
    
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    bool m_initialized = false;
};

} // namespace monitorfusion
