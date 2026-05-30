#include "Rendering/ShaderManager.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

// Embedded vertex shader - full screen quad with texture coordinates
const char* ShaderManager::s_compositorVS = R"(
struct VS_IN {
    float4 pos : POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

struct VS_OUT {
    float4 pos : SV_POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

VS_OUT main(VS_IN input) {
    VS_OUT output;
    output.pos = input.pos;
    output.tex = input.tex;
    output.col = input.col;
    return output;
}
)";

// Pixel shader - sample source texture with alpha blending support
const char* ShaderManager::s_compositorPS = R"(
Texture2D<float4> tex0 : register(t0);
SamplerState sam0 : register(s0);

struct PS_IN {
    float4 pos : SV_POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

float4 main(PS_IN input) : SV_TARGET {
    float4 color = tex0.Sample(sam0, input.tex);
    return color * input.col;
}
)";

// Cursor pixel shader
const char* ShaderManager::s_cursorPS = R"(
Texture2D<float4> tex0 : register(t0);
SamplerState sam0 : register(s0);

struct PS_IN {
    float4 pos : SV_POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

float4 main(PS_IN input) : SV_TARGET {
    float4 color = tex0.Sample(sam0, input.tex);
    clip(color.a - 0.01f);
    return color;
}
)";

// Overlay pixel shader
const char* ShaderManager::s_overlayPS = R"(
Texture2D<float4> tex0 : register(t0);
SamplerState sam0 : register(s0);

struct PS_IN {
    float4 pos : SV_POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

float4 main(PS_IN input) : SV_TARGET {
    float4 color = tex0.Sample(sam0, input.tex);
    return color * input.col;
}
)";

ShaderManager::ShaderManager(D3D11Device* device)
    : m_device(device) {
}

ShaderManager::~ShaderManager() {
    Shutdown();
}

bool ShaderManager::Initialize() {
    if (m_initialized) return true;
    
    if (!m_device || !m_device->GetDevice()) {
        MF_LOG_ERROR("ShaderManager: Invalid device");
        return false;
    }

    ID3D11Device* device = m_device->GetDevice();
    ID3D11DeviceContext* context = m_device->GetContext();

    // Create sampler states
    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    device->CreateSamplerState(&sampDesc, &m_pointSampler);

    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    device->CreateSamplerState(&sampDesc, &m_linearSampler);

    sampDesc.Filter = D3D11_FILTER_ANISOTROPIC;
    sampDesc.MaxAnisotropy = 16;
    device->CreateSamplerState(&sampDesc, &m_anisotropicSampler);

    // Create blend states
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    device->CreateBlendState(&blendDesc, &m_alphaBlendState);

    blendDesc.RenderTarget[0].BlendEnable = FALSE;
    device->CreateBlendState(&blendDesc, &m_noBlendState);

    // Create rasterizer state
    D3D11_RASTERIZER_DESC rsDesc = {};
    rsDesc.FillMode = D3D11_FILL_SOLID;
    rsDesc.CullMode = D3D11_CULL_NONE;
    rsDesc.DepthClipEnable = TRUE;
    rsDesc.ScissorEnable = FALSE;
    rsDesc.MultisampleEnable = FALSE;
    rsDesc.AntialiasedLineEnable = FALSE;
    device->CreateRasterizerState(&rsDesc, &m_defaultRasterizer);

    // Create depth-stencil state (no depth)
    D3D11_DEPTH_STENCIL_DESC dsDesc = {};
    dsDesc.DepthEnable = FALSE;
    dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    dsDesc.StencilEnable = FALSE;
    device->CreateDepthStencilState(&dsDesc, &m_noDepthState);

    // Create built-in shaders
    if (!CreateBuiltInShaders()) {
        MF_LOG_ERROR("Failed to create built-in shaders");
        return false;
    }

    m_initialized = true;
    MF_LOG_INFO("ShaderManager initialized");
    return true;
}

bool ShaderManager::CreateBuiltInShaders() {
    // Full-screen quad vertex shader
    D3D11_INPUT_ELEMENT_DESC inputDesc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    CompileShaders(L"", L"", m_compositorShader, inputDesc, 3);
    CompileShaders(L"", L"", m_cursorShader, inputDesc, 3);
    CompileShaders(L"", L"", m_overlayShader, inputDesc, 3);

    return CreateFullScreenQuad();
}

bool ShaderManager::CompileShaders(const std::wstring& vsPath, const std::wstring& psPath,
                                    ShaderPair& outPair, const D3D11_INPUT_ELEMENT_DESC* inputDesc,
                                    UINT inputDescCount) {
    ID3D11Device* device = m_device->GetDevice();

    // Choose shader source based on which pair
    const char* vsSource = s_compositorVS;
    const char* psSource = s_compositorPS;

    if (&outPair == &m_cursorShader) {
        psSource = s_cursorPS;
    } else if (&outPair == &m_overlayShader) {
        psSource = s_overlayPS;
    }

    // Compile vertex shader
    ComPtr<ID3DBlob> vsBlob;
    if (!CompileShaderFromSource(vsSource, strlen(vsSource), "main", "vs_5_0", &vsBlob)) {
        MF_LOG_ERROR("Failed to compile vertex shader");
        return false;
    }

    HRESULT hr = device->CreateVertexShader(
        vsBlob->GetBufferPointer(),
        vsBlob->GetBufferSize(),
        nullptr,
        &outPair.vertexShader
    );
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create vertex shader: 0x%08X", hr);
        return false;
    }

