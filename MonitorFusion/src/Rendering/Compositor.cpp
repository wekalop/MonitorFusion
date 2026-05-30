#include "Rendering/Compositor.h"
#include "Rendering/D3D11Device.h"
#include "Rendering/ShaderManager.h"
#include "Canvas/VirtualCanvas.h"
#include "Canvas/CanvasMonitor.h"
#include "Core/Logger.h"

namespace monitorfusion {

Compositor::Compositor(D3D11Device* device, VirtualCanvas* canvas)
    : m_device(device)
    , m_canvas(canvas) {
}

Compositor::~Compositor() {
    Shutdown();
}

bool Compositor::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_canvas) {
        MF_LOG_ERROR("Compositor: Invalid device or canvas");
        return false;
    }
    
    auto [canvasWidth, canvasHeight] = m_canvas->GetCanvasDimensions();
    
    if (canvasWidth == 0 || canvasHeight == 0) {
        canvasWidth = 1920;
        canvasHeight = 1080;
    }
    
    if (!CreateOutputTexture(canvasWidth, canvasHeight)) {
        return false;
    }
    
    m_initialized = true;
    MF_LOG_INFO("Compositor initialized: canvas %ux%u", canvasWidth, canvasHeight);
    return true;
}

bool Compositor::CreateOutputTexture(UINT width, UINT height) {
    m_outputTexture.Reset();
    m_outputRTV.Reset();
    m_outputSRV.Reset();
    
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
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = 0;
    
    ID3D11Device* device = m_device->GetDevice();
    
    HRESULT hr = device->CreateTexture2D(&desc, nullptr, &m_outputTexture);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create compositor output texture: 0x%08X", hr);
        return false;
    }
    
    // Create RTV
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
    rtvDesc.Format = desc.Format;
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    
    hr = device->CreateRenderTargetView(m_outputTexture.Get(), &rtvDesc, &m_outputRTV);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create compositor RTV: 0x%08X", hr);
        return false;
    }
    
    // Create SRV
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    
    hr = device->CreateShaderResourceView(m_outputTexture.Get(), &srvDesc, &m_outputSRV);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create compositor SRV: 0x%08X", hr);
        return false;
    }
    
    return true;
}

