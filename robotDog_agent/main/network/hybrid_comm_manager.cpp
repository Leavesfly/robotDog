/**
 * @file hybrid_comm_manager.cpp
 * @brief 混合通信管理器实现
 */

#include "hybrid_comm_manager.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "HybridComm";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][HybridComm] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[WARN][HybridComm] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][HybridComm] " fmt "\n", ##__VA_ARGS__)
#endif

HybridCommManager::HybridCommManager() :
    ws_connected_(false),
    udp_connected_(false),
    mqtt_connected_(false),
    on_message_(nullptr),
    on_status_(nullptr),
    on_error_(nullptr),
    message_user_data_(nullptr),
    status_user_data_(nullptr),
    error_user_data_(nullptr)
{
    memset(&stats_, 0, sizeof(stats_));
}

HybridCommManager::~HybridCommManager() {
    disconnectAll();
}

bool HybridCommManager::init(const HybridCommConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing Hybrid Communication Manager");
    LOG_INFO("  WebSocket: %s", config_.enable_websocket ? "enabled" : "disabled");
    LOG_INFO("  UDP: %s", config_.enable_udp ? "enabled" : "disabled");
    LOG_INFO("  MQTT: %s", config_.enable_mqtt ? "enabled" : "disabled");
    LOG_INFO("  Fallback: %s", config_.enable_fallback ? "enabled" : "disabled");
    
    // 初始化 WebSocket
    if (config_.enable_websocket && !config_.ws_url.empty()) {
        ws_client_.setMessageCallback(handleWSMessage, this);
        ws_client_.setConnectCallback(handleWSConnect, this);
        // 注意: DisconnectCallback 需要三个参数
        ws_client_.setDisconnectCallback(handleWSDisconnectFull, this);
        LOG_INFO("  WS URL: %s", config_.ws_url.c_str());
    }
    
    // 初始化 UDP
    if (config_.enable_udp) {
        UDPConfig udp_config;
        udp_config.remote_ip = config_.udp_remote_ip;
        udp_config.remote_port = config_.udp_remote_port;
        udp_config.local_port = config_.udp_local_port;
        
        if (udp_client_.init(udp_config)) {
            udp_client_.setDataCallback(handleUDPData, this);
            LOG_INFO("  UDP Remote: %s:%d", config_.udp_remote_ip.c_str(), 
                     config_.udp_remote_port);
        }
    }
    
    // 初始化 MQTT
    if (config_.enable_mqtt && !config_.mqtt_broker.empty()) {
        MQTTConfig mqtt_config;
        mqtt_config.broker_url = config_.mqtt_broker;
        mqtt_config.client_id = config_.mqtt_client_id;
        mqtt_config.username = config_.mqtt_username;
        mqtt_config.password = config_.mqtt_password;
        mqtt_config.auto_reconnect = true;
        
        // 设置遗嘱消息
        mqtt_config.lwt_topic = config_.mqtt_topic_prefix + "status";
        mqtt_config.lwt_message = "{\"status\":\"offline\"}";
        
        if (mqtt_client_.init(mqtt_config)) {
            mqtt_client_.setMessageCallback(handleMQTTMessage, this);
            mqtt_client_.setConnectCallback(handleMQTTConnect, this);
            mqtt_client_.setDisconnectCallback(handleMQTTDisconnect, this);
            LOG_INFO("  MQTT Broker: %s", config_.mqtt_broker.c_str());
        }
    }
    
    LOG_INFO("Hybrid Communication Manager initialized");
    return true;
}

bool HybridCommManager::connectAll() {
    LOG_INFO("Connecting all protocols...");
    
    bool any_success = false;
    
    // 连接 WebSocket
    if (config_.enable_websocket && !config_.ws_url.empty()) {
        WebSocketConfig ws_config;
        ws_config.auto_reconnect = true;
        
        if (ws_client_.connect(config_.ws_url, ws_config)) {
            LOG_INFO("WebSocket connected");
            any_success = true;
        } else {
            LOG_WARN("WebSocket connection failed");
        }
    }
    
    // 打开 UDP
    if (config_.enable_udp) {
        if (udp_client_.open()) {
            udp_connected_ = true;
            udp_client_.startAsyncReceive();
            LOG_INFO("UDP opened on port %d", udp_client_.getLocalPort());
            any_success = true;
        } else {
            LOG_WARN("UDP open failed");
        }
    }
    
    // 连接 MQTT
    if (config_.enable_mqtt && !config_.mqtt_broker.empty()) {
        if (mqtt_client_.connect()) {
            LOG_INFO("MQTT connecting...");
            any_success = true;
        } else {
            LOG_WARN("MQTT connection failed");
        }
    }
    
    return any_success;
}

