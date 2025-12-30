/**
 * @file websocket_client.cpp
 * @brief WebSocket 客户端实现
 */

#include "websocket_client.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_websocket_client.h"
#include "esp_log.h"

static const char* TAG = "WebSocket";
#endif

// ===== 构造和析构 =====

WebSocketClient::WebSocketClient() :
    state_(WSState::DISCONNECTED),
    user_data_(nullptr),
    on_connected_(nullptr),
    on_disconnected_(nullptr),
    on_message_(nullptr),
    on_binary_(nullptr),
    on_error_(nullptr)
#ifdef ESP_PLATFORM
    , client_handle_(nullptr)
#endif
{
    memset(&stats_, 0, sizeof(stats_));
}

WebSocketClient::~WebSocketClient() {
    if (isConnected()) {
        disconnect();
    }
    
#ifdef ESP_PLATFORM
    if (client_handle_) {
        esp_websocket_client_destroy((esp_websocket_client_handle_t)client_handle_);
        client_handle_ = nullptr;
    }
#endif
}

// ===== WebSocket 事件处理 =====

#ifdef ESP_PLATFORM
void WebSocketClient::event_handler(void* handler_args,
                                    esp_event_base_t base,
                                    int32_t event_id,
                                    void* event_data) {
    WebSocketClient* self = (WebSocketClient*)handler_args;
    esp_websocket_event_data_t* data = (esp_websocket_event_data_t*)event_data;
    
    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            ESP_LOGI(TAG, "WebSocket connected");
            self->state_ = WSState::CONNECTED;
            
            if (self->on_connected_) {
                self->on_connected_(self->user_data_);
            }
            break;
            
        case WEBSOCKET_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "WebSocket disconnected");
            self->state_ = WSState::DISCONNECTED;
            
            if (self->on_disconnected_) {
                self->on_disconnected_(self->user_data_, 1000, "Disconnected");
            }
            break;
            
        case WEBSOCKET_EVENT_DATA:
            if (data) {
                // 更新统计
                self->stats_.bytes_received += data->data_len;
                self->stats_.messages_received++;
                
                // 处理数据
                if (data->op_code == 0x01) {
                    // 文本帧
                    if (self->on_message_) {
                        self->on_message_(self->user_data_, 
                                        (const char*)data->data_ptr, 
                                        data->data_len);
                    }
                } else if (data->op_code == 0x02) {
                    // 二进制帧
                    if (self->on_binary_) {
                        self->on_binary_(self->user_data_,
                                       (const uint8_t*)data->data_ptr,
                                       data->data_len);
                    }
                }
            }
            break;
            
        case WEBSOCKET_EVENT_ERROR:
            ESP_LOGE(TAG, "WebSocket error");
            self->state_ = WSState::ERROR;
            
            if (self->on_error_) {
                self->on_error_(self->user_data_, "WebSocket error");
            }
            
            // 尝试重连
            if (self->config_.auto_reconnect) {
                self->attemptReconnect();
            }
            break;
            
        default:
            break;
    }
}
#endif

// ===== 连接管理 =====

bool WebSocketClient::connect(const std::string& url, 
                              const WebSocketConfig& config) {
    if (state_ == WSState::CONNECTED || state_ == WSState::CONNECTING) {
        printf("[WebSocket] Already connected or connecting\n");
        return false;
    }
    
    config_ = config;
    config_.url = url;
    
    printf("[WebSocket] Connecting to %s\n", url.c_str());
    
#ifdef ESP_PLATFORM
    // 配置 WebSocket 客户端
    esp_websocket_client_config_t ws_config = {};
    ws_config.uri = url.c_str();
    ws_config.buffer_size = config_.buffer_size;
    ws_config.task_stack = 4096;
    ws_config.ping_interval_sec = config_.ping_interval_ms / 1000;
    
    // 创建客户端
    client_handle_ = esp_websocket_client_init(&ws_config);
    
    if (!client_handle_) {
        ESP_LOGE(TAG, "Failed to create WebSocket client");
        state_ = WSState::ERROR;
        return false;
    }
    
    // 注册事件处理器
    esp_websocket_register_events((esp_websocket_client_handle_t)client_handle_,
                                 WEBSOCKET_EVENT_ANY,
                                 event_handler,
                                 this);
    
    // 开始连接
    state_ = WSState::CONNECTING;
    esp_err_t err = esp_websocket_client_start((esp_websocket_client_handle_t)client_handle_);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start WebSocket client: %s", esp_err_to_name(err));
        state_ = WSState::ERROR;
        return false;
    }
    
    ESP_LOGI(TAG, "WebSocket client started");
    return true;
    