void Compositor::Composite(ID3D11Texture2D* canvasTexture) {
    if (!m_initialized || !canvasTexture) return;
    
    ID3D11DeviceContext* context = m_device->GetContext();
    ID3D11Device* device = m_device->GetDevice();
    
    // Check if output needs resize
    D3D11_TEXTURE2D_DESC canvasDesc;
    canvasTexture->GetDesc(&canvasDesc);
    
    if (canvasDesc.Width != m_width || canvasDesc.Height != m_height) {
        CreateOutputTexture(canvasDesc.Width, canvasDesc.Height);
    }
    
    ClearOutput();
    
    // Setup rendering state
    context->OMSetRenderTargets(1, m_outputRTV.GetAddressOf(), nullptr);
    
    float blendFactor[4] = { 1, 1, 1, 1 };
    context->OMSetBlendState(m_canvas->GetShaderManager()->GetAlphaBlendState(), blendFactor, 0xFFFFFFFF);
    context->OMSetDepthStencilState(m_canvas->GetShaderManager()->GetNoDepthState(), 0);
    context->RSSetState(m_canvas->GetShaderManager()->GetDefaultRasterizer());
    
    // Viewport
    D3D11_VIEWPORT vp = {};
    vp.Width = static_cast<float>(m_width);
    vp.Height = static_cast<float>(m_height);
    vp.MaxDepth = 1.0f;
    context->RSSetViewports(1, &vp);
    
    // Set up each monitor as a separate render pass with transforms
    const auto& monitors = m_canvas->GetMonitors();
    
    int renderedCount = 0;
    for (const auto& monitor : monitors) {
        if (!monitor || !monitor->IsVisible()) {
            MF_LOG_WARN("Compositor: monitor skip invisible/null");
            continue;
        }
        
        auto frame = monitor->GetCurrentFrame();
        if (!frame) {
            MF_LOG_WARN("Compositor: monitor %u frame is null", monitor->GetId());
            continue;
        }
        if (!frame->valid) {
            MF_LOG_WARN("Compositor: monitor %u frame invalid", monitor->GetId());
            continue;
        }
        if (!frame->texture) {
            MF_LOG_WARN("Compositor: monitor %u frame texture null", monitor->GetId());
            continue;
        }
        
        ComPtr<ID3D11ShaderResourceView> monitorSRV = m_device->CreateSRV(frame->texture.Get());
        if (!monitorSRV) {
            MF_LOG_WARN("Compositor: monitor %u SRV creation failed", monitor->GetId());
            continue;
        }
        renderedCount++;
        
        // Calculate render position and scale
        auto [monX, monY] = monitor->GetCanvasPosition();
        UINT monW = monitor->GetWidth();
        UINT monH = monitor->GetHeight();
        float opacity = monitor->GetOpacity();
        
        // Convert canvas coordinates to clip space (-1 to 1)
        float clipX = (static_cast<float>(monX) / m_width) * 2.0f - 1.0f;
        float clipY = 1.0f - (static_cast<float>(monY) / m_height) * 2.0f;
        float clipW = (static_cast<float>(monW) / m_width) * 2.0f;
        float clipH = (static_cast<float>(monH) / m_height) * 2.0f;
        
        // Vertex data: position (clip space) + texcoord + color
        struct SpriteVertex {
            float pos[4];
            float tex[2];
            float col[4];
        };
        
        SpriteVertex vertices[] = {
            { { clipX,         clipY,          0, 1 }, { 0, 0 }, { 1, 1, 1, opacity } },
            { { clipX + clipW, clipY,          0, 1 }, { 1, 0 }, { 1, 1, 1, opacity } },
            { { clipX,         clipY - clipH,  0, 1 }, { 0, 1 }, { 1, 1, 1, opacity } },
            { { clipX + clipW, clipY - clipH,  0, 1 }, { 1, 1 }, { 1, 1, 1, opacity } },
        };
        
        // Create temp vertex buffer
        D3D11_BUFFER_DESC vbDesc = {};
        vbDesc.ByteWidth = sizeof(vertices);
        vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
        vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        
        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = vertices;
        
        ComPtr<ID3D11Buffer> vb;
        HRESULT hr = device->CreateBuffer(&vbDesc, &initData, &vb);
        if (FAILED(hr)) continue;
        
        // Bind shaders
        auto* shaders = m_canvas->GetShaderManager()->GetCompositorShader();
        context->VSSetShader(shaders->vertexShader.Get(), nullptr, 0);
        context->PSSetShader(shaders->pixelShader.Get(), nullptr, 0);
        
        UINT stride = sizeof(SpriteVertex);
        UINT offset = 0;
        context->IASetVertexBuffers(0, 1, vb.GetAddressOf(), &stride, &offset);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        context->IASetInputLayout(shaders->inputLayout.Get());
        
        context->PSSetShaderResources(0, 1, monitorSRV.GetAddressOf());
        
        ID3D11SamplerState* samplers[] = { 
            m_canvas->GetShaderManager()->GetLinearSampler() 
        };
        context->PSSetSamplers(0, 1, samplers);
        
        context->Draw(4, 0);
    }
    
    if (renderedCount != static_cast<int>(monitors.size())) {
        MF_LOG_INFO("Compositor: rendered %d/%zu monitors", renderedCount, monitors.size());
    }
    
    if (m_showGrid) {
        RenderGrid();
    }
    
    // Restore render targets
    context->OMSetRenderTargets(0, nullptr, nullptr);
}

void Compositor::ClearOutput() {
    if (!m_outputRTV) return;
    
    ID3D11DeviceContext* context = m_device->GetContext();
    context->ClearRenderTargetView(m_outputRTV.Get(), &m_bgColor.x);
}

void Compositor::RenderGrid() {
    ID3D11DeviceContext* context = m_device->GetContext();
    
    // Simple grid overlay using line rendering
    // In a production app this would use a proper grid shader
    const float gridSpacing = 100.0f;
    const float gridColor[] = { 0.15f, 0.15f, 0.2f, 0.5f };
    
    // Draw grid lines using line list
    // For simplicity this is a placeholder - full implementation would use line D3D11 primitives
}

void Compositor::RenderCursor() {
    // Cursor rendering happens per-monitor in the capture phase
    // This is a placeholder for unified cursor overlay
}

void Compositor::Resize(UINT width, UINT height) {
    CreateOutputTexture(width, height);
}

void Compositor::Shutdown() {
    m_outputSRV.Reset();
    m_outputRTV.Reset();
    m_outputTexture.Reset();
    m_initialized = false;
}

} // namespace monitorfusion
