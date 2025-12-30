/**
 * @file opus_codec.cpp
 * @brief OPUS 音频编解码器实现
 */

#include "opus_codec.h"
#include <cstring>

// 日志宏
#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "OPUS";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#include <stdio.h>
#define LOG_INFO(fmt, ...) printf("[INFO][OPUS] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[WARN][OPUS] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][OPUS] " fmt "\n", ##__VA_ARGS__)
#endif

OpusCodec::OpusCodec() :
    is_initialized_(false)
#if HAS_OPUS
    , encoder_(nullptr)
    , decoder_(nullptr)
#endif
{
}

OpusCodec::~OpusCodec() {
#if HAS_OPUS
    if (encoder_) {
        opus_encoder_destroy(encoder_);
        encoder_ = nullptr;
    }
    
    if (decoder_) {
        opus_decoder_destroy(decoder_);
        decoder_ = nullptr;
    }
#endif
}

bool OpusCodec::validateConfig(const OpusConfig& config) {
    // 验证采样率
    if (config.sample_rate != 8000 &&
        config.sample_rate != 16000 &&
        config.sample_rate != 24000 &&
        config.sample_rate != 48000) {
        LOG_ERROR("Invalid sample rate: %d (must be 8000/16000/24000/48000)", 
                  config.sample_rate);
        return false;
    }
    
    // 验证声道数
    if (config.channels < 1 || config.channels > 2) {
        LOG_ERROR("Invalid channels: %d (must be 1 or 2)", config.channels);
        return false;
    }
    
    // 验证码率
    if (config.bitrate < 6000 || config.bitrate > 510000) {
        LOG_ERROR("Invalid bitrate: %d (range: 6000-510000)", config.bitrate);
        return false;
    }
    
    // 验证帧时长
    int valid_durations[] = {2, 5, 10, 20, 40, 60};
    bool valid = false;
    for (int i = 0; i < 6; i++) {
        if (config.frame_duration_ms == valid_durations[i]) {
            valid = true;
            break;
        }
    }
    if (!valid) {
        LOG_ERROR("Invalid frame duration: %d (must be 2.5/5/10/20/40/60)", 
                  config.frame_duration_ms);
        return false;
    }
    
    // 验证复杂度
    if (config.complexity < 0 || config.complexity > 10) {
        LOG_ERROR("Invalid complexity: %d (range: 0-10)", config.complexity);
        return false;
    }
    
    return true;
}

bool OpusCodec::init(const OpusConfig& config) {
    // 验证配置
    if (!validateConfig(config)) {
        return false;
    }
    
    config_ = config;
    
    LOG_INFO("Initializing OPUS codec...");
    LOG_INFO("  Sample rate: %d Hz", config_.sample_rate);
    LOG_INFO("  Channels: %d", config_.channels);
    LOG_INFO("  Bitrate: %d bps", config_.bitrate);
    LOG_INFO("  Frame duration: %d ms", config_.frame_duration_ms);
    LOG_INFO("  Complexity: %d", config_.complexity);
    
#if HAS_OPUS
    int error;
    
    // 创建编码器
    encoder_ = opus_encoder_create(
        config_.sample_rate,
        config_.channels,
        OPUS_APPLICATION_VOIP,  // 语音优化
        &error
    );
    
    if (error != OPUS_OK || !encoder_) {
        LOG_ERROR("Failed to create OPUS encoder: %s", opus_strerror(error));
        return false;
    }
    
    // 配置编码器
    opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(config_.bitrate));
    opus_encoder_ctl(encoder_, OPUS_SET_COMPLEXITY(config_.complexity));
    opus_encoder_ctl(encoder_, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(encoder_, OPUS_SET_VBR(1));  // 启用VBR
    opus_encoder_ctl(encoder_, OPUS_SET_DTX(0));  // 禁用DTX (连续传输)
    
    LOG_INFO("OPUS encoder created successfully");
    
    // 创建解码器
    decoder_ = opus_decoder_create(
        config_.sample_rate,
        config_.channels,
        &error
    );
    
    if (error != OPUS_OK || !decoder_) {
        LOG_ERROR("Failed to create OPUS decoder: %s", opus_strerror(error));
        opus_encoder_destroy(encoder_);
        encoder_ = nullptr;
        return false;
    }
    
    LOG_INFO("OPUS decoder created successfully");
    
    is_initialized_ = true;
    LOG_INFO("OPUS codec initialized successfully");
    
    // 打印性能估算
    int frame_samples = getFrameSamples();
    int frame_bytes_pcm = getFrameBytes();
    int frame_bytes_opus = config_.bitrate / 8 * config_.frame_duration_ms / 1000;
    float compression_ratio = (float)frame_bytes_pcm / frame_bytes_opus;
    
    LOG_INFO("Performance estimates:");
    LOG_INFO("  Frame samples: %d", frame_samples);
    LOG_INFO("  PCM frame size: %d bytes", frame_bytes_pcm);
    LOG_INFO("  OPUS frame size: ~%d bytes", frame_bytes_opus);
    LOG_INFO("  Compression ratio: %.1fx", compression_ratio);
    LOG_INFO("  Bandwidth saving: %.1f%%", (1.0 - 1.0/compression_ratio) * 100);
    
    return true;
    
#else
    LOG_WARN("OPUS library not available - codec disabled");
    LOG_WARN("To enable OPUS:");
    LOG_WARN("  1. Install libopus library");
    LOG_WARN("  2. Add to CMakeLists.txt: target_link_libraries(... opus)");
    LOG_WARN("  3. Enable CONFIG_OPUS_ENABLED in sdkconfig");
    return false;
#endif
}