    // Create input layout
    if (inputDesc && inputDescCount > 0) {
        hr = device->CreateInputLayout(
            inputDesc, inputDescCount,
            vsBlob->GetBufferPointer(),
            vsBlob->GetBufferSize(),
            &outPair.inputLayout
        );
        if (FAILED(hr)) {
            MF_LOG_WARN("Failed to create input layout: 0x%08X", hr);
        }
    }

    // Compile pixel shader
    ComPtr<ID3DBlob> psBlob;
    if (!CompileShaderFromSource(psSource, strlen(psSource), "main", "ps_5_0", &psBlob)) {
        MF_LOG_ERROR("Failed to compile pixel shader");
        return false;
    }

    hr = device->CreatePixelShader(
        psBlob->GetBufferPointer(),
        psBlob->GetBufferSize(),
        nullptr,
        &outPair.pixelShader
    );
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create pixel shader: 0x%08X", hr);
        return false;
    }

    // Create constant buffer
    D3D11_BUFFER_DESC cbDesc = {};
    cbDesc.ByteWidth = sizeof(XMMATRIX) * 4;
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = device->CreateBuffer(&cbDesc, nullptr, &outPair.constantBuffer);
    if (FAILED(hr)) {
        MF_LOG_WARN("Failed to create constant buffer: 0x%08X", hr);
    }

    return true;
}

bool ShaderManager::CompileShaderFromFile(const std::wstring& path, const std::string& entryPoint,
                                           const std::string& target, ID3DBlob** blob) {
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    ComPtr<ID3DBlob> errorBlob;
    HRESULT hr = D3DCompileFromFile(
        path.c_str(),
        nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entryPoint.c_str(),
        target.c_str(),
        flags,
        0,
        blob,
        &errorBlob
    );

    if (FAILED(hr)) {
        if (errorBlob) {
            MF_LOG_ERROR("Shader compilation error: %s", (const char*)errorBlob->GetBufferPointer());
        }
        return false;
    }

    return true;
}

bool ShaderManager::CompileShaderFromSource(const char* source, size_t sourceLen,
                                             const std::string& entryPoint,
                                             const std::string& target, ID3DBlob** blob) {
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    ComPtr<ID3DBlob> errorBlob;
    HRESULT hr = D3DCompile(
        source,
        sourceLen,
        nullptr,
        nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entryPoint.c_str(),
        target.c_str(),
        flags,
        0,
        blob,
        &errorBlob
    );

    if (FAILED(hr)) {
        if (errorBlob) {
            MF_LOG_ERROR("Shader compilation error: %s", (const char*)errorBlob->GetBufferPointer());
        }
        return false;
    }

    return true;
}

bool ShaderManager::CreateFullScreenQuad() {
    ID3D11Device* device = m_device->GetDevice();

    // Full screen quad vertices (position, texcoord, color)
    CompositorVertex vertices[] = {
        { XMFLOAT4(-1.0f,  1.0f, 0.0f, 1.0f), XMFLOAT2(0.0f, 0.0f), XMFLOAT4(1,1,1,1) },
        { XMFLOAT4( 1.0f,  1.0f, 0.0f, 1.0f), XMFLOAT2(1.0f, 0.0f), XMFLOAT4(1,1,1,1) },
        { XMFLOAT4(-1.0f, -1.0f, 0.0f, 1.0f), XMFLOAT2(0.0f, 1.0f), XMFLOAT4(1,1,1,1) },
        { XMFLOAT4( 1.0f, -1.0f, 0.0f, 1.0f), XMFLOAT2(1.0f, 1.0f), XMFLOAT4(1,1,1,1) },
    };

    D3D11_BUFFER_DESC vbDesc = {};
    vbDesc.ByteWidth = sizeof(vertices);
    vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = vertices;

    HRESULT hr = device->CreateBuffer(&vbDesc, &initData, &m_fullscreenQuadVB);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create fullscreen quad VB: 0x%08X", hr);
        return false;
    }

    // Index buffer
    uint32_t indices[] = { 0, 1, 2, 2, 1, 3 };
    D3D11_BUFFER_DESC ibDesc = {};
    ibDesc.ByteWidth = sizeof(indices);
    ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
    ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    initData.pSysMem = indices;
    hr = device->CreateBuffer(&ibDesc, &initData, &m_fullscreenQuadIB);
    if (FAILED(hr)) {
        MF_LOG_ERROR("Failed to create fullscreen quad IB: 0x%08X", hr);
        return false;
    }

    return true;
}

void ShaderManager::Shutdown() {
    m_pointSampler.Reset();
    m_linearSampler.Reset();
    m_anisotropicSampler.Reset();
    m_alphaBlendState.Reset();
    m_noBlendState.Reset();
    m_defaultRasterizer.Reset();
    m_noDepthState.Reset();
    m_fullscreenQuadVB.Reset();
    m_fullscreenQuadIB.Reset();
    m_fullscreenVS.Reset();
    m_copyPS.Reset();
    m_defaultInputLayout.Reset();
    m_compositorShader = {};
    m_cursorShader = {};
    m_overlayShader = {};
    m_initialized = false;
}

} // namespace monitorfusion