void HybridCommManager::disconnectAll() {
    LOG_INFO("Disconnecting all protocols...");
    
    // 断开 WebSocket
    if (ws_client_.isConnected()) {
        ws_client_.disconnect();
    }
    ws_connected_ = false;
    
    // 关闭 UDP
    if (udp_client_.isOpen()) {
        udp_client_.close();
    }
    udp_connected_ = false;
    
    // 断开 MQTT
    if (mqtt_client_.isConnected()) {
        // 发送离线状态
        mqtt_client_.publish(config_.mqtt_topic_prefix + "status",
                            "{\"status\":\"offline\"}", 
                            MQTTQoS::AT_LEAST_ONCE, true);
        mqtt_client_.disconnect();
    }
    mqtt_connected_ = false;
    
    LOG_INFO("All protocols disconnected");
}

bool HybridCommManager::isConnected(CommProtocol protocol) const {
    switch (protocol) {
        case COMM_WEBSOCKET:
            return ws_connected_;
        case COMM_UDP:
            return udp_connected_;
        case COMM_MQTT:
            return mqtt_connected_;
        default:
            return false;
    }
}

bool HybridCommManager::isAnyConnected() const {
    return ws_connected_ || udp_connected_ || mqtt_connected_;
}

CommProtocol HybridCommManager::selectProtocol(MessageType type) const {
    switch (type) {
        case MSG_CONTROL_REALTIME:
            // 实时控制: UDP > WS > MQTT
            if (udp_connected_) return COMM_UDP;
            if (ws_connected_) return COMM_WEBSOCKET;
            if (mqtt_connected_) return COMM_MQTT;
            break;
            
        case MSG_AUDIO_STREAM:
            // 音频流: WS only
            if (ws_connected_) return COMM_WEBSOCKET;
            break;
            
        case MSG_TEXT_CHAT:
            // 文本对话: WS > MQTT
            if (ws_connected_) return COMM_WEBSOCKET;
            if (mqtt_connected_) return COMM_MQTT;
            break;
            
        case MSG_STATUS_REPORT:
            // 状态上报: MQTT > WS
            if (mqtt_connected_) return COMM_MQTT;
            if (ws_connected_) return COMM_WEBSOCKET;
            break;
            
        case MSG_CONFIG_SYNC:
            // 配置同步: MQTT > WS
            if (mqtt_connected_) return COMM_MQTT;
            if (ws_connected_) return COMM_WEBSOCKET;
            break;
            
        case MSG_BINARY_DATA:
        case MSG_COMMAND:
            // 通用: WS > MQTT > UDP
            if (ws_connected_) return COMM_WEBSOCKET;
            if (mqtt_connected_) return COMM_MQTT;
            if (udp_connected_) return COMM_UDP;
            break;
            
        case MSG_HEARTBEAT:
            // 心跳: UDP > WS
            if (udp_connected_) return COMM_UDP;
            if (ws_connected_) return COMM_WEBSOCKET;
            break;
    }
    
    return COMM_AUTO;  // 无可用协议
}

CommProtocol HybridCommManager::getFallbackProtocol(CommProtocol primary) const {
    switch (primary) {
        case COMM_UDP:
            if (ws_connected_) return COMM_WEBSOCKET;
            if (mqtt_connected_) return COMM_MQTT;
            break;
        case COMM_WEBSOCKET:
            if (mqtt_connected_) return COMM_MQTT;
            if (udp_connected_) return COMM_UDP;
            break;
        case COMM_MQTT:
            if (ws_connected_) return COMM_WEBSOCKET;
            break;
        default:
            break;
    }
    return COMM_AUTO;  // 无备选
}

bool HybridCommManager::send(MessageType type, const uint8_t* data, size_t length) {
    CommProtocol protocol = selectProtocol(type);
    
    if (protocol == COMM_AUTO) {
        LOG_ERROR("No available protocol for message type %d", (int)type);
        return false;
    }
    
    bool success = sendVia(protocol, data, length);
    
    // 故障转移
    if (!success && config_.enable_fallback) {
        CommProtocol fallback = getFallbackProtocol(protocol);
        if (fallback != COMM_AUTO) {
            LOG_WARN("Primary protocol failed, trying fallback");
            success = sendVia(fallback, data, length);
            if (success) {
                stats_.fallback_count++;
            }
        }
    }
    
    return success;
}

