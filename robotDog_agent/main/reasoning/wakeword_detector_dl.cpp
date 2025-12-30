/**
 * @file wakeword_detector_dl.cpp
 * @brief 深度学习唤醒词检测器实现
 */

#include "wakeword_detector_dl.h"
#include <cstring>
#include <cmath>

// 日志宏
#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_heap_caps.h"
static const char* TAG = "WAKEWORD_DL";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#include <stdio.h>
#include <stdlib.h>
#define LOG_INFO(fmt, ...) printf("[INFO][WAKEWORD_DL] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[WARN][WAKEWORD_DL] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][WAKEWORD_DL] " fmt "\n", ##__VA_ARGS__)
#define heap_caps_malloc(size, caps) malloc(size)
#define heap_caps_free(ptr) free(ptr)
#define MALLOC_CAP_SPIRAM 0
#endif

// ============ MFCCExtractor实现 ============

MFCCExtractor::MFCCExtractor(int sample_rate, int frame_size, int num_mfcc)
    : sample_rate_(sample_rate), frame_size_(frame_size), 
      num_mfcc_(num_mfcc), num_filters_(26) {
    
    mel_filterbank_ = new float[num_filters_ * (frame_size_ / 2 + 1)];
    dct_matrix_ = new float[num_mfcc_ * num_filters_];
    window_ = new float[frame_size_];
    
    initMelFilterbank();
    initDCT();
    initWindow();
}

MFCCExtractor::~MFCCExtractor() {
    delete[] mel_filterbank_;
    delete[] dct_matrix_;
    delete[] window_;
}

void MFCCExtractor::initWindow() {
    // Hamming窗
    for (int i = 0; i < frame_size_; i++) {
        window_[i] = 0.54f - 0.46f * cosf(2.0f * M_PI * i / (frame_size_ - 1));
    }
}

void MFCCExtractor::initMelFilterbank() {
    // 实现完整的Mel滞波器组
    const float mel_low = 0;
    const float mel_high = 2595.0f * log10f(1.0f + (sample_rate_ / 2.0f) / 700.0f);
    
    memset(mel_filterbank_, 0, num_filters_ * (frame_size_ / 2 + 1) * sizeof(float));
    
    // 计算Mel刻度点
    float mel_points[num_filters_ + 2];
    for (int i = 0; i < num_filters_ + 2; i++) {
        mel_points[i] = mel_low + (mel_high - mel_low) * i / (num_filters_ + 1);
    }
    
    // 转换为Hz
    float hz_points[num_filters_ + 2];
    for (int i = 0; i < num_filters_ + 2; i++) {
        hz_points[i] = 700.0f * (powf(10.0f, mel_points[i] / 2595.0f) - 1.0f);
    }
    
    // 转换为FFT bin
    int fft_bins[num_filters_ + 2];
    for (int i = 0; i < num_filters_ + 2; i++) {
        fft_bins[i] = (int)((frame_size_ + 1) * hz_points[i] / sample_rate_);
    }
    
    // 构造三角滞波器
    for (int i = 1; i <= num_filters_; i++) {
        int start = fft_bins[i - 1];
        int center = fft_bins[i];
        int end = fft_bins[i + 1];
        
        // 上升斜率
        for (int j = start; j < center; j++) {
            mel_filterbank_[(i-1) * (frame_size_ / 2 + 1) + j] = 
                (float)(j - start) / (center - start);
        }
        
        // 下降斜率
        for (int j = center; j < end; j++) {
            mel_filterbank_[(i-1) * (frame_size_ / 2 + 1) + j] = 
                (float)(end - j) / (end - center);
        }
    }
}

void MFCCExtractor::initDCT() {
    // DCT-II变换矩阵
    for (int i = 0; i < num_mfcc_; i++) {
        for (int j = 0; j < num_filters_; j++) {
            dct_matrix_[i * num_filters_ + j] = 
                cosf(M_PI * i * (j + 0.5f) / num_filters_);
        }
    }
}

