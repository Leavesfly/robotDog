/**
 * @file mqtt_client.cpp
 * @brief MQTT 客户端实现
 */

#include "mqtt_client.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "mqtt_client.h"
static const char* TAG = "MQTT";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][MQTT] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][MQTT] " fmt "\n", ##__VA_ARGS__)
#endif

// 前向声明
void mqttErrorHandler(void* user_data, const char* error);

MQTTClient::MQTTClient() :
    state_(MQTTState::DISCONNECTED),
    on_connect_(nullptr),
    on_disconnect_(nullptr),
    on_message_(nullptr),
    on_error_(nullptr),
    connect_user_data_(nullptr),
    disconnect_user_data_(nullptr),
    message_user_data_(nullptr),
    error_user_data_(nullptr)
#ifdef ESP_PLATFORM
    , mqtt_handle_(nullptr)
#endif
{
    memset(&stats_, 0, sizeof(stats_));
}

MQTTClient::~MQTTClient() {
    disconnect();
}

bool MQTTClient::init(const MQTTConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing MQTT client");
    LOG_INFO("  Broker: %s", config_.broker_url.c_str());
    LOG_INFO("  Client ID: %s", config_.client_id.c_str());
    LOG_INFO("  Keepalive: %d sec", config_.keepalive_sec);
    
    return true;
}

bool MQTTClient::connect() {
    if (state_ == MQTTState::CONNECTED) {
        return true;
    }
    
    LOG_INFO("Connecting to MQTT broker...");
    state_ = MQTTState::CONNECTING;
    
#ifdef ESP_PLATFORM
    // ESP-IDF MQTT 客户端配置
    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.uri = config_.broker_url.c_str();
    
    if (!config_.username.empty()) {
        mqtt_cfg.credentials.username = config_.username.c_str();
        mqtt_cfg.credentials.authentication.password = config_.password.c_str();
    }
    
    mqtt_cfg.credentials.client_id = config_.client_id.c_str();
    mqtt_cfg.session.keepalive = config_.keepalive_sec;
    mqtt_cfg.session.disable_clean_session = !config_.clean_session;
    
    // 设置遗嘱消息
    if (!config_.lwt_topic.empty()) {
        mqtt_cfg.session.last_will.topic = config_.lwt_topic.c_str();
        mqtt_cfg.session.last_will.msg = config_.lwt_message.c_str();
        mqtt_cfg.session.last_will.msg_len = config_.lwt_message.length();
        mqtt_cfg.session.last_will.qos = (int)config_.lwt_qos;
        mqtt_cfg.session.last_will.retain = true;
    }
    
    // 创建客户端
    mqtt_handle_ = esp_mqtt_client_init(&mqtt_cfg);
    if (!mqtt_handle_) {
        LOG_ERROR("Failed to create MQTT client");
        state_ = MQTTState::ERROR;
        return false;
    }
    
    // 注册事件处理器
    esp_mqtt_client_register_event((esp_mqtt_client_handle_t)mqtt_handle_, 
                                   MQTT_EVENT_ANY, eventHandler, this);
    
    // 启动客户端
    esp_err_t err = esp_mqtt_client_start((esp_mqtt_client_handle_t)mqtt_handle_);
    if (err != ESP_OK) {
        LOG_ERROR("Failed to start MQTT client: %d", err);
        state_ = MQTTState::ERROR;
        return false;
    }
#else
    // 模拟模式
    state_ = MQTTState::CONNECTED;
    if (on_connect_) {
        on_connect_(connect_user_data_);
    }
#endif
    
    return true;
}

void MQTTClient::disconnect() {
    if (state_ == MQTTState::DISCONNECTED) {
        return;
    }
    
    LOG_INFO("Disconnecting from MQTT broker...");
    
#ifdef ESP_PLATFORM
    if (mqtt_handle_) {
        esp_mqtt_client_stop((esp_mqtt_client_handle_t)mqtt_handle_);
        esp_mqtt_client_destroy((esp_mqtt_client_handle_t)mqtt_handle_);
        mqtt_handle_ = nullptr;
    }
#endif
    
    state_ = MQTTState::DISCONNECTED;
    subscriptions_.clear();
    
    if (on_disconnect_) {
        on_disconnect_(disconnect_user_data_);
    }
    
    LOG_INFO("MQTT disconnected");
}

int MQTTClient::publish(const std::string& topic, const std::string& payload,
                        MQTTQoS qos, bool retain) {
    return publishBinary(topic, (const uint8_t*)payload.c_str(), 
                         payload.length(), qos, retain);
}

