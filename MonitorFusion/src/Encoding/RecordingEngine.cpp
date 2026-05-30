#include "Encoding/RecordingEngine.h"
#include "Rendering/D3D11Device.h"
#include "Core/Logger.h"

namespace monitorfusion {

RecordingEngine::RecordingEngine() {
}

RecordingEngine::~RecordingEngine() {
    Shutdown();
}

bool RecordingEngine::Initialize(D3D11Device* device) {
    if (m_initialized) return true;
    
    m_device = device;
    m_initialized = true;
    MF_LOG_INFO("RecordingEngine initialized");
    return true;
}

bool RecordingEngine::StartRecording(const RecordingConfig& config) {
    if (m_state == RecordingState::Recording) {
        MF_LOG_WARN("Recording already in progress");
        return false;
    }
    
    m_config = config;
    m_recordedFrames = 0;
    m_recordedDuration = 0;
    
    MF_LOG_INFO("RecordingEngine starting recording to: %ls", config.outputPath.c_str());
    MF_LOG_INFO("  Resolution: %ux%u @ %.1f fps", 
                 config.encoderConfig.width, config.encoderConfig.height,
                 config.encoderConfig.framerate);
    MF_LOG_INFO("  Codec: %d, Bitrate: %u kbps",
                 static_cast<int>(config.encoderConfig.codec),
                 config.encoderConfig.bitrate);
    
    if (!InitializeEncoder(config.encoderConfig)) {
        MF_LOG_ERROR("Failed to initialize encoder");
        m_state = RecordingState::Error;
        return false;
    }
    
    if (!InitializeMuxer(config.outputPath)) {
        MF_LOG_ERROR("Failed to initialize muxer");
        m_state = RecordingState::Error;
        return false;
    }
    
    m_state = RecordingState::Recording;
    m_startTime = std::chrono::steady_clock::now();
    
    MF_LOG_INFO("Recording started");
    return true;
}

bool RecordingEngine::InitializeEncoder(const EncoderConfig& config) {
    m_encoder = std::make_unique<NVENCEncoder>();
    return m_encoder->Initialize(config);
}

bool RecordingEngine::InitializeMuxer(const std::wstring& path) {
    // Muxer initialization (would use MKV/MP4 muxer)
    // Placeholder for actual muxing setup
    return true;
}

void RecordingEngine::StopRecording() {
    if (m_state != RecordingState::Recording && m_state != RecordingState::Paused) return;
    
    MF_LOG_INFO("RecordingEngine stopping recording");
    MF_LOG_INFO("  Total frames: %llu", m_recordedFrames);
    MF_LOG_INFO("  Duration: %llu ms", m_recordedDuration);
    
    m_encoder.reset();
    m_state = RecordingState::Idle;
}

void RecordingEngine::PauseRecording() {
    if (m_state == RecordingState::Recording) {
        m_state = RecordingState::Paused;
    }
}

void RecordingEngine::ResumeRecording() {
    if (m_state == RecordingState::Paused) {
        m_state = RecordingState::Recording;
    }
}

bool RecordingEngine::RecordFrame(ID3D11Texture2D* frame, uint64_t timestamp) {
    if (m_state != RecordingState::Recording) return false;
    
    if (m_encoder && m_encoder->IsInitialized()) {
        if (m_encoder->EncodeFrame(frame, timestamp)) {
            m_recordedFrames++;
            
            auto now = std::chrono::steady_clock::now();
            m_recordedDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - m_startTime).count();
            return true;
        }
    }
    
    return false;
}

void RecordingEngine::Shutdown() {
    if (m_state == RecordingState::Recording) {
        StopRecording();
    }
    m_encoder.reset();
    m_initialized = false;
}

} // namespace monitorfusion
