#pragma once

#include "Core/Platform.h"
#include "Encoding/NVENCEncoder.h"
#include <string>
#include <fstream>

namespace monitorfusion {

class D3D11Device;

enum class RecordingState {
    Idle,
    Recording,
    Paused,
    Error
};

struct RecordingConfig {
    std::wstring outputPath;
    EncoderConfig encoderConfig;
    bool enableAudio = true;
    bool enablePreview = false;
    uint32_t splitInterval = 0; // seconds, 0 = single file
    uint32_t maxFileSize = 0; // MB, 0 = no limit
};

class RecordingEngine {
public:
    RecordingEngine();
    ~RecordingEngine();

    bool Initialize(D3D11Device* device);
    void Shutdown();
    
    bool StartRecording(const RecordingConfig& config);
    void StopRecording();
    void PauseRecording();
    void ResumeRecording();
    
    bool RecordFrame(ID3D11Texture2D* frame, uint64_t timestamp);
    
    RecordingState GetState() const { return m_state; }
    uint64_t GetRecordedFrames() const { return m_recordedFrames; }
    uint64_t GetRecordedDuration() const { return m_recordedDuration; }

private:
    bool InitializeEncoder(const EncoderConfig& config);
    bool InitializeMuxer(const std::wstring& path);

    D3D11Device* m_device = nullptr;
    RecordingState m_state = RecordingState::Idle;
    RecordingConfig m_config;
    
    UniquePtr<NVENCEncoder> m_encoder;
    
    uint64_t m_recordedFrames = 0;
    uint64_t m_recordedDuration = 0; // ms
    std::chrono::steady_clock::time_point m_startTime;
    
    bool m_initialized = false;
};

} // namespace monitorfusion
