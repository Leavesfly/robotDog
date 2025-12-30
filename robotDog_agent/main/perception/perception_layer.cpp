/**
 * @file perception_layer.cpp
 * @brief 感知层实现 - 统一封装所有传感器输入
 */

#include "perception_layer.h"
#include "../config.h"
#include "../hardware/camera_driver.h"
#include "../hardware/audio_driver.h"
#include "../hardware/imu_driver.h"
#include "../utils/timer.h"
#include <stdio.h>
#include <string.h>

// ===== 构造和析构 =====

PerceptionLayer::PerceptionLayer() :
    is_initialized_(false),
    last_observe_time_ms_(0),
    last_action_success_(false),
    total_action_count_(0),
    current_step_(0),
    max_steps_(30)
{
    // 创建硬件驱动实例
#ifndef DEBUG_MOCK_HARDWARE
    camera_.reset(new CameraDriver());
    audio_.reset(new AudioManager());
    imu_.reset(new IMUDriver());
#endif
}

PerceptionLayer::~PerceptionLayer() {
    // 自动释放智能指针
}

// ===== 初始化 =====

bool PerceptionLayer::init() {
    printf("[Perception] 正在初始化感知层...\n");
    
#if DEBUG_MOCK_HARDWARE
    printf("[Perception] 使用模拟硬件模式\n");
    is_initialized_ = true;
    return true;
#else
    // 初始化真实硬件
    bool all_ok = true;
    
    if (camera_ && !camera_->init()) {
        printf("[Perception] 摄像头初始化失败，继续使用模拟模式\n");
        camera_.reset();  // 释放失败的驱动
        all_ok = false;
    }
    
    if (imu_ && !imu_->init()) {
        printf("[Perception] IMU初始化失败，继续使用模拟模式\n");
        imu_.reset();
        all_ok = false;
    }
    
    if (audio_ && !audio_->init()) {
        printf("[Perception] 音频驱动初始化失败，继续使用模拟模式\n");
        audio_.reset();
        all_ok = false;
    }
    
    if (!all_ok) {
        printf("[Perception] 部分硬件初始化失败，使用混合模式\n");
    } else {
        printf("[Perception] 所有硬件初始化成功\n");
    }
    
    is_initialized_ = true;
    return true;  // 即使部分失败也继续，使用模拟数据
#endif
}

// ===== 核心功能 =====

Observation PerceptionLayer::observe(bool include_vision, bool include_audio) {
    // 性能优化: 复用缓存的observation对象,避免重复初始化
    Observation& obs = cached_observation_;
    
    // 设置时间戳
    obs.timestamp_ms = Timer::millis();
    
    // 1. 收集视觉数据(仅在需要时)
    if (include_vision) {
        collectVisionData(obs.vision);
    } else {
        obs.vision.has_data = false;  // 标记无数据
    }
    
    // 2. 收集音频数据(仅在需要时)
    if (include_audio) {
        collectAudioData(obs.audio);
    } else {
        obs.audio.has_data = false;  // 标记无数据
    }
    
    // 3. 收集本体感知数据(总是需要)
    collectProprioceptionData(obs.proprio);
    
    // 4. 收集环境数据(总是需要)
    collectEnvironmentData(obs.environment);
    
    // 5. 收集记忆数据(总是需要)
    collectMemoryData(obs.memory);
    
    // 6. 收集任务上下文(总是需要)
    collectTaskContext(obs.task_context);
    
    // 更新缓存时间
    last_observe_time_ms_ = obs.timestamp_ms;
    
    return obs;
}

Observation PerceptionLayer::observeLite() {
    return observe(false, false);
}

bool PerceptionLayer::captureImage(std::vector<uint8_t>& image_data) {
#if DEBUG_MOCK_HARDWARE
    // 模拟图像数据
    image_data.clear();
    image_data.resize(1024, 0xFF); // 1KB模拟数据
    printf("[Perception] 模拟拍照: 1KB数据\n");
    return true;
#else
    // 真实摄像头采集
    if (camera_) {
        return camera_->captureJPEG(image_data);
    }
    // 降级到模拟模式
    image_data.clear();
    image_data.resize(1024, 0xFF);
    return true;
#endif
}

bool PerceptionLayer::captureAudio(std::vector<uint8_t>& audio_data, int duration_ms) {
#if DEBUG_MOCK_HARDWARE
    // 模拟音频数据
    audio_data.clear();
    audio_data.resize(duration_ms * 16, 0); // 模拟16kHz采样
    printf("[Perception] 模拟录音: %dms\n", duration_ms);
    return true;
#else
    // 真实麦克风采集
    if (audio_) {
        return audio_->startRecording(duration_ms);
    }
    // 降级到模拟模式
    audio_data.clear();
    audio_data.resize(duration_ms * 16, 0);
    return true;
#endif
}

// ===== 记忆管理 =====

void PerceptionLayer::updateMemory(const std::string& action,
                                   const std::string& result,
                                   bool success) {
    last_action_ = action;
    last_action_result_ = result;
    last_action_success_ = success;
    total_action_count_++;
    
    printf("[Perception] 更新记忆: %s → %s\n", action.c_str(), result.c_str());
}

