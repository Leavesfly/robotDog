/**
 * @file speaker_recognition.h
 * @brief 说话人识别 - 多用户声纹识别
 * 
 * 设计思路:
 * - 提取声纹特征 (MFCC/i-vector/x-vector)
 * - 声纹注册和比对
 * - 支持多用户管理
 * 
 * 技术方案:
 * 1. 特征提取: MFCC (梅尔频率倒谱系数)
 * 2. 声纹建模: i-vector 或简化的模板匹配
 * 3. 相似度计算: 余弦相似度
 * 
 * 应用场景:
 * - 个性化服务 (记住用户偏好)
 * - 权限管理 (仅主人可执行某些命令)
 * - 多用户区分 (家庭成员识别)
 * 
 * 性能指标:
 * - 识别准确率: >90%
 * - 识别延迟: <100ms
 * - 支持用户数: 10+
 * 
 * @date 2025-12-29
 */

#ifndef SPEAKER_RECOGNITION_H
#define SPEAKER_RECOGNITION_H

#include <string>
#include <vector>
#include <map>
#include <stdint.h>

/**
 * @brief 用户信息
 */
struct UserProfile {
    std::string user_id;        // 用户ID
    std::string name;           // 用户名
    std::vector<float> voiceprint; // 声纹特征
    int enrollment_samples;     // 注册样本数
    float confidence_threshold; // 识别阈值
    
    // 用户偏好 (可扩展)
    std::map<std::string, std::string> preferences;
    
    UserProfile() :
        enrollment_samples(0),
        confidence_threshold(0.7f) {}
};

/**
 * @brief 识别结果
 */
struct RecognitionResult {
    std::string user_id;        // 识别到的用户ID
    std::string name;           // 用户名
    float confidence;           // 置信度 [0.0, 1.0]
    bool is_verified;           // 是否通过验证
    
    RecognitionResult() :
        confidence(0.0f),
        is_verified(false) {}
};

/**
 * @brief 说话人识别配置
 */
struct SpeakerRecognitionConfig {
    int sample_rate;            // 采样率 (Hz)
    int frame_length_ms;        // 帧长 (毫秒)
    int frame_shift_ms;         // 帧移 (毫秒)
    int mfcc_dim;               // MFCC 维度
    int enrollment_duration_sec;// 注册时长 (秒)
    float min_confidence;       // 最小置信度
    
    SpeakerRecognitionConfig() :
        sample_rate(16000),
        frame_length_ms(25),
        frame_shift_ms(10),
        mfcc_dim(13),
        enrollment_duration_sec(3),
        min_confidence(0.7f) {}
};

/**
 * @brief 说话人识别器
 * 
 * 工作流程:
 * 1. 用户注册:
 *    - 录制 3-5 秒语音样本
 *    - 提取 MFCC 特征
 *    - 计算平均声纹向量
 *    - 保存用户档案
 * 
 * 2. 用户识别:
 *    - 提取实时音频 MFCC
 *    - 与所有用户声纹比对
 *    - 返回最相似用户
 * 
 * 3. 用户管理:
 *    - 添加/删除用户
 *    - 更新声纹
 *    - 设置权限
 */
class SpeakerRecognition {
public:
    // 回调函数类型
    typedef void (*RecognitionCallback)(void* user_data, const RecognitionResult& result);
    
    SpeakerRecognition();
    ~SpeakerRecognition();
    
    /**
     * @brief 初始化说话人识别
     */
    bool init(const SpeakerRecognitionConfig& config);
    
    // ===== 用户管理 =====
    
    /**
     * @brief 注册新用户
     * @param user_id 用户ID
     * @param name 用户名
     * @param audio_data 音频数据 (PCM)
     * @param samples 样本数
     * @return 成功返回 true
     */
    bool enrollUser(const std::string& user_id,
                   const std::string& name,
                   const int16_t* audio_data,
                   int samples);
    
    /**
     * @brief 删除用户
     */
    bool removeUser(const std::string& user_id);
    
    /**
     * @brief 获取用户信息
     */
    UserProfile* getUserProfile(const std::string& user_id);
    
    /**
     * @brief 获取所有用户
     */
    std::vector<std::string> getAllUsers() const;
    
    /**
     * @brief 用户数量
     */
    int getUserCount() const { return (int)users_.size(); }
    
    // ===== 识别功能 =====
    
    /**
     * @brief 识别说话人
     * @param audio_data 音频数据 (PCM)
     * @param samples 样本数
     * @return 识别结果
     */
    RecognitionResult recognize(const int16_t* audio_data, int samples);
    
    /**
     * @brief 验证说话人 (1:1 验证)
     * @param user_id 声称的用户ID
     * @param audio_data 音频数据
     * @param samples 样本数
     * @return 是否通过验证
     */
    bool verify(const std::string& user_id,
               const int16_t* audio_data,
               int samples);
    
    // ===== 回调设置 =====
    
    /**
     * @brief 设置识别回调
     */
    void setRecognitionCallback(RecognitionCallback callback, void* user_data = nullptr) {
        on_recognition_ = callback;
        recognition_user_data_ = user_data;
    }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint32_t total_recognitions;    // 总识别次数
        uint32_t successful_recognitions; // 成功识别次数
        uint32_t failed_recognitions;   // 失败识别次数
        float avg_confidence;           // 平均置信度
    };
    
    Stats getStats() const { return stats_; }
    
    // ===== 持久化 =====
    
    /**
     * @brief 保存用户数据到文件
     */
    bool saveUsers(const std::string& filepath);
    
    /**
     * @brief 从文件加载用户数据
     */
    bool loadUsers(const std::string& filepath);
    
private:
    SpeakerRecognitionConfig config_;
    Stats stats_;
    
    // 用户数据库
    std::map<std::string, UserProfile> users_;
    
    // 回调
    RecognitionCallback on_recognition_;
    void* recognition_user_data_;
    
    /**
     * @brief 提取 MFCC 特征
     * @param audio_data 音频数据
     * @param samples 样本数
     * @param mfcc_features 输出 MFCC 特征 (帧数 x 维度)
     * @return 帧数
     */
    int extractMFCC(const int16_t* audio_data, int samples,
                    std::vector<std::vector<float> >& mfcc_features);
    
    /**
     * @brief 计算平均声纹向量
     */
    std::vector<float> computeVoiceprint(const std::vector<std::vector<float> >& mfcc_features);
    
    /**
     * @brief 计算余弦相似度
     */
    float cosineSimilarity(const std::vector<float>& a, const std::vector<float>& b);
    
    /**
     * @brief 预加重 (Pre-emphasis)
     */
    void preEmphasis(const int16_t* input, int length, float* output, float alpha = 0.97f);
    
    /**
     * @brief 加窗 (Hamming window)
     */
    void applyHammingWindow(float* frame, int length);
    
    /**
     * @brief 计算 FFT (简化版)
     */
    void computeFFT(const float* input, int length, float* magnitude);
    
    /**
     * @brief 梅尔滤波器组
     */
    void applyMelFilterbank(const float* magnitude, int fft_size,
                           float* mel_energies, int num_filters);
    
    /**
     * @brief 计算 DCT (离散余弦变换)
     */
    void computeDCT(const float* mel_energies, int num_filters,
                   float* mfcc, int num_coeffs);
};

#endif // SPEAKER_RECOGNITION_H
