/**
 * @file power_manager.cpp
 * @brief 电源管理器实现
 */

#include "power_manager.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_wifi.h"
#include "driver/adc.h"
#include "esp_adc_cal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static const char* TAG = "PowerMgr";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#include <chrono>
#define LOG_INFO(fmt, ...) printf("[INFO][Power] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[WARN][Power] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][Power] " fmt "\n", ##__VA_ARGS__)
#endif

// ADC 配置 (用于电池电压检测)
#define BATTERY_ADC_CHANNEL ADC1_CHANNEL_0
#define BATTERY_VOLTAGE_DIVIDER 2.0f  // 电压分压比

PowerManager::PowerManager() :
    current_mode_(POWER_ACTIVE),
    last_activity_time_(0),
    last_update_time_(0),
    on_battery_(nullptr),
    on_low_battery_(nullptr),
    on_power_mode_(nullptr),
    battery_user_data_(nullptr),
    low_battery_user_data_(nullptr),
    power_mode_user_data_(nullptr),
    low_battery_warned_(false),
    peripherals_enabled_(true)
{
    memset(&stats_, 0, sizeof(stats_));
}

PowerManager::~PowerManager() {
}

bool PowerManager::init(const PowerConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing Power Manager");
    LOG_INFO("  Low battery: %.1f%%", config_.low_battery_threshold);
    LOG_INFO("  Idle timeout: %d sec", config_.idle_timeout_sec);
    LOG_INFO("  Auto sleep: %s", config_.auto_sleep_enabled ? "enabled" : "disabled");
    
#ifdef ESP_PLATFORM
    // 配置 ADC 用于电池电压检测
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(BATTERY_ADC_CHANNEL, ADC_ATTEN_DB_11);
    
    // 配置电源管理 (动态调频)
    if (config_.dynamic_frequency) {
        esp_pm_config_esp32_t pm_config;
        pm_config.max_freq_mhz = 240;
        pm_config.min_freq_mhz = 80;
        pm_config.light_sleep_enable = true;
        esp_pm_configure(&pm_config);
        LOG_INFO("  Dynamic frequency enabled");
    }
    
    // 配置 WiFi 省电模式
    if (config_.wifi_power_save) {
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
        LOG_INFO("  WiFi power save enabled");
    }
    
    // 配置唤醒源
    configureWakeupSources();
#endif
    
    // 初始化时间戳
#ifdef ESP_PLATFORM
    last_activity_time_ = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
    last_update_time_ = last_activity_time_;
#else
    auto now = std::chrono::steady_clock::now();
    last_activity_time_ = std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count();
    last_update_time_ = last_activity_time_;
#endif
    
    LOG_INFO("Power Manager initialized");
    return true;
}

void PowerManager::update() {
    // 获取当前时间
    uint64_t now;
#ifdef ESP_PLATFORM
    now = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
#else
    auto time_now = std::chrono::steady_clock::now();
    now = std::chrono::duration_cast<std::chrono::seconds>(
        time_now.time_since_epoch()).count();
#endif
    
    uint64_t delta = now - last_update_time_;
    last_update_time_ = now;
    
    // 更新统计
    stats_.total_runtime_sec += delta;
    if (current_mode_ == POWER_ACTIVE) {
        stats_.active_time_sec += delta;
    } else {
        stats_.sleep_time_sec += delta;
    }
    
    // 读取电池状态
    battery_status_.voltage = readBatteryVoltage();
    battery_status_.current = readBatteryCurrent();
    battery_status_.capacity = calculateBatteryCapacity(battery_status_.voltage);
    
    // 计算剩余时间 (粗略估算)
    if (battery_status_.current > 0) {
        float battery_mah = 5000.0f;  // 假设5000mAh电池
        battery_status_.remaining_mins = (int)((battery_mah * battery_status_.capacity / 100.0f) 
                                              / battery_status_.current * 60);
    }
    
    // 触发电池状态回调
    if (on_battery_) {
        on_battery_(battery_user_data_, battery_status_);
    }
    
    // 检查低电量
    if (isLowBattery() && !low_battery_warned_) {
        LOG_WARN("Low battery: %.1f%%", battery_status_.capacity);
        if (on_low_battery_) {
            on_low_battery_(low_battery_user_data_, battery_status_.capacity);
        }
        low_battery_warned_ = true;
    }
    
    // 极低电量保护
    if (battery_status_.capacity < config_.critical_battery_threshold) {
        LOG_ERROR("Critical battery! Entering deep sleep...");
        enterDeepSleep(0);  // 永久休眠直到充电
    }
    
    // 检查自动休眠
    if (config_.auto_sleep_enabled && current_mode_ == POWER_ACTIVE) {
        checkAutoSleep();
    }
}