#else
    // 模拟模式
    printf("[WebSocket] Mock mode: connected to %s\n", url.c_str());
    state_ = WSState::CONNECTED;
    
    if (on_connected_) {
        on_connected_(user_data_);
    }
    
    return true;
#endif
}

void WebSocketClient::disconnect(int code, const std::string& reason) {
    if (state_ == WSState::DISCONNECTED) {
        return;
    }
    
    printf("[WebSocket] Disconnecting (code=%d, reason=%s)\n", 
           code, reason.c_str());
    
    state_ = WSState::CLOSING;
    
#ifdef ESP_PLATFORM
    if (client_handle_) {
        esp_websocket_client_close((esp_websocket_client_handle_t)client_handle_, 
                                   portMAX_DELAY);
        esp_websocket_client_stop((esp_websocket_client_handle_t)client_handle_);
    }
#endif
    
    state_ = WSState::DISCONNECTED;
    
    if (on_disconnected_) {
        on_disconnected_(user_data_, code, reason.c_str());
    }
}

// ===== 数据发送 =====

bool WebSocketClient::sendText(const std::string& message) {
    if (!isConnected()) {
        printf("[WebSocket] Not connected, cannot send text\n");
        return false;
    }
    
#ifdef ESP_PLATFORM
    int sent = esp_websocket_client_send_text(
        (esp_websocket_client_handle_t)client_handle_,
        message.c_str(),
        message.length(),
        portMAX_DELAY
    );
    
    if (sent < 0) {
        ESP_LOGE(TAG, "Failed to send text message");
        return false;
    }
    
    // 更新统计
    stats_.bytes_sent += sent;
    stats_.messages_sent++;
    
    return true;
    
#else
    // 模拟模式
    printf("[WebSocket] Mock send text: %s\n", message.c_str());
    stats_.bytes_sent += message.length();
    stats_.messages_sent++;
    return true;
#endif
}

bool WebSocketClient::sendBinary(const uint8_t* data, size_t length) {
    if (!isConnected()) {
        printf("[WebSocket] Not connected, cannot send binary\n");
        return false;
    }
    
    if (!data || length == 0) {
        return false;
    }
    
#ifdef ESP_PLATFORM
    int sent = esp_websocket_client_send_bin(
        (esp_websocket_client_handle_t)client_handle_,
        (const char*)data,
        length,
        portMAX_DELAY
    );
    
    if (sent < 0) {
        ESP_LOGE(TAG, "Failed to send binary data");
        return false;
    }
    
    // 更新统计
    stats_.bytes_sent += sent;
    stats_.messages_sent++;
    
    return true;
    
#else
    // 模拟模式
    printf("[WebSocket] Mock send binary: %zu bytes\n", length);
    stats_.bytes_sent += length;
    stats_.messages_sent++;
    return true;
#endif
}

bool WebSocketClient::sendPing() {
    if (!isConnected()) {
        return false;
    }
    
#ifdef ESP_PLATFORM
    // ESP WebSocket 客户端会自动发送 Ping
    // 这里可以手动触发
    return true;
#else
    printf("[WebSocket] Mock send ping\n");
    return true;
#endif
}

// ===== 重连逻辑 =====

void WebSocketClient::attemptReconnect() {
    if (!config_.auto_reconnect) {
        return;
    }
    
    if (stats_.reconnect_count >= (uint32_t)config_.max_reconnect_attempts) {
        printf("[WebSocket] Max reconnect attempts reached\n");
        if (on_error_) {
            on_error_(user_data_, "Max reconnect attempts reached");
        }
        return;
    }
    
    printf("[WebSocket] Attempting reconnect (%d/%d)...\n",
           stats_.reconnect_count + 1,
           config_.max_reconnect_attempts);
    
    stats_.reconnect_count++;
    
    // 延迟重连
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(config_.reconnect_interval_ms));
#endif
    
    // 尝试重新连接
    connect(config_.url, config_);
}

void WebSocketClient::heartbeatTask() {
    // 心跳任务 (可以在后台线程中运行)
    while (isConnected()) {
        sendPing();
        
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(config_.ping_interval_ms));
#endif
    }
}
