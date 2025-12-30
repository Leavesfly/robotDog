/**
 * @file wakeword_detector.cpp
 * @brief 唤醒词检测器实现 - 集成 ESP-SR 库
 */

#include "wakeword_detector.h"
#include <cmath>
#include <cstring>

// 日志宏（兼容ESP-IDF和标准C++）
#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "WAKEWORD";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#include <stdio.h>
#define LOG_INFO(fmt, ...) printf("[INFO][WAKEWORD] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[WARN][WAKEWORD] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][WAKEWORD] " fmt "\n", ##__VA_ARGS__)
#endif

WakewordDetector::WakewordDetector() : 
    is_initialized_(false)
#if USE_ESP_SR
    , wakenet_(nullptr)
    , model_data_(nullptr)
    , vad_handle_(nullptr)
    , det_mode_(0)
#endif
{
}

WakewordDetector::~WakewordDetector() {
#if USE_ESP_SR
    // 清理 ESP-SR 资源
    if (model_data_ && wakenet_) {
        wakenet_->destroy(model_data_);
        model_data_ = nullptr;
    }
    
    if (vad_handle_) {
        esp_vad_destroy(vad_handle_);
        vad_handle_ = nullptr;
    }
#endif
}

bool WakewordDetector::init(const WakewordConfig& config) {
    config_ = config;
    
    LOG_INFO("Wakeword detector initializing...");
    LOG_INFO("  Threshold: %.2f", config_.threshold);
    LOG_INFO("  Sample rate: %d Hz", config_.sample_rate);
    LOG_INFO("  Frame size: %d samples", config_.frame_size);
    LOG_INFO("  Mode: %s", config_.use_esp_sr ? "ESP-SR" : "Energy Detection");
    
#if USE_ESP_SR
    if (config_.use_esp_sr) {
        LOG_INFO("  ESP-SR Model: %s", config_.model_name);
        LOG_INFO("  VAD Mode: %d", config_.vad_mode);
        
        // 初始化 WakeNet
        // 根据模型名称选择对应的模型
        // 支持的模型: "hilexin", "alexa", "nihaoxiaozhi" 等
        // 这里使用 hilexin ("Hi 乐鑫") 作为示例
        wakenet_ = esp_wn_handle_from_name(config_.model_name);
        
        if (!wakenet_) {
            LOG_ERROR("Failed to load ESP-SR model: %s", config_.model_name);
            LOG_WARN("Fallback to energy detection mode");
            config_.use_esp_sr = false;
        } else {
            // 创建模型数据
            model_data_ = wakenet_->create(wakenet_, det_mode_);
            
            if (!model_data_) {
                LOG_ERROR("Failed to create WakeNet model data");
                config_.use_esp_sr = false;
            } else {
                LOG_INFO("WakeNet initialized successfully");
                LOG_INFO("  Sample rate: %d Hz", wakenet_->get_samp_rate(model_data_));
                LOG_INFO("  Frame size: %d samples", wakenet_->get_samp_chunksize(model_data_));
                LOG_INFO("  Channel: %d", wakenet_->get_samp_chunknum(model_data_));
                
                // 初始化 VAD
                if (config_.vad_mode > 0) {
                    vad_handle_ = esp_vad_create(config_.vad_mode, 
                                                 config_.sample_rate, 
                                                 config_.sample_rate / 1000 * 30);  // 30ms frame
                    
                    if (vad_handle_) {
                        LOG_INFO("VAD initialized (mode=%d)", config_.vad_mode);
                    } else {
                        LOG_WARN("VAD initialization failed, continuing without VAD");
                    }
                }
            }
        }
    }
#else
    if (config_.use_esp_sr) {
        LOG_WARN("ESP-SR not available (not in ESP-IDF environment)");
        LOG_WARN("Fallback to energy detection mode");
        config_.use_esp_sr = false;
    }
#endif
    
    is_initialized_ = true;
    LOG_INFO("Wakeword detector initialized successfully");
    return true;
}