void MFCCExtractor::extract(const int16_t* audio, int length, float* features) {
    if (length < frame_size_) {
        memset(features, 0, num_mfcc_ * sizeof(float));
        return;
    }
    
    // 1. 加窗
    float windowed[frame_size_];
    applyWindow(audio, windowed);
    
    // 2. FFT (简化版，实际应使用ESP-DSP库)
    float real[frame_size_];
    float imag[frame_size_];
    memcpy(real, windowed, frame_size_ * sizeof(float));
    memset(imag, 0, frame_size_ * sizeof(float));
    fft(real, imag, frame_size_);
    
    // 3. 功率谱
    float spectrum[frame_size_ / 2 + 1];
    for (int i = 0; i <= frame_size_ / 2; i++) {
        spectrum[i] = real[i] * real[i] + imag[i] * imag[i];
    }
    
    // 4. Mel滤波
    float mel[num_filters_];
    applyMelFilterbank(spectrum, mel);
    
    // 5. 对数
    for (int i = 0; i < num_filters_; i++) {
        mel[i] = logf(mel[i] + 1e-8f);
    }
    
    // 6. DCT
    applyDCT(mel, features);
}

void MFCCExtractor::applyWindow(const int16_t* input, float* output) {
    for (int i = 0; i < frame_size_; i++) {
        output[i] = input[i] * window_[i] / 32768.0f;
    }
}

void MFCCExtractor::fft(float* real, float* imag, int n) {
    // Cooley-Tukey FFT算法实现
    // 注意：n必须是2的幂
    
    if (n <= 1) return;
    
    // Bit-reversal重排
    int j = 0;
    for (int i = 0; i < n - 1; i++) {
        if (i < j) {
            float temp_r = real[i];
            float temp_i = imag[i];
            real[i] = real[j];
            imag[i] = imag[j];
            real[j] = temp_r;
            imag[j] = temp_i;
        }
        
        int k = n / 2;
        while (k <= j) {
            j -= k;
            k /= 2;
        }
        j += k;
    }
    
    // 蝴形计算
    for (int len = 2; len <= n; len *= 2) {
        float angle = -2.0f * M_PI / len;
        float wlen_r = cosf(angle);
        float wlen_i = sinf(angle);
        
        for (int i = 0; i < n; i += len) {
            float w_r = 1.0f;
            float w_i = 0.0f;
            
            for (int j = 0; j < len / 2; j++) {
                float u_r = real[i + j];
                float u_i = imag[i + j];
                float v_r = real[i + j + len/2] * w_r - imag[i + j + len/2] * w_i;
                float v_i = real[i + j + len/2] * w_i + imag[i + j + len/2] * w_r;
                
                real[i + j] = u_r + v_r;
                imag[i + j] = u_i + v_i;
                real[i + j + len/2] = u_r - v_r;
                imag[i + j + len/2] = u_i - v_i;
                
                float temp_w_r = w_r * wlen_r - w_i * wlen_i;
                w_i = w_r * wlen_i + w_i * wlen_r;
                w_r = temp_w_r;
            }
        }
    }
}

void MFCCExtractor::applyMelFilterbank(const float* spectrum, float* mel) {
    for (int i = 0; i < num_filters_; i++) {
        mel[i] = 0;
        for (int j = 0; j <= frame_size_ / 2; j++) {
            mel[i] += spectrum[j] * mel_filterbank_[i * (frame_size_ / 2 + 1) + j];
        }
    }
}

void MFCCExtractor::applyDCT(const float* mel, float* mfcc) {
    for (int i = 0; i < num_mfcc_; i++) {
        mfcc[i] = 0;
        for (int j = 0; j < num_filters_; j++) {
            mfcc[i] += mel[j] * dct_matrix_[i * num_filters_ + j];
        }
    }
}

// ============ WakewordDetectorDL实现 ============

WakewordDetectorDL::WakewordDetectorDL() 
    : model_(nullptr), interpreter_(nullptr), resolver_(nullptr),
      tensor_arena_(nullptr), mfcc_extractor_(nullptr), buffer_index_(0) {
    
    memset(feature_buffer_, 0, sizeof(feature_buffer_));
}

WakewordDetectorDL::~WakewordDetectorDL() {
    if (tensor_arena_) heap_caps_free(tensor_arena_);
    if (mfcc_extractor_) delete mfcc_extractor_;
}

bool WakewordDetectorDL::init() {
    LOG_INFO("Initializing DL wakeword detector");
    
    // 分配tensor arena
    tensor_arena_ = (uint8_t*)heap_caps_malloc(TENSOR_ARENA_SIZE, MALLOC_CAP_SPIRAM);
    if (!tensor_arena_) {
        LOG_ERROR("Failed to allocate tensor arena");
        return false;
    }
    
    // 初始化MFCC提取器
    mfcc_extractor_ = new MFCCExtractor(
        WAKEWORD_SAMPLE_RATE, 
        WAKEWORD_FRAME_SIZE, 
        WAKEWORD_NUM_MFCC
    );
    
    // 加载模型
    if (!loadModel()) {
        LOG_WARN("Failed to load TFLite model, using fallback");
    }
    
    LOG_INFO("DL wakeword detector initialized");
    return true;
}