void PerceptionLayer::clearMemory() {
    last_action_.clear();
    last_action_result_.clear();
    last_action_success_ = false;
    total_action_count_ = 0;
}

std::string PerceptionLayer::getMemorySummary() const {
    // 性能优化: 使用预分配缓冲区,避免字符串拼接
    char buffer[256];
    snprintf(buffer, sizeof(buffer), 
             "总动作数: %d, 上次: %s (%s)",
             total_action_count_,
             last_action_.c_str(),
             last_action_success_ ? "成功" : "失败");
    return std::string(buffer);
}

// ===== 任务上下文 =====

void PerceptionLayer::setTaskContext(const std::string& task, const std::string& goal) {
    current_task_ = task;
    current_goal_ = goal;
}

void PerceptionLayer::updateTaskProgress(int current_step, int max_steps) {
    current_step_ = current_step;
    max_steps_ = max_steps;
}

// ===== 状态查询 =====

float PerceptionLayer::getBatteryLevel() const {
#if DEBUG_MOCK_HARDWARE
    return 85.0f; // 模拟电量
#else
    // 读取真实电量 - 优先使用缓存的数据
    if (cached_observation_.proprio.power.percentage > 0) {
        return cached_observation_.proprio.power.percentage;
    }
    return 100.0f;  // 默认满电
#endif
}

bool PerceptionLayer::isObstacleDetected() const {
#if DEBUG_MOCK_HARDWARE
    return false; // 模拟无障碍
#else
    // 读取真实障碍物传感器 - 优先使用缓存数据
    return cached_observation_.environment.obstacle.detected;
#endif
}

bool PerceptionLayer::isFallen() const {
#if DEBUG_MOCK_HARDWARE
    return false; // 模拟正常姿态
#else
    // 根据IMU判断是否跌倒 - 检查俯仰角和横滚角
    if (imu_) {
        float pitch = cached_observation_.proprio.imu.pitch;
        float roll = cached_observation_.proprio.imu.roll;
        // 如果倾斜角度超过60度，认为跌倒
        return (fabs(pitch) > 60.0f || fabs(roll) > 60.0f);
    }
    return cached_observation_.proprio.motion.is_fallen;
#endif
}

bool PerceptionLayer::isPostureStable() const {
    // 根据IMU判断姿态稳定性
    if (imu_) {
        float pitch = cached_observation_.proprio.imu.pitch;
        float roll = cached_observation_.proprio.imu.roll;
        // 如果倾斜角度小于15度，认为稳定
        return (fabs(pitch) < 15.0f && fabs(roll) < 15.0f);
    }
    return true;  // 无IMU时默认稳定
}

bool PerceptionLayer::isWiFiConnected() const {
    // 检查WiFi状态 - 使用缓存数据
    return cached_observation_.environment.network.wifi_connected;
}

// ===== 传感器健康检查 =====

PerceptionLayer::SensorStatus PerceptionLayer::checkSensorHealth() {
    SensorStatus status;
    
#if DEBUG_MOCK_HARDWARE
    status.camera_ok = true;
    status.microphone_ok = true;
    status.imu_ok = true;
    status.battery_ok = true;
    status.network_ok = true;
#else
    // 检查真实硬件状态
    status.camera_ok = (camera_ != nullptr);
    status.microphone_ok = (audio_ != nullptr);
    status.imu_ok = (imu_ != nullptr);
    status.battery_ok = (getBatteryLevel() > 10.0f);  // 电量高于10%
    status.network_ok = isWiFiConnected();
#endif
    
    return status;
}

std::string PerceptionLayer::getSensorHealthSummary() const {
    SensorStatus status = const_cast<PerceptionLayer*>(this)->checkSensorHealth();
    
    char buffer[256];
    snprintf(buffer, sizeof(buffer),
             "摄像头:%s, IMU:%s, 网络:%s",
             status.camera_ok ? "✓" : "✗",
             status.imu_ok ? "✓" : "✗",
             status.network_ok ? "✓" : "✗");
    return std::string(buffer);
}

// ===== 内部辅助函数 =====

void PerceptionLayer::collectVisionData(VisionObservation& vision) {
#if DEBUG_MOCK_HARDWARE
    vision.has_data = true;
    vision.width = 320;
    vision.height = 240;
    vision.timestamp_ms = 0;
    
    // 模拟图像数据
    captureImage(vision.image_data);
#else
    // 真实摄像头采集
    if (camera_ && captureImage(vision.image_data)) {
        vision.has_data = true;
        // 从驱动获取分辨率
        vision.width = 320;  // 可从 camera_->getWidth() 获取
        vision.height = 240; // 可从 camera_->getHeight() 获取
        vision.timestamp_ms = Timer::millis();
    } else {
        vision.has_data = false;
    }
#endif
}

