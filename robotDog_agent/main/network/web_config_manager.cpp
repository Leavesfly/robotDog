/**
 * @file web_config_manager.cpp
 * @brief Web 配置管理器实现
 */

#include "web_config_manager.h"
#include "../motion/motion_controller.h"
#include "../utils/power_manager.h"
#include "../perception/perception_layer.h"
#include <cstdio>
#include <cstring>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
static const char* TAG = "WebConfig";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][WebConfig] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][WebConfig] " fmt "\n", ##__VA_ARGS__)
#endif

WebConfigManager::WebConfigManager() :
    motion_(NULL),
    power_(NULL),
    perception_(NULL)
{
}

WebConfigManager::~WebConfigManager() {
    stop();
}

bool WebConfigManager::init(const WebServerConfig& config) {
    LOG_INFO("Initializing Web Config Manager");
    
    if (!web_server_.init(config)) {
        LOG_ERROR("Failed to init web server");
        return false;
    }
    
    return true;
}

bool WebConfigManager::start() {
    // 注册所有处理器
    registerAllHandlers();
    
    // 启动服务器
    if (!web_server_.start()) {
        LOG_ERROR("Failed to start web server");
        return false;
    }
    
    LOG_INFO("Web Config Manager started");
    return true;
}

void WebConfigManager::stop() {
    web_server_.stop();
    LOG_INFO("Web Config Manager stopped");
}

void WebConfigManager::update() {
    // 定期推送实时数据到 WebSocket 客户端
    // 这里可以推送状态更新
}

void WebConfigManager::registerAllHandlers() {
    // 注册 API 端点
    web_server_.registerHandler(HTTP_GET, "/api/status", handleGetStatus, this);
    web_server_.registerHandler(HTTP_GET, "/api/battery", handleGetBattery, this);
    web_server_.registerHandler(HTTP_GET, "/api/sensors", handleGetSensors, this);
    web_server_.registerHandler(HTTP_POST, "/api/config/wifi", handleConfigWifi, this);
    web_server_.registerHandler(HTTP_POST, "/api/config/motion", handleConfigMotion, this);
    web_server_.registerHandler(HTTP_POST, "/api/control/move", handleControlMove, this);
    web_server_.registerHandler(HTTP_POST, "/api/control/stop", handleControlStop, this);
    web_server_.registerHandler(HTTP_GET, "/api/logs", handleGetLogs, this);
    web_server_.registerHandler(HTTP_POST, "/api/system/reboot", handleSystemReboot, this);
    
    // WebSocket
    web_server_.setWsMessageHandler(handleWsMessage, this);
    
    LOG_INFO("Registered all API handlers");
}

