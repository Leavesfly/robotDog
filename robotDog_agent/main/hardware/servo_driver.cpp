/**
 * @file servo_driver.cpp
 * @brief 舵机驱动实现 - PCA9685
 */

#include "servo_driver.h"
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
static const char* TAG = "ServoDriver";
#endif

// PCA9685寄存器定义
#define PCA9685_MODE1       0x00
#define PCA9685_MODE2       0x01
#define PCA9685_PRESCALE    0xFE
#define PCA9685_LED0_ON_L   0x06
#define PCA9685_LED0_ON_H   0x07
#define PCA9685_LED0_OFF_L  0x08
#define PCA9685_LED0_OFF_H  0x09

// MODE1寄存器位
#define MODE1_RESTART   0x80
#define MODE1_SLEEP     0x10
#define MODE1_AI        0x20

// 常量
#define PCA9685_FREQUENCY   50      // 舵机PWM频率(Hz)
#define PCA9685_CLOCK       25000000  // 内部时钟(Hz)

// ===== 构造和析构 =====

ServoDriver::ServoDriver() : is_initialized_(false) {
    memset(limits_, 0, sizeof(limits_));
    memset(calibrations_, 0, sizeof(calibrations_));
    memset(states_, 0, sizeof(states_));
}

ServoDriver::~ServoDriver() {
}

// ===== 初始化 =====

bool ServoDriver::init(const PCA9685Config& config) {
    config_ = config;
    
    printf("[Servo] 正在初始化 PCA9685...\n");
    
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
#endif
    
    // 检查连接
    if (!isConnected()) {
        printf("[Servo] 错误: PCA9685未连接\n");
        return false;
    }
    
    // 重置PCA9685
    if (!reset()) {
        printf("[Servo] 警告: 重置失败\n");
    }
    
    // 设置PWM频率
    uint8_t prescale = (uint8_t)(PCA9685_CLOCK / (4096.0f * config.pwm_freq_hz) - 1);
    
    uint8_t old_mode;
    readRegister(PCA9685_MODE1, old_mode);
    uint8_t new_mode = (old_mode & 0x7F) | MODE1_SLEEP;  // 进入睡眠模式
    writeRegister(PCA9685_MODE1, new_mode);
    writeRegister(PCA9685_PRESCALE, prescale);  // 设置预分频
    writeRegister(PCA9685_MODE1, old_mode);     // 恢复
    
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(5));
#endif
    
    writeRegister(PCA9685_MODE1, old_mode | MODE1_RESTART | MODE1_AI);
    
    // 初始化默认限位和校准
    initializeDefaults();
    
    // 尝试加载校准数据
    if (!loadCalibrations()) {
        printf("[Servo] 未找到校准数据,使用默认值\n");
    }
    
    is_initialized_ = true;
    
    printf("[Servo] 初始化成功: PWM频率=%dHz\n", config.pwm_freq_hz);
    return true;
}

bool ServoDriver::isConnected() {
    uint8_t mode1;
    return readRegister(PCA9685_MODE1, mode1);
}

// ===== 单个舵机控制 =====

bool ServoDriver::setAngle(ServoID id, float angle, int duration_ms) {
    if (!is_initialized_) {
        return false;
    }
    
    int servo_id = (int)id;
    if (servo_id < 0 || servo_id >= SERVO_COUNT) {
        return false;
    }
    
    // 检查限位
    if (!checkAngleLimits(id, angle)) {
        printf("[Servo] 警告: 角度超出限位 [%.1f, %.1f]\n",
               limits_[servo_id].min_angle,
               limits_[servo_id].max_angle);
        return false;
    }
    
    // 设置目标角度
    states_[servo_id].target_angle = angle;
    
    if (duration_ms == 0) {
        // 立即执行
        states_[servo_id].current_angle = angle;
        states_[servo_id].is_moving = false;
        
        int pulse = angleToPulse(id, angle);
        return setPulse(id, pulse);
    } else {
        // 标记为运动中,update()函数会插值
        states_[servo_id].is_moving = true;
        return true;
    }
}

bool ServoDriver::setPulse(ServoID id, int pulse_us) {
    if (!is_initialized_) {
        return false;
    }
    
    int servo_id = (int)id;
    if (servo_id < 0 || servo_id >= SERVO_COUNT) {
        return false;
    }
    
    // 转换为PCA9685的12位值
    // PWM周期 = 1/50Hz = 20ms = 20000μs
    // 4096步对应20000μs
    uint16_t value = (uint16_t)((pulse_us * 4096.0f) / 20000.0f);
    
    // 设置PWM
    if (!setPWM(servo_id, 0, value)) {
        return false;
    }
    
    states_[servo_id].current_pulse = pulse_us;
    states_[servo_id].enabled = true;
    
    return true;
}

