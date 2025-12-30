/**
 * @file opus_codec.h
 * @brief OPUS 音频编解码器
 * 
 * 功能:
 * - 音频压缩: PCM → OPUS (节省 75-80% 带宽)
 * - 音频解压: OPUS → PCM
 * - 低延迟: 编解码延迟 < 20ms
 * - 高音质: 支持多种采样率和码率
 * 
 * 应用场景:
 * - 实时语音识别 (ASR)
 * - 语音合成流式播放 (TTS)
 * - 网络音频传输
 * 
 * 性能对比:
 * 格式    带宽         延迟      音质
 * PCM    256kbps      0ms       无损
 * OPUS   32-64kbps    <20ms     接近无损
 * 
 * 使用示例:
 * OpusCodec codec;
 * codec.init(16000, 1, 32000);  // 16kHz, 单声道, 32kbps
 * 
 * // 编码 (用于上传)
 * int16_t pcm[320];
 * uint8_t opus_data[1024];
 * int opus_len = codec.encode(pcm, 320, opus_data, 1024);
 * 
 * // 解码 (用于播放)
 * int16_t decoded_pcm[320];
 * int samples = codec.decode(opus_data, opus_len, decoded_pcm, 320);
 * 
 * @date 2025-12-29
 */

#ifndef OPUS_CODEC_H
#define OPUS_CODEC_H

#include <stdint.h>
#include <stddef.h>

// OPUS 库支持检测
#ifdef ESP_PLATFORM
    // ESP-IDF 环境
    #ifdef CONFIG_OPUS_ENABLED
        #include "opus/opus.h"
        #define HAS_OPUS 1
    #else
        #define HAS_OPUS 0
    #endif
#else
    // 标准环境
    #ifdef __has_include
        #if __has_include(<opus/opus.h>)
            #include <opus/opus.h>
            #define HAS_OPUS 1
        #else
            #define HAS_OPUS 0
        #endif
    #else
        #define HAS_OPUS 0
    #endif
#endif

/**
 * @brief OPUS 编解码器配置
 */
struct OpusConfig {
    int sample_rate;        // 采样率 (Hz): 8000, 16000, 24000, 48000
    int channels;           // 声道数: 1=单声道, 2=立体声
    int bitrate;            // 码率 (bps): 8000-128000, 推荐 32000-64000
    int frame_duration_ms;  // 帧时长 (ms): 2.5, 5, 10, 20, 40, 60
    int complexity;         // 复杂度: 0-10 (越高音质越好但CPU占用越高)
    
    OpusConfig() :
        sample_rate(16000),
        channels(1),
        bitrate(32000),
        frame_duration_ms(20),
        complexity(5) {}
};

/**
 * @brief OPUS 音频编解码器
 * 
 * 技术特点:
 * - 基于 libopus 实现
 * - 支持变码率 (VBR) 和固定码率 (CBR)
 * - 自适应码率控制
 * - 丢包隐藏 (PLC)
 * 
 * 性能:
 * - 编码延迟: 5-20ms
 * - 解码延迟: <5ms
 * - CPU 占用: 5-15% (取决于复杂度)
 * - 内存占用: ~50KB
 */
class OpusCodec {
public:
    OpusCodec();
    ~OpusCodec();
    
    /**
     * @brief 初始化编解码器
     * @param config 配置参数
     * @return 成功返回 true
     */
    bool init(const OpusConfig& config = OpusConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 编码: PCM → OPUS
     * @param pcm_data 输入 PCM 数据 (int16_t 格式)
     * @param samples PCM 样本数
     * @param opus_data 输出 OPUS 数据缓冲区
     * @param max_size 输出缓冲区最大大小
     * @return 编码后的字节数，失败返回 <0
     */
    int encode(const int16_t* pcm_data, int samples,
               uint8_t* opus_data, int max_size);
    
    /**
     * @brief 解码: OPUS → PCM
     * @param opus_data 输入 OPUS 数据
     * @param opus_size OPUS 数据大小 (字节)
     * @param pcm_data 输出 PCM 数据缓冲区
     * @param max_samples 输出缓冲区最大样本数
     * @return 解码后的样本数，失败返回 <0
     */
    int decode(const uint8_t* opus_data, int opus_size,
               int16_t* pcm_data, int max_samples);
    
    /**
     * @brief 获取每帧的样本数
     */
    int getFrameSamples() const { 
        return config_.sample_rate * config_.frame_duration_ms / 1000; 
    }
    
    /**
     * @brief 获取每帧的字节数 (PCM)
     */
    int getFrameBytes() const {
        return getFrameSamples() * config_.channels * sizeof(int16_t);
    }
    
    /**
     * @brief 设置码率
     */
    bool setBitrate(int bitrate);
    
    /**
     * @brief 获取当前配置
     */
    const OpusConfig& getConfig() const { return config_; }
    
    /**
     * @brief 重置编解码器
     */
    void reset();
    
private:
    bool is_initialized_;
    OpusConfig config_;
    
#if HAS_OPUS
    OpusEncoder* encoder_;
    OpusDecoder* decoder_;
#endif
    
    /**
     * @brief 验证配置参数
     */
    bool validateConfig(const OpusConfig& config);
};

#endif // OPUS_CODEC_H
