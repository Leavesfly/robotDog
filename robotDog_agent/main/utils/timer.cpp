/**
 * @file timer.cpp
 * @brief 时间工具库实现
 */

#include "timer.h"
#include <stdio.h>
#include <time.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_system.h"
#else
#include <chrono>
#include <thread>
#include <sys/time.h>
#endif

// ===== Timer 静态方法 =====

uint32_t Timer::millis() {
#ifdef ESP_PLATFORM
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
#else
    auto now = std::chrono::steady_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
#endif
}

uint64_t Timer::micros() {
#ifdef ESP_PLATFORM
    return esp_timer_get_time();
#else
    auto now = std::chrono::steady_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
#endif
}

void Timer::delay(uint32_t ms) {
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(ms));
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}

void Timer::delayMicroseconds(uint32_t us) {
#ifdef ESP_PLATFORM
    uint64_t start = esp_timer_get_time();
    while ((esp_timer_get_time() - start) < us) {
        // 忙等待
    }
#else
    std::this_thread::sleep_for(std::chrono::microseconds(us));
#endif
}

const char* Timer::getDateTime() {
    static char buffer[32];
    time_t now = time(NULL);
    struct tm* timeinfo = localtime(&now);
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
    return buffer;
}

uint64_t Timer::getTimestamp() {
#ifdef ESP_PLATFORM
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec;
#else
    return std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
#endif
}

// ===== Stopwatch =====

Stopwatch::Stopwatch() :
    is_running_(false),
    start_time_(0),
    stop_time_(0),
    elapsed_time_(0)
{
}

void Stopwatch::start() {
    if (!is_running_) {
        start_time_ = Timer::micros();
        is_running_ = true;
    }
}

void Stopwatch::stop() {
    if (is_running_) {
        stop_time_ = Timer::micros();
        elapsed_time_ += (stop_time_ - start_time_);
        is_running_ = false;
    }
}

void Stopwatch::reset() {
    start_time_ = 0;
    stop_time_ = 0;
    elapsed_time_ = 0;
    is_running_ = false;
}

uint32_t Stopwatch::elapsedMillis() const {
    uint64_t total = elapsed_time_;
    if (is_running_) {
        total += (Timer::micros() - start_time_);
    }
    return (uint32_t)(total / 1000ULL);
}

uint64_t Stopwatch::elapsedMicros() const {
    uint64_t total = elapsed_time_;
    if (is_running_) {
        total += (Timer::micros() - start_time_);
    }
    return total;
}

float Stopwatch::elapsedSeconds() const {
    return elapsedMicros() / 1000000.0f;
}

// ===== PeriodicTimer =====

PeriodicTimer::PeriodicTimer() :
    interval_ms_(1000),
    last_trigger_time_(0)
{
}

PeriodicTimer::PeriodicTimer(uint32_t interval_ms) :
    interval_ms_(interval_ms),
    last_trigger_time_(0)
{
}

void PeriodicTimer::setInterval(uint32_t interval_ms) {
    interval_ms_ = interval_ms;
}

bool PeriodicTimer::check() {
    uint32_t now = Timer::millis();
    
    if (last_trigger_time_ == 0) {
        last_trigger_time_ = now;
        return true;
    }
    
    if (now - last_trigger_time_ >= interval_ms_) {
        last_trigger_time_ = now;
        return true;
    }
    
    return false;
}

void PeriodicTimer::reset() {
    last_trigger_time_ = 0;
}

uint32_t PeriodicTimer::remaining() const {
    if (last_trigger_time_ == 0) {
        return 0;
    }
    
    uint32_t now = Timer::millis();
    uint32_t elapsed = now - last_trigger_time_;
    
    if (elapsed >= interval_ms_) {
        return 0;
    }
    
    return interval_ms_ - elapsed;
}

// ===== CountdownTimer =====

CountdownTimer::CountdownTimer() :
    is_running_(false),
    start_time_(0),
    duration_ms_(0)
{
}

void CountdownTimer::start(uint32_t duration_ms) {
    start_time_ = Timer::millis();
    duration_ms_ = duration_ms;
    is_running_ = true;
}

bool CountdownTimer::isExpired() const {
    if (!is_running_) {
        return false;
    }
    
    uint32_t now = Timer::millis();
    return (now - start_time_) >= duration_ms_;
}

void CountdownTimer::stop() {
    is_running_ = false;
}

uint32_t CountdownTimer::remaining() const {
    if (!is_running_) {
        return 0;
    }
    
    uint32_t now = Timer::millis();
    uint32_t elapsed = now - start_time_;
    
    if (elapsed >= duration_ms_) {
        return 0;
    }
    
    return duration_ms_ - elapsed;
}

// ===== FPSCounter =====

FPSCounter::FPSCounter() :
    frame_count_(0),
    last_time_(0),
    last_fps_time_(0),
    fps_(0.0f)
{
}

void FPSCounter::tick() {
    uint32_t now = Timer::millis();
    
    if (last_time_ == 0) {
        last_time_ = now;
        last_fps_time_ = now;
        return;
    }
    
    frame_count_++;
    
    // 每秒更新一次FPS
    if (now - last_fps_time_ >= 1000) {
        float elapsed_sec = (now - last_fps_time_) / 1000.0f;
        fps_ = frame_count_ / elapsed_sec;
        frame_count_ = 0;
        last_fps_time_ = now;
    }
    
    last_time_ = now;
}

float FPSCounter::getAverageFrameTime() const {
    if (fps_ > 0) {
        return 1000.0f / fps_;
    }
    return 0.0f;
}

void FPSCounter::reset() {
    frame_count_ = 0;
    last_time_ = 0;
    last_fps_time_ = 0;
    fps_ = 0.0f;
}
