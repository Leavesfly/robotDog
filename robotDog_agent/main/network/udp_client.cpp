/**
 * @file udp_client.cpp
 * @brief UDP 客户端实现
 */

#include "udp_client.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static const char* TAG = "UDP";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#define LOG_INFO(fmt, ...) printf("[INFO][UDP] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][UDP] " fmt "\n", ##__VA_ARGS__)
#endif

UDPClient::UDPClient() :
    state_(UDPState::CLOSED),
    socket_fd_(-1),
    local_port_(0),
    async_running_(false),
    on_data_(nullptr),
    on_error_(nullptr),
    data_user_data_(nullptr),
    error_user_data_(nullptr)
#ifdef ESP_PLATFORM
    , recv_task_handle_(nullptr)
#endif
{
    memset(&stats_, 0, sizeof(stats_));
}

UDPClient::~UDPClient() {
    close();
}

bool UDPClient::init(const UDPConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing UDP client");
    LOG_INFO("  Remote: %s:%d", config_.remote_ip.c_str(), config_.remote_port);
    LOG_INFO("  Local port: %d", config_.local_port);
    
    return true;
}

bool UDPClient::open() {
    if (state_ == UDPState::OPEN) {
        return true;
    }
    
    // 创建 UDP 套接字
    socket_fd_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_fd_ < 0) {
        LOG_ERROR("Failed to create socket");
        state_ = UDPState::ERROR;
        return false;
    }
    
    // 设置接收超时
    struct timeval timeout;
    timeout.tv_sec = config_.recv_timeout_ms / 1000;
    timeout.tv_usec = (config_.recv_timeout_ms % 1000) * 1000;
    setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    
    // 设置缓冲区大小
    setsockopt(socket_fd_, SOL_SOCKET, SO_RCVBUF, 
               &config_.recv_buffer_size, sizeof(config_.recv_buffer_size));
    setsockopt(socket_fd_, SOL_SOCKET, SO_SNDBUF, 
               &config_.send_buffer_size, sizeof(config_.send_buffer_size));
    
    // 启用广播
    if (config_.broadcast) {
        int broadcast_enable = 1;
        setsockopt(socket_fd_, SOL_SOCKET, SO_BROADCAST, 
                   &broadcast_enable, sizeof(broadcast_enable));
    }
    
    // 绑定本地地址
    struct sockaddr_in local_addr;
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = htons(config_.local_port);
    
    if (config_.local_ip.empty()) {
        local_addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, config_.local_ip.c_str(), &local_addr.sin_addr);
    }
    
    if (bind(socket_fd_, (struct sockaddr*)&local_addr, sizeof(local_addr)) < 0) {
        LOG_ERROR("Failed to bind socket");
#ifdef ESP_PLATFORM
        ::close(socket_fd_);
#else
        ::close(socket_fd_);
#endif
        socket_fd_ = -1;
        state_ = UDPState::ERROR;
        return false;
    }
    
    // 获取实际绑定的端口
    socklen_t addr_len = sizeof(local_addr);
    getsockname(socket_fd_, (struct sockaddr*)&local_addr, &addr_len);
    local_port_ = ntohs(local_addr.sin_port);
    
    state_ = UDPState::OPEN;
    LOG_INFO("UDP socket opened on port %d", local_port_);
    return true;
}

void UDPClient::close() {
    if (state_ == UDPState::CLOSED) {
        return;
    }
    
    stopAsyncReceive();
    
    if (socket_fd_ >= 0) {
#ifdef ESP_PLATFORM
        ::close(socket_fd_);
#else
        ::close(socket_fd_);
#endif
        socket_fd_ = -1;
    }
    
    state_ = UDPState::CLOSED;
    LOG_INFO("UDP socket closed");
}

int UDPClient::send(const uint8_t* data, size_t length) {
    if (!isOpen() || config_.remote_ip.empty()) {
        return -1;
    }
    return sendTo(data, length, config_.remote_ip, config_.remote_port);
}

int UDPClient::sendTo(const uint8_t* data, size_t length,
                      const std::string& remote_ip, int remote_port) {
    if (!isOpen()) {
        return -1;
    }
    
    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(remote_port);
    inet_pton(AF_INET, remote_ip.c_str(), &dest_addr.sin_addr);
    
    int sent = sendto(socket_fd_, data, length, 0,
                     (struct sockaddr*)&dest_addr, sizeof(dest_addr));
    
    if (sent > 0) {
        stats_.bytes_sent += sent;
        stats_.packets_sent++;
    } else {
        stats_.send_errors++;
    }
    
    return sent;
}

int UDPClient::broadcast(const uint8_t* data, size_t length, int port) {
    if (!isOpen() || !config_.broadcast) {
        return -1;
    }
    
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;
    
    int sent = sendto(socket_fd_, data, length, 0,
                     (struct sockaddr*)&broadcast_addr, sizeof(broadcast_addr));
    
    if (sent > 0) {
        stats_.bytes_sent += sent;
        stats_.packets_sent++;
    } else {
        stats_.send_errors++;
    }
    
    return sent;
}

int UDPClient::receive(uint8_t* buffer, size_t max_length,
                       std::string& remote_ip, int& remote_port) {
    if (!isOpen()) {
        return -1;
    }
    
    struct sockaddr_in src_addr;
    socklen_t addr_len = sizeof(src_addr);
    
    int received = recvfrom(socket_fd_, buffer, max_length, 0,
                           (struct sockaddr*)&src_addr, &addr_len);
    
    if (received > 0) {
        char ip_str[16];
        inet_ntop(AF_INET, &src_addr.sin_addr, ip_str, sizeof(ip_str));
        remote_ip = ip_str;
        remote_port = ntohs(src_addr.sin_port);
        
        stats_.bytes_received += received;
        stats_.packets_received++;
    } else if (received < 0) {
        stats_.recv_errors++;
    }
    
    return received;
}

bool UDPClient::startAsyncReceive() {
    if (!isOpen() || async_running_) {
        return false;
    }
    
    async_running_ = true;
    
#ifdef ESP_PLATFORM
    xTaskCreate(asyncReceiveTask, "udp_recv", 4096, this, 5, 
                (TaskHandle_t*)&recv_task_handle_);
#endif
    
    LOG_INFO("Async receive started");
    return true;
}

void UDPClient::stopAsyncReceive() {
    if (!async_running_) {
        return;
    }
    
    async_running_ = false;
    
#ifdef ESP_PLATFORM
    if (recv_task_handle_) {
        vTaskDelay(pdMS_TO_TICKS(200));  // 等待任务退出
        recv_task_handle_ = nullptr;
    }
#endif
    
    LOG_INFO("Async receive stopped");
}

void UDPClient::asyncReceiveTask(void* param) {
    UDPClient* self = (UDPClient*)param;
    uint8_t buffer[1500];
    
    while (self->async_running_) {
        std::string remote_ip;
        int remote_port;
        
        int received = self->receive(buffer, sizeof(buffer), remote_ip, remote_port);
        
        if (received > 0 && self->on_data_) {
            self->on_data_(self->data_user_data_, buffer, received,
                          remote_ip.c_str(), remote_port);
        }
        
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(1));  // 短暂让出 CPU
#endif
    }
    
#ifdef ESP_PLATFORM
    vTaskDelete(NULL);
#endif
}
