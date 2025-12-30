/**
 * @file servo_driver.h
 * @brief 舵机驱动 - PCA9685 PWM控制器
 * 
 * 提供机器狗的运动控制能力(12个舵机)
 */

#ifndef SERVO_DRIVER_H
#define SERVO_DRIVER_H

#include <cstdint>
#include <vector>

/**
 * @brief 舵机ID定义
 */
enum class ServoID {
    // 左前腿
    LF_SHOULDER = 0,        // 左前肩
    LF_ELBOW = 1,           // 左前肘
    LF_WRIST = 2,           // 左前腕
    
    // 右前腿
    RF_SHOULDER = 3,        // 右前肩
    RF_ELBOW = 4,           // 右前肘
    RF_WRIST = 5,           // 右前腕
    
    // 左后腿
    LB_SHOULDER = 6,        // 左后肩
    LB_ELBOW = 7,           // 左后肘
    LB_WRIST = 8,           // 左后腕
    
    // 右后腿
    RB_SHOULDER = 9,        // 右后肩
    RB_ELBOW = 10,          // 右后肘
    RB_WRIST = 11           // 右后腕
};

/**
 * @brief 舵机角度限制
 */
struct ServoLimits {
    float min_angle;        // 最小角度(度)
    float max_angle;        // 最大角度(度)
    float home_angle;       // 归位角度(度)
    
    ServoLimits() :
        min_angle(0),
        max_angle(180),
        home_angle(90) {}
    
    ServoLimits(float min, float max, float home) :
        min_angle(min),
        max_angle(max),
        home_angle(home) {}
};

/**
 * @brief 舵机校准数据
 */
struct ServoCalibration {
    int pulse_min;          // 最小脉冲宽度(μs)
    int pulse_max;          // 最大脉冲宽度(μs)
    float angle_offset;     // 角度偏移(度)
    bool reverse;           // 是否反向
    
    ServoCalibration() :
        pulse_min(500),
        pulse_max(2500),
        angle_offset(0),
        reverse(false) {}
};

/**
 * @brief 舵机状态
 */
struct ServoState {
    float current_angle;    // 当前角度(度)
    float target_angle;     // 目标角度(度)
    int current_pulse;      // 当前脉冲宽度(μs)
    bool is_moving;         // 是否正在运动
    bool enabled;           // 是否启用
    uint32_t last_update;   // 最后更新时间
    
    ServoState() :
        current_angle(90),
        target_angle(90),
        current_pulse(1500),
        is_moving(false),
        enabled(false),
        last_update(0) {}
};

/**
 * @brief PCA9685配置
 */
struct PCA9685Config {
    uint8_t i2c_address;    // I2C地址 (默认0x40)
    int i2c_sda_pin;        // SDA引脚
    int i2c_scl_pin;        // SCL引脚
    uint32_t i2c_freq_hz;   // I2C频率
    int pwm_freq_hz;        // PWM频率 (50Hz用于舵机)
    
    PCA9685Config() :
        i2c_address(0x40),
        i2c_sda_pin(21),
        i2c_scl_pin(22),
        i2c_freq_hz(400000),
        pwm_freq_hz(50) {}
};

/**
 * @brief 舵机驱动类
 */
class ServoDriver {
public:
    ServoDriver();
    ~ServoDriver();
    
    /**
     * @brief 初始化舵机驱动
     * @param config PCA9685配置
     * @return true 成功, false 失败
     */
    bool init(const PCA9685Config& config = PCA9685Config());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 单个舵机控制 =====
    
    /**
     * @brief 设置舵机角度
     * @param id 舵机ID
     * @param angle 目标角度(度)
     * @param duration_ms 运动时长(0=立即)
     * @return true 成功, false 失败
     */
    bool setAngle(ServoID id, float angle, int duration_ms = 0);
    
    /**
     * @brief 设置舵机脉冲宽度
     * @param id 舵机ID
     * @param pulse_us 脉冲宽度(微秒)
     * @return true 成功, false 失败
     */
    bool setPulse(ServoID id, int pulse_us);
    
    /**
     * @brief 启用舵机
     */
    bool enable(ServoID id);
    
    /**
     * @brief 禁用舵机(断电)
     */
    bool disable(ServoID id);
    
    /**
     * @brief 舵机归位
     */
    bool home(ServoID id);
    
    // ===== 批量控制 =====
    
    /**
     * @brief 批量设置角度
     * @param angles 舵机ID和角度的映射
     * @param duration_ms 运动时长
     */
    bool setAngles(const std::vector<std::pair<ServoID, float> >& angles,
                   int duration_ms = 0);
    
    /**
     * @brief 全部舵机归位
     */
    bool homeAll();
    
    /**
     * @brief 全部舵机启用
     */
    bool enableAll();
    
    /**
     * @brief 全部舵机禁用
     */
    bool disableAll();
    
    /**
     * @brief 紧急停止(所有舵机断电)
     */
    void emergencyStop();
    
    // ===== 校准 =====
    
    /**
     * @brief 设置舵机限位
     * @param id 舵机ID
     * @param limits 限位参数
     */
    void setLimits(ServoID id, const ServoLimits& limits);
    
    /**
     * @brief 设置舵机校准数据
     * @param id 舵机ID
     * @param calibration 校准数据
     */
    void setCalibration(ServoID id, const ServoCalibration& calibration);
    
    /**
     * @brief 获取舵机校准数据
     */
    ServoCalibration getCalibration(ServoID id) const;
    
    /**
     * @brief 保存校准数据到NVS
     */
    bool saveCalibrations();
    
    /**
     * @brief 从NVS加载校准数据
     */
    bool loadCalibrations();
    
    // ===== 状态查询 =====
    
    /**
     * @brief 获取舵机当前角度
     */
    float getAngle(ServoID id) const;
    
    /**
     * @brief 获取舵机状态
     */
    ServoState getState(ServoID id) const;
    
    /**
     * @brief 检查舵机是否正在运动
     */
    bool isMoving(ServoID id) const;
    
    /**
     * @brief 检查所有舵机是否停止
     */
    bool allStopped() const;
    
    /**
     * @brief 获取所有舵机状态
     */
    std::vector<ServoState> getAllStates() const;
    
    // ===== 更新 =====
    
    /**
     * @brief 更新舵机状态(需要周期调用)
     * 用于平滑运动插值
     */
    void update();
    
    // ===== 诊断 =====
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
    /**
     * @brief 重置PCA9685
     */
    bool reset();
    
    /**
     * @brief 检查PCA9685连接
     */
    bool isConnected();
    
private:
    static const int MAX_SERVOS = 12;
    
    bool is_initialized_;
    PCA9685Config config_;
    
    // 每个舵机的数据
    ServoLimits limits_[MAX_SERVOS];
    ServoCalibration calibrations_[MAX_SERVOS];
    ServoState states_[MAX_SERVOS];
    
    // PCA9685寄存器操作
    bool writeRegister(uint8_t reg, uint8_t value);
    bool readRegister(uint8_t reg, uint8_t& value);
    bool setPWM(uint8_t channel, uint16_t on, uint16_t off);
    
    // 内部工具函数
    int angleToPulse(ServoID id, float angle);
    float pulseToAngle(ServoID id, int pulse_us);
    bool checkAngleLimits(ServoID id, float angle);
    void interpolateServo(ServoID id, float dt);
    
    // 初始化默认限位和校准
    void initializeDefaults();
};

#endif // SERVO_DRIVER_H