int MQTTClient::publishBinary(const std::string& topic, const uint8_t* data, 
                              size_t length, MQTTQoS qos, bool retain) {
    if (!isConnected()) {
        return -1;
    }
    
    int msg_id = -1;
    
#ifdef ESP_PLATFORM
    msg_id = esp_mqtt_client_publish((esp_mqtt_client_handle_t)mqtt_handle_,
                                     topic.c_str(),
                                     (const char*)data, length,
                                     (int)qos, retain ? 1 : 0);
#else
    // 模拟模式
    static int mock_msg_id = 0;
    msg_id = ++mock_msg_id;
    LOG_INFO("Publish to %s: %.*s", topic.c_str(), (int)length, data);
#endif
    
    if (msg_id >= 0) {
        stats_.bytes_sent += length;
        stats_.messages_sent++;
    }
    
    return msg_id;
}

bool MQTTClient::subscribe(const std::string& topic, MQTTQoS qos) {
    if (!isConnected()) {
        return false;
    }
    
    int msg_id = -1;
    
#ifdef ESP_PLATFORM
    msg_id = esp_mqtt_client_subscribe((esp_mqtt_client_handle_t)mqtt_handle_,
                                       topic.c_str(), (int)qos);
#else
    // 模拟模式
    msg_id = 1;
    LOG_INFO("Subscribe to %s", topic.c_str());
#endif
    
    if (msg_id >= 0) {
        subscriptions_.push_back(topic);
        LOG_INFO("Subscribed to: %s", topic.c_str());
        return true;
    }
    
    return false;
}

bool MQTTClient::unsubscribe(const std::string& topic) {
    if (!isConnected()) {
        return false;
    }
    
    int msg_id = -1;
    
#ifdef ESP_PLATFORM
    msg_id = esp_mqtt_client_unsubscribe((esp_mqtt_client_handle_t)mqtt_handle_,
                                         topic.c_str());
#else
    msg_id = 1;
    LOG_INFO("Unsubscribe from %s", topic.c_str());
#endif
    
    if (msg_id >= 0) {
        // 从订阅列表中移除
        for (size_t i = 0; i < subscriptions_.size(); i++) {
            if (subscriptions_[i] == topic) {
                subscriptions_.erase(subscriptions_.begin() + i);
                break;
            }
        }
        LOG_INFO("Unsubscribed from: %s", topic.c_str());
        return true;
    }
    
    return false;
}

#ifdef ESP_PLATFORM
void MQTTClient::eventHandler(void* handler_args, void* base,
                              int32_t event_id, void* event_data) {
    MQTTClient* self = (MQTTClient*)handler_args;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    
    switch (event_id) {
        case MQTT_EVENT_CONNECTED:
            LOG_INFO("MQTT connected");
            self->state_ = MQTTState::CONNECTED;
            if (self->on_connect_) {
                self->on_connect_(self->connect_user_data_);
            }
            break;
            
        case MQTT_EVENT_DISCONNECTED:
            LOG_INFO("MQTT disconnected");
            self->state_ = MQTTState::DISCONNECTED;
            if (self->on_disconnect_) {
                self->on_disconnect_(self->disconnect_user_data_);
            }
            
            // 自动重连
            if (self->config_.auto_reconnect) {
                self->stats_.reconnect_count++;
            }
            break;
            
        case MQTT_EVENT_SUBSCRIBED:
            LOG_INFO("MQTT subscribed, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_UNSUBSCRIBED:
            LOG_INFO("MQTT unsubscribed, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_PUBLISHED:
            LOG_INFO("MQTT published, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_DATA:
            if (self->on_message_) {
                // 确保 topic 以 null 结尾
                char* topic = (char*)malloc(event->topic_len + 1);
                if (topic) {
                    memcpy(topic, event->topic, event->topic_len);
                    topic[event->topic_len] = '\0';
                    
                    self->on_message_(self->message_user_data_,
                                     topic,
                                     event->data,
                                     event->data_len);
                    
                    self->stats_.bytes_received += event->data_len;
                    self->stats_.messages_received++;
                    
                    free(topic);
                }
            }
            break;
            
        case MQTT_EVENT_ERROR:
            LOG_ERROR("MQTT error");
            self->state_ = MQTTState::ERROR;
            if (self->on_error_) {
                self->on_error_(self->error_user_data_, "MQTT error");
            }
            break;
            
        default:
            break;
    }
}
#else
void MQTTClient::eventHandler(void* handler_args, void* base,
                              int32_t event_id, void* event_data) {
    (void)handler_args;
    (void)base;
    (void)event_id;
    (void)event_data;
}
#endif

void mqttErrorHandler(void* user_data, const char* error) {
    MQTTClient* self = (MQTTClient*)user_data;
    (void)self;
    LOG_ERROR("MQTT error: %s", error);
}
