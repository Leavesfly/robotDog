/**
 * @file streaming_asr.h
 * @brief 流式语音识别 (Streaming ASR)
 * 
 * 架构设计:
 * 麦克风采集 → OPUS编码 → WebSocket流式上传 → 云端ASR → 实时返回文本
 * 
 * 技术优势:
 * - 边说边识别 (延迟 < 1s)
 * - 支持中间结果 (Partial Results)
 * - 支持打断 (VAD检测)
 * - 低带宽传输 (OPUS 32kbps)
 * 
 * 对比传统方案:
 * 方案         延迟          用户体验
 * 传统录音     3-5秒         需要等待说完
 * 流式ASR      0.5-1秒       实时反馈
 * 
 * 使用示例:
 * StreamingASR asr;
 * asr.setPartialCallback([](const std::string& text) {
 *     printf("识别中: %s\n", text.c_str());
 * });
 * asr.setFinalCallback([](const std::string& text) {
 *     printf("最终: %s\n", text.c_str());
 * });
 * 
 * asr.start("wss://asr.example.com/stream");
 * 
 * // 持续发送音频
 * while (recording) {
 *     int16_t audio[320];
 *     mic.read(audio, 320);
 *     asr.sendAudio(audio, 320);
 * }
 * 
 * asr.stop();
 * 
 * @date 2025-12-29
 */

#ifndef STREAMING_ASR_H
#define STREAMING_ASR_H

#include <string>
#include <vector>
#include <stdint.h>
#include <stddef.h>
#include "../network/websocket_client.h"
#include "../utils/opus_codec.h"

/**
 * @brief ASR 识别状态
 */
enum class ASRState {
    IDLE = 0,           // 空闲
    CONNECTING = 1,     // 连接中
    READY = 2,          // 就绪
    STREAMING = 3,      // 流式识别中
    PROCESSING = 4,     // 处理最后的音频
    ERROR = 5           // 错误
};

/**
 * @brief ASR 结果类型
 */
enum class ASRResultType {
    PARTIAL = 0,        // 中间结果 (可能变化)
    FINAL = 1,          // 最终结果 (确定)
    ERROR = 2           // 错误
};

/**
 * @brief ASR 识别结果
 */
struct ASRResult {
    ASRResultType type;     // 结果类型
    std::string text;       // 识别文本
    float confidence;       // 置信度 [0.0, 1.0]
    bool is_final;          // 是否最终结果
    int64_t timestamp_ms;   // 时间戳
    
    ASRResult() : 
        type(ASRResultType::PARTIAL),
        confidence(0.0f),
        is_final(false),
        timestamp_ms(0) {}
};

/**
 * @brief 流式 ASR 配置
 */
struct StreamingASRConfig {
    std::string server_url;     // ASR 服务器 WebSocket URL
    std::string api_key;        // API Key
    std::string language;       // 语言 (zh-CN, en-US, ja-JP)
    int sample_rate;            // 采样率 (Hz)
    int channels;               // 声道数
    bool enable_vad;            // 启用 VAD (语音活动检测)
    bool enable_punctuation;    // 启用标点符号
    bool enable_intermediate;   // 启用中间结果
    int audio_chunk_ms;         // 音频块大小 (毫秒)
    
    StreamingASRConfig() :
        server_url(""),
        api_key(""),
        language("zh-CN"),
        sample_rate(16000),
        channels(1),
        enable_vad(true),
        enable_punctuation(true),
        enable_intermediate(true),
        audio_chunk_ms(20) {}
};

/**
 * @brief 流式语音识别客户端
 * 
 * 工作流程:
 * 1. 连接 ASR 服务器 (WebSocket)
 * 2. 发送配置参数 (语言、采样率等)
 * 3. 流式发送音频块 (OPUS编码)
 * 4. 接收实时识别结果
 *    - Partial: 中间结果，可能变化
 *    - Final: 最终结果，不再变化
 * 5. 结束识别，关闭连接
 * 
 * 支持的 ASR 服务:
 * - 阿里云实时语音识别
 * - 腾讯云实时语音识别
 * - 讯飞实时语音转写
 * - Google Cloud Speech-to-Text
 * - Azure Speech Service
 */
class StreamingASR {
public:
    // 回调函数类型
    typedef void (*PartialResultCallback)(void* user_data, const char* text);
    typedef void (*FinalResultCallback)(void* user_data, const char* text);
    typedef void (*ErrorCallback)(void* user_data, const char* error);
    
    StreamingASR();
    ~StreamingASR();
    
    /**
     * @brief 初始化流式 ASR
     */
    bool init(const StreamingASRConfig& config);
    
    /**
     * @brief 开始流式识别
     * @return 成功返回 true
     */
    bool start();
    
    /**
     * @brief 停止流式识别
     */
    void stop();
    
    /**
     * @brief 检查是否正在运行
     */
    bool isRunning() const { 
        return state_ == ASRState::STREAMING || state_ == ASRState::PROCESSING; 
    }
    
    /**
     * @brief 获取当前状态
     */
    ASRState getState() const { return state_; }
    
    /**
     * @brief 发送音频数据 (PCM)
     * @param pcm_data PCM 音频数据
     * @param samples 样本数
     * @return 成功返回 true
     */
    bool sendAudio(const int16_t* pcm_data, int samples);
    
    /**
     * @brief 刷新缓冲区 (发送剩余音频)
     */
    bool flush();
    
    /**
     * @brief 设置中间结果回调
     */
    void setPartialResultCallback(PartialResultCallback callback, void* user_data = nullptr) {
        on_partial_result_ = callback;
        partial_user_data_ = user_data;
    }
    
    /**
     * @brief 设置最终结果回调
     */
    void setFinalResultCallback(FinalResultCallback callback, void* user_data = nullptr) {
        on_final_result_ = callback;
        final_user_data_ = user_data;
    }
    
    /**
     * @brief 设置错误回调
     */
    void setErrorCallback(ErrorCallback callback, void* user_data = nullptr) {
        on_error_ = callback;
        error_user_data_ = user_data;
    }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint64_t audio_bytes_sent;      // 发送的音频字节数
        uint64_t audio_duration_ms;     // 音频总时长 (毫秒)
        uint32_t partial_results;       // 中间结果数量
        uint32_t final_results;         // 最终结果数量
        int64_t avg_latency_ms;         // 平均延迟 (毫秒)
    };
    
    Stats getStats() const { return stats_; }
    
private:
    ASRState state_;
    StreamingASRConfig config_;
    Stats stats_;
    
    WebSocketClient ws_client_;
    OpusCodec opus_codec_;
    
    // 回调函数
    PartialResultCallback on_partial_result_;
    FinalResultCallback on_final_result_;
    ErrorCallback on_error_;
    void* partial_user_data_;
    void* final_user_data_;
    void* error_user_data_;
    
    // 音频缓冲
    std::vector<int16_t> audio_buffer_;
    int buffer_samples_;
    
    /**
     * @brief 处理 WebSocket 消息
     */
    static void handleMessage(void* user_data, const char* message, size_t length);
    
    /**
     * @brief 处理二进制消息
     */
    static void handleBinary(void* user_data, const uint8_t* data, size_t length);
    
    /**
     * @brief 发送配置到服务器
     */
    bool sendConfig();
    
    /**
     * @brief 编码并发送音频块
     */
    bool encodeAndSend(const int16_t* pcm_data, int samples);
    
    // 允许静态函数访问私有成员
    friend void handleErrorCallback(void* user_data, const char* error);
};

#endif // STREAMING_ASR_H
