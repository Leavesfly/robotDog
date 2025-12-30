/**
 * @file performance_optimizer.h
 * @brief 性能优化工具集
 * 
 * 提供内存池、对象池、缓存管理等性能优化功能
 */

#ifndef PERFORMANCE_OPTIMIZER_H
#define PERFORMANCE_OPTIMIZER_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "timer.h"

/**
 * @brief 固定大小内存池
 * 避免频繁的malloc/free,减少内存碎片
 */
template<typename T, int SIZE>
class ObjectPool {
public:
    ObjectPool() : free_count_(SIZE), next_free_(0) {
        for (int i = 0; i < SIZE; i++) {
            free_list_[i] = i;
            in_use_[i] = false;
        }
    }
    
    /**
     * @brief 分配一个对象
     * @return 对象指针,如果池已满返回NULL
     */
    T* allocate() {
        if (free_count_ == 0) {
            return NULL;  // 池已满
        }
        
        int index = free_list_[--free_count_];
        in_use_[index] = true;
        next_free_ = index;
        
        // 调用构造函数
        return new (&pool_[index]) T();
    }
    
    /**
     * @brief 释放对象
     */
    void deallocate(T* ptr) {
        if (!ptr) return;
        
        // 计算索引
        int index = ptr - pool_;
        if (index < 0 || index >= SIZE || !in_use_[index]) {
            return;  // 无效指针
        }
        
        // 调用析构函数
        ptr->~T();
        
        // 归还到池中
        free_list_[free_count_++] = index;
        in_use_[index] = false;
    }
    
    /**
     * @brief 获取已用数量
     */
    int getUsedCount() const {
        return SIZE - free_count_;
    }
    
    /**
     * @brief 获取可用数量
     */
    int getFreeCount() const {
        return free_count_;
    }
    
    /**
     * @brief 重置池(释放所有对象)
     */
    void reset() {
        for (int i = 0; i < SIZE; i++) {
            if (in_use_[i]) {
                pool_[i].~T();
                in_use_[i] = false;
            }
            free_list_[i] = i;
        }
        free_count_ = SIZE;
        next_free_ = 0;
    }

private:
    T pool_[SIZE];              // 对象池
    int free_list_[SIZE];       // 空闲对象索引列表
    bool in_use_[SIZE];         // 使用标志
    int free_count_;            // 空闲对象数
    int next_free_;             // 下一个空闲位置提示
};

/**
 * @brief 固定大小缓冲区池
 * 用于图像、音频等大缓冲区的复用
 */
class BufferPool {
public:
    BufferPool(size_t buffer_size, int pool_size) :
        buffer_size_(buffer_size),
        pool_size_(pool_size),
        free_count_(pool_size)
    {
        buffers_ = new uint8_t*[pool_size];
        in_use_ = new bool[pool_size];
        
        for (int i = 0; i < pool_size; i++) {
            buffers_[i] = new uint8_t[buffer_size];
            in_use_[i] = false;
        }
    }
    
    ~BufferPool() {
        for (int i = 0; i < pool_size_; i++) {
            delete[] buffers_[i];
        }
        delete[] buffers_;
        delete[] in_use_;
    }
    
    /**
     * @brief 获取缓冲区
     */
    uint8_t* acquire() {
        for (int i = 0; i < pool_size_; i++) {
            if (!in_use_[i]) {
                in_use_[i] = true;
                free_count_--;
                return buffers_[i];
            }
        }
        return NULL;  // 池已满
    }
    
    /**
     * @brief 释放缓冲区
     */
    void release(uint8_t* buffer) {
        for (int i = 0; i < pool_size_; i++) {
            if (buffers_[i] == buffer && in_use_[i]) {
                in_use_[i] = false;
                free_count_++;
                return;
            }
        }
    }
    
    /**
     * @brief 获取缓冲区大小
     */
    size_t getBufferSize() const { return buffer_size_; }
    
    /**
     * @brief 获取空闲缓冲区数量
     */
    int getFreeCount() const { return free_count_; }

private:
    uint8_t** buffers_;
    bool* in_use_;
    size_t buffer_size_;
    int pool_size_;
    int free_count_;
};

/**
 * @brief 循环缓冲区
 * 用于日志、传感器数据等流式数据
 */
template<typename T, int SIZE>
class CircularBuffer {
public:
    CircularBuffer() : head_(0), tail_(0), count_(0) {}
    
    /**
     * @brief 写入一个元素
     * @return true成功, false缓冲区满
     */
    bool push(const T& item) {
        if (count_ >= SIZE) {
            return false;  // 满了
        }
        
        buffer_[tail_] = item;
        tail_ = (tail_ + 1) % SIZE;
        count_++;
        return true;
    }
    
    /**
     * @brief 写入一个元素(覆盖旧数据)
     */
    void pushOverwrite(const T& item) {
        buffer_[tail_] = item;
        tail_ = (tail_ + 1) % SIZE;
        
        if (count_ < SIZE) {
            count_++;
        } else {
            head_ = (head_ + 1) % SIZE;  // 覆盖最老的数据
        }
    }
    
