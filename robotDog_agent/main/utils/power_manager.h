/**
 * @file power_manager.h
 * @brief 电源管理器 - 智能休眠和电量监控
 * 
 * 设计思路:
 * - 监控电池电量和电流消耗
 * - 自动进入低功耗模式
 * - 根据活动状态动态调整功耗
 * 
 * 功耗策略:
 * 模式           CPU频率   WiFi    功耗      使用场景
 * ACTIVE         240MHz    ON      150mA     正常工作
 * LIGHT_SLEEP    80MHz     ON      80mA      待命状态
 * DEEP_SLEEP     OFF       OFF     10mA      长时间闲置
 * HIBERNATE      OFF       OFF     5μA       关机保存状态
 * 
 * 续航时间估算 (5000mAh电池):
 * - ACTIVE: 33小时
 * - LIGHT_SLEEP: 62小时
 * - DEEP_SLEEP: 500小时 (21天)
 * 
 * @date 2025-12-29
 */

#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include <stdint.h>
#include <string>

/**
 * @brief 电源模式
 */
enum PowerMode {
    POWER_ACTIVE = 0,         // 活跃模式
    POWER_LIGHT_SLEEP = 1,    // 轻度休眠 (CPU降频)
    POWER_DEEP_SLEEP = 2,     // 深度休眠 (关闭非必要外设)
    POWER_HIBERNATE = 3       // 休眠模式 (最低功耗)
};

/**
 * @brief 唤醒源
 */
enum WakeupSource {
    WAKEUP_NONE = 0,
    WAKEUP_TIMER = 1,          // 定时器唤醒
    WAKEUP_GPIO = 2,           // GPIO 中断
    WAKEUP_TOUCHPAD = 3,       // 触摸板
    WAKEUP_UART = 4,           // 串口数据
    WAKEUP_EXT0 = 5,           // 外部中断0
    WAKEUP_EXT1 = 6            // 外部中断1
};

/**
 * @brief 电池状态
 */
struct BatteryStatus {
    float voltage;          // 电压 (V)
    float current;          // 电流 (mA)
    float capacity;         // 剩余容量 (%)
    float temperature;      // 温度 (℃)
    bool charging;          // 是否充电中
    int remaining_mins;     // 预计剩余时间 (分钟)
    
    BatteryStatus() :
        voltage(0.0f),
        current(0.0f),
        capacity(100.0f),
        temperature(25.0f),
        charging(false),
        remaining_mins(0) {}
};

/**
 * @brief 电源管理配置
 */
struct PowerConfig {
    // 电池参数
    float low_battery_threshold;    // 低电量阈值 (%)
    float critical_battery_threshold;// 极低电量阈值 (%)
    
    // 自动休眠
    bool auto_sleep_enabled;         // 启用自动休眠
    int idle_timeout_sec;            // 闲置超时 (秒)
    int deep_sleep_timeout_sec;      // 深度休眠超时 (秒)
    
    // 功耗优化
    bool dynamic_frequency;          // 动态调频
    bool wifi_power_save;            // WiFi省电模式
    
    // 唤醒配置
    bool enable_timer_wakeup;        // 定时唤醒
    int timer_wakeup_sec;            // 定时间隔 (秒)
    bool enable_gpio_wakeup;         // GPIO唤醒
    int wakeup_gpio_num;             // 唤醒GPIO号
    
    PowerConfig() :
        low_battery_threshold(20.0f),
        critical_battery_threshold(5.0f),
        auto_sleep_enabled(true),
        idle_timeout_sec(300),
        deep_sleep_timeout_sec(1800),
        dynamic_frequency(true),
        wifi_power_save(true),
        enable_timer_wakeup(false),
        timer_wakeup_sec(0),
        enable_gpio_wakeup(true),
        wakeup_gpio_num(0) {}
};

/**
 * @brief 电源管理器
 * 
 * 核心功能:
 * 1. 电池监控: 实时监控电压、电流、容量
 * 2. 智能休眠: 根据活动状态自动休眠
 * 3. 功耗优化: 动态调整CPU频率和外设功耗
 * 4. 唤醒管理: 配置多种唤醒源
 * 5. 低电量保护: 自动保存状态并关机
 */
class PowerManager {
public:
    // 回调函数类型
    typedef void (*BatteryCallback)(void* user_data, const BatteryStatus& status);
    typedef void (*LowBatteryCallback)(void* user_data, float capacity);
    typedef void (*PowerModeCallback)(void* user_data, PowerMode mode);
    