bool HybridCommManager::sendVia(CommProtocol protocol, const uint8_t* data, size_t length) {
    bool success = false;
    
    switch (protocol) {
        case COMM_UDP:
            if (udp_connected_) {
                int sent = udp_client_.send(data, length);
                success = (sent > 0);
                if (success) stats_.udp_messages++;
            }
            break;
            
        case COMM_WEBSOCKET:
            if (ws_connected_) {
                success = ws_client_.sendBinary(data, length);
                if (success) stats_.ws_messages++;
            }
            break;
            
        case COMM_MQTT:
            if (mqtt_connected_) {
                std::string topic = config_.mqtt_topic_prefix + "data";
                int msg_id = mqtt_client_.publishBinary(topic, data, length,
                                                        MQTTQoS::AT_LEAST_ONCE);
                success = (msg_id >= 0);
                if (success) stats_.mqtt_messages++;
            }
            break;
            
        default:
            break;
    }
    
    if (success) {
        stats_.total_bytes_sent += length;
    }
    
    return success;
}

bool HybridCommManager::sendText(MessageType type, const std::string& text) {
    return send(type, (const uint8_t*)text.c_str(), text.length());
}

bool HybridCommManager::sendRealtimeControl(const uint8_t* data, size_t length) {
    // 实时控制强制使用 UDP
    if (udp_connected_) {
        int sent = udp_client_.send(data, length);
        if (sent > 0) {
            stats_.udp_messages++;
            stats_.total_bytes_sent += length;
            return true;
        }
    }
    
    // 降级到 WebSocket
    if (ws_connected_) {
        bool success = ws_client_.sendBinary(data, length);
        if (success) {
            stats_.ws_messages++;
            stats_.total_bytes_sent += length;
            stats_.fallback_count++;
        }
        return success;
    }
    
    return false;
}

bool HybridCommManager::publishStatus(const std::string& subtopic, 
                                      const std::string& payload) {
    if (!mqtt_connected_) {
        LOG_WARN("MQTT not connected, cannot publish status");
        return false;
    }
    
    std::string topic = config_.mqtt_topic_prefix + subtopic;
    int msg_id = mqtt_client_.publish(topic, payload, 
                                      MQTTQoS::AT_LEAST_ONCE, true);
    
    if (msg_id >= 0) {
        stats_.mqtt_messages++;
        stats_.total_bytes_sent += payload.length();
        return true;
    }
    
    return false;
}

// ===== 回调处理 =====

// WebSocket 断开回调 (完整签名)
void HybridCommManager::handleWSDisconnectFull(void* user_data, int code, const char* reason) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    (void)code;
    (void)reason;
    self->ws_connected_ = false;
    
    LOG_INFO("WebSocket disconnected (code=%d)", code);
    
    if (self->on_status_) {
        self->on_status_(self->status_user_data_, COMM_WEBSOCKET, false);
    }
}

void HybridCommManager::handleWSMessage(void* user_data, const char* msg, size_t len) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    
    self->stats_.total_bytes_received += len;
    
    if (self->on_message_) {
        self->on_message_(self->message_user_data_, MSG_BINARY_DATA,
                         (const uint8_t*)msg, len, COMM_WEBSOCKET);
    }
}

void HybridCommManager::handleUDPData(void* user_data, const uint8_t* data, 
                                      size_t len, const char* ip, int port) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    (void)ip;
    (void)port;
    
    self->stats_.total_bytes_received += len;
    
    if (self->on_message_) {
        self->on_message_(self->message_user_data_, MSG_CONTROL_REALTIME,
                         data, len, COMM_UDP);
    }
}

void HybridCommManager::handleMQTTMessage(void* user_data, const char* topic,
                                          const char* payload, size_t len) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    (void)topic;
    
    self->stats_.total_bytes_received += len;
    
    if (self->on_message_) {
        self->on_message_(self->message_user_data_, MSG_CONFIG_SYNC,
                         (const uint8_t*)payload, len, COMM_MQTT);
    }
}

void HybridCommManager::handleWSConnect(void* user_data) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    self->ws_connected_ = true;
    
    LOG_INFO("WebSocket connected");
    
    if (self->on_status_) {
        self->on_status_(self->status_user_data_, COMM_WEBSOCKET, true);
    }
}

void HybridCommManager::handleMQTTConnect(void* user_data) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    self->mqtt_connected_ = true;
    
    LOG_INFO("MQTT connected");
    
    // 发布上线状态
    self->publishStatus("status", "{\"status\":\"online\"}");
    
    // 订阅命令主题
    std::string cmd_topic = self->config_.mqtt_topic_prefix + "command/#";
    self->mqtt_client_.subscribe(cmd_topic, MQTTQoS::AT_LEAST_ONCE);
    
    if (self->on_status_) {
        self->on_status_(self->status_user_data_, COMM_MQTT, true);
    }
}

void HybridCommManager::handleMQTTDisconnect(void* user_data) {
    HybridCommManager* self = (HybridCommManager*)user_data;
    self->mqtt_connected_ = false;
    
    LOG_INFO("MQTT disconnected");
    
    if (self->on_status_) {
        self->on_status_(self->status_user_data_, COMM_MQTT, false);
    }
}
