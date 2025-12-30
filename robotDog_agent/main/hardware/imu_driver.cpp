/**
 * @file imu_driver.cpp
 * @brief IMU驱动实现
 */

#include "imu_driver.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

// ESP32相关头文件
#ifdef ESP_PLATFORM
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"
static const char* TAG = "IMUDriver";
#endif

// MPU6050寄存器定义
#define MPU6050_REG_PWR_MGMT_1      0x6B
#define MPU6050_REG_SMPLRT_DIV      0x19
#define MPU6050_REG_CONFIG          0x1A
#define MPU6050_REG_GYRO_CONFIG     0x1B
#define MPU6050_REG_ACCEL_CONFIG    0x1C
#define MPU6050_REG_ACCEL_XOUT_H    0x3B
#define MPU6050_REG_TEMP_OUT_H      0x41
#define MPU6050_REG_GYRO_XOUT_H     0x43
#define MPU6050_REG_WHO_AM_I        0x75

// 常量定义
#define GRAVITY                     9.80665f
#define DEG_TO_RAD                  (M_PI / 180.0f)
#define RAD_TO_DEG                  (180.0f / M_PI)

// ===== 构造和析构 =====

IMUDriver::IMUDriver() :
    is_initialized_(false),
    last_update_time_ms_(0),
    complementary_pitch_(0),
    complementary_roll_(0)
{
}

IMUDriver::~IMUDriver() {
}

// ===== 初始化 =====

bool IMUDriver::init(const IMUConfig& config) {
    config_ = config;
    
    printf("[IMU] 正在初始化 MPU6050...\n");
    
#ifdef ESP_PLATFORM
    // 配置I2C
    i2c_config_t i2c_conf = {};
    i2c_conf.mode = I2C_MODE_MASTER;
    i2c_conf.sda_io_num = (gpio_num_t)config.i2c_sda_pin;
    i2c_conf.scl_io_num = (gpio_num_t)config.i2c_scl_pin;
    i2c_conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.master.clk_speed = config.i2c_freq_hz;
    
    esp_err_t err = i2c_param_config(I2C_NUM_0, &i2c_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C配置失败: %d", err);
        return false;
    }
    
    err = i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C驱动安装失败: %d", err);
        return false;
    }
    
    ESP_LOGI(TAG, "I2C初始化成功");
#endif
    
    // 检查连接
    if (!isConnected()) {
        printf("[IMU] 错误: MPU6050未连接\n");
        return false;
    }
    
    // 唤醒MPU6050
    if (!writeRegister(MPU6050_REG_PWR_MGMT_1, 0x00)) {
        printf("[IMU] 错误: 无法唤醒MPU6050\n");
        return false;
    }
    
    // 等待稳定
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(100));
#else
    // 非ESP32环境,简单延迟
#endif
    
    // 配置采样率
    uint8_t sample_div = (1000 / config.sample_rate) - 1;
    writeRegister(MPU6050_REG_SMPLRT_DIV, sample_div);
    
    // 配置数字低通滤波器
    writeRegister(MPU6050_REG_CONFIG, 0x03);  // 44Hz
    
    // 配置陀螺仪量程
    writeRegister(MPU6050_REG_GYRO_CONFIG, config.gyro_range << 3);
    
    // 配置加速度计量程
    writeRegister(MPU6050_REG_ACCEL_CONFIG, config.accel_range << 3);
    
    // 尝试加载校准数据
    if (!loadCalibration()) {
        printf("[IMU] 未找到校准数据,使用默认值\n");
    }
    
    is_initialized_ = true;
    last_update_time_ms_ = 0;  // TODO: 获取实际时间
    
    printf("[IMU] 初始化成功\n");
    return true;
}

bool IMUDriver::isConnected() {
    uint8_t who_am_i = 0;
    if (!readRegister(MPU6050_REG_WHO_AM_I, who_am_i)) {
        return false;
    }
    
    // MPU6050的WHO_AM_I应该返回0x68
    return (who_am_i == 0x68);
}