void WebConfigManager::handleGetStatus(void* user_data, 
                                       const HttpRequest& req, 
                                       HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    std::map<std::string, std::string> data;
    data["status"] = "ok";
    data["uptime"] = "3600";  // TODO: 实际运行时间
    data["wifi_connected"] = "true";
    data["ip_address"] = "192.168.1.100";  // TODO: 实际IP
    
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleGetBattery(void* user_data,
                                       const HttpRequest& req,
                                       HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    std::map<std::string, std::string> data;
    
    if (self->power_) {
        BatteryStatus battery = self->power_->getBatteryStatus();
        
        char buf[32];
        snprintf(buf, sizeof(buf), "%.2f", battery.voltage);
        data["voltage"] = buf;
        
        snprintf(buf, sizeof(buf), "%.1f", battery.capacity);
        data["capacity"] = buf;
        
        snprintf(buf, sizeof(buf), "%d", battery.remaining_mins);
        data["remaining_mins"] = buf;
    } else {
        data["error"] = "Power manager not available";
    }
    
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleGetSensors(void* user_data,
                                       const HttpRequest& req,
                                       HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    std::map<std::string, std::string> data;
    
    if (self->perception_) {
        // TODO: 从 perception 获取传感器数据
        data["temperature"] = "25.5";
        data["humidity"] = "60.0";
        data["distance"] = "150";
    } else {
        data["error"] = "Perception layer not available";
    }
    
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleConfigWifi(void* user_data,
                                       const HttpRequest& req,
                                       HttpResponse& resp) {
    std::map<std::string, std::string> params;
    if (!WebServer::parseJson(req.body, params)) {
        WebServer::errorResponse(resp, 400, "Invalid JSON");
        return;
    }
    
    std::string ssid = params["ssid"];
    std::string password = params["password"];
    
    if (ssid.empty()) {
        WebServer::errorResponse(resp, 400, "SSID required");
        return;
    }
    
    LOG_INFO("Configuring WiFi: %s", ssid.c_str());
    
#ifdef ESP_PLATFORM
    // TODO: 配置 WiFi
    wifi_config_t wifi_config = {};
    strncpy((char*)wifi_config.sta.ssid, ssid.c_str(), sizeof(wifi_config.sta.ssid));
    strncpy((char*)wifi_config.sta.password, password.c_str(), sizeof(wifi_config.sta.password));
    
    // esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
#endif
    
    std::map<std::string, std::string> data;
    data["status"] = "success";
    data["message"] = "WiFi configured";
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleConfigMotion(void* user_data,
                                         const HttpRequest& req,
                                         HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    std::map<std::string, std::string> params;
    if (!WebServer::parseJson(req.body, params)) {
        WebServer::errorResponse(resp, 400, "Invalid JSON");
        return;
    }
    
    // TODO: 更新运动参数
    LOG_INFO("Configuring motion parameters");
    
    std::map<std::string, std::string> data;
    data["status"] = "success";
    data["message"] = "Motion parameters updated";
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleControlMove(void* user_data,
                                        const HttpRequest& req,
                                        HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    std::map<std::string, std::string> params;
    if (!WebServer::parseJson(req.body, params)) {
        WebServer::errorResponse(resp, 400, "Invalid JSON");
        return;
    }
    
    std::string action = params["action"];
    
    if (!self->motion_) {
        WebServer::errorResponse(resp, 500, "Motion controller not available");
        return;
    }
    
    bool success = false;
    
    if (action == "walk") {
        float speed = 0.5f;  // TODO: 解析参数
        float direction = 0.0f;
        success = self->motion_->walk(speed, direction);
    } else if (action == "turn") {
        float angle = 90.0f;  // TODO: 解析参数
        success = self->motion_->turn(angle);
    }
    
    std::map<std::string, std::string> data;
    data["status"] = success ? "success" : "failed";
    data["action"] = action;
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleControlStop(void* user_data,
                                        const HttpRequest& req,
                                        HttpResponse& resp) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    if (!self->motion_) {
        WebServer::errorResponse(resp, 500, "Motion controller not available");
        return;
    }
    
    bool success = self->motion_->stop();
    
    std::map<std::string, std::string> data;
    data["status"] = success ? "success" : "failed";
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleGetLogs(void* user_data,
                                    const HttpRequest& req,
                                    HttpResponse& resp) {
    // TODO: 读取日志文件
    std::map<std::string, std::string> data;
    data["logs"] = "System started\\nWiFi connected\\n";
    resp.body = WebServer::jsonResponse(data);
}

void WebConfigManager::handleSystemReboot(void* user_data,
                                         const HttpRequest& req,
                                         HttpResponse& resp) {
    LOG_INFO("System reboot requested");
    
    std::map<std::string, std::string> data;
    data["status"] = "success";
    data["message"] = "System rebooting...";
    resp.body = WebServer::jsonResponse(data);
    
#ifdef ESP_PLATFORM
    // 延迟重启
    // esp_restart();
#endif
}

void WebConfigManager::handleWsMessage(void* user_data, int client_id,
                                      const char* message, size_t length) {
    WebConfigManager* self = (WebConfigManager*)user_data;
    
    LOG_INFO("WebSocket message from %d: %.*s", client_id, (int)length, message);
    
    // 处理 WebSocket 命令
    // TODO: 解析 JSON 命令并执行
}
