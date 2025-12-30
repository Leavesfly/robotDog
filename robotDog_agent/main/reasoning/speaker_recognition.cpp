/**
 * @file speaker_recognition.cpp
 * @brief 说话人识别实现 (简化版 MFCC + 模板匹配)
 */

#include "speaker_recognition.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>

#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "Speaker";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][Speaker] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][Speaker] " fmt "\n", ##__VA_ARGS__)
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

SpeakerRecognition::SpeakerRecognition() :
    on_recognition_(nullptr),
    recognition_user_data_(nullptr)
{
    memset(&stats_, 0, sizeof(stats_));
}

SpeakerRecognition::~SpeakerRecognition() {
}

bool SpeakerRecognition::init(const SpeakerRecognitionConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing Speaker Recognition");
    LOG_INFO("  Sample rate: %d Hz", config_.sample_rate);
    LOG_INFO("  MFCC dim: %d", config_.mfcc_dim);
    LOG_INFO("  Min confidence: %.2f", config_.min_confidence);
    
    return true;
}

bool SpeakerRecognition::enrollUser(const std::string& user_id,
                                    const std::string& name,
                                    const int16_t* audio_data,
                                    int samples) {
    LOG_INFO("Enrolling user: %s", name.c_str());
    
    // 提取 MFCC 特征
    std::vector<std::vector<float> > mfcc_features;
    int num_frames = extractMFCC(audio_data, samples, mfcc_features);
    
    if (num_frames < 10) {
        LOG_ERROR("Insufficient audio for enrollment");
        return false;
    }
    
    // 计算声纹向量
    std::vector<float> voiceprint = computeVoiceprint(mfcc_features);
    
    // 创建用户档案
    UserProfile profile;
    profile.user_id = user_id;
    profile.name = name;
    profile.voiceprint = voiceprint;
    profile.enrollment_samples = num_frames;
    profile.confidence_threshold = config_.min_confidence;
    
    users_[user_id] = profile;
    
    LOG_INFO("User enrolled: %s (%d frames)", name.c_str(), num_frames);
    return true;
}

bool SpeakerRecognition::removeUser(const std::string& user_id) {
    if (users_.find(user_id) == users_.end()) {
        return false;
    }
    
    users_.erase(user_id);
    LOG_INFO("User removed: %s", user_id.c_str());
    return true;
}

UserProfile* SpeakerRecognition::getUserProfile(const std::string& user_id) {
    if (users_.find(user_id) == users_.end()) {
        return NULL;
    }
    return &users_[user_id];
}

std::vector<std::string> SpeakerRecognition::getAllUsers() const {
    std::vector<std::string> user_ids;
    for (std::map<std::string, UserProfile>::const_iterator it = users_.begin();
         it != users_.end(); ++it) {
        user_ids.push_back(it->first);
    }
    return user_ids;
}

RecognitionResult SpeakerRecognition::recognize(const int16_t* audio_data, int samples) {
    RecognitionResult result;
    
    if (users_.empty()) {
        LOG_ERROR("No users enrolled");
        return result;
    }
    
    // 提取 MFCC
    std::vector<std::vector<float> > mfcc_features;
    int num_frames = extractMFCC(audio_data, samples, mfcc_features);
    
    if (num_frames < 5) {
        LOG_ERROR("Insufficient audio for recognition");
        return result;
    }
    
    // 计算声纹
    std::vector<float> voiceprint = computeVoiceprint(mfcc_features);
    
    // 与所有用户比对
    float max_similarity = 0.0f;
    std::string best_user_id;
    
    for (std::map<std::string, UserProfile>::iterator it = users_.begin();
         it != users_.end(); ++it) {
        float similarity = cosineSimilarity(voiceprint, it->second.voiceprint);
        
        if (similarity > max_similarity) {
            max_similarity = similarity;
            best_user_id = it->first;
        }
    }
    
    // 填充结果
    if (!best_user_id.empty() && max_similarity >= config_.min_confidence) {
        result.user_id = best_user_id;
        result.name = users_[best_user_id].name;
        result.confidence = max_similarity;
        result.is_verified = true;
        
        stats_.successful_recognitions++;
        LOG_INFO("Recognized: %s (%.2f)", result.name.c_str(), max_similarity);
    } else {
        stats_.failed_recognitions++;
        LOG_INFO("Recognition failed (max similarity: %.2f)", max_similarity);
    }
    
    stats_.total_recognitions++;
    stats_.avg_confidence = (stats_.avg_confidence * (stats_.total_recognitions - 1) + max_similarity) 
                           / stats_.total_recognitions;
    
    // 触发回调
    if (on_recognition_) {
        on_recognition_(recognition_user_data_, result);
    }
    
    return result;
}

bool SpeakerRecognition::verify(const std::string& user_id,
                                const int16_t* audio_data,
                                int samples) {
    if (users_.find(user_id) == users_.end()) {
        return false;
    }
    
    // 提取 MFCC
    std::vector<std::vector<float> > mfcc_features;
    extractMFCC(audio_data, samples, mfcc_features);
    
    // 计算声纹
    std::vector<float> voiceprint = computeVoiceprint(mfcc_features);
    
    // 计算相似度
    float similarity = cosineSimilarity(voiceprint, users_[user_id].voiceprint);
    
    return similarity >= users_[user_id].confidence_threshold;
}