BatteryStatus PowerManager::getBatteryStatus() const {
    return battery_status_;
}

bool PowerManager::isLowBattery() const {
    return battery_status_.capacity < config_.low_battery_threshold;
}

bool PowerManager::setPowerMode(PowerMode mode) {
    if (current_mode_ == mode) {
        return true;
    }
    
    PowerMode old_mode = current_mode_;
    current_mode_ = mode;
    
    LOG_INFO("Power mode: %d -> %d", (int)old_mode, (int)mode);
    
    // 根据模式调整设置
    switch (mode) {
        case POWER_ACTIVE:
            setCPUFrequency(240);
            enablePeripherals();
            break;
            
        case POWER_LIGHT_SLEEP:
            setCPUFrequency(80);
            break;
            
        case POWER_DEEP_SLEEP:
            disablePeripherals();
            break;
            
        case POWER_HIBERNATE:
            disablePeripherals();
            break;
    }
    
    // 触发回调
    if (on_power_mode_) {
        on_power_mode_(power_mode_user_data_, mode);
    }
    
    return true;
}

void PowerManager::enterLightSleep(int duration_sec) {
    LOG_INFO("Entering light sleep for %d sec", duration_sec);
    
    setPowerMode(POWER_LIGHT_SLEEP);
    stats_.sleep_count++;
    
#ifdef ESP_PLATFORM
    if (duration_sec > 0) {
        esp_sleep_enable_timer_wakeup(duration_sec * 1000000ULL);
    }
    
    // 轻度休眠 (保持WiFi连接)
    esp_light_sleep_start();
    
    // 唤醒后
    LOG_INFO("Woke up from light sleep");
    setPowerMode(POWER_ACTIVE);
#endif
}

void PowerManager::enterDeepSleep(int duration_sec) {
    LOG_INFO("Entering deep sleep for %d sec", duration_sec);
    
    setPowerMode(POWER_DEEP_SLEEP);
    stats_.sleep_count++;
    
#ifdef ESP_PLATFORM
    if (duration_sec > 0) {
        esp_sleep_enable_timer_wakeup(duration_sec * 1000000ULL);
    }
    
    // 深度休眠
    esp_deep_sleep_start();
    
    // 注意: 深度休眠后会重启，不会执行到这里
#endif
}

void PowerManager::wakeup() {
    LOG_INFO("Wakeup from sleep");
    setPowerMode(POWER_ACTIVE);
    resetIdleTimer();
}

WakeupSource PowerManager::getWakeupReason() const {
#ifdef ESP_PLATFORM
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    
    switch (cause) {
        case ESP_SLEEP_WAKEUP_TIMER:
            return WAKEUP_TIMER;
        case ESP_SLEEP_WAKEUP_EXT0:
            return WAKEUP_EXT0;
        case ESP_SLEEP_WAKEUP_EXT1:
            return WAKEUP_EXT1;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            return WAKEUP_TOUCHPAD;
        case ESP_SLEEP_WAKEUP_GPIO:
            return WAKEUP_GPIO;
        case ESP_SLEEP_WAKEUP_UART:
            return WAKEUP_UART;
        default:
            return WAKEUP_NONE;
    }
#else
    return WAKEUP_NONE;
#endif
}

bool PowerManager::setCPUFrequency(int freq_mhz) {
#ifdef ESP_PLATFORM
    esp_pm_lock_handle_t lock;
    esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "cpu_freq", &lock);
    
    if (freq_mhz == 240) {
        rtc_cpu_freq_config_t config;
        rtc_clk_cpu_freq_mhz_to_config(240, &config);
        rtc_clk_cpu_freq_set_config(&config);
        LOG_INFO("CPU frequency set to 240 MHz");
    } else if (freq_mhz == 160) {
        rtc_cpu_freq_config_t config;
        rtc_clk_cpu_freq_mhz_to_config(160, &config);
        rtc_clk_cpu_freq_set_config(&config);
        LOG_INFO("CPU frequency set to 160 MHz");
    } else if (freq_mhz == 80) {
        rtc_cpu_freq_config_t config;
        rtc_clk_cpu_freq_mhz_to_config(80, &config);
        rtc_clk_cpu_freq_set_config(&config);
        LOG_INFO("CPU frequency set to 80 MHz");
    }
    
    esp_pm_lock_delete(lock);
#else
    LOG_INFO("CPU frequency set to %d MHz (simulated)", freq_mhz);
#endif
    return true;
}

void PowerManager::setWiFiPowerSave(bool enable) {
#ifdef ESP_PLATFORM
    if (enable) {
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
        LOG_INFO("WiFi power save enabled");
    } else {
        esp_wifi_set_ps(WIFI_PS_NONE);
        LOG_INFO("WiFi power save disabled");
    }
#else
    LOG_INFO("WiFi power save %s (simulated)", enable ? "enabled" : "disabled");
#endif
}

