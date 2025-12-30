#ifndef BLE_SERVER_H
#define BLE_SERVER_H

#include <string>
#include <functional>

typedef std::function<void(const std::string& command)> ble_command_callback_t;

class BLEServer {
public:
    BLEServer();
    ~BLEServer();
    
    // 初始化BLE服务器
    bool init(const char* device_name);
    
    // 启动广播
    void startAdvertising();
    
    // 停止广播
    void stopAdvertising();
    
    // 发送通知
    void notify(const std::string& message);
    
    // 设置命令回调
    void setCommandCallback(ble_command_callback_t callback);
    
    // 是否已连接
    bool isConnected() const { return connected_; }
    
private:
    bool initialized_;
    bool connected_;
    ble_command_callback_t command_callback_;
};

#endif // BLE_SERVER_H