// ===== 数据读取 =====

bool IMUDriver::readRaw(IMURawData& data) {
    if (!is_initialized_) {
        return false;
    }
    
    uint8_t buffer[14];
    if (!readRegisters(MPU6050_REG_ACCEL_XOUT_H, buffer, 14)) {
        return false;
    }
    
    // 解析数据(大端序)
    data.accel_x = (int16_t)((buffer[0] << 8) | buffer[1]);
    data.accel_y = (int16_t)((buffer[2] << 8) | buffer[3]);
    data.accel_z = (int16_t)((buffer[4] << 8) | buffer[5]);
    data.temperature = (int16_t)((buffer[6] << 8) | buffer[7]);
    data.gyro_x = (int16_t)((buffer[8] << 8) | buffer[9]);
    data.gyro_y = (int16_t)((buffer[10] << 8) | buffer[11]);
    data.gyro_z = (int16_t)((buffer[12] << 8) | buffer[13]);
    
    return true;
}

bool IMUDriver::readProcessed(IMUProcessedData& data) {
    IMURawData raw;
    if (!readRaw(raw)) {
        return false;
    }
    
    processRawData(raw, data);
    return true;
}

bool IMUDriver::readAttitude(IMUAttitude& attitude) {
    attitude = current_attitude_;
    return is_initialized_;
}

void IMUDriver::update() {
    if (!is_initialized_) {
        return;
    }
    
    // 读取处理后数据
    IMUProcessedData data;
    if (!readProcessed(data)) {
        return;
    }
    
    // 计算时间差
    uint32_t current_time = 0;  // TODO: 获取实际时间
    float dt = 0.01f;  // 假设10ms
    if (last_update_time_ms_ > 0) {
        dt = (current_time - last_update_time_ms_) / 1000.0f;
    }
    last_update_time_ms_ = current_time;
    
    // 传感器融合
    fuseSensorData(data, dt);
    
    // 更新时间戳
    current_attitude_.timestamp_ms = current_time;
}

// ===== 校准 =====

bool IMUDriver::calibrate(int sample_count) {
    printf("[IMU] 开始校准(请保持静止)...\n");
    
    if (!is_initialized_) {
        return false;
    }
    
    // 重置校准数据
    calibration_.accel_offset_x = 0;
    calibration_.accel_offset_y = 0;
    calibration_.accel_offset_z = 0;
    calibration_.gyro_offset_x = 0;
    calibration_.gyro_offset_y = 0;
    calibration_.gyro_offset_z = 0;
    
    // 采样
    for (int i = 0; i < sample_count; i++) {
        IMURawData raw;
        if (!readRaw(raw)) {
            printf("[IMU] 校准失败: 无法读取数据\n");
            return false;
        }
        
        calibration_.accel_offset_x += raw.accel_x;
        calibration_.accel_offset_y += raw.accel_y;
        calibration_.accel_offset_z += raw.accel_z;
        calibration_.gyro_offset_x += raw.gyro_x;
        calibration_.gyro_offset_y += raw.gyro_y;
        calibration_.gyro_offset_z += raw.gyro_z;
        
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(10));
#endif
    }
    
    // 求平均
    calibration_.accel_offset_x /= sample_count;
    calibration_.accel_offset_y /= sample_count;
    calibration_.accel_offset_z /= sample_count;
    calibration_.gyro_offset_x /= sample_count;
    calibration_.gyro_offset_y /= sample_count;
    calibration_.gyro_offset_z /= sample_count;
    
    // Z轴加速度应该是1g,调整偏移
    float accel_scale = 16384.0f;  // ±2g量程
    calibration_.accel_offset_z -= accel_scale;
    
    printf("[IMU] 校准完成\n");
    printf("  AccelOffset: %.1f, %.1f, %.1f\n",
           calibration_.accel_offset_x,
           calibration_.accel_offset_y,
           calibration_.accel_offset_z);
    printf("  GyroOffset: %.1f, %.1f, %.1f\n",
           calibration_.gyro_offset_x,
           calibration_.gyro_offset_y,
           calibration_.gyro_offset_z);
    
    return true;
}