int SpeakerRecognition::extractMFCC(const int16_t* audio_data, int samples,
                                    std::vector<std::vector<float> >& mfcc_features) {
    int frame_length = (config_.sample_rate * config_.frame_length_ms) / 1000;
    int frame_shift = (config_.sample_rate * config_.frame_shift_ms) / 1000;
    int num_frames = (samples - frame_length) / frame_shift + 1;
    
    if (num_frames <= 0) {
        return 0;
    }
    
    mfcc_features.clear();
    mfcc_features.reserve(num_frames);
    
    float* frame_buffer = new float[frame_length];
    float* magnitude = new float[frame_length];
    float* mel_energies = new float[config_.mfcc_dim];
    
    for (int i = 0; i < num_frames; i++) {
        int start = i * frame_shift;
        
        // 预加重
        preEmphasis(&audio_data[start], frame_length, frame_buffer);
        
        // 加窗
        applyHammingWindow(frame_buffer, frame_length);
        
        // FFT
        computeFFT(frame_buffer, frame_length, magnitude);
        
        // 梅尔滤波
        applyMelFilterbank(magnitude, frame_length, mel_energies, config_.mfcc_dim);
        
        // DCT
        std::vector<float> mfcc(config_.mfcc_dim);
        computeDCT(mel_energies, config_.mfcc_dim, &mfcc[0], config_.mfcc_dim);
        
        mfcc_features.push_back(mfcc);
    }
    
    delete[] frame_buffer;
    delete[] magnitude;
    delete[] mel_energies;
    
    return num_frames;
}

std::vector<float> SpeakerRecognition::computeVoiceprint(
    const std::vector<std::vector<float> >& mfcc_features) {
    
    if (mfcc_features.empty()) {
        return std::vector<float>();
    }
    
    int dim = (int)mfcc_features[0].size();
    std::vector<float> voiceprint(dim, 0.0f);
    
    // 计算平均值
    for (size_t i = 0; i < mfcc_features.size(); i++) {
        for (int j = 0; j < dim; j++) {
            voiceprint[j] += mfcc_features[i][j];
        }
    }
    
    for (int j = 0; j < dim; j++) {
        voiceprint[j] /= mfcc_features.size();
    }
    
    return voiceprint;
}

float SpeakerRecognition::cosineSimilarity(const std::vector<float>& a,
                                          const std::vector<float>& b) {
    if (a.size() != b.size() || a.empty()) {
        return 0.0f;
    }
    
    float dot_product = 0.0f;
    float norm_a = 0.0f;
    float norm_b = 0.0f;
    
    for (size_t i = 0; i < a.size(); i++) {
        dot_product += a[i] * b[i];
        norm_a += a[i] * a[i];
        norm_b += b[i] * b[i];
    }
    
    if (norm_a == 0.0f || norm_b == 0.0f) {
        return 0.0f;
    }
    
    return dot_product / (sqrtf(norm_a) * sqrtf(norm_b));
}

void SpeakerRecognition::preEmphasis(const int16_t* input, int length,
                                    float* output, float alpha) {
    output[0] = (float)input[0];
    for (int i = 1; i < length; i++) {
        output[i] = (float)input[i] - alpha * (float)input[i - 1];
    }
}

void SpeakerRecognition::applyHammingWindow(float* frame, int length) {
    for (int i = 0; i < length; i++) {
        float window = 0.54f - 0.46f * cosf(2.0f * M_PI * i / (length - 1));
        frame[i] *= window;
    }
}

void SpeakerRecognition::computeFFT(const float* input, int length, float* magnitude) {
    // 简化版 FFT: 直接计算功率谱 (仅用于演示)
    // 实际应用中应使用优化的 FFT 库 (如 FFTW, ESP-DSP)
    
    for (int k = 0; k < length / 2; k++) {
        float real = 0.0f;
        float imag = 0.0f;
        
        for (int n = 0; n < length; n++) {
            float angle = 2.0f * M_PI * k * n / length;
            real += input[n] * cosf(angle);
            imag += input[n] * sinf(angle);
        }
        
        magnitude[k] = sqrtf(real * real + imag * imag);
    }
}

void SpeakerRecognition::applyMelFilterbank(const float* magnitude, int fft_size,
                                           float* mel_energies, int num_filters) {
    // 简化的梅尔滤波器组
    // 实际应用中需要更精确的梅尔频率映射
    
    int bins_per_filter = fft_size / (2 * num_filters);
    
    for (int i = 0; i < num_filters; i++) {
        mel_energies[i] = 0.0f;
        int start = i * bins_per_filter;
        int end = start + bins_per_filter;
        
        for (int j = start; j < end && j < fft_size / 2; j++) {
            mel_energies[i] += magnitude[j];
        }
        
        // 取对数
        if (mel_energies[i] > 0) {
            mel_energies[i] = logf(mel_energies[i]);
        }
    }
}

void SpeakerRecognition::computeDCT(const float* mel_energies, int num_filters,
                                   float* mfcc, int num_coeffs) {
    // DCT-II
    for (int k = 0; k < num_coeffs; k++) {
        mfcc[k] = 0.0f;
        for (int n = 0; n < num_filters; n++) {
            mfcc[k] += mel_energies[n] * cosf(M_PI * k * (n + 0.5f) / num_filters);
        }
    }
}

bool SpeakerRecognition::saveUsers(const std::string& filepath) {
    // TODO: 实现用户数据序列化
    LOG_INFO("Saving users to: %s", filepath.c_str());
    return true;
}

bool SpeakerRecognition::loadUsers(const std::string& filepath) {
    // TODO: 实现用户数据反序列化
    LOG_INFO("Loading users from: %s", filepath.c_str());
    return true;
}
