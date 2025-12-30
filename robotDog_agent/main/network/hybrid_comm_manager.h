/**
 * @file hybrid_comm_manager.h
 * @brief 混合通信管理器 - 智能协议选择
 * 
 * 设计思路:
 * - 根据消息类型自动选择最佳协议
 * - 统一的发送/接收接口
 * - 故障转移和冗余通信
 * 
 * 协议选择策略:
 * 消息类型           首选协议    备选协议    原因
 * 实时控制命令       UDP         WS         延迟最低，可丢包
 * 音频流             WS          -          双向流式
 * 状态上报           MQTT        WS         可靠性高，支持离线缓存
 * 配置下发           MQTT        WS         需要确保到达
 * 文本对话           WS          MQTT       实时双向
 * 
 * 架构:
 *                    ┌─────────────────────────┐
 *                    │   HybridCommManager     │
 *                    │  (统一接口,智能路由)    │
 *                    └───────────┬─────────────┘
 *          ┌─────────────────────┼─────────────────────┐
 *          │                     │                     │
 *   ┌──────▼──────┐      ┌──────▼──────┐      ┌──────▼──────┐
 *   │  UDPClient  │      │  WSClient   │      │ MQTTClient  │
 *   │  延迟<10ms  │      │  延迟20-50ms│      │ 延迟50-100ms│
 *   └─────────────┘      └─────────────┘      └─────────────┘
 * 
 * @date 2025-12-29
 */

#ifndef HYBRID_COMM_MANAGER_H
#define HYBRID_COMM_MANAGER_H

#include <string>
#include <stdint.h>
#include "websocket_client.h"
#include "udp_client.h"
#include "mqtt_client.h"

/**
 * @brief 消息类型
 */
enum MessageType {
    MSG_CONTROL_REALTIME = 0,   // 实时控制 (摇杆、遥控)
    MSG_AUDIO_STREAM = 1,       // 音频流
    MSG_TEXT_CHAT = 2,          // 文本对话
    MSG_STATUS_REPORT = 3,      // 状态上报
    MSG_CONFIG_SYNC = 4,        // 配置同步
    MSG_BINARY_DATA = 5,        // 通用二进制
    MSG_COMMAND = 6,            // 命令 (非实时)
    MSG_HEARTBEAT = 7           // 心跳
};

/**
 * @brief 通信协议
 */
enum CommProtocol {
    COMM_AUTO = 0,       // 自动选择
    COMM_UDP = 1,        // UDP
    COMM_WEBSOCKET = 2,  // WebSocket
    COMM_MQTT = 3        // MQTT
};

/**
 * @brief 混合通信配置
 */
struct HybridCommConfig {
    // WebSocket 配置
    std::string ws_url;
    
    // UDP 配置
    std::string udp_remote_ip;
    int udp_remote_port;
    int udp_local_port;
    
    // MQTT 配置
    std::string mqtt_broker;
    std::string mqtt_client_id;
    std::string mqtt_username;
    std::string mqtt_password;
    std::string mqtt_topic_prefix;  // 主题前缀 (如 robotdog/device_001/)
    
    // 通用配置
    bool enable_udp;
    bool enable_websocket;
    bool enable_mqtt;
    bool enable_fallback;           // 启用故障转移
    
    HybridCommConfig() :
        ws_url(""),
        udp_remote_ip(""),
        udp_remote_port(8888),
        udp_local_port(0),
        mqtt_broker(""),
        mqtt_client_id("robotdog"),
        mqtt_username(""),
        mqtt_password(""),
        mqtt_topic_prefix("robotdog/"),
        enable_udp(true),
        enable_websocket(true),
        enable_mqtt(true),
        enable_fallback(true) {}
};

/**
 * @brief 混合通信管理器
 * 
 * 核心功能:
 * 1. 统一接口: 上层无需关心使用哪种协议
 * 2. 智能选择: 根据消息类型自动选择最佳协议
 * 3. 故障转移: 协议失败时自动切换备选协议
 * 4. 连接管理: 统一管理所有协议的连接状态
 */
class HybridCommManager {
public:
    // 回调函数类型
    typedef void (*MessageCallback)(void* user_data, MessageType type,
                                   const uint8_t* data, size_t length,
                                   CommProtocol protocol);
    typedef void (*StatusCallback)(void* user_data, CommProtocol protocol, 
                                  bool connected);
    typedef void (*ErrorCallback)(void* user_data, const char* error);
    
