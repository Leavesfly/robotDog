/**
 * @file websocket_client.h
 * @brief WebSocket 客户端 - 实时双向通信
 * 
 * 功能特性:
 * - 实时双向通信 (全双工)
 * - 自动重连机制
 * - 心跳保活
 * - 消息队列缓冲
 * - 支持文本和二进制数据
 * 
 * 应用场景:
 * - 流式 ASR/TTS 音频传输
 * - 实时遥测数据上报
 * - 服务器主动推送
 * - 低延迟指令控制
 * 
 * 性能对比:
 * 协议        延迟      开销      实时性    双向
 * HTTP       200ms+    高        差        单向
 * WebSocket  20-50ms   低        优秀      双向
 * 
 * 使用示例:
 * WebSocketClient ws;
 * ws.setMessageCallback([](const std::string& msg) {
 *     printf("收到消息: %s\n", msg.c_str());
 * });
 * 
 * ws.connect("ws://server:8080/ws");
 * ws.sendText("Hello Server");
 * 
 * @date 2025-12-29
 */

#ifndef WEBSOCKET_CLIENT_H
#define WEBSOCKET_CLIENT_H

#include <string>
#include <vector>
#include <stdint.h>
#include <stddef.h>

/**
 * @brief WebSocket 连接状态
 */
enum class WSState {
    DISCONNECTED = 0,   // 未连接
    CONNECTING = 1,     // 连接中
    CONNECTED = 2,      // 已连接
    CLOSING = 3,        // 关闭中
    ERROR = 4           // 错误状态
};

/**
 * @brief WebSocket 配置
 */
struct WebSocketConfig {
    std::string url;            // WebSocket URL (ws:// 或 wss://)
    int timeout_ms;             // 连接超时 (毫秒)
    int ping_interval_ms;       // 心跳间隔 (毫秒)
    int pong_timeout_ms;        // Pong 超时 (毫秒)
    bool auto_reconnect;        // 自动重连
    int max_reconnect_attempts; // 最大重连次数
    int reconnect_interval_ms;  // 重连间隔 (毫秒)
    int buffer_size;            // 缓冲区大小 (字节)
    
    WebSocketConfig() :
        timeout_ms(5000),
        ping_interval_ms(30000),
        pong_timeout_ms(5000),
        auto_reconnect(true),
        max_reconnect_attempts(5),
        reconnect_interval_ms(3000),
        buffer_size(4096) {}
};

/**
 * @brief WebSocket 客户端
 * 
 * 技术特点:
 * - 基于 ESP-IDF esp_websocket_client (ESP32)
 * - 支持 WebSocket RFC 6455 标准
 * - 自动处理握手和分帧
 * - 支持文本和二进制帧
 * - 内置心跳保活机制
 * 
 * 回调机制:
 * - onConnected: 连接建立回调
 * - onDisconnected: 连接断开回调
 * - onMessage: 文本消息回调
 * - onBinary: 二进制消息回调
 * - onError: 错误回调
 */
class WebSocketClient {
public:
    // 回调函数类型定义 (使用函数指针代替 std::function 以兼容 C++98)
    typedef void (*ConnectCallback)(void* user_data);
    typedef void (*DisconnectCallback)(void* user_data, int code, const char* reason);
    typedef void (*MessageCallback)(void* user_data, const char* message, size_t length);
    typedef void (*BinaryCallback)(void* user_data, const uint8_t* data, size_t length);
    typedef void (*ErrorCallback)(void* user_data, const char* error);
    
    WebSocketClient();
    ~WebSocketClient();
    
    /**
     * @brief 连接到 WebSocket 服务器
     * @param url WebSocket URL (ws:// 或 wss://)
     * @param config 配置参数
     * @return 成功返回 true
     */
    bool connect(const std::string& url, 
                 const WebSocketConfig& config = WebSocketConfig());
    
    /**
     * @brief 断开连接
     * @param code 关闭码
     * @param reason 关闭原因
     */
    void disconnect(int code = 1000, const std::string& reason = "Normal closure");
    
    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const { return state_ == WSState::CONNECTED; }
    
    /**
     * @brief 获取当前状态
     */
    WSState getState() const { return state_; }
    
    /**
     * @brief 发送文本消息
     * @param message 文本内容
     * @return 成功返回 true
     */
    bool sendText(const std::string& message);
    
    /**
     * @brief 发送二进制数据
     * @param data 数据指针
     * @param length 数据长度
     * @return 成功返回 true
     */
    bool sendBinary(const uint8_t* data, size_t length);
    
    /**
     * @brief 发送 Ping 帧
     * @return 成功返回 true
     */
    bool sendPing();
    
    /**
     * @brief 设置连接回调
     */
    void setConnectCallback(ConnectCallback callback, void* user_data = nullptr) {
        on_connected_ = callback;
        user_data_ = user_data;
    }
    
    /**
     * @brief 设置断开回调
     */
    void setDisconnectCallback(DisconnectCallback callback, void* user_data = nullptr) {
        on_disconnected_ = callback;
        user_data_ = user_data;
    }
    
    /**
     * @brief 设置消息回调
     */
    void setMessageCallback(MessageCallback callback, void* user_data = nullptr) {
        on_message_ = callback;
        user_data_ = user_data;
    }
    
    /**
     * @brief 设置二进制回调
     */
    void setBinaryCallback(BinaryCallback callback, void* user_data = nullptr) {
        on_binary_ = callback;
        user_data_ = user_data;
    }
    
    /**
     * @brief 设置错误回调
     */
    void setErrorCallback(ErrorCallback callback, void* user_data = nullptr) {
        on_error_ = callback;
        user_data_ = user_data;
    }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint64_t bytes_sent;
        uint64_t bytes_received;
        uint32_t messages_sent;
        uint32_t messages_received;
        uint32_t reconnect_count;
        int64_t last_activity_ms;
    };
    
    Stats getStats() const { return stats_; }
    
private:
    WSState state_;
    WebSocketConfig config_;
    Stats stats_;
    void* user_data_;
    
    // 回调函数
    ConnectCallback on_connected_;
    DisconnectCallback on_disconnected_;
    MessageCallback on_message_;
    BinaryCallback on_binary_;
    ErrorCallback on_error_;
    
#ifdef ESP_PLATFORM
    void* client_handle_;  // esp_websocket_client_handle_t
    
    /**
     * @brief WebSocket 事件处理器
     */
    static void event_handler(void* handler_args, 
                             esp_event_base_t base,
                             int32_t event_id, 
                             void* event_data);
#endif
    
    /**
     * @brief 处理接收到的数据
     */
    void handleData(const uint8_t* data, size_t length, bool is_binary);
    
    /**
     * @brief 自动重连逻辑
     */
    void attemptReconnect();
    
    /**
     * @brief 心跳任务
     */
    void heartbeatTask();
};

#endif // WEBSOCKET_CLIENT_H
