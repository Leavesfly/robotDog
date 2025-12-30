/**
 * @file perception_layer.h
 * @brief 感知层 - ReAct架构的Observe模块
 * 
 * 统一封装所有传感器输入,提供多模态感知能力
 */

#ifndef PERCEPTION_LAYER_H
#define PERCEPTION_LAYER_H

#include "../models/observation.h"
#include <memory>

// 前向声明硬件驱动类
class CameraDriver;
class AudioDriver;
class IMUDriver;

/**
 * @brief 感知层管理器
 * 
 * 负责:
 * 1. 收集所有传感器数据
 * 2. 融合多模态信息
 * 3. 管理短期记忆
 * 4. 提供观察数据给推理引擎
 */
class PerceptionLayer {
public:
    PerceptionLayer();
    ~PerceptionLayer();
    
    /**
     * @brief 初始化感知层
     * @return true 成功, false 失败
     */
    bool init();
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 核心功能 =====
    
    /**
     * @brief 获取完整观察(ReAct的Observe步骤)
     * @param include_vision 是否包含视觉数据(耗时操作)
     * @param include_audio 是否包含音频数据
     * @return 多模态观察数据
     */
    Observation observe(bool include_vision = true, 
                       bool include_audio = false);
    
    /**
     * @brief 轻量级观察(仅传感器数据,不含图像/音频)
     * 用于频繁轮询状态
     */
    Observation observeLite();
    
    /**
     * @brief 单独获取视觉数据
     * @param image_data 输出图像数据(JPEG)
     * @return true 成功, false 失败
     */
    bool captureImage(std::vector<uint8_t>& image_data);
    
    /**
     * @brief 单独获取音频数据
     * @param audio_data 输出音频数据(PCM)
     * @param duration_ms 录音时长(毫秒)
     * @return true 成功, false 失败
     */
    bool captureAudio(std::vector<uint8_t>& audio_data, 
                     int duration_ms = 3000);
    
    // ===== 记忆管理 =====
    
    /**
     * @brief 更新短期记忆
     * 在每次Act后调用,记录动作和结果
     */
    void updateMemory(const std::string& action,
                     const std::string& result,
                     bool success);
    
    /**
     * @brief 清空记忆
     */
    void clearMemory();
    
    /**
     * @brief 获取记忆摘要
     */
    std::string getMemorySummary() const;
    
    // ===== 任务上下文 =====
    
    /**
     * @brief 设置任务上下文
     * 用于在观察数据中包含任务信息
     */
    void setTaskContext(const std::string& task, 
                       const std::string& goal);
    
    /**
     * @brief 更新任务进度
     */
    void updateTaskProgress(int current_step, int max_steps);
    
    // ===== 状态查询 =====
    
    /**
     * @brief 获取电池电量
     */
    float getBatteryLevel() const;
    
    /**
     * @brief 检查是否检测到障碍物
     */
    bool isObstacleDetected() const;
    
    /**
     * @brief 检查是否跌倒
     */
    bool isFallen() const;
    
    /**
     * @brief 检查姿态是否稳定
     */
    bool isPostureStable() const;
    
    /**
     * @brief 获取WiFi连接状态
     */
    bool isWiFiConnected() const;
    
    // ===== 传感器健康检查 =====
    
    /**
     * @brief 传感器状态
     */
    struct SensorStatus {
        bool camera_ok;         // 摄像头正常
        bool microphone_ok;     // 麦克风正常
        bool imu_ok;            // IMU正常
        bool battery_ok;        // 电源正常
        bool network_ok;        // 网络正常
    };
    
    /**
     * @brief 检查传感器健康状态
     */
    SensorStatus checkSensorHealth();
    
    /**
     * @brief 获取传感器健康摘要
     */
    std::string getSensorHealthSummary() const;
    
private:
    // ===== 硬件驱动实例 =====
    std::unique_ptr<CameraDriver> camera_;
    std::unique_ptr<AudioDriver> audio_;
    std::unique_ptr<IMUDriver> imu_;
    
    // ===== 状态 =====
    bool is_initialized_;
    
    // ===== 缓存数据 =====
    Observation cached_observation_;        // 上次观察缓存
    uint32_t last_observe_time_ms_;         // 上次观察时间
    
    // ===== 短期记忆 =====
    std::string last_action_;
    std::string last_action_result_;
    bool last_action_success_;
    uint32_t total_action_count_;
    
    // ===== 任务上下文 =====
    std::string current_task_;
    std::string current_goal_;
    int current_step_;
    int max_steps_;
    
    // ===== 内部辅助函数 =====
    
    /**
     * @brief 收集视觉数据
     */
    void collectVisionData(VisionObservation& vision);
    
    /**
     * @brief 收集音频数据
     */
    void collectAudioData(AudioObservation& audio);
    
    /**
     * @brief 收集本体感知数据
     */
    void collectProprioceptionData(ProprioceptionObservation& proprio);
    
    /**
     * @brief 收集环境感知数据
     */
    void collectEnvironmentData(EnvironmentObservation& env);
    
    /**
     * @brief 收集记忆数据
     */
    void collectMemoryData(MemoryObservation& memory);
    
    /**
     * @brief 收集任务上下文
     */
    void collectTaskContext(TaskContext& context);
};

#endif // PERCEPTION_LAYER_H
