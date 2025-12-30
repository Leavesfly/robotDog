/**
 * @file streaming_asr.cpp
 * @brief 流式语音识别实现
 */

#include "streaming_asr.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "StreamingASR";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][ASR] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][ASR] " fmt "\n", ##__VA_ARGS__)
#endif

// 前向声明
static void handleErrorCallback(void* user_data, const char* error);

// JSON 解析辅助函数 (简化版)
static std::string extractJsonString(const std::string& json, const char* key) {
    size_t pos = json.find(std::string("\"") + key + "\":");
    if (pos == std::string::npos) return "";
    
    pos = json.find("\"", pos + strlen(key) + 3);
    if (pos == std::string::npos) return "";
    
    size_t end = json.find("\"", pos + 1);
    if (end == std::string::npos) return "";
    
    return json.substr(pos + 1, end - pos - 1);
}

StreamingASR::StreamingASR() :
    state_(ASRState::IDLE),
    on_partial_result_(nullptr),
    on_final_result_(nullptr),
    on_error_(nullptr),
    partial_user_data_(nullptr),
    final_user_data_(nullptr),
    error_user_data_(nullptr),
    buffer_samples_(0)
{
    memset(&stats_, 0, sizeof(stats_));
}

StreamingASR::~StreamingASR() {
    stop();
}

bool StreamingASR::init(const StreamingASRConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing Streaming ASR");
    LOG_INFO("  Server: %s", config_.server_url.c_str());
    LOG_INFO("  Language: %s", config_.language.c_str());
    LOG_INFO("  Sample rate: %d Hz", config_.sample_rate);
    LOG_INFO("  Chunk size: %d ms", config_.audio_chunk_ms);
    
    // 初始化 OPUS 编码器
    OpusConfig opus_config;
    opus_config.sample_rate = config_.sample_rate;
    opus_config.channels = config_.channels;
    opus_config.bitrate = 32000;  // 32kbps 足够语音识别
    opus_config.frame_duration_ms = config_.audio_chunk_ms;
    
    if (!opus_codec_.init(opus_config)) {
        LOG_ERROR("Failed to initialize OPUS codec");
        return false;
    }
    
    // 设置 WebSocket 回调
    ws_client_.setMessageCallback(handleMessage, this);
    ws_client_.setErrorCallback(handleErrorCallback, this);
    
    // 预分配音频缓冲区
    buffer_samples_ = config_.sample_rate * config_.audio_chunk_ms / 1000;
    audio_buffer_.reserve(buffer_samples_);
    
    LOG_INFO("Streaming ASR initialized");
    return true;
}

bool StreamingASR::start() {
    if (state_ != ASRState::IDLE) {
        LOG_ERROR("ASR already running");
        return false;
    }
    
    LOG_INFO("Starting streaming ASR...");
    state_ = ASRState::CONNECTING;
    
    // 连接 WebSocket
    WebSocketConfig ws_config;
    ws_config.auto_reconnect = false;  // ASR 不自动重连
    
    if (!ws_client_.connect(config_.server_url, ws_config)) {
        LOG_ERROR("Failed to connect to ASR server");
        state_ = ASRState::ERROR;
        return false;
    }
    
    // 等待连接建立 (简化处理)
    int retry = 0;
    while (!ws_client_.isConnected() && retry++ < 50) {
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(100));
#endif
    }
    
    if (!ws_client_.isConnected()) {
        LOG_ERROR("Connection timeout");
        state_ = ASRState::ERROR;
        return false;
    }
    
    // 发送配置
    if (!sendConfig()) {
        LOG_ERROR("Failed to send config");
        state_ = ASRState::ERROR;
        return false;
    }
    
    state_ = ASRState::STREAMING;
    LOG_INFO("Streaming ASR started");
    return true;
}

