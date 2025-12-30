#include "ble_server.h"
#include <stdio.h>
#include <string.h>
#include <functional>

// ESP32蓝牙支持（条件编译）
#ifdef ESP_PLATFORM
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "esp_log.h"

static const char* TAG = "BLE_SERVER";

// BLE服务UUID
#define SERVICE_UUID        0x00FF
#define CHAR_UUID_RX        0xFF01  // 接收特征（手机 -> 机器狗）
#define CHAR_UUID_TX        0xFF02  // 发送特征（机器狗 -> 手机）

#define GATTS_TAG "GATTS_SERVER"

static uint16_t g_conn_id = 0;
static uint16_t g_gatts_if = 0;
static bool g_connected = false;
static BLEServer* g_server_instance = nullptr;

// GAP事件处理
static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param) {
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
            ESP_LOGI(TAG, "Advertising data set, starting advertising");
            esp_ble_gap_start_advertising(&param->adv_data_cmpl.adv_data_raw);
            break;
        default:
            break;
    }
}

// GATT事件处理
static void gatts_event_handler(esp_gatts_cb_event_t event, 
                               esp_gatt_if_t gatts_if, 
                               esp_ble_gatts_cb_param_t* param) {
    switch (event) {
        case ESP_GATTS_REG_EVT:
            ESP_LOGI(TAG, "GATT server registered");
            g_gatts_if = gatts_if;
            break;
            
        case ESP_GATTS_CONNECT_EVT:
            ESP_LOGI(TAG, "Client connected");
            g_connected = true;
            g_conn_id = param->connect.conn_id;
            break;
            
        case ESP_GATTS_DISCONNECT_EVT:
            ESP_LOGI(TAG, "Client disconnected");
            g_connected = false;
            if (g_server_instance) {
                g_server_instance->startAdvertising();
            }
            break;
            
        case ESP_GATTS_WRITE_EVT:
            // 接收到客户端写入的数据
            if (param->write.len > 0 && g_server_instance) {
                std::string command((char*)param->write.value, param->write.len);
                ESP_LOGI(TAG, "Received command: %s", command.c_str());
                // 调用回调
                if (g_server_instance->command_callback_) {
                    g_server_instance->command_callback_(command);
                }
            }
            break;
            
        default:
            break;
    }
}
#endif // ESP_PLATFORM

BLEServer::BLEServer() : initialized_(false), connected_(false) {
#ifdef ESP_PLATFORM
    g_server_instance = this;
#endif
}

BLEServer::~BLEServer() {
#ifdef ESP_PLATFORM
    g_server_instance = nullptr;
#endif
}

bool BLEServer::init(const char* device_name) {
#ifdef ESP_PLATFORM
    ESP_LOGI(TAG, "Initializing BLE server: %s", device_name);
    
    // 1. 初始化NVS（蓝牙堆栈需要）
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 2. 释放经典蓝牙内存
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    
    // 3. 初始化蓝牙控制器
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(TAG, "BT controller init failed: %s", esp_err_to_name(ret));
        return false;
    }
    
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(TAG, "BT controller enable failed: %s", esp_err_to_name(ret));
        return false;
    }
    
    // 4. 初始化Bluedroid堆栈
    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(TAG, "Bluedroid init failed: %s", esp_err_to_name(ret));
        return false;
    }
    
    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(TAG, "Bluedroid enable failed: %s", esp_err_to_name(ret));
        return false;
    }
    
    // 5. 注册回调
    esp_ble_gap_register_callback(gap_event_handler);
    esp_ble_gatts_register_callback(gatts_event_handler);
    esp_ble_gatts_app_register(0);
    
    // 6. 设置设备名称
    esp_ble_gap_set_device_name(device_name);
    
    ESP_LOGI(TAG, "BLE server initialized successfully");
    initialized_ = true;
    return true;
#else
    printf("[BLE] Mock mode: BLE server initialized (device: %s)\n", device_name);
    initialized_ = true;
    return true;
#endif
}

void BLEServer::startAdvertising() {
#ifdef ESP_PLATFORM
    if (!initialized_) return;
    
    ESP_LOGI(TAG, "Starting BLE advertising");
    
    // 设置广播参数
    esp_ble_adv_params_t adv_params = {
        .adv_int_min = 0x20,
        .adv_int_max = 0x40,
        .adv_type = ADV_TYPE_IND,
        .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
        .channel_map = ADV_CHNL_ALL,
        .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
    };
    
    esp_ble_gap_start_advertising(&adv_params);
#else
    printf("[BLE] Mock: Advertising started\n");
#endif
}

void BLEServer::stopAdvertising() {
#ifdef ESP_PLATFORM
    ESP_LOGI(TAG, "Stopping BLE advertising");
    esp_ble_gap_stop_advertising();
#else
    printf("[BLE] Mock: Advertising stopped\n");
#endif
}

void BLEServer::notify(const std::string& message) {
#ifdef ESP_PLATFORM
    if (!connected_) {
        ESP_LOGW(TAG, "Not connected, cannot send notification");
        return;
    }
    
    ESP_LOGI(TAG, "Sending notification: %s", message.c_str());
    
    // 发送通知特征（需要在初始化时创建服务和特征）
    esp_ble_gatts_send_indicate(g_gatts_if, g_conn_id, 
                                CHAR_UUID_TX,
                                message.length(),
                                (uint8_t*)message.c_str(),
                                false);
#else
    printf("[BLE] Mock: Notify: %s\n", message.c_str());
#endif
}

void BLEServer::setCommandCallback(ble_command_callback_t callback) {
    command_callback_ = callback;
}