void IMUDriver::setCalibration(const IMUCalibration& calib) {
    calibration_ = calib;
}

bool IMUDriver::saveCalibration() {
#ifdef ESP_PLATFORM
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("imu", NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "无法打开NVS");
        return false;
    }
    
    // 保存校准数据
    nvs_set_blob(nvs, "calib", &calibration_, sizeof(calibration_));
    nvs_commit(nvs);
    nvs_close(nvs);
    
    ESP_LOGI(TAG, "校准数据已保存");
    return true;
#else
    printf("[IMU] NVS保存仅在ESP32上可用\n");
    return false;
#endif
}

bool IMUDriver::loadCalibration() {
#ifdef ESP_PLATFORM
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("imu", NVS_READONLY, &nvs);
    if (err != ESP_OK) {
        return false;
    }
    
    size_t size = sizeof(calibration_);
    err = nvs_get_blob(nvs, "calib", &calibration_, &size);
    nvs_close(nvs);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "校准数据已加载");
        return true;
    }
#endif
    return false;
}

// ===== 状态检查 =====

bool IMUDriver::isFallen(float threshold) const {
    float abs_pitch = fabs(current_attitude_.pitch);
    float abs_roll = fabs(current_attitude_.roll);
    return (abs_pitch > threshold || abs_roll > threshold);
}

bool IMUDriver::isStable(float pitch_threshold, float roll_threshold) const {
    float abs_pitch = fabs(current_attitude_.pitch);
    float abs_roll = fabs(current_attitude_.roll);
    return (abs_pitch < pitch_threshold && abs_roll < roll_threshold);
}

float IMUDriver::getTiltLevel() const {
    float abs_pitch = fabs(current_attitude_.pitch);
    float abs_roll = fabs(current_attitude_.roll);
    float max_tilt = (abs_pitch > abs_roll) ? abs_pitch : abs_roll;
    return max_tilt / 90.0f;  // 归一化到[0, 1]
}

// ===== 诊断 =====

bool IMUDriver::selfTest() {
    printf("[IMU] 执行自检...\n");
    
    if (!isConnected()) {
        printf("[IMU] 自检失败: 设备未连接\n");
        return false;
    }
    
    // 读取几次数据
    for (int i = 0; i < 5; i++) {
        IMURawData raw;
        if (!readRaw(raw)) {
            printf("[IMU] 自检失败: 无法读取数据\n");
            return false;
        }
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(10));
#endif
    }
    
    printf("[IMU] 自检通过\n");
    return true;
}

bool IMUDriver::reset() {
    return writeRegister(MPU6050_REG_PWR_MGMT_1, 0x80);
}

uint8_t IMUDriver::getDeviceID() {
    uint8_t id = 0;
    readRegister(MPU6050_REG_WHO_AM_I, id);
    return id;
}

// ===== 内部实现 =====

