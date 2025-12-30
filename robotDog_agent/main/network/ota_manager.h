#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include <string>
#include <functional>

typedef std::function<void(int progress)> ota_progress_callback_t;

class OTAManager {
public:
    OTAManager();
    ~OTAManager();
    
    // 初始化OTA
    bool init();
    
    // 从URL下载并升级
    bool updateFromURL(const std::string& url, ota_progress_callback_t callback = nullptr);
    
    // 从内存缓冲区升级
    bool updateFromBuffer(const uint8_t* data, size_t length);
    
    // 回滚到上一个版本
    bool rollback();
    
    // 获取当前运行分区信息
    std::string getCurrentPartition();
    std::string getAppVersion();
    
    // 标记当前固件为有效
    void markValid();
    
private:
    bool initialized_;
    
    bool verifyFirmware(const uint8_t* data, size_t length);
};

#endif // OTA_MANAGER_H
