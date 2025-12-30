/**
 * @file imu_driver.h
 * @brief IMU驱动 - MPU6050姿态传感器
 * 
 * 提供机器狗的姿态感知能力(俯仰、横滚、偏航)
 */

#ifndef IMU_DRIVER_H
#define IMU_DRIVER_H

#include <cstdint>
#include <cstddef>  // for size_t

/**
 * @brief IMU原始数据
 */
struct IMURawData {
    int16_t accel_x;        // 加速度X轴 (原始值)
    int16_t accel_y;        // 加速度Y轴
    int16_t accel_z;        // 加速度Z轴
    int16_t gyro_x;         // 角速度X轴 (原始值)
    int16_t gyro_y;         // 角速度Y轴
    int16_t gyro_z;         // 角速度Z轴
    int16_t temperature;    // 温度 (原始值)
};

/**
 * @brief IMU校准数据
 */
struct IMUCalibration {
    float accel_offset_x;
    float accel_offset_y;
    float accel_offset_z;
    float gyro_offset_x;
    float gyro_offset_y;
    float gyro_offset_z;
    
    IMUCalibration() :
        accel_offset_x(0), accel_offset_y(0), accel_offset_z(0),
        gyro_offset_x(0), gyro_offset_y(0), gyro_offset_z(0) {}
};

/**
 * @brief IMU处理后数据(物理单位)
 */
struct IMUProcessedData {
    float accel_x;          // 加速度X轴 (m/s²)
    float accel_y;          // 加速度Y轴 (m/s²)
    float accel_z;          // 加速度Z轴 (m/s²)
    float gyro_x;           // 角速度X轴 (°/s)
    float gyro_y;           // 角速度Y轴 (°/s)
    float gyro_z;           // 角速度Z轴 (°/s)
    float temperature;      // 温度 (℃)
};

/**
 * @brief IMU姿态数据(融合后)
 */
struct IMUAttitude {
    float pitch;            // 俯仰角 (°) [-180, 180]
    float roll;             // 横滚角 (°) [-180, 180]
    float yaw;              // 偏航角 (°) [0, 360]
    float pitch_rate;       // 俯仰角速度 (°/s)
    float roll_rate;        // 横滚角速度 (°/s)
    float yaw_rate;         // 偏航角速度 (°/s)
    uint32_t timestamp_ms;  // 时间戳
    
    IMUAttitude() :
        pitch(0), roll(0), yaw(0),
        pitch_rate(0), roll_rate(0), yaw_rate(0),
        timestamp_ms(0) {}
};

/**
 * @brief IMU配置
 */
struct IMUConfig {
    uint8_t i2c_address;        // I2C地址 (0x68或0x69)
    int i2c_sda_pin;            // SDA引脚
    int i2c_scl_pin;            // SCL引脚
    uint32_t i2c_freq_hz;       // I2C频率
    
    uint8_t accel_range;        // 加速度量程 (2g=0, 4g=1, 8g=2, 16g=3)
    uint8_t gyro_range;         // 陀螺仪量程 (250°/s=0, 500°/s=1, 1000°/s=2, 2000°/s=3)
    uint8_t sample_rate;        // 采样率 (Hz)
    
    bool enable_dmp;            // 是否启用DMP(数字运动处理器)
    bool enable_filter;         // 是否启用滤波
    float filter_alpha;         // 互补滤波系数 [0.0, 1.0]
    
    IMUConfig() :
        i2c_address(0x68),
        i2c_sda_pin(21),
        i2c_scl_pin(22),
        i2c_freq_hz(400000),
        accel_range(0),
        gyro_range(0),
        sample_rate(100),
        enable_dmp(false),
        enable_filter(true),
        filter_alpha(0.98f) {}
};

/**
 * @brief IMU驱动类
 */
class IMUDriver {
public:
    IMUDriver();
    ~IMUDriver();
    
    /**
     * @brief 初始化IMU
     * @param config 配置参数
     * @return true 成功, false 失败
     */
    bool init(const IMUConfig& config = IMUConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 检查IMU连接状态
     */
    bool isConnected();
    
    // ===== 数据读取 =====
    
    /**
     * @brief 读取原始数据
     * @param data 输出原始数据
     * @return true 成功, false 失败
     */
    bool readRaw(IMURawData& data);
    
    /**
     * @brief 读取处理后数据
     * @param data 输出处理后数据
     * @return true 成功, false 失败
     */
    bool readProcessed(IMUProcessedData& data);
    
    /**
     * @brief 读取姿态数据(推荐)
     * @param attitude 输出姿态数据
     * @return true 成功, false 失败
     */
    bool readAttitude(IMUAttitude& attitude);
    
    /**
     * @brief 更新姿态(需要周期调用)
     * 内部进行传感器融合计算
     */
    void update();
    
    /**
     * @brief 获取最新姿态
     */
    IMUAttitude getAttitude() const { return current_attitude_; }
    
    // ===== 校准 =====
    
    /**
     * @brief 校准IMU(静止状态下调用)
     * @param sample_count 采样次数
     * @return true 成功, false 失败
     */
    bool calibrate(int sample_count = 100);
    
    /**
     * @brief 设置校准数据
     */
    void setCalibration(const IMUCalibration& calib);
    
    /**
     * @brief 获取校准数据
     */
    IMUCalibration getCalibration() const { return calibration_; }
    
    /**
     * @brief 保存校准数据到NVS
     */
    bool saveCalibration();
    
    /**
     * @brief 从NVS加载校准数据
     */
    bool loadCalibration();
    
    // ===== 状态检查 =====
    
    /**
     * @brief 检查是否跌倒
     * @param threshold 阈值(度)
     */
    bool isFallen(float threshold = 60.0f) const;
    
    /**
     * @brief 检查姿态是否稳定
     * @param pitch_threshold 俯仰阈值(度)
     * @param roll_threshold 横滚阈值(度)
     */
    bool isStable(float pitch_threshold = 15.0f, 
                  float roll_threshold = 15.0f) const;
    
    /**
     * @brief 获取倾斜程度 [0.0, 1.0]
     */
    float getTiltLevel() const;
    
    // ===== 诊断 =====
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
    /**
     * @brief 重置
     */
    bool reset();
    
    /**
     * @brief 获取设备ID
     */
    uint8_t getDeviceID();
    
private:
    bool is_initialized_;
    IMUConfig config_;
    IMUCalibration calibration_;
    IMUAttitude current_attitude_;
    
    // 上次更新时间
    uint32_t last_update_time_ms_;
    
    // 互补滤波状态
    float complementary_pitch_;
    float complementary_roll_;
    
    // I2C操作
    bool writeRegister(uint8_t reg, uint8_t value);
    bool readRegister(uint8_t reg, uint8_t& value);
    bool readRegisters(uint8_t reg, uint8_t* buffer, size_t len);
    
    // 数据处理
    void processRawData(const IMURawData& raw, IMUProcessedData& processed);
    void fuseSensorData(const IMUProcessedData& data, float dt);
    void complementaryFilter(float accel_pitch, float accel_roll, 
                            float gyro_pitch_rate, float gyro_roll_rate, 
                            float dt);
};

#endif // IMU_DRIVER_H