int OpusCodec::encode(const int16_t* pcm_data, int samples,
                      uint8_t* opus_data, int max_size) {
    if (!is_initialized_) {
        LOG_WARN("Encoder not initialized");
        return -1;
    }
    
    if (!pcm_data || !opus_data) {
        LOG_WARN("Invalid input/output buffers");
        return -1;
    }
    
    int expected_samples = getFrameSamples();
    if (samples != expected_samples) {
        LOG_WARN("Invalid sample count: %d (expected: %d)", 
                 samples, expected_samples);
        return -1;
    }
    
#if HAS_OPUS
    // 编码
    int encoded_bytes = opus_encode(
        encoder_,
        pcm_data,
        samples,
        opus_data,
        max_size
    );
    
    if (encoded_bytes < 0) {
        LOG_ERROR("OPUS encode failed: %s", opus_strerror(encoded_bytes));
        return -1;
    }
    
    return encoded_bytes;
    
#else
    LOG_WARN("OPUS not available - returning original data");
    // 回退: 直接复制 PCM 数据
    int bytes_to_copy = samples * config_.channels * sizeof(int16_t);
    if (bytes_to_copy > max_size) {
        bytes_to_copy = max_size;
    }
    memcpy(opus_data, pcm_data, bytes_to_copy);
    return bytes_to_copy;
#endif
}

int OpusCodec::decode(const uint8_t* opus_data, int opus_size,
                      int16_t* pcm_data, int max_samples) {
    if (!is_initialized_) {
        LOG_WARN("Decoder not initialized");
        return -1;
    }
    
    if (!opus_data || !pcm_data) {
        LOG_WARN("Invalid input/output buffers");
        return -1;
    }
    
#if HAS_OPUS
    // 解码
    int decoded_samples = opus_decode(
        decoder_,
        opus_data,
        opus_size,
        pcm_data,
        max_samples,
        0  // 不使用FEC
    );
    
    if (decoded_samples < 0) {
        LOG_ERROR("OPUS decode failed: %s", opus_strerror(decoded_samples));
        return -1;
    }
    
    return decoded_samples;
    
#else
    LOG_WARN("OPUS not available - returning original data");
    // 回退: 直接复制数据
    int samples_to_copy = opus_size / (config_.channels * sizeof(int16_t));
    if (samples_to_copy > max_samples) {
        samples_to_copy = max_samples;
    }
    memcpy(pcm_data, opus_data, samples_to_copy * config_.channels * sizeof(int16_t));
    return samples_to_copy;
#endif
}

bool OpusCodec::setBitrate(int bitrate) {
    if (!is_initialized_) {
        LOG_WARN("Codec not initialized");
        return false;
    }
    
    if (bitrate < 6000 || bitrate > 510000) {
        LOG_ERROR("Invalid bitrate: %d", bitrate);
        return false;
    }
    
#if HAS_OPUS
    int error = opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(bitrate));
    if (error != OPUS_OK) {
        LOG_ERROR("Failed to set bitrate: %s", opus_strerror(error));
        return false;
    }
    
    config_.bitrate = bitrate;
    LOG_INFO("Bitrate updated to %d bps", bitrate);
    return true;
    
#else
    config_.bitrate = bitrate;
    return true;
#endif
}

void OpusCodec::reset() {
#if HAS_OPUS
    if (encoder_) {
        opus_encoder_ctl(encoder_, OPUS_RESET_STATE);
    }
    
    if (decoder_) {
        opus_decoder_ctl(decoder_, OPUS_RESET_STATE);
    }
    
    LOG_INFO("OPUS codec reset");
#endif
}
