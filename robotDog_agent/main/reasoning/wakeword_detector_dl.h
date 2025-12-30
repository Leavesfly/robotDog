/**
 * @file wakeword_detector_dl.h
 * @brief 深度学习唤醒词检测器 - TensorFlow Lite Micro版本
 * 
 * 需要集成TFLite Micro组件才能使用
 * 编译选项：在sdkconfig中启用 CONFIG_TFLITE_MICRO_ENABLE
 */

#ifndef WAKEWORD_DETECTOR_DL_H
#define WAKEWORD_DETECTOR_DL_H

#include "wakeword_detector.h"

// 模型参数
static const int WAKEWORD_SAMPLE_RATE = 16000;
static const int WAKEWORD_FRAME_SIZE = 480;      // 30ms @ 16kHz
static const int WAKEWORD_NUM_MFCC = 13;         // MFCC特征数
static const int WAKEWORD_NUM_FRAMES = 50;       // 时间窗口：50帧 = 1.5秒
static const float WAKEWORD_DETECTION_THRESHOLD = 0.7f;

/**
 * @brief MFCC特征提取器
 */
class MFCCExtractor {
public:
    MFCCExtractor(int sample_rate, int frame_size, int num_mfcc);
    ~MFCCExtractor();
    
    /**
     * @brief 提取MFCC特征
     * @param audio 音频数据 (int16_t)
     * @param length 音频长度
     * @param features 输出特征 (num_mfcc维)
     */
    void extract(const int16_t* audio, int length, float* features);
    
private:
    int sample_rate_;
    int frame_size_;
    int num_mfcc_;
    int num_filters_;
    
    float* mel_filterbank_;
    float* dct_matrix_;
    float* window_;
    
    void initMelFilterbank();
    void initDCT();
    void initWindow();
    void applyWindow(const int16_t* input, float* output);
    void fft(float* real, float* imag, int n);
    void applyMelFilterbank(const float* spectrum, float* mel);
    void applyDCT(const float* mel, float* mfcc);
};

/**
 * @brief 深度学习唤醒词检测器
 * 使用TensorFlow Lite Micro进行推理
 */
class WakewordDetectorDL {
public:
    WakewordDetectorDL();
    ~WakewordDetectorDL();
    
    /**
     * @brief 初始化模型
     */
    bool init();
    
    /**
     * @brief 处理音频帧
     * @param audio 音频数据
     * @param length 长度
     * @return 检测结果
     */
    WakewordResult processAudio(const int16_t* audio, int length);
    
    /**
     * @brief 获取置信度
     */
    float getConfidence() const;
    
    /**
     * @brief 重置状态
     */
    void reset();
    
private:
    // TFLite Micro组件（需要单独集成）
    // const tflite::Model* model_;
    // tflite::MicroInterpreter* interpreter_;
    // tflite::MicroMutableOpResolver<10>* resolver_;
    
    void* model_;          // 占位符
    void* interpreter_;    // 占位符
    void* resolver_;       // 占位符
    
    uint8_t* tensor_arena_;
    static const int TENSOR_ARENA_SIZE = 70 * 1024;  // 70KB
    
    // MFCC提取器
    MFCCExtractor* mfcc_extractor_;
    
    // 特征缓冲区（滑动窗口）
    float feature_buffer_[WAKEWORD_NUM_FRAMES][WAKEWORD_NUM_MFCC];
    int buffer_index_;
    
    // 检测结果
    WakewordResult last_result_;
    
    // 加载模型
    bool loadModel();
    
    // 运行推理
    WakewordResult runInference(const float* features);
};

#endif // WAKEWORD_DETECTOR_DL_H