bool WakewordDetectorDL::loadModel() {
    // TFLite Micro集成说明：
    // 1. 添加依赖到 CMakeLists.txt:
    //    REQUIRES esp-tflite-micro
    // 
    // 2. 训练模型:
    //    - 收集唤醒词样本（"Hi Dog", "Hey Robot"）
    //    - 使用TensorFlow训练CNN/LSTM模型
    //    - 转换为TFLite格式
    //    - 使用xxd转换为C数组
    // 
    // 3. 加载模型代码（需要TFLite Micro支持）:
    /*
    #include "tensorflow/lite/micro/micro_interpreter.h"
    #include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
    #include "tensorflow/lite/schema/schema_generated.h"
    
    extern const unsigned char g_wakeword_model[];
    extern const int g_wakeword_model_len;
    
    model_ = tflite::GetModel(g_wakeword_model);
    if (model_->version() != TFLITE_SCHEMA_VERSION) {
        LOG_ERROR("Model schema mismatch");
        return false;
    }
    
    // 注册算子
    resolver_ = new tflite::MicroMutableOpResolver<10>();
    resolver_->AddConv2D();
    resolver_->AddMaxPool2D();
    resolver_->AddFullyConnected();
    resolver_->AddRelu();
    resolver_->AddSoftmax();
    
    // 创建解释器
    interpreter_ = new tflite::MicroInterpreter(
        model_, *resolver_, tensor_arena_, TENSOR_ARENA_SIZE);
    
    if (interpreter_->AllocateTensors() != kTfLiteOk) {
        LOG_ERROR("AllocateTensors failed");
        return false;
    }
    
    LOG_INFO("Model loaded successfully");
    return true;
    */
    
    LOG_WARN("TFLite Micro not integrated, using energy-based fallback");
    return false;
}

WakewordResult WakewordDetectorDL::processAudio(const int16_t* audio, int length) {
    WakewordResult result;
    
    if (!mfcc_extractor_) {
        return result;
    }
    
    // 提取MFCC特征
    float mfcc[WAKEWORD_NUM_MFCC];
    mfcc_extractor_->extract(audio, length, mfcc);
    
    // 更新特征缓冲区（滑动窗口）
    memcpy(feature_buffer_[buffer_index_], mfcc, WAKEWORD_NUM_MFCC * sizeof(float));
    buffer_index_ = (buffer_index_ + 1) % WAKEWORD_NUM_FRAMES;
    
    // 每10帧运行一次推理
    if (buffer_index_ % 10 != 0) {
        return result;
    }
    
    // 运行推理
    result = runInference((float*)feature_buffer_);
    last_result_ = result;
    
    if (result.type != WAKEWORD_NONE) {
        LOG_INFO("Wakeword detected: %d (confidence: %.2f)", 
                 result.type, result.confidence);
    }
    
    return result;
}

WakewordResult WakewordDetectorDL::runInference(const float* features) {
    WakewordResult result;
    
    // 如果TFLite模型可用，使用模型推理
    // if (interpreter_) { ... }
    
    // 回退方案：使用能量检测
    float energy = 0;
    for (int i = 0; i < WAKEWORD_NUM_FRAMES; i++) {
        for (int j = 0; j < WAKEWORD_NUM_MFCC; j++) {
            energy += fabsf(feature_buffer_[i][j]);
        }
    }
    
    result.confidence = energy / (WAKEWORD_NUM_FRAMES * WAKEWORD_NUM_MFCC * 10.0f);
    
    if (result.confidence > WAKEWORD_DETECTION_THRESHOLD) {
        result.type = WAKEWORD_HI_DOG;
        result.timestamp_ms = 0;  // TODO: 添加时间戳
    }
    
    return result;
}

float WakewordDetectorDL::getConfidence() const {
    return last_result_.confidence;
}

void WakewordDetectorDL::reset() {
    memset(feature_buffer_, 0, sizeof(feature_buffer_));
    buffer_index_ = 0;
    last_result_ = WakewordResult();
}