bool IMUDriver::writeRegister(uint8_t reg, uint8_t value) {
#ifdef ESP_PLATFORM
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (config_.i2c_address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, value, true);
    i2c_master_stop(cmd);
    
    esp_err_t err = i2c_master_cmd_begin(I2C_NUM_0, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
    
    return (err == ESP_OK);
#else
    // 模拟模式
    return true;
#endif
}

bool IMUDriver::readRegister(uint8_t reg, uint8_t& value) {
#ifdef ESP_PLATFORM
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (config_.i2c_address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (config_.i2c_address << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, &value, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    
    esp_err_t err = i2c_master_cmd_begin(I2C_NUM_0, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
    
    return (err == ESP_OK);
#else
    value = 0x68;  // 模拟WHO_AM_I
    return true;
#endif
}

bool IMUDriver::readRegisters(uint8_t reg, uint8_t* buffer, size_t len) {
#ifdef ESP_PLATFORM
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (config_.i2c_address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (config_.i2c_address << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, buffer, len, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    
    esp_err_t err = i2c_master_cmd_begin(I2C_NUM_0, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
    
    return (err == ESP_OK);
#else
    memset(buffer, 0, len);
    return true;
#endif
}

void IMUDriver::processRawData(const IMURawData& raw, IMUProcessedData& processed) {
    // 加速度计量程转换
    float accel_scale = 16384.0f;  // ±2g
    if (config_.accel_range == 1) accel_scale = 8192.0f;   // ±4g
    else if (config_.accel_range == 2) accel_scale = 4096.0f;  // ±8g
    else if (config_.accel_range == 3) accel_scale = 2048.0f;  // ±16g
    
    // 陀螺仪量程转换
    float gyro_scale = 131.0f;  // ±250°/s
    if (config_.gyro_range == 1) gyro_scale = 65.5f;   // ±500°/s
    else if (config_.gyro_range == 2) gyro_scale = 32.8f;   // ±1000°/s
    else if (config_.gyro_range == 3) gyro_scale = 16.4f;   // ±2000°/s
    
    // 应用校准并转换
    processed.accel_x = ((raw.accel_x - calibration_.accel_offset_x) / accel_scale) * GRAVITY;
    processed.accel_y = ((raw.accel_y - calibration_.accel_offset_y) / accel_scale) * GRAVITY;
    processed.accel_z = ((raw.accel_z - calibration_.accel_offset_z) / accel_scale) * GRAVITY;
    
    processed.gyro_x = (raw.gyro_x - calibration_.gyro_offset_x) / gyro_scale;
    processed.gyro_y = (raw.gyro_y - calibration_.gyro_offset_y) / gyro_scale;
    processed.gyro_z = (raw.gyro_z - calibration_.gyro_offset_z) / gyro_scale;
    
    processed.temperature = (raw.temperature / 340.0f) + 36.53f;
}

void IMUDriver::fuseSensorData(const IMUProcessedData& data, float dt) {
    // 从加速度计计算角度
    float accel_pitch = atan2f(data.accel_y, sqrtf(data.accel_x * data.accel_x + 
                                                    data.accel_z * data.accel_z)) * RAD_TO_DEG;
    float accel_roll = atan2f(-data.accel_x, sqrtf(data.accel_y * data.accel_y + 
                                                    data.accel_z * data.accel_z)) * RAD_TO_DEG;
    
    // 互补滤波
    if (config_.enable_filter) {
        complementaryFilter(accel_pitch, accel_roll, 
                          data.gyro_x, data.gyro_y, dt);
        
        current_attitude_.pitch = complementary_pitch_;
        current_attitude_.roll = complementary_roll_;
    } else {
        current_attitude_.pitch = accel_pitch;
        current_attitude_.roll = accel_roll;
    }
    
    // 角速度
    current_attitude_.pitch_rate = data.gyro_x;
    current_attitude_.roll_rate = data.gyro_y;
    current_attitude_.yaw_rate = data.gyro_z;
    
    // 偏航角需要积分(简化处理)
    current_attitude_.yaw += data.gyro_z * dt;
    if (current_attitude_.yaw > 360.0f) current_attitude_.yaw -= 360.0f;
    if (current_attitude_.yaw < 0.0f) current_attitude_.yaw += 360.0f;
}

void IMUDriver::complementaryFilter(float accel_pitch, float accel_roll,
                                   float gyro_pitch_rate, float gyro_roll_rate,
                                   float dt) {
    float alpha = config_.filter_alpha;
    
    // 陀螺仪积分
    complementary_pitch_ += gyro_pitch_rate * dt;
    complementary_roll_ += gyro_roll_rate * dt;
    
    // 互补滤波融合
    complementary_pitch_ = alpha * complementary_pitch_ + (1.0f - alpha) * accel_pitch;
    complementary_roll_ = alpha * complementary_roll_ + (1.0f - alpha) * accel_roll;
}
