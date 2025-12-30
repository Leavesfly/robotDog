/**
 * @file timer.h
 * @brief 时间工具库 - 系统时钟、计时器、延时
 */

#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/**
 * @brief 时间工具类
 */
class Timer {
public:
    /**
     * @brief 获取系统启动后的毫秒数
     */
    static uint32_t millis();
    
    /**
     * @brief 获取系统启动后的微秒数
     */
    static uint64_t micros();
    
    /**
     * @brief 延时(毫秒)
     */
    static void delay(uint32_t ms);
    
    /**
     * @brief 延时(微秒)
     */
    static void delayMicroseconds(uint32_t us);
    
    /**
     * @brief 获取当前日期时间字符串
     * @return 格式: "2024-12-28 17:30:45"
     */
    static const char* getDateTime();
    
    /**
     * @brief 获取当前时间戳(Unix时间戳,秒)
     */
    static uint64_t getTimestamp();
};

/**
 * @brief 计时器类(用于测量时间间隔)
 */
class Stopwatch {
public:
    Stopwatch();
    
    /**
     * @brief 启动计时器
     */
    void start();
    
    /**
     * @brief 停止计时器
     */
    void stop();
    
    /**
     * @brief 重置计时器
     */
    void reset();
    
    /**
     * @brief 获取经过的毫秒数
     */
    uint32_t elapsedMillis() const;
    
    /**
     * @brief 获取经过的微秒数
     */
    uint64_t elapsedMicros() const;
    
    /**
     * @brief 获取经过的秒数
     */
    float elapsedSeconds() const;
    
    /**
     * @brief 检查是否正在运行
     */
    bool isRunning() const { return is_running_; }
    
private:
    bool is_running_;
    uint64_t start_time_;
    uint64_t stop_time_;
    uint64_t elapsed_time_;
};

/**
 * @brief 周期性定时器
 */
class PeriodicTimer {
public:
    PeriodicTimer();
    PeriodicTimer(uint32_t interval_ms);
    
    /**
     * @brief 设置间隔时间(毫秒)
     */
    void setInterval(uint32_t interval_ms);
    
    /**
     * @brief 检查是否到达触发时间
     */
    bool check();
    
    /**
     * @brief 重置定时器
     */
    void reset();
    
    /**
     * @brief 获取距离下次触发的剩余时间(毫秒)
     */
    uint32_t remaining() const;
    
private:
    uint32_t interval_ms_;
    uint32_t last_trigger_time_;
};

/**
 * @brief 倒计时定时器
 */
class CountdownTimer {
public:
    CountdownTimer();
    
    /**
     * @brief 启动倒计时
     */
    void start(uint32_t duration_ms);
    
    /**
     * @brief 检查是否已超时
     */
    bool isExpired() const;
    
    /**
     * @brief 停止倒计时
     */
    void stop();
    
    /**
     * @brief 获取剩余时间(毫秒)
     */
    uint32_t remaining() const;
    
    /**
     * @brief 检查是否正在运行
     */
    bool isRunning() const { return is_running_; }
    
private:
    bool is_running_;
    uint32_t start_time_;
    uint32_t duration_ms_;
};

/**
 * @brief 帧率计算器
 */
class FPSCounter {
public:
    FPSCounter();
    
    /**
     * @brief 记录一帧
     */
    void tick();
    
    /**
     * @brief 获取当前FPS
     */
    float getFPS() const { return fps_; }
    
    /**
     * @brief 获取平均帧时间(毫秒)
     */
    float getAverageFrameTime() const;
    
    /**
     * @brief 重置统计
     */
    void reset();
    
private:
    uint32_t frame_count_;
    uint32_t last_time_;
    uint32_t last_fps_time_;
    float fps_;
};

#endif // TIMER_H