    /**
     * @brief 读取一个元素
     * @return true成功, false缓冲区空
     */
    bool pop(T& item) {
        if (count_ == 0) {
            return false;  // 空了
        }
        
        item = buffer_[head_];
        head_ = (head_ + 1) % SIZE;
        count_--;
        return true;
    }
    
    /**
     * @brief 查看但不移除
     */
    bool peek(T& item) const {
        if (count_ == 0) {
            return false;
        }
        item = buffer_[head_];
        return true;
    }
    
    /**
     * @brief 获取元素数量
     */
    int size() const { return count_; }
    
    /**
     * @brief 是否为空
     */
    bool empty() const { return count_ == 0; }
    
    /**
     * @brief 是否已满
     */
    bool full() const { return count_ >= SIZE; }
    
    /**
     * @brief 清空
     */
    void clear() {
        head_ = tail_ = count_ = 0;
    }

private:
    T buffer_[SIZE];
    int head_;
    int tail_;
    int count_;
};

/**
 * @brief LRU缓存
 * 用于LLM响应、图像识别结果等
 */
template<typename K, typename V, int SIZE>
class LRUCache {
public:
    struct Entry {
        K key;
        V value;
        int last_access;
        bool valid;
        
        Entry() : last_access(0), valid(false) {}
    };
    
    LRUCache() : access_counter_(0) {}
    
    /**
     * @brief 获取值
     * @param key 键
     * @param value 输出值
     * @return true命中, false未命中
     */
    bool get(const K& key, V& value) {
        for (int i = 0; i < SIZE; i++) {
            if (entries_[i].valid && entries_[i].key == key) {
                value = entries_[i].value;
                entries_[i].last_access = ++access_counter_;
                return true;
            }
        }
        return false;
    }
    
    /**
     * @brief 设置值
     */
    void put(const K& key, const V& value) {
        // 查找是否已存在
        for (int i = 0; i < SIZE; i++) {
            if (entries_[i].valid && entries_[i].key == key) {
                entries_[i].value = value;
                entries_[i].last_access = ++access_counter_;
                return;
            }
        }
        
        // 查找空位
        for (int i = 0; i < SIZE; i++) {
            if (!entries_[i].valid) {
                entries_[i].key = key;
                entries_[i].value = value;
                entries_[i].last_access = ++access_counter_;
                entries_[i].valid = true;
                return;
            }
        }
        
        // LRU替换
        int lru_index = 0;
        int min_access = entries_[0].last_access;
        for (int i = 1; i < SIZE; i++) {
            if (entries_[i].last_access < min_access) {
                min_access = entries_[i].last_access;
                lru_index = i;
            }
        }
        
        entries_[lru_index].key = key;
        entries_[lru_index].value = value;
        entries_[lru_index].last_access = ++access_counter_;
    }
    
    /**
     * @brief 清空缓存
     */
    void clear() {
        for (int i = 0; i < SIZE; i++) {
            entries_[i].valid = false;
        }
        access_counter_ = 0;
    }

private:
    Entry entries_[SIZE];
    int access_counter_;
};

/**
 * @brief 性能计数器
 * 用于统计函数调用次数和耗时
 */
class PerformanceCounter {
public:
    PerformanceCounter() : 
        call_count_(0),
        total_time_us_(0),
        min_time_us_(0xFFFFFFFF),
        max_time_us_(0)
    {}
    
    /**
     * @brief 记录一次调用
     * @param time_us 耗时(微秒)
     */
    void record(uint32_t time_us) {
        call_count_++;
        total_time_us_ += time_us;
        
        if (time_us < min_time_us_) {
            min_time_us_ = time_us;
        }
        if (time_us > max_time_us_) {
            max_time_us_ = time_us;
        }
    }
    
    /**
     * @brief 获取平均耗时(微秒)
     */
    uint32_t getAverageUs() const {
        return call_count_ > 0 ? (total_time_us_ / call_count_) : 0;
    }
    
    /**
     * @brief 获取调用次数
     */
    uint32_t getCallCount() const { return call_count_; }
    
    /**
     * @brief 获取最小耗时
     */
    uint32_t getMinUs() const { return min_time_us_; }
    
    /**
     * @brief 获取最大耗时
     */
    uint32_t getMaxUs() const { return max_time_us_; }
    
    /**
     * @brief 重置统计
     */
    void reset() {
        call_count_ = 0;
        total_time_us_ = 0;
        min_time_us_ = 0xFFFFFFFF;
        max_time_us_ = 0;
    }

private:
    uint32_t call_count_;
    uint64_t total_time_us_;
    uint32_t min_time_us_;
    uint32_t max_time_us_;
};

/**
 * @brief RAII性能计时器
 * 自动计时并记录
 */
class ScopedTimer {
public:
    ScopedTimer(PerformanceCounter& counter) :
        counter_(counter),
        start_us_(Timer::micros())
    {}
    
    ~ScopedTimer() {
        uint64_t end_us = Timer::micros();
        uint32_t duration = (uint32_t)(end_us - start_us_);
        counter_.record(duration);
    }

private:
    PerformanceCounter& counter_;
    uint64_t start_us_;
};

#endif // PERFORMANCE_OPTIMIZER_H