    PowerManager();
    ~PowerManager();
    
    /**
     * @brief 初始化电源管理器
     */
    bool init(const PowerConfig& config);
    
    /**
     * @brief 更新电源状态 (需要周期调用)
     */
    void update();
    
    // ===== 电池监控 =====
    
    /**
     * @brief 获取电池状态
     */
    BatteryStatus getBatteryStatus() const;
    
    /**
     * @brief 获取电池电量 (%)
     */
    float getBatteryLevel() const { return battery_status_.capacity; }
    
    /**
     * @brief 检查是否低电量
     */
    bool isLowBattery() const;
    
    /**
     * @brief 检查是否充电中
     */
    bool isCharging() const { return battery_status_.charging; }
    
    // ===== 电源模式管理 =====
    
    /**
     * @brief 设置电源模式
     */
    bool setPowerMode(PowerMode mode);
    
    /**
     * @brief 获取当前电源模式
     */
    PowerMode getPowerMode() const { return current_mode_; }
    
    /**
     * @brief 进入轻度休眠
     * @param duration_sec 休眠时长 (秒)，0=永久
     */
    void enterLightSleep(int duration_sec = 0);
    
    /**
     * @brief 进入深度休眠
     * @param duration_sec 休眠时长 (秒)，0=永久
     */
    void enterDeepSleep(int duration_sec = 0);
    
    /**
     * @brief 从休眠唤醒
     */
    void wakeup();
    
    /**
     * @brief 获取唤醒原因
     */
    WakeupSource getWakeupReason() const;
    
    // ===== 功耗优化 =====
    
    /**
     * @brief 设置 CPU 频率
     * @param freq_mhz 频率 (MHz): 80, 160, 240
     */
    bool setCPUFrequency(int freq_mhz);
    
    /**
     * @brief 启用/禁用 WiFi 省电模式
     */
    void setWiFiPowerSave(bool enable);
    
    /**
     * @brief 关闭非必要外设
     */
    void disablePeripherals();
    
    /**
     * @brief 恢复外设
     */
    void enablePeripherals();
    
    // ===== 活动检测 =====
    
    /**
     * @brief 重置闲置计时器 (有活动时调用)
     */
    void resetIdleTimer();
    
    /**
     * @brief 获取闲置时间 (秒)
     */
    int getIdleTime() const;
    
    // ===== 回调设置 =====
    
    /**
     * @brief 设置电池状态回调
     */
    void setBatteryCallback(BatteryCallback callback, void* user_data = nullptr) {
        on_battery_ = callback;
        battery_user_data_ = user_data;
    }
    
    /**
     * @brief 设置低电量回调
     */
    void setLowBatteryCallback(LowBatteryCallback callback, void* user_data = nullptr) {
        on_low_battery_ = callback;
        low_battery_user_data_ = user_data;
    }
    
    /**
     * @brief 设置电源模式改变回调
     */
    void setPowerModeCallback(PowerModeCallback callback, void* user_data = nullptr) {
        on_power_mode_ = callback;
        power_mode_user_data_ = user_data;
    }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint64_t total_runtime_sec;     // 总运行时间
        uint64_t active_time_sec;       // 活跃时间
        uint64_t sleep_time_sec;        // 休眠时间
        uint32_t sleep_count;           // 休眠次数
        float avg_power_consumption;    // 平均功耗 (mW)
    };
    
    Stats getStats() const { return stats_; }
    
private:
    PowerConfig config_;
    PowerMode current_mode_;
    BatteryStatus battery_status_;
    Stats stats_;
    
    // 闲置检测
    uint64_t last_activity_time_;
    uint64_t last_update_time_;
    
    // 回调
    BatteryCallback on_battery_;
    LowBatteryCallback on_low_battery_;
    PowerModeCallback on_power_mode_;
    void* battery_user_data_;
    void* low_battery_user_data_;
    void* power_mode_user_data_;
    
    // 状态标志
    bool low_battery_warned_;
    bool peripherals_enabled_;
    
    /**
     * @brief 读取电池电压
     */
    float readBatteryVoltage();
    
    /**
     * @brief 读取电池电流
     */
    float readBatteryCurrent();
    
    /**
     * @brief 计算电池容量
     */
    float calculateBatteryCapacity(float voltage);
    
    /**
     * @brief 检查是否需要休眠
     */
    void checkAutoSleep();
    
    /**
     * @brief 配置唤醒源
     */
    void configureWakeupSources();
};

#endif // POWER_MANAGER_H
