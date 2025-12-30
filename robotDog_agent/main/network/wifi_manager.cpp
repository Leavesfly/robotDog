/**
 * @file wifi_manager.cpp
 * @brief WiFi管理器实现
 */

#include "wifi_manager.h"
#include <stdio.h>
#include <string.h>
#include <vector>

#ifdef ESP_PLATFORM
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char* TAG = "WiFi";
static EventGroupHandle_t s_wifi_event_group;
static const int WIFI_CONNECTED_BIT = BIT0;
static const int WIFI_FAIL_BIT = BIT1;
static int s_retry_num = 0;

// WiFi事件处理
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data) {
    WiFiManager* manager = (WiFiManager*)arg;
    
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < 10) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "重试连接WiFi (%d/10)", s_retry_num);
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        manager->onDisconnect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "获得IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        manager->onConnect();
    }
}
#endif

// ===== 构造和析构 =====

WiFiManager::WiFiManager() :
    is_initialized_(false),
    status_(WiFiStatus::DISCONNECTED),
    connection_callback_(NULL),
    rssi_(-100)
{
}

WiFiManager::~WiFiManager() {
    if (status_ != WiFiStatus::DISCONNECTED) {
        disconnect();
    }
}

// ===== 初始化 =====

bool WiFiManager::init() {
    if (is_initialized_) {
        printf("[WiFi] 警告: 已经初始化\n");
        return true;
    }
    
    printf("[WiFi] 正在初始化WiFi管理器...\n");
    
#ifdef ESP_PLATFORM
    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化网络接口
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // 创建STA接口
    esp_netif_create_default_wifi_sta();
    
    // 初始化WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // 创建事件组
    s_wifi_event_group = xEventGroupCreate();
    
    // 注册事件处理器
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT,
        ESP_EVENT_ANY_ID,
        &wifi_event_handler,
        this,
        NULL));
    
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        &wifi_event_handler,
        this,
        NULL));
    
    ESP_LOGI(TAG, "WiFi初始化成功");
#else
    printf("[WiFi] 模拟模式: WiFi初始化\n");
#endif
    
    is_initialized_ = true;
    status_ = WiFiStatus::DISCONNECTED;
    
    printf("[WiFi] 初始化完成\n");
    return true;
}

// ===== 连接管理 =====

bool WiFiManager::connect(const std::string& ssid, const std::string& password) {
    if (!is_initialized_) {
        printf("[WiFi] 错误: 未初始化\n");
        return false;
    }
    
    if (status_ == WiFiStatus::CONNECTED) {
        printf("[WiFi] 警告: 已经连接\n");
        return true;
    }
    
    printf("[WiFi] 连接到: %s\n", ssid.c_str());
    
    config_.ssid = ssid;
    config_.password = password;
    status_ = WiFiStatus::CONNECTING;
    
#ifdef ESP_PLATFORM
    wifi_config_t wifi_config;
    memset(&wifi_config, 0, sizeof(wifi_config));
    
    // 复制SSID
    strncpy((char*)wifi_config.sta.ssid, ssid.c_str(), sizeof(wifi_config.sta.ssid) - 1);
    
    // 复制密码
    if (!password.empty()) {
        strncpy((char*)wifi_config.sta.password, password.c_str(), sizeof(wifi_config.sta.password) - 1);
    }
    
    // 设置阈值
    wifi_config.sta.threshold.authmode = password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "等待连接...");
    
    // 等待连接结果
    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_event_group,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(10000));  // 10秒超时
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "连接成功");
        status_ = WiFiStatus::CONNECTED;
        return true;
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "连接失败");
        status_ = WiFiStatus::FAILED;
        return false;
    } else {
        ESP_LOGE(TAG, "连接超时");
        status_ = WiFiStatus::FAILED;
        return false;
    }
#else
    printf("[WiFi] 模拟模式: 连接成功\n");
    status_ = WiFiStatus::CONNECTED;
    ip_address_ = "192.168.1.100";
    mac_address_ = "AA:BB:CC:DD:EE:FF";
    rssi_ = -45;
    return true;
#endif
}

void WiFiManager::disconnect() {
    if (status_ == WiFiStatus::DISCONNECTED) {
        return;
    }
    
    printf("[WiFi] 断开连接\n");
    
#ifdef ESP_PLATFORM
    esp_wifi_disconnect();
    esp_wifi_stop();
#endif
    
    status_ = WiFiStatus::DISCONNECTED;
    ip_address_.clear();
}