void PowerManager::disablePeripherals() {
    if (!peripherals_enabled_) {
        return;
    }
    
    LOG_INFO("Disabling peripherals");
    
    // 关闭非必要外设
    // TODO: 根据实际硬件配置关闭外设
    
    peripherals_enabled_ = false;
}

void PowerManager::enablePeripherals() {
    if (peripherals_enabled_) {
        return;
    }
    
    LOG_INFO("Enabling peripherals");
    
    // 恢复外设
    // TODO: 根据实际硬件配置恢复外设
    
    peripherals_enabled_ = true;
}

void PowerManager::resetIdleTimer() {
#ifdef ESP_PLATFORM
    last_activity_time_ = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
#else
    auto now = std::chrono::steady_clock::now();
    last_activity_time_ = std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count();
#endif
}

int PowerManager::getIdleTime() const {
    uint64_t now;
#ifdef ESP_PLATFORM
    now = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
#else
    auto time_now = std::chrono::steady_clock::now();
    now = std::chrono::duration_cast<std::chrono::seconds>(
        time_now.time_since_epoch()).count();
#endif
    
    return (int)(now - last_activity_time_);
}

float PowerManager::readBatteryVoltage() {
#ifdef ESP_PLATFORM
    // 读取 ADC 值
    int raw = adc1_get_raw(BATTERY_ADC_CHANNEL);
    
    // 转换为电压 (考虑分压)
    float voltage = (raw / 4095.0f) * 3.3f * BATTERY_VOLTAGE_DIVIDER;
    
    return voltage;
#else
    // 模拟电压 (逐渐下降)
    static float mock_voltage = 4.2f;
    mock_voltage -= 0.0001f;
    if (mock_voltage < 3.0f) mock_voltage = 4.2f;
    return mock_voltage;
#endif
}

float PowerManager::readBatteryCurrent() {
    // TODO: 实现电流检测 (需要专用芯片如INA219)
    // 这里返回估算值
    
    float estimated_current = 0.0f;
    
    switch (current_mode_) {
        case POWER_ACTIVE:
            estimated_current = 150.0f;  // 150mA
            break;
        case POWER_LIGHT_SLEEP:
            estimated_current = 80.0f;   // 80mA
            break;
        case POWER_DEEP_SLEEP:
            estimated_current = 10.0f;   // 10mA
            break;
        case POWER_HIBERNATE:
            estimated_current = 0.005f;  // 5μA
            break;
    }
    
    return estimated_current;
}

float PowerManager::calculateBatteryCapacity(float voltage) {
    // 锂电池电压-容量曲线 (简化线性模型)
    // 4.2V = 100%, 3.7V = 50%, 3.0V = 0%
    
    if (voltage >= 4.2f) {
        return 100.0f;
    } else if (voltage <= 3.0f) {
        return 0.0f;
    } else if (voltage >= 3.7f) {
        // 3.7V - 4.2V: 50% - 100%
        return 50.0f + (voltage - 3.7f) / (4.2f - 3.7f) * 50.0f;
    } else {
        // 3.0V - 3.7V: 0% - 50%
        return (voltage - 3.0f) / (3.7f - 3.0f) * 50.0f;
    }
}

void PowerManager::checkAutoSleep() {
    int idle_time = getIdleTime();
    
    // 检查轻度休眠
    if (idle_time >= config_.idle_timeout_sec && current_mode_ == POWER_ACTIVE) {
        LOG_INFO("Idle timeout reached, entering light sleep");
        setPowerMode(POWER_LIGHT_SLEEP);
    }
    
    // 检查深度休眠
    if (idle_time >= config_.deep_sleep_timeout_sec && current_mode_ == POWER_LIGHT_SLEEP) {
        LOG_INFO("Deep sleep timeout reached");
        enterDeepSleep(0);
    }
}

void PowerManager::configureWakeupSources() {
#ifdef ESP_PLATFORM
    // 配置定时器唤醒
    if (config_.enable_timer_wakeup && config_.timer_wakeup_sec > 0) {
        esp_sleep_enable_timer_wakeup(config_.timer_wakeup_sec * 1000000ULL);
        LOG_INFO("Timer wakeup enabled: %d sec", config_.timer_wakeup_sec);
    }
    
    // 配置 GPIO 唤醒
    if (config_.enable_gpio_wakeup) {
        esp_sleep_enable_ext0_wakeup((gpio_num_t)config_.wakeup_gpio_num, 0);
        LOG_INFO("GPIO wakeup enabled: GPIO%d", config_.wakeup_gpio_num);
    }
#endif
}