    HybridCommManager();
    ~HybridCommManager();
    
    /**
     * @brief 初始化混合通信管理器
     */
    bool init(const HybridCommConfig& config);
    
    /**
     * @brief 连接所有启用的协议
     */
    bool connectAll();
    
    /**
     * @brief 断开所有连接
     */
    void disconnectAll();
    
    /**
     * @brief 检查指定协议是否已连接
     */
    bool isConnected(CommProtocol protocol) const;
    
    /**
     * @brief 检查是否有任何协议已连接
     */
    bool isAnyConnected() const;
    
    // ===== 发送接口 =====
    
    /**
     * @brief 发送消息 (自动选择协议)
     * @param type 消息类型
     * @param data 数据
     * @param length 长度
     * @return 成功返回 true
     */
    bool send(MessageType type, const uint8_t* data, size_t length);
    
    /**
     * @brief 发送消息 (指定协议)
     */
    bool sendVia(CommProtocol protocol, const uint8_t* data, size_t length);
    
    /**
     * @brief 发送文本消息
     */
    bool sendText(MessageType type, const std::string& text);
    
    /**
     * @brief 发送实时控制命令 (优化延迟)
     */
    bool sendRealtimeControl(const uint8_t* data, size_t length);
    
    /**
     * @brief 发布状态到 MQTT
     */
    bool publishStatus(const std::string& subtopic, const std::string& payload);
    
    // ===== 回调设置 =====
    
    /**
     * @brief 设置消息回调
     */
    void setMessageCallback(MessageCallback callback, void* user_data = nullptr) {
        on_message_ = callback;
        message_user_data_ = user_data;
    }
    
    /**
     * @brief 设置状态回调
     */
    void setStatusCallback(StatusCallback callback, void* user_data = nullptr) {
        on_status_ = callback;
        status_user_data_ = user_data;
    }
    
    /**
     * @brief 设置错误回调
     */
    void setErrorCallback(ErrorCallback callback, void* user_data = nullptr) {
        on_error_ = callback;
        error_user_data_ = user_data;
    }
    
    // ===== 协议访问 =====
    
    /**
     * @brief 获取 WebSocket 客户端 (高级操作)
     */
    WebSocketClient* getWebSocket() { return &ws_client_; }
    
    /**
     * @brief 获取 UDP 客户端 (高级操作)
     */
    UDPClient* getUDP() { return &udp_client_; }
    
    /**
     * @brief 获取 MQTT 客户端 (高级操作)
     */
    MQTTClient* getMQTT() { return &mqtt_client_; }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint64_t total_bytes_sent;
        uint64_t total_bytes_received;
        uint32_t udp_messages;
        uint32_t ws_messages;
        uint32_t mqtt_messages;
        uint32_t fallback_count;
    };
    
    Stats getStats() const { return stats_; }
    
private:
    HybridCommConfig config_;
    Stats stats_;
    
    // 协议客户端
    WebSocketClient ws_client_;
    UDPClient udp_client_;
    MQTTClient mqtt_client_;
    
    // 连接状态
    bool ws_connected_;
    bool udp_connected_;
    bool mqtt_connected_;
    
    // 回调
    MessageCallback on_message_;
    StatusCallback on_status_;
    ErrorCallback on_error_;
    void* message_user_data_;
    void* status_user_data_;
    void* error_user_data_;
    
    /**
     * @brief 根据消息类型选择最佳协议
     */
    CommProtocol selectProtocol(MessageType type) const;
    
    /**
     * @brief 获取备选协议
     */
    CommProtocol getFallbackProtocol(CommProtocol primary) const;
    
    // ===== 回调处理 =====
    static void handleWSMessage(void* user_data, const char* msg, size_t len);
    static void handleWSDisconnectFull(void* user_data, int code, const char* reason);
    static void handleUDPData(void* user_data, const uint8_t* data, size_t len,
                             const char* ip, int port);
    static void handleMQTTMessage(void* user_data, const char* topic,
                                 const char* payload, size_t len);
    
    static void handleWSConnect(void* user_data);
    static void handleMQTTConnect(void* user_data);
    static void handleMQTTDisconnect(void* user_data);
};

#endif // HYBRID_COMM_MANAGER_H