void StreamingASR::stop() {
    if (state_ == ASRState::IDLE) {
        return;
    }
    
    LOG_INFO("Stopping streaming ASR...");
    
    // 刷新缓冲区
    flush();
    
    // 发送结束标记
    ws_client_.sendText("{\"type\":\"end\"}");
    
    // 断开连接
    ws_client_.disconnect();
    
    state_ = ASRState::IDLE;
    audio_buffer_.clear();
    
    LOG_INFO("Streaming ASR stopped");
}

bool StreamingASR::sendAudio(const int16_t* pcm_data, int samples) {
    if (state_ != ASRState::STREAMING) {
        return false;
    }
    
    // 添加到缓冲区
    for (int i = 0; i < samples; i++) {
        audio_buffer_.push_back(pcm_data[i]);
    }
    
    // 当缓冲区满一帧时，编码并发送
    while ((int)audio_buffer_.size() >= buffer_samples_) {
        encodeAndSend(&audio_buffer_[0], buffer_samples_);
        
        // 移除已发送的数据
        audio_buffer_.erase(audio_buffer_.begin(), 
                           audio_buffer_.begin() + buffer_samples_);
    }
    
    return true;
}

bool StreamingASR::flush() {
    if (audio_buffer_.empty()) {
        return true;
    }
    
    // 发送剩余音频
    encodeAndSend(&audio_buffer_[0], audio_buffer_.size());
    audio_buffer_.clear();
    
    return true;
}

bool StreamingASR::sendConfig() {
    // 构建配置 JSON
    char config_json[512];
    snprintf(config_json, sizeof(config_json),
             "{"
             "\"type\":\"start\","
             "\"language\":\"%s\","
             "\"sample_rate\":%d,"
             "\"format\":\"opus\","
             "\"enable_intermediate_result\":%s,"
             "\"enable_punctuation\":%s"
             "}",
             config_.language.c_str(),
             config_.sample_rate,
             config_.enable_intermediate ? "true" : "false",
             config_.enable_punctuation ? "true" : "false");
    
    return ws_client_.sendText(config_json);
}

bool StreamingASR::encodeAndSend(const int16_t* pcm_data, int samples) {
    // OPUS 编码
    uint8_t opus_data[1024];
    int opus_len = opus_codec_.encode(pcm_data, samples, opus_data, sizeof(opus_data));
    
    if (opus_len < 0) {
        LOG_ERROR("OPUS encode failed");
        return false;
    }
    
    // 发送二进制数据
    bool success = ws_client_.sendBinary(opus_data, opus_len);
    
    if (success) {
        stats_.audio_bytes_sent += opus_len;
        stats_.audio_duration_ms += (samples * 1000) / config_.sample_rate;
    }
    
    return success;
}

void StreamingASR::handleMessage(void* user_data, const char* message, size_t length) {
    StreamingASR* self = (StreamingASR*)user_data;
    
    std::string msg(message, length);
    
    // 解析 JSON 响应 (简化版)
    std::string type = extractJsonString(msg, "type");
    std::string text = extractJsonString(msg, "text");
    
    if (type == "partial" && self->on_partial_result_) {
        // 中间结果
        self->stats_.partial_results++;
        self->on_partial_result_(self->partial_user_data_, text.c_str());
        
    } else if (type == "final" && self->on_final_result_) {
        // 最终结果
        self->stats_.final_results++;
        self->on_final_result_(self->final_user_data_, text.c_str());
        
    } else if (type == "error" && self->on_error_) {
        // 错误
        std::string error = extractJsonString(msg, "message");
        self->on_error_(self->error_user_data_, error.c_str());
    }
}

void StreamingASR::handleBinary(void* user_data, const uint8_t* data, size_t length) {
    // ASR 通常不返回二进制数据
    (void)user_data;
    (void)data;
    (void)length;
}

// 错误回调处理
static void handleErrorCallback(void* user_data, const char* error) {
    StreamingASR* self = (StreamingASR*)user_data;
    // 直接调用用户设置的错误回调
    if (self->on_error_) {
        self->on_error_(self->error_user_data_, error);
    }
}