bool ServoDriver::enable(ServoID id) {
    // 舵机默认启用,这里仅更新状态
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        states_[servo_id].enabled = true;
        return true;
    }
    return false;
}

bool ServoDriver::disable(ServoID id) {
    int servo_id = (int)id;
    if (servo_id < 0 || servo_id >= SERVO_COUNT) {
        return false;
    }
    
    // 设置PWM为0(断电)
    setPWM(servo_id, 0, 0);
    states_[servo_id].enabled = false;
    
    return true;
}

bool ServoDriver::home(ServoID id) {
    int servo_id = (int)id;
    if (servo_id < 0 || servo_id >= SERVO_COUNT) {
        return false;
    }
    
    float home_angle = limits_[servo_id].home_angle;
    return setAngle(id, home_angle, 0);
}

// ===== 批量控制 =====

bool ServoDriver::setAngles(const std::vector<std::pair<ServoID, float> >& angles,
                           int duration_ms) {
    bool success = true;
    
    for (size_t i = 0; i < angles.size(); i++) {
        if (!setAngle(angles[i].first, angles[i].second, duration_ms)) {
            success = false;
        }
    }
    
    return success;
}

bool ServoDriver::homeAll() {
    bool success = true;
    
    for (int i = 0; i < 12; i++) {
        if (!home((ServoID)i)) {
            success = false;
        }
    }
    
    return success;
}

bool ServoDriver::enableAll() {
    for (int i = 0; i < 12; i++) {
        enable((ServoID)i);
    }
    return true;
}

bool ServoDriver::disableAll() {
    for (int i = 0; i < 12; i++) {
        disable((ServoID)i);
    }
    return true;
}

void ServoDriver::emergencyStop() {
    printf("[Servo] 紧急停止!\n");
    disableAll();
}

// ===== 校准 =====

void ServoDriver::setLimits(ServoID id, const ServoLimits& limits) {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        limits_[servo_id] = limits;
    }
}

void ServoDriver::setCalibration(ServoID id, const ServoCalibration& calibration) {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        calibrations_[servo_id] = calibration;
    }
}

ServoCalibration ServoDriver::getCalibration(ServoID id) const {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        return calibrations_[servo_id];
    }
    return ServoCalibration();
}

bool ServoDriver::saveCalibrations() {
#ifdef ESP_PLATFORM
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("servo", NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "无法打开NVS");
        return false;
    }
    
    // 保存所有校准数据
    nvs_set_blob(nvs, "calibrations", calibrations_, sizeof(calibrations_));
    nvs_set_blob(nvs, "limits", limits_, sizeof(limits_));
    nvs_commit(nvs);
    nvs_close(nvs);
    
    ESP_LOGI(TAG, "校准数据已保存");
    return true;
#else
    printf("[Servo] NVS保存仅在ESP32上可用\n");
    return false;
#endif
}

bool ServoDriver::loadCalibrations() {
#ifdef ESP_PLATFORM
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("servo", NVS_READONLY, &nvs);
    if (err != ESP_OK) {
        return false;
    }
    
    size_t size = sizeof(calibrations_);
    err = nvs_get_blob(nvs, "calibrations", calibrations_, &size);
    
    if (err == ESP_OK) {
        size = sizeof(limits_);
        nvs_get_blob(nvs, "limits", limits_, &size);
        
        nvs_close(nvs);
        ESP_LOGI(TAG, "校准数据已加载");
        return true;
    }
    
    nvs_close(nvs);
#endif
    return false;
}

// ===== 状态查询 =====

float ServoDriver::getAngle(ServoID id) const {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        return states_[servo_id].current_angle;
    }
    return 0.0f;
}

ServoState ServoDriver::getState(ServoID id) const {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        return states_[servo_id];
    }
    return ServoState();
}

bool ServoDriver::isMoving(ServoID id) const {
    int servo_id = (int)id;
    if (servo_id >= 0 && servo_id < SERVO_COUNT) {
        return states_[servo_id].is_moving;
    }
    return false;
}

bool ServoDriver::allStopped() const {
    for (int i = 0; i < 12; i++) {
        if (states_[i].is_moving) {
            return false;
        }
    }
    return true;
}

std::vector<ServoState> ServoDriver::getAllStates() const {
    std::vector<ServoState> result;
    for (int i = 0; i < 12; i++) {
        result.push_back(states_[i]);
    }
    return result;
}

// ===== 更新 =====

void ServoDriver::update() {
    if (!is_initialized_) {
        return;
    }
    
    // 计算时间差(假设固定20ms更新)
    float dt = 0.02f;
    
    // 更新所有正在运动的舵机
    for (int i = 0; i < 12; i++) {
        if (states_[i].is_moving) {
            interpolateServo((ServoID)i, dt);
        }
    }
}