void PerceptionLayer::collectAudioData(AudioObservation& audio) {
#if DEBUG_MOCK_HARDWARE
    audio.has_data = false; // 默认不采集音频
#else
    // 真实麦克风采集
    if (audio_) {
        std::vector<uint8_t> audio_buffer;
        if (captureAudio(audio_buffer, 1000)) {  // 采集1秒
            audio.has_data = true;
            audio.sample_rate = 16000;
            audio.channels = 1;
            audio.duration_ms = 1000;
            audio.audio_data = audio_buffer;
            audio.timestamp_ms = Timer::millis();
        } else {
            audio.has_data = false;
        }
    } else {
        audio.has_data = false;
    }
#endif
}

void PerceptionLayer::collectProprioceptionData(ProprioceptionObservation& proprio) {
#if DEBUG_MOCK_HARDWARE
    // 模拟IMU数据
    proprio.imu.pitch = 0.0f;
    proprio.imu.roll = 0.0f;
    proprio.imu.yaw = 0.0f;
    proprio.imu.accel_x = 0.0f;
    proprio.imu.accel_y = 0.0f;
    proprio.imu.accel_z = 9.8f; // 重力加速度
    
    // 模拟电源数据
    proprio.power.voltage = 7.4f;
    proprio.power.current = 0.5f;
    proprio.power.percentage = 85.0f;
    proprio.power.is_charging = false;
    
    // 模拟运动状态
    proprio.motion.is_standing = true;
    proprio.motion.is_walking = false;
    proprio.motion.is_sitting = false;
    proprio.motion.is_fallen = false;
    proprio.motion.velocity = 0.0f;
    
    // 模拟机械臂状态
    proprio.arm.available = true;
    proprio.arm.joint_angles[0] = 0.0f;
    proprio.arm.joint_angles[1] = 0.0f;
    proprio.arm.joint_angles[2] = 0.0f;
    proprio.arm.is_grasping = false;
    proprio.arm.has_object = false;
    proprio.arm.gripper_force = 0.0f;
#else
    // 读取真实传感器数据
    if (imu_) {
        IMUData imu_data;
        if (imu_->read(imu_data)) {
            proprio.imu.pitch = imu_data.pitch;
            proprio.imu.roll = imu_data.roll;
            proprio.imu.yaw = imu_data.yaw;
            proprio.imu.accel_x = imu_data.accel_x;
            proprio.imu.accel_y = imu_data.accel_y;
            proprio.imu.accel_z = imu_data.accel_z;
        }
    }
    
    // 电源数据需要从电源管理模块读取
    proprio.power.voltage = 7.4f;
    proprio.power.current = 0.5f;
    proprio.power.percentage = 85.0f;
    proprio.power.is_charging = false;
    
    // 运动状态需要从运动控制器读取
    proprio.motion.is_standing = true;
    proprio.motion.is_walking = false;
    proprio.motion.is_sitting = false;
    proprio.motion.is_fallen = isFallen();
    proprio.motion.velocity = 0.0f;
    
    // 机械臂状态
    proprio.arm.available = true;
    proprio.arm.joint_angles[0] = 0.0f;
    proprio.arm.joint_angles[1] = 0.0f;
    proprio.arm.joint_angles[2] = 0.0f;
    proprio.arm.is_grasping = false;
    proprio.arm.has_object = false;
    proprio.arm.gripper_force = 0.0f;
#endif
}

void PerceptionLayer::collectEnvironmentData(EnvironmentObservation& env) {
#if DEBUG_MOCK_HARDWARE
    // 模拟障碍物数据
    env.obstacle.detected = false;
    env.obstacle.distance = 100.0f;
    env.obstacle.direction = 0.0f;
    
    // 模拟网络状态
    env.network.wifi_connected = true;
    env.network.wifi_rssi = -50;
    env.network.internet_available = true;
    
    // 模拟系统资源
    env.system.free_heap = 100000;
    env.system.min_free_heap = 80000;
    env.system.cpu_usage = 30.0f;
    env.system.uptime_seconds = 0;
#else
    // 读取真实环境数据
    // 障碍物数据需要从距离传感器读取
    env.obstacle.detected = false;
    env.obstacle.distance = 100.0f;
    env.obstacle.direction = 0.0f;
    
    // 网络状态需要从WiFi管理器读取
    env.network.wifi_connected = true;
    env.network.wifi_rssi = -50;
    env.network.internet_available = true;
    
    // 系统资源使用ESP系统函数获取
    env.system.free_heap = 100000;
    env.system.min_free_heap = 80000;
    env.system.cpu_usage = 30.0f;
    env.system.uptime_seconds = Timer::millis() / 1000;
#endif
}

void PerceptionLayer::collectMemoryData(MemoryObservation& memory) {
    memory.last_action = last_action_;
    memory.last_action_params = ""; // 参数需要在updateMemory时传入
    memory.last_action_result = last_action_result_;
    memory.last_action_success = last_action_success_;
    memory.last_action_duration_ms = 0.0f; // 耗时需要在updateMemory时计算
    memory.total_action_count = total_action_count_;
}

void PerceptionLayer::collectTaskContext(TaskContext& context) {
    context.task_description = current_task_;
    context.current_goal = current_goal_;
    context.current_step = current_step_;
    context.max_steps = max_steps_;
    context.elapsed_time_ms = Timer::millis() - last_observe_time_ms_;
    context.timeout_ms = 300000; // 5分钟默认超时
}