// ===== 信息查询 =====

std::string WiFiManager::getIPAddress() const {
#ifdef ESP_PLATFORM
    if (status_ != WiFiStatus::CONNECTED) {
        return "";
    }
    
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!netif) {
        return "";
    }
    
    esp_netif_ip_info_t ip_info;
    if (esp_netif_get_ip_info(netif, &ip_info) == ESP_OK) {
        char ip_str[16];
        snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_info.ip));
        return std::string(ip_str);
    }
#endif
    return ip_address_;
}

std::string WiFiManager::getMACAddress() const {
#ifdef ESP_PLATFORM
    uint8_t mac[6];
    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        char mac_str[18];
        snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        return std::string(mac_str);
    }
#endif
    return mac_address_;
}

int WiFiManager::getRSSI() const {
#ifdef ESP_PLATFORM
    if (status_ != WiFiStatus::CONNECTED) {
        return -100;
    }
    
    wifi_ap_record_t ap_info;
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        return ap_info.rssi;
    }
#endif
    return rssi_;
}

// ===== WiFi扫描 =====

std::vector<std::string> WiFiManager::scan() {
    std::vector<std::string> networks;
    
    if (!is_initialized_) {
        return networks;
    }
    
    printf("[WiFi] 扫描WiFi网络...\n");
    
#ifdef ESP_PLATFORM
    wifi_scan_config_t scan_config;
    memset(&scan_config, 0, sizeof(scan_config));
    scan_config.show_hidden = true;
    
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, true));
    
    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    
    if (ap_count > 0) {
        wifi_ap_record_t* ap_records = new wifi_ap_record_t[ap_count];
        ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_records));
        
        for (int i = 0; i < ap_count; i++) {
            char ssid_str[128];
            snprintf(ssid_str, sizeof(ssid_str), "%s (RSSI: %d)",
                     (char*)ap_records[i].ssid, ap_records[i].rssi);
            networks.push_back(std::string(ssid_str));
        }
        
        delete[] ap_records;
    }
    
    ESP_LOGI(TAG, "扫描到%d个网络", ap_count);
#else
    printf("[WiFi] 模拟模式: 扫描到3个网络\n");
    networks.push_back("Home-WiFi (RSSI: -45)");
    networks.push_back("Office-5G (RSSI: -60)");
    networks.push_back("Guest-Network (RSSI: -75)");
#endif
    
    return networks;
}

// ===== AP模式 =====

bool WiFiManager::startAP(const std::string& ssid, const std::string& password) {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[WiFi] 启动AP模式: %s\n", ssid.c_str());
    
#ifdef ESP_PLATFORM
    wifi_config_t wifi_config;
    memset(&wifi_config, 0, sizeof(wifi_config));
    
    strncpy((char*)wifi_config.ap.ssid, ssid.c_str(), sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len = ssid.length();
    wifi_config.ap.channel = 1;
    wifi_config.ap.max_connection = 4;
    wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    
    if (!password.empty()) {
        strncpy((char*)wifi_config.ap.password, password.c_str(), sizeof(wifi_config.ap.password) - 1);
        wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    }
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "AP模式已启动");
    return true;
#else
    printf("[WiFi] 模拟模式: AP启动成功\n");
    return true;
#endif
}

// ===== 回调 =====

void WiFiManager::setConnectionCallback(WiFiConnectionCallback callback) {
    connection_callback_ = callback;
}

// ===== 内部函数 =====

void WiFiManager::onConnect() {
    status_ = WiFiStatus::CONNECTED;
    ip_address_ = getIPAddress();
    mac_address_ = getMACAddress();
    rssi_ = getRSSI();
    
    printf("[WiFi] 已连接\n");
    printf("[WiFi] IP: %s\n", ip_address_.c_str());
    printf("[WiFi] RSSI: %d dBm\n", rssi_);
    
    if (connection_callback_) {
        connection_callback_(true);
    }
}

void WiFiManager::onDisconnect() {
    if (status_ == WiFiStatus::CONNECTED) {
        status_ = WiFiStatus::DISCONNECTED;
        printf("[WiFi] 连接已断开\n");
        
        if (connection_callback_) {
            connection_callback_(false);
        }
    }
}