// ===== 诊断 =====

bool ServoDriver::selfTest() {
    printf("[Servo] 执行自检...\n");
    
    if (!isConnected()) {
        printf("[Servo] 自检失败: 设备未连接\n");
        return false;
    }
    
    // 测试设置一个舵机
    if (!setAngle(ServoID::LF_SHOULDER, 90.0f, 0)) {
        printf("[Servo] 自检失败: 无法控制舵机\n");
        return false;
    }
    
    printf("[Servo] 自检通过\n");
    return true;
}

bool ServoDriver::reset() {
    // PCA9685软件复位
    return writeRegister(PCA9685_MODE1, 0x00);
}

// ===== 内部实现 =====

bool ServoDriver::writeRegister(uint8_t reg, uint8_t value) {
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
    return true;
#endif
}

bool ServoDriver::readRegister(uint8_t reg, uint8_t& value) {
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
    value = 0;
    return true;
#endif
}

bool ServoDriver::setPWM(uint8_t channel, uint16_t on, uint16_t off) {
    if (channel >= 16) {
        return false;
    }
    
    uint8_t reg_base = PCA9685_LED0_ON_L + 4 * channel;
    
    // 写入ON值
    writeRegister(reg_base, on & 0xFF);
    writeRegister(reg_base + 1, on >> 8);
    
    // 写入OFF值
    writeRegister(reg_base + 2, off & 0xFF);
    writeRegister(reg_base + 3, off >> 8);
    
    return true;
}

int ServoDriver::angleToPulse(ServoID id, float angle) {
    int servo_id = (int)id;
    
    // 应用偏移
    angle += calibrations_[servo_id].angle_offset;
    
    // 反向
    if (calibrations_[servo_id].reverse) {
        angle = 180.0f - angle;
    }
    
    // 线性映射: angle [0, 180] -> pulse [min, max]
    int pulse_min = calibrations_[servo_id].pulse_min;
    int pulse_max = calibrations_[servo_id].pulse_max;
    
    float pulse = pulse_min + (angle / 180.0f) * (pulse_max - pulse_min);
    
    return (int)pulse;
}

float ServoDriver::pulseToAngle(ServoID id, int pulse_us) {
    int servo_id = (int)id;
    
    int pulse_min = calibrations_[servo_id].pulse_min;
    int pulse_max = calibrations_[servo_id].pulse_max;
    
    float angle = ((pulse_us - pulse_min) * 180.0f) / (pulse_max - pulse_min);
    
    // 反向
    if (calibrations_[servo_id].reverse) {
        angle = 180.0f - angle;
    }
    
    // 减去偏移
    angle -= calibrations_[servo_id].angle_offset;
    
    return angle;
}

bool ServoDriver::checkAngleLimits(ServoID id, float angle) {
    int servo_id = (int)id;
    
    if (angle < limits_[servo_id].min_angle || 
        angle > limits_[servo_id].max_angle) {
        return false;
    }
    
    return true;
}

void ServoDriver::interpolateServo(ServoID id, float dt) {
    int servo_id = (int)id;
    
    float current = states_[servo_id].current_angle;
    float target = states_[servo_id].target_angle;
    
    // 简单的线性插值(可以改为更平滑的曲线)
    float speed = 60.0f;  // 度/秒
    float delta = speed * dt;
    
    if (fabs(target - current) < delta) {
        // 到达目标
        states_[servo_id].current_angle = target;
        states_[servo_id].is_moving = false;
        
        int pulse = angleToPulse(id, target);
        setPulse(id, pulse);
    } else {
        // 继续插值
        if (target > current) {
            states_[servo_id].current_angle += delta;
        } else {
            states_[servo_id].current_angle -= delta;
        }
        
        int pulse = angleToPulse(id, states_[servo_id].current_angle);
        setPulse(id, pulse);
    }
}

void ServoDriver::initializeDefaults() {
    // 为所有舵机设置默认限位和校准
    for (int i = 0; i < 12; i++) {
        limits_[i].min_angle = 0.0f;
        limits_[i].max_angle = 180.0f;
        limits_[i].home_angle = 90.0f;
        
        calibrations_[i].pulse_min = 500;
        calibrations_[i].pulse_max = 2500;
        calibrations_[i].angle_offset = 0.0f;
        calibrations_[i].reverse = false;
        
        states_[i].current_angle = 90.0f;
        states_[i].target_angle = 90.0f;
        states_[i].current_pulse = 1500;
        states_[i].is_moving = false;
        states_[i].enabled = false;
    }
}
