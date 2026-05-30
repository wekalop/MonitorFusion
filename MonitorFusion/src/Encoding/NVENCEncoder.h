#pragma once

#include "Core/Platform.h"
#include <queue>
#include <functional>

struct ID3D11Texture2D;

namespace monitorfusion {

class D3D11Device;

enum class EncoderCodec {
    H264,
    H265,
    AV1
};

enum class EncoderPreset {
    Default,
    HighPerformance,
    Balanced,
    HighQuality,
    Lossless
};

struct EncoderConfig {
    EncoderCodec codec = EncoderCodec::H264;
    EncoderPreset preset = EncoderPreset::Balanced;
    uint32_t bitrate = 20000; // kbps
    uint32_t maxBitrate = 50000;
    uint32_t width = 1920;
    uint32_t height = 1080;
    float framerate = 60.0f;
    uint32_t keyframeInterval = 250; // frames
    bool lossless = false;
    bool hdr = false;
};

class NVENCEncoder {
public:
    NVENCEncoder();
    ~NVENCEncoder();

    bool Initialize(const EncoderConfig& config);
    void Shutdown();
    bool EncodeFrame(ID3D11Texture2D* frame, uint64_t timestamp);
    bool IsInitialized() const { return m_initialized; }

private:
    bool m_initialized = false;
    EncoderConfig m_config;
};

} // namespace monitorfusion
