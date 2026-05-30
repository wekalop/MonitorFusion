#include "Rendering/Renderer.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

Renderer::Renderer(D3D11Device* device)
    : m_device(device) {
}

Renderer::~Renderer() {
    Shutdown();
}

bool Renderer::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_device->GetDevice()) {
        MF_LOG_ERROR("Renderer: Invalid device");
        return false;
    }
    
    if (!CreateShaders()) {
        MF_LOG_ERROR("Renderer: Failed to create shaders");
        return false;
    }
    
    m_initialized = true;
    MF_LOG_INFO("Renderer initialized");
    return true;
}

bool Renderer::CreateShaders() {
    ID3D11Device* device = m_device->GetDevice();
    
    const char* vsSource = R"(
        struct VS_IN { float4 pos : POSITION; float2 tex : TEXCOORD0; float4 col : COLOR0; };
        struct VS_OUT { float4 pos : SV_POSITION; float2 tex : TEXCOORD0; float4 col : COLOR0; };
        VS_OUT main(VS_IN input) {
            VS_OUT output;
            output.pos = input.pos;
            output.tex = input.tex;
            output.col = input.col;
            return output;
        }
    )";
    
    const char* psSource = R"(
        Texture2D<float4> tex0 : register(t0);
        SamplerState sam0 : register(s0);
        struct PS_IN { float4 pos : SV_POSITION; float2 tex : TEXCOORD0; float4 col : COLOR0; };
        float4 main(PS_IN input) : SV_TARGET {
            return tex0.Sample(sam0, input.tex) * input.col;
        }
    )";
    
    D3D11_INPUT_ELEMENT_DESC inputDesc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    
    ComPtr<ID3DBlob> vsBlob, psBlob, errorBlob;
    
    if (FAILED(D3DCompile(vsSource, strlen(vsSource), nullptr, nullptr,
                           D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "vs_5_0", flags, 0, &vsBlob, &errorBlob))) {
        if (errorBlob) MF_LOG_ERROR("VS compile error: %s", (const char*)errorBlob->GetBufferPointer());
        return false;
    }
    
    if (FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) {
        return false;
    }
    
    if (FAILED(device->CreateInputLayout(inputDesc, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout))) {
        return false;
    }
    
    if (FAILED(D3DCompile(psSource, strlen(psSource), nullptr, nullptr,
                           D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", flags, 0, &psBlob, &errorBlob))) {
        if (errorBlob) MF_LOG_ERROR("PS compile error: %s", (const char*)errorBlob->GetBufferPointer());
        return false;
    }
    
    if (FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) {
        return false;
    }
    
    // Sampler
    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device->CreateSamplerState(&sampDesc, &m_sampler))) {
        return false;
    }
    
    return CreateVertexBuffer();
}

bool Renderer::CreateVertexBuffer() {
    // Quad vertices (position, texcoord, color) - updated per frame with aspect ratio
    struct QuadVertex {
        float pos[4];
        float tex[2];
        float col[4];
    };
    
    // Dynamic buffer so we can update aspect ratio each frame
    D3D11_BUFFER_DESC vbDesc = {};
    vbDesc.ByteWidth = sizeof(QuadVertex) * 4;
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    
    HRESULT hr = m_device->GetDevice()->CreateBuffer(&vbDesc, nullptr, &m_vertexBuffer);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create vertex buffer: 0x%08X", hr);
        return false;
    }
    
    m_vertexStride = sizeof(QuadVertex);
    return true;
}

void Renderer::Render(ID3D11Texture2D* source, UINT sourceWidth, UINT sourceHeight) {
    if (!m_initialized || !source) return;
    
    ID3D11DeviceContext* context = m_device->GetContext();
    ID3D11Device* device = m_device->GetDevice();
    ID3D11RenderTargetView* rtv = m_device->GetRenderTargetView();
    
    if (!rtv) return;
    
    // Clear back buffer
    context->ClearRenderTargetView(rtv, &m_clearColor.x);
    context->ClearDepthStencilView(m_device->GetDepthStencilView(), 
                                    D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    
    // Create SRV for source
    ComPtr<ID3D11ShaderResourceView> sourceSRV = m_device->CreateSRV(source);
    if (!sourceSRV) return;
    
    context->OMSetRenderTargets(1, &rtv, m_device->GetDepthStencilView());
    
    UINT backBufferWidth = m_device->GetWidth();
    UINT backBufferHeight = m_device->GetHeight();
    
    // Ensure full-backbuffer viewport (ImGui might have changed it)
    D3D11_VIEWPORT vp = {};
    vp.Width = static_cast<float>(backBufferWidth);
    vp.Height = static_cast<float>(backBufferHeight);
    vp.MaxDepth = 1.0f;
    context->RSSetViewports(1, &vp);
    
    float sourceAspect = static_cast<float>(sourceWidth) / sourceHeight;
    float targetAspect = static_cast<float>(backBufferWidth) / backBufferHeight;
    
    float scaleX, scaleY;
    if (sourceAspect > targetAspect) {
        scaleX = 1.0f;
        scaleY = targetAspect / sourceAspect;
    } else {
        scaleX = sourceAspect / targetAspect;
        scaleY = 1.0f;
    }
    
    // Update vertex buffer with correct aspect ratio
    struct QuadVertex {
        float pos[4];
        float tex[2];
        float col[4];
    };
    
    QuadVertex vertices[] = {
        { { -scaleX,  scaleY, 0, 1 }, { 0, 0 }, { 1, 1, 1, 1 } },
        { {  scaleX,  scaleY, 0, 1 }, { 1, 0 }, { 1, 1, 1, 1 } },
        { { -scaleX, -scaleY, 0, 1 }, { 0, 1 }, { 1, 1, 1, 1 } },
        { {  scaleX, -scaleY, 0, 1 }, { 1, 1 }, { 1, 1, 1, 1 } },
    };
    
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (SUCCEEDED(context->Map(m_vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        memcpy(mapped.pData, vertices, sizeof(vertices));
        context->Unmap(m_vertexBuffer.Get(), 0);
    }
    
    context->VSSetShader(m_vs.Get(), nullptr, 0);
    context->PSSetShader(m_ps.Get(), nullptr, 0);
    context->IASetInputLayout(m_inputLayout.Get());
    
    UINT stride = m_vertexStride;
    UINT offset = 0;
    context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    
    context->PSSetShaderResources(0, 1, sourceSRV.GetAddressOf());
    context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    
    context->Draw(4, 0);
    
    // Cleanup SRV
    ID3D11ShaderResourceView* nullSRV = nullptr;
    context->PSSetShaderResources(0, 1, &nullSRV);
    
    static int frameCounter = 0;
    if (frameCounter++ % 60 == 0) {
        D3D11_TEXTURE2D_DESC srcDesc;
        source->GetDesc(&srcDesc);
        MF_LOG_INFO("Renderer: frame %d, output %ux%u, canvas %ux%u, viewport %.0fx%.0f", 
                    frameCounter, srcDesc.Width, srcDesc.Height, sourceWidth, sourceHeight,
                    backBufferWidth, backBufferHeight);
    }
    
    m_device->Present(m_vsync);
}

void Renderer::Resize(UINT width, UINT height) {
}

void Renderer::Shutdown() {
    m_vertexBuffer.Reset();
    m_sampler.Reset();
    m_inputLayout.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_mainRTV.Reset();
    m_initialized = false;
}

} // namespace monitorfusion