/**
 * @file mqtt_client.h
 * @brief MQTT 客户端 - 可靠消息传递
 * 
 * 设计思路:
 * - 用于可靠的状态同步 (设备状态上报)
 * - 支持发布/订阅模式
 * - QoS 等级保证消息可靠性
 * 
 * 适用场景:
 * - 设备状态上报
 * - 配置下发
 * - 遗嘱消息 (设备离线通知)
 * - IoT 生态集成
 * 
 * QoS 等级:
 * - QoS 0: 最多一次 (可能丢失)
 * - QoS 1: 至少一次 (可能重复)
 * - QoS 2: 恰好一次 (保证唯一)
 * 
 * @date 2025-12-29
 */

#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <string>
#include <map>
#include <vector>
#include <stdint.h>

/**
 * @brief MQTT 连接状态
 */
enum class MQTTState {
    DISCONNECTED = 0,   // 未连接
    CONNECTING = 1,     // 连接中
    CONNECTED = 2,      // 已连接
    ERROR = 3           // 错误
};

/**
 * @brief MQTT QoS 等级
 */
enum class MQTTQoS {
    AT_MOST_ONCE = 0,   // QoS 0
    AT_LEAST_ONCE = 1,  // QoS 1
    EXACTLY_ONCE = 2    // QoS 2
};

/**
 * @brief MQTT 消息
 */
struct MQTTMessage {
    std::string topic;      // 主题
    std::string payload;    // 负载
    MQTTQoS qos;           // QoS 等级
    bool retain;           // 是否保留
    
    MQTTMessage() : qos(MQTTQoS::AT_MOST_ONCE), retain(false) {}
};

/**
 * @brief MQTT 配置
 */
struct MQTTConfig {
    std::string broker_url;     // Broker URL (mqtt://host:port)
    std::string client_id;      // 客户端 ID
    std::string username;       // 用户名
    std::string password;       // 密码
    
    // 遗嘱消息 (客户端异常断开时发送)
    std::string lwt_topic;      // 遗嘱主题
    std::string lwt_message;    // 遗嘱消息
    MQTTQoS lwt_qos;           // 遗嘱 QoS
    
    // 连接参数
    int keepalive_sec;          // 心跳间隔 (秒)
    bool clean_session;         // 清理会话
    bool auto_reconnect;        // 自动重连
    int reconnect_timeout_ms;   // 重连超时 (毫秒)
    
    MQTTConfig() :
        broker_url(""),
        client_id("robotdog"),
        username(""),
        password(""),
        lwt_topic(""),
        lwt_message(""),
        lwt_qos(MQTTQoS::AT_LEAST_ONCE),
        keepalive_sec(60),
        clean_session(true),
        auto_reconnect(true),
        reconnect_timeout_ms(5000) {}
};

/**
 * @brief MQTT 客户端
 * 
 * 特点:
 * - 发布/订阅模式
 * - 多级 QoS 保证
 * - 遗嘱消息支持
 * - 自动重连
 * - 主题通配符 (+, #)
 */
class MQTTClient {
public:
    // 回调函数类型
    typedef void (*ConnectCallback)(void* user_data);
    typedef void (*DisconnectCallback)(void* user_data);
    typedef void (*MessageCallback)(void* user_data, const char* topic, 
                                   const char* payload, size_t length);
    typedef void (*ErrorCallback)(void* user_data, const char* error);
    
    MQTTClient();
    ~MQTTClient();
    
    /**
     * @brief 初始化 MQTT 客户端
     */
    bool init(const MQTTConfig& config);
    
    /**
     * @brief 连接到 Broker
     */
    bool connect();
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const { return state_ == MQTTState::CONNECTED; }
    
    /**
     * @brief 获取当前状态
     */
    MQTTState getState() const { return state_; }
    
    /**
     * @brief 发布消息
     * @param topic 主题
     * @param payload 负载
     * @param qos QoS 等级
     * @param retain 是否保留
     * @return 成功返回消息 ID，失败返回 -1
     */
    int publish(const std::string& topic, const std::string& payload,
               MQTTQoS qos = MQTTQoS::AT_MOST_ONCE, bool retain = false);
    
    /**
     * @brief 发布二进制消息
     */
    int publishBinary(const std::string& topic, const uint8_t* data, size_t length,
                     MQTTQoS qos = MQTTQoS::AT_MOST_ONCE, bool retain = false);
    
    /**
     * @brief 订阅主题
     * @param topic 主题 (支持 + 和 # 通配符)
     * @param qos QoS 等级
     * @return 成功返回 true
     */
    bool subscribe(const std::string& topic, MQTTQoS qos = MQTTQoS::AT_MOST_ONCE);
    
    /**
     * @brief 取消订阅
     */
    bool unsubscribe(const std::string& topic);
    
    /**
     * @brief 设置连接回调
     */
    void setConnectCallback(ConnectCallback callback, void* user_data = nullptr) {
        on_connect_ = callback;
        connect_user_data_ = user_data;
    }
    
    /**
     * @brief 设置断开回调
     */
    void setDisconnectCallback(DisconnectCallback callback, void* user_data = nullptr) {
        on_disconnect_ = callback;
        disconnect_user_data_ = user_data;
    }
    
    /**
     * @brief 设置消息回调
     */
    void setMessageCallback(MessageCallback callback, void* user_data = nullptr) {
        on_message_ = callback;
        message_user_data_ = user_data;
    }
    
    /**
     * @brief 设置错误回调
     */
    void setErrorCallback(ErrorCallback callback, void* user_data = nullptr) {
        on_error_ = callback;
        error_user_data_ = user_data;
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
    };
    
    Stats getStats() const { return stats_; }
    
private:
    MQTTState state_;
    MQTTConfig config_;
    Stats stats_;
    
    // 回调函数
    ConnectCallback on_connect_;
    DisconnectCallback on_disconnect_;
    MessageCallback on_message_;
    ErrorCallback on_error_;
    void* connect_user_data_;
    void* disconnect_user_data_;
    void* message_user_data_;
    void* error_user_data_;
    
    // 订阅列表
    std::vector<std::string> subscriptions_;
    
#ifdef ESP_PLATFORM
    void* mqtt_handle_;
#endif
    
    /**
     * @brief MQTT 事件处理器
     */
    static void eventHandler(void* handler_args, void* base, 
                            int32_t event_id, void* event_data);
    
    // 友元函数
    friend void mqttErrorHandler(void* user_data, const char* error);
};

#endif // MQTT_CLIENT_H
