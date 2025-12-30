/**
 * @file observation.h
 * @brief 观察数据结构 - ReAct架构的Observe步骤输出
 * 
 * 定义了智能体从环境中获取的多模态观察数据
 */

#ifndef OBSERVATION_H
#define OBSERVATION_H

#include <vector>
#include <string>
#include <cstdint>

/**
 * @brief 视觉观察数据
 */
struct VisionObservation {
    bool has_data;                          // 是否包含视觉数据
    std::vector<uint8_t> image_data;        // JPEG编码的图像
    uint32_t width;                         // 图像宽度
    uint32_t height;                        // 图像高度
    uint32_t timestamp_ms;                  // 采集时间戳
    
    VisionObservation() : has_data(false), width(0), height(0), timestamp_ms(0) {}
};

/**
 * @brief 听觉观察数据
 */
struct AudioObservation {
    bool has_data;                          // 是否包含音频数据
    std::vector<uint8_t> audio_data;        // PCM音频数据
    uint32_t sample_rate;                   // 采样率(Hz)
    uint32_t duration_ms;                   // 持续时间(毫秒)
    std::string transcription;              // ASR转写结果(可选)
    
    AudioObservation() : has_data(false), sample_rate(16000), duration_ms(0) {}
};

/**
 * @brief 本体感知数据 (Proprioception)
 * 机器人对自身状态的感知
 */
struct ProprioceptionObservation {
    // IMU数据
    struct IMU {
        float pitch;        // 俯仰角(度) [-90, 90]
        float roll;         // 横滚角(度) [-180, 180]
        float yaw;          // 偏航角(度) [0, 360]
        float accel_x;      // X轴加速度(m/s²)
        float accel_y;      // Y轴加速度(m/s²)
        float accel_z;      // Z轴加速度(m/s²)
        
        IMU() : pitch(0), roll(0), yaw(0), accel_x(0), accel_y(0), accel_z(0) {}
    } imu;
    
    // 电源状态
    struct Power {
        float voltage;      // 电池电压(V)
        float current;      // 当前电流(A)
        float percentage;   // 电量百分比 [0, 100]
        bool is_charging;   // 是否正在充电
        
        Power() : voltage(0), current(0), percentage(0), is_charging(false) {}
    } power;
    
    // 运动状态
    struct Motion {
        bool is_standing;   // 是否站立
        bool is_walking;    // 是否行走
        bool is_sitting;    // 是否坐下
        bool is_fallen;     // 是否跌倒
        float velocity;     // 估计速度(m/s)
        
        Motion() : is_standing(false), is_walking(false), 
                  is_sitting(false), is_fallen(false), velocity(0) {}
    } motion;
    
    // 机械臂状态(可选)
    struct Arm {
        bool available;             // 是否可用
        float joint_angles[3];      // 关节角度[肩/肘/腕](度)
        bool is_grasping;          // 是否正在抓取
        bool has_object;           // 是否抓到物体
        float gripper_force;       // 夹持力(N)
        
        Arm() : available(false), is_grasping(false), 
               has_object(false), gripper_force(0) {
            joint_angles[0] = joint_angles[1] = joint_angles[2] = 0;
        }
    } arm;
};

/**
 * @brief 环境感知数据
 * 对外部环境的感知
 */
struct EnvironmentObservation {
    // 障碍物检测
    struct Obstacle {
        bool detected;              // 是否检测到障碍物
        float distance;             // 最近障碍物距离(cm)
        float direction;            // 障碍物方向(度) [0, 360]
        
        Obstacle() : detected(false), distance(0), direction(0) {}
    } obstacle;
    
    // 网络状态
    struct Network {
        bool wifi_connected;        // WiFi连接状态
        int wifi_rssi;              // WiFi信号强度(dBm)
        bool internet_available;    // 互联网可用性
        
        Network() : wifi_connected(false), wifi_rssi(-100), 
                   internet_available(false) {}
    } network;
    
    // 系统资源
    struct System {
        uint32_t free_heap;         // 可用堆内存(bytes)
        uint32_t min_free_heap;     // 最小可用堆(bytes)
        float cpu_usage;            // CPU使用率 [0, 100]
        uint32_t uptime_seconds;    // 运行时间(秒)
        
        System() : free_heap(0), min_free_heap(0), 
                  cpu_usage(0), uptime_seconds(0) {}
    } system;
};

/**
 * @brief 短期记忆
 * 记录最近的行动和结果
 */
struct MemoryObservation {
    std::string last_action;            // 上次执行的动作
    std::string last_action_params;     // 上次动作的参数
    std::string last_action_result;     // 上次动作的结果描述
    bool last_action_success;           // 上次动作是否成功
    float last_action_duration_ms;      // 上次动作执行时长(毫秒)
    uint32_t total_action_count;        // 总动作执行次数
    
    MemoryObservation() : last_action_success(false), 
                         last_action_duration_ms(0), 
                         total_action_count(0) {}
};

/**
 * @brief 任务上下文
 * 当前正在执行的任务信息
 */
struct TaskContext {
    std::string task_description;       // 任务描述
    std::string current_goal;           // 当前子目标
    int current_step;                   // 当前步数
    int max_steps;                      // 最大允许步数
    uint32_t elapsed_time_ms;           // 已用时间(毫秒)
    uint32_t timeout_ms;                // 超时时间(毫秒)
    
    TaskContext() : current_step(0), max_steps(30), 
                   elapsed_time_ms(0), timeout_ms(300000) {}
};

/**
 * @brief 完整的观察数据
 * 包含所有模态的感知信息
 */
struct Observation {
    // 多模态感知
    VisionObservation vision;                   // 视觉
    AudioObservation audio;                     // 听觉
    ProprioceptionObservation proprio;          // 本体感知
    EnvironmentObservation environment;         // 环境感知
    
    // 记忆与上下文
    MemoryObservation memory;                   // 短期记忆
    TaskContext task_context;                   // 任务上下文
    
    // 时间戳
    uint32_t timestamp_ms;                      // 观察时间戳
    
    Observation() : timestamp_ms(0) {}
    
    /**
     * @brief 序列化为JSON字符串
     * @return JSON格式的观察数据
     */
    std::string toJSON() const;
    
    /**
     * @brief 生成人类可读的摘要
     * @return 观察摘要字符串
     */
    std::string toSummary() const;
    
    /**
     * @brief 检查观察数据是否有效
     * @return true 有效, false 无效
     */
    bool isValid() const;
};

#endif // OBSERVATION_H
