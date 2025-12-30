/**
 * @file web_config_manager.h
 * @brief Web 配置管理器 - 集成 WebServer 和各种配置功能
 * 
 * 提供完整的 Web 配置界面:
 * - WiFi 配置
 * - 运动参数调整
 * - 系统设置
 * - 实时监控
 * - 日志查看
 * - OTA 升级
 * 
 * @date 2025-12-29
 */

#ifndef WEB_CONFIG_MANAGER_H
#define WEB_CONFIG_MANAGER_H

#include "web_server.h"
#include <string>
#include <stdint.h>

// 前向声明
class MotionController;
class PowerManager;
class PerceptionLayer;

/**
 * @brief Web 配置管理器
 */
class WebConfigManager {
public:
    WebConfigManager();
    ~WebConfigManager();
    
    /**
     * @brief 初始化配置管理器
     */
    bool init(const WebServerConfig& config);
    
    /**
     * @brief 设置依赖组件
     */
    void setMotionController(MotionController* motion) { motion_ = motion; }
    void setPowerManager(PowerManager* power) { power_ = power; }
    void setPerceptionLayer(PerceptionLayer* perception) { perception_ = perception; }
    
    /**
     * @brief 启动服务
     */
    bool start();
    
    /**
     * @brief 停止服务
     */
    void stop();
    
    /**
     * @brief 更新实时数据 (定期调用)
     */
    void update();
    
private:
    WebServer web_server_;
    
    // 依赖组件
    MotionController* motion_;
    PowerManager* power_;
    PerceptionLayer* perception_;
    
    // ===== API 处理器 =====
    
    /**
     * @brief GET /api/status - 获取系统状态
     */
    static void handleGetStatus(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief GET /api/battery - 获取电池状态
     */
    static void handleGetBattery(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief GET /api/sensors - 获取传感器数据
     */
    static void handleGetSensors(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief POST /api/config/wifi - 配置WiFi
     * Body: {"ssid": "xxx", "password": "xxx"}
     */
    static void handleConfigWifi(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief POST /api/config/motion - 配置运动参数
     * Body: {"speed": "0.5", "turn_rate": "30"}
     */
    static void handleConfigMotion(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief POST /api/control/move - 运动控制
     * Body: {"action": "walk", "speed": "0.5", "direction": "0"}
     */
    static void handleControlMove(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief POST /api/control/stop - 停止运动
     */
    static void handleControlStop(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief GET /api/logs - 获取日志
     */
    static void handleGetLogs(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief POST /api/system/reboot - 重启系统
     */
    static void handleSystemReboot(void* user_data, const HttpRequest& req, HttpResponse& resp);
    
    /**
     * @brief WebSocket 消息处理
     */
    static void handleWsMessage(void* user_data, int client_id, 
                               const char* message, size_t length);
    
    /**
     * @brief 注册所有 API 端点
     */
    void registerAllHandlers();
};

#endif // WEB_CONFIG_MANAGER_H
