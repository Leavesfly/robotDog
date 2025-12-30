/**
 * @file wifi_manager.h
 * @brief WiFi管理器
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <string>
#include <stdint.h>

/**
 * @brief WiFi配置
 */
struct WiFiConfig {
    std::string ssid;
    std::string password;
    int max_retry;
    int timeout_ms;
    
    WiFiConfig() : max_retry(5), timeout_ms(10000) {}
};

/**
 * @brief WiFi状态
 */
enum class WiFiStatus {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    FAILED
};

/**
 * @brief WiFi管理器
 */
class WiFiManager {
public:
    WiFiManager();
    ~WiFiManager();
    
    /**
     * @brief 初始化WiFi
     */
    bool init();
    
    /**
     * @brief 连接WiFi
     */
    bool connect(const std::string& ssid, const std::string& password);
    bool connect(const WiFiConfig& config);
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    /**
     * @brief 获取连接状态
     */
    WiFiStatus getStatus() const { return status_; }
    bool isConnected() const { return status_ == WiFiStatus::CONNECTED; }
    
    /**
     * @brief 获取IP地址
     */
    std::string getIPAddress() const;
    
    /**
     * @brief 获取MAC地址
     */
    std::string getMACAddress() const;
    
    /**
     * @brief 获取信号强度 (dBm)
     */
    int getRSSI() const;
    
    /**
     * @brief 扫描附近WiFi
     */
    std::vector<std::string> scan();
    
    /**
     * @brief 连接状态回调
     */
    typedef void (*WiFiConnectionCallback)(bool connected);
    void setConnectionCallback(WiFiConnectionCallback callback);
    
    /**
     * @brief 启动AP模式 (热点)
     */
    bool startAP(const std::string& ssid, const std::string& password = "");
    
    /**
     * @brief 停止AP模式
     */
    void stopAP();
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
private:
    WiFiStatus status_;
    WiFiConfig config_;
    bool is_initialized_;
    
    // 缓存信息
    std::string ip_address_;
    std::string mac_address_;
    int rssi_;
    
    // 回调
    WiFiConnectionCallback connection_callback_;
    
    // 内部函数
    void handleEvent(int event);
    void onConnect();
    void onDisconnect();
};

#endif // WIFI_MANAGER_H
