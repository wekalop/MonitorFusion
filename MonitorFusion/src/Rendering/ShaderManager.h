#pragma once

#include "Core/Platform.h"
#include <unordered_map>

namespace monitorfusion {

class D3D11Device;

struct ShaderPair {
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11InputLayout> inputLayout;
    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> indexBuffer;
    ComPtr<ID3D11Buffer> constantBuffer;
};

struct CompositorVertex {
    XMFLOAT4 position;
    XMFLOAT2 texcoord;
    XMFLOAT4 color;
};

class ShaderManager {
public:
    explicit ShaderManager(D3D11Device* device);
    ~ShaderManager();

    bool Initialize();
    void Shutdown();

    bool CompileShaders(const std::wstring& vsPath, const std::wstring& psPath, 
                         ShaderPair& outPair, const D3D11_INPUT_ELEMENT_DESC* inputDesc = nullptr,
                         UINT inputDescCount = 0);

    ShaderPair* GetCompositorShader() { return &m_compositorShader; }
    ShaderPair* GetCursorShader() { return &m_cursorShader; }
    ShaderPair* GetOverlayShader() { return &m_overlayShader; }

    ID3D11VertexShader* GetFullScreenQuadVS() { return m_fullscreenVS.Get(); }
    ID3D11PixelShader* GetCopyPS() { return m_copyPS.Get(); }
    ID3D11SamplerState* GetPointSampler() const { return m_pointSampler.Get(); }
    ID3D11SamplerState* GetLinearSampler() const { return m_linearSampler.Get(); }
    ID3D11BlendState* GetAlphaBlendState() const { return m_alphaBlendState.Get(); }
    ID3D11RasterizerState* GetDefaultRasterizer() const { return m_defaultRasterizer.Get(); }
    ID3D11DepthStencilState* GetNoDepthState() const { return m_noDepthState.Get(); }

private:
    bool CreateFullScreenQuad();
    bool CreateBuiltInShaders();
    bool CompileShaderFromFile(const std::wstring& path, const std::string& entryPoint, 
                                const std::string& target, ID3DBlob** blob);
    bool CompileShaderFromSource(const char* source, size_t sourceLen, const std::string& entryPoint,
                                  const std::string& target, ID3DBlob** blob);

    D3D11Device* m_device = nullptr;
    
    ShaderPair m_compositorShader;
    ShaderPair m_cursorShader;
    ShaderPair m_overlayShader;
    
    ComPtr<ID3D11VertexShader> m_fullscreenVS;
    ComPtr<ID3D11PixelShader> m_copyPS;
    ComPtr<ID3D11InputLayout> m_defaultInputLayout;
    
    ComPtr<ID3D11Buffer> m_fullscreenQuadVB;
    ComPtr<ID3D11Buffer> m_fullscreenQuadIB;
    
    ComPtr<ID3D11SamplerState> m_pointSampler;
    ComPtr<ID3D11SamplerState> m_linearSampler;
    ComPtr<ID3D11SamplerState> m_anisotropicSampler;
    ComPtr<ID3D11BlendState> m_alphaBlendState;
    ComPtr<ID3D11BlendState> m_noBlendState;
    ComPtr<ID3D11RasterizerState> m_defaultRasterizer;
    ComPtr<ID3D11DepthStencilState> m_noDepthState;

    bool m_initialized = false;

    static const char* s_compositorVS;
    static const char* s_compositorPS;
    static const char* s_cursorPS;
    static const char* s_overlayPS;
};

} // namespace monitorfusion
