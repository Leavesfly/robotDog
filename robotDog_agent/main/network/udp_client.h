/**
 * @file udp_client.h
 * @brief UDP 客户端 - 低延迟实时通信
 * 
 * 设计思路:
 * - 用于低延迟遥控命令 (操控摇杆、实时控制)
 * - 无连接协议，允许丢包
 * - 延迟 < 10ms
 * 
 * 适用场景:
 * - 遥控器实时控制
 * - 传感器数据流
 * - 视频流传输
 * 
 * 对比其他协议:
 * 协议        延迟      可靠性    适用场景
 * UDP         <10ms     低        实时控制
 * WebSocket   20-50ms   高        双向通信
 * MQTT        50-100ms  很高      状态同步
 * HTTP        200ms+    高        请求响应
 * 
 * @date 2025-12-29
 */

#ifndef UDP_CLIENT_H
#define UDP_CLIENT_H

#include <string>
#include <stdint.h>
#include <stddef.h>

/**
 * @brief UDP 客户端状态
 */
enum class UDPState {
    CLOSED = 0,     // 关闭
    OPEN = 1,       // 已打开
    ERROR = 2       // 错误
};

/**
 * @brief UDP 配置
 */
struct UDPConfig {
    std::string local_ip;       // 本地 IP (空=自动)
    int local_port;             // 本地端口 (0=自动)
    std::string remote_ip;      // 远程 IP
    int remote_port;            // 远程端口
    int recv_buffer_size;       // 接收缓冲区大小
    int send_buffer_size;       // 发送缓冲区大小
    bool broadcast;             // 启用广播
    int recv_timeout_ms;        // 接收超时 (毫秒)
    
    UDPConfig() :
        local_ip(""),
        local_port(0),
        remote_ip(""),
        remote_port(0),
        recv_buffer_size(1500),
        send_buffer_size(1500),
        broadcast(false),
        recv_timeout_ms(100) {}
};

/**
 * @brief UDP 客户端
 * 
 * 特点:
 * - 无连接，低延迟
 * - 不保证到达顺序
 * - 不保证可靠性
 * - 适合实时控制场景
 */
class UDPClient {
public:
    // 回调函数类型
    typedef void (*DataCallback)(void* user_data, const uint8_t* data, 
                                 size_t length, const char* remote_ip, int remote_port);
    typedef void (*ErrorCallback)(void* user_data, const char* error);
    
    UDPClient();
    ~UDPClient();
    
    /**
     * @brief 初始化 UDP 客户端
     */
    bool init(const UDPConfig& config);
    
    /**
     * @brief 打开 UDP 套接字
     */
    bool open();
    
    /**
     * @brief 关闭 UDP 套接字
     */
    void close();
    
    /**
     * @brief 检查是否已打开
     */
    bool isOpen() const { return state_ == UDPState::OPEN; }
    
    /**
     * @brief 获取当前状态
     */
    UDPState getState() const { return state_; }
    
    /**
     * @brief 发送数据到远程地址 (使用配置的远程地址)
     */
    int send(const uint8_t* data, size_t length);
    
    /**
     * @brief 发送数据到指定地址
     */
    int sendTo(const uint8_t* data, size_t length, 
               const std::string& remote_ip, int remote_port);
    
    /**
     * @brief 广播数据
     */
    int broadcast(const uint8_t* data, size_t length, int port);
    
    /**
     * @brief 接收数据 (阻塞)
     * @param buffer 接收缓冲区
     * @param max_length 最大长度
     * @param remote_ip 远程 IP (输出)
     * @param remote_port 远程端口 (输出)
     * @return 接收到的字节数，-1 表示错误
     */
    int receive(uint8_t* buffer, size_t max_length,
                std::string& remote_ip, int& remote_port);
    
    /**
     * @brief 设置数据接收回调 (用于异步模式)
     */
    void setDataCallback(DataCallback callback, void* user_data = nullptr) {
        on_data_ = callback;
        data_user_data_ = user_data;
    }
    
    /**
     * @brief 设置错误回调
     */
    void setErrorCallback(ErrorCallback callback, void* user_data = nullptr) {
        on_error_ = callback;
        error_user_data_ = user_data;
    }
    
    /**
     * @brief 启动异步接收任务
     */
    bool startAsyncReceive();
    
    /**
     * @brief 停止异步接收任务
     */
    void stopAsyncReceive();
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint64_t bytes_sent;
        uint64_t bytes_received;
        uint32_t packets_sent;
        uint32_t packets_received;
        uint32_t send_errors;
        uint32_t recv_errors;
    };
    
    Stats getStats() const { return stats_; }
    
    /**
     * @brief 获取本地端口
     */
    int getLocalPort() const { return local_port_; }
    
private:
    UDPState state_;
    UDPConfig config_;
    Stats stats_;
    
    int socket_fd_;
    int local_port_;
    bool async_running_;
    
    DataCallback on_data_;
    ErrorCallback on_error_;
    void* data_user_data_;
    void* error_user_data_;
    
#ifdef ESP_PLATFORM
    void* recv_task_handle_;
#endif
    
    /**
     * @brief 异步接收任务
     */
    static void asyncReceiveTask(void* param);
};

#endif // UDP_CLIENT_H