WakewordResult WakewordDetector::detect(const int16_t* audio_data, size_t samples) {
    WakewordResult result;
    
    if (!is_initialized_) {
        LOG_WARN("Detector not initialized");
        return result;
    }
    
    if (!audio_data || samples == 0) {
        LOG_WARN("Invalid audio data");
        return result;
    }
    
    float confidence = 0.0f;
    bool detected = false;
    
#if USE_ESP_SR
    // 优先使用 ESP-SR
    if (config_.use_esp_sr && wakenet_ && model_data_) {
        detected = detectByESPSR(audio_data, samples, confidence);
    } else {
        // 回退到能量检测
        detected = detectByEnergy(audio_data, samples, confidence);
    }
#else
    // 仅能量检测
    detected = detectByEnergy(audio_data, samples, confidence);
#endif
    
    if (detected) {
        result.type = WAKEWORD_HI_DOG;
        result.confidence = confidence;
        result.timestamp_ms = 0;  // TODO: 添加实际时间戳
        
        LOG_INFO("✓ Wakeword detected! Type=%d, Confidence=%.2f, Mode=%s", 
                 result.type, result.confidence, getMode());
    }
    
    last_result_ = result;
    return result;
}

void WakewordDetector::setThreshold(float threshold) {
    config_.threshold = threshold;
    LOG_INFO("Threshold updated to %.2f", threshold);
}

void WakewordDetector::reset() {
    last_result_ = WakewordResult();
    
#if USE_ESP_SR
    // 重置 ESP-SR 状态
    if (model_data_ && wakenet_) {
        // ESP-SR 会自动管理内部状态
        // 无需显式重置
    }
#endif
}

float WakewordDetector::calculateEnergy(const int16_t* data, size_t samples) {
    if (!data || samples == 0) {
        return 0.0f;
    }
    
    // 计算RMS能量
    float sum = 0.0f;
    for (size_t i = 0; i < samples; i++) {
        float val = data[i] / 32768.0f;  // 归一化到 [-1.0, 1.0]
        sum += val * val;
    }
    
    float rms = sqrtf(sum / samples);
    
    // 转换为dB scale (相对于满量程)
    float energy_db = 20.0f * log10f(rms + 1e-10f);
    
    // 映射到 [0, 1] 范围
    // -60dB -> 0.0, -10dB -> 1.0
    float normalized = (energy_db + 60.0f) / 50.0f;
    if (normalized < 0.0f) normalized = 0.0f;
    if (normalized > 1.0f) normalized = 1.0f;
    
    return normalized;
}

bool WakewordDetector::detectByEnergy(const int16_t* data, size_t samples, 
                                      float& confidence) {
    // 计算能量
    confidence = calculateEnergy(data, samples);
    
    // 简单的阈值检测
    // 注意：这只是基础实现，实际应用中建议使用深度学习模型
    // 推荐方案：
    // 1. 使用Picovoice Porcupine（商业方案）
    // 2. 使用Snowboy（开源，但已停止维护）
    // 3. 训练自定义TFLite Micro模型
    
    bool detected = confidence > config_.threshold;
    
    // 可选：添加更多启发式规则
    // - 持续时间检查（避免短暂噪声触发）
    // - 频谱分析（检查特定频率成分）
    // - 零交叉率（区分语音和噪声）
    
    return detected;
}

#if USE_ESP_SR
/**
 * @brief 使用 ESP-SR WakeNet 进行唤醒词检测
 */
bool WakewordDetector::detectByESPSR(const int16_t* data, size_t samples, 
                                     float& confidence) {
    if (!wakenet_ || !model_data_) {
        return false;
    }
    
    // 可选: 先用 VAD 过滤非语音段
    if (vad_handle_) {
        vad_state_t vad_state = esp_vad_process(vad_handle_, data, 
                                               samples * sizeof(int16_t), 
                                               config_.sample_rate);
        
        if (vad_state != VAD_SPEECH) {
            // 非语音段，跳过检测
            return false;
        }
    }
    
    // 调用 WakeNet 检测
    // detect() 返回值:
    // - 0: 未检测到唤醒词
    // - 1: 检测到唤醒词
    int wake_result = wakenet_->detect(model_data_, data);
    
    if (wake_result > 0) {
        // 检测到唤醒词
        confidence = 0.95f;  // ESP-SR 内部置信度较高
        
        // 获取唤醒词 ID
        char* wake_word_name = wakenet_->get_word_name(model_data_, wake_result);
        if (wake_word_name) {
            LOG_INFO("ESP-SR detected wake word: %s", wake_word_name);
        }
        
        return true;
    }
    
    return false;
}
#endif
