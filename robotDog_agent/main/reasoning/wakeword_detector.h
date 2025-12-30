/**
 * @file wakeword_detector.h
 * @brief 唤醒词检测器 - 集成 ESP-SR 库实现高准确率唤醒
 * 
 * 技术方案:
 * 1. 使用 Espressif 官方 ESP-SR 库
 * 2. WakeNet 模型进行唤醒词识别 (准确率 95%+)
 * 3. VADNet 进行语音活动检测
 * 4. 支持多语言唤醒词和自定义训练
 */

#ifndef WAKEWORD_DETECTOR_H
#define WAKEWORD_DETECTOR_H

#include <stdint.h>
#include <stddef.h>

// ESP-SR 库支持 (需在 ESP-IDF 环境中)
#ifdef ESP_PLATFORM
#include "esp_wn_iface.h"
#include "esp_wn_models.h"
#include "esp_afe_sr_models.h"
#include "esp_mn_iface.h"
#include "esp_vad.h"
#define USE_ESP_SR 1
#else
#define USE_ESP_SR 0
#endif

/**
 * @brief 唤醒词类型
 */
enum WakewordType {
    WAKEWORD_NONE = 0,      // 无唤醒词
    WAKEWORD_HI_DOG = 1,    // "Hi Dog"
    WAKEWORD_HEY_ROBOT = 2, // "Hey Robot"
    WAKEWORD_CUSTOM = 3     // 自定义唤醒词
};

/**
 * @brief 检测结果
 */
struct WakewordResult {
    WakewordType type;      // 检测到的唤醒词类型
    float confidence;       // 置信度 [0.0, 1.0]
    uint32_t timestamp_ms;  // 检测时间戳
    
    WakewordResult() : type(WAKEWORD_NONE), confidence(0.0f), timestamp_ms(0) {}
};

/**
 * @brief 唤醒词检测器配置
 */
struct WakewordConfig {
    float threshold;        // 检测阈值 [0.0, 1.0]
    int sample_rate;        // 采样率 (Hz)
    int frame_size;         // 帧大小 (samples)
    bool use_esp_sr;        // 是否使用 ESP-SR 库
    const char* model_name; // ESP-SR 模型名称 ("hilexin", "alexa", "nihaoxiaozhi" 等)
    int vad_mode;           // VAD 模式 (0=关闭, 1=较松, 2=正常, 3=较严)
    
    WakewordConfig() :
        threshold(0.7f),
        sample_rate(16000),
        frame_size(480),
        use_esp_sr(true),
        model_name("hilexin"),  // 默认使用 "Hi 乐鑫"
        vad_mode(2) {}
};

/**
 * @brief 唤醒词检测器 - ESP-SR 增强版本
 * 
 * 特性:
 * - 使用 ESP-SR WakeNet 模型 (准确率 95%+)
 * - 集成 VAD 语音活动检测
 * - 支持自定义唤醒词训练
 * - 抗噪声能力强
 * - 低误触发率 (<1%)
 * 
 * 使用方法:
 * WakewordDetector detector;
 * WakewordConfig config;
 * config.use_esp_sr = true;
 * config.model_name = "hilexin";  // "Hi 乐鑫"
 * detector.init(config);
 * 
 * while (recording) {
 *     int16_t audio[480];
 *     read_audio(audio, 480);
 *     WakewordResult result = detector.detect(audio, 480);
 *     if (result.type != WAKEWORD_NONE) {
 *         printf("检测到唤醒词! 置信度: %.2f\n", result.confidence);
 *         break;
 *     }
 * }
 */
class WakewordDetector {
public:
    WakewordDetector();
    ~WakewordDetector();
    
    /**
     * @brief 初始化检测器
     */
    bool init(const WakewordConfig& config = WakewordConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 检测音频中是否包含唤醒词
     * @param audio_data 音频数据 (int16_t PCM)
     * @param samples 样本数
     * @return 检测结果
     */
    WakewordResult detect(const int16_t* audio_data, size_t samples);
    
    /**
     * @brief 设置检测阈值
     */
    void setThreshold(float threshold);
    
    /**
     * @brief 获取上次检测结果
     */
    WakewordResult getLastResult() const { return last_result_; }
    
    /**
     * @brief 重置检测器状态
     */
    void reset();
    
    /**
     * @brief 获取当前使用的检测模式
     */
    const char* getMode() const {
        return config_.use_esp_sr ? "ESP-SR" : "Energy Detection";
    }
    
private:
    bool is_initialized_;
    WakewordConfig config_;
    WakewordResult last_result_;
    
#if USE_ESP_SR
    // ESP-SR 相关句柄
    esp_wn_iface_t* wakenet_;
    model_iface_data_t* model_data_;
    vad_handle_t vad_handle_;
    int det_mode_;  // 0=连续检测, 1=单次检测
    
    /**
     * @brief 使用 ESP-SR 进行检测
     */
    bool detectByESPSR(const int16_t* data, size_t samples, float& confidence);
#endif
    
    /**
     * @brief 计算音频能量
     */
    float calculateEnergy(const int16_t* data, size_t samples);
    
    /**
     * @brief 简单的能量阈值检测 (回退方案)
     */
    bool detectByEnergy(const int16_t* data, size_t samples, float& confidence);
};

#endif // WAKEWORD_DETECTOR_H
