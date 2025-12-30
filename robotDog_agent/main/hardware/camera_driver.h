/**
 * @file camera_driver.h
 * @brief 摄像头驱动 - OV2640图像传感器
 * 
 * 提供机器狗的视觉感知能力
 */

#ifndef CAMERA_DRIVER_H
#define CAMERA_DRIVER_H

#include <cstdint>
#include <vector>

/**
 * @brief 图像格式
 */
enum class ImageFormat {
    JPEG,               // JPEG压缩格式(推荐)
    RGB565,             // RGB565原始格式
    RGB888,             // RGB888原始格式
    GRAYSCALE           // 灰度格式
};

/**
 * @brief 图像分辨率
 */
enum class ImageResolution {
    QQVGA,              // 160x120
    QVGA,               // 320x240
    VGA,                // 640x480
    SVGA,               // 800x600
    XGA,                // 1024x768
    SXGA,               // 1280x1024
    UXGA                // 1600x1200
};

/**
 * @brief 图像数据
 */
struct ImageData {
    std::vector<uint8_t> data;      // 图像数据
    ImageFormat format;             // 格式
    int width;                      // 宽度
    int height;                     // 高度
    size_t size;                    // 数据大小(字节)
    uint32_t timestamp_ms;          // 时间戳
    
    ImageData() : 
        format(ImageFormat::JPEG),
        width(0), height(0), size(0),
        timestamp_ms(0) {}
};

/**
 * @brief 摄像头配置
 */
struct CameraConfig {
    // 引脚配置
    int pin_pwdn;               // 电源控制引脚
    int pin_reset;              // 复位引脚
    int pin_xclk;               // 时钟引脚
    int pin_siod;               // SCCB数据引脚
    int pin_sioc;               // SCCB时钟引脚
    int pin_d0;                 // 数据0-7引脚
    int pin_d1;
    int pin_d2;
    int pin_d3;
    int pin_d4;
    int pin_d5;
    int pin_d6;
    int pin_d7;
    int pin_vsync;              // 垂直同步
    int pin_href;               // 水平同步
    int pin_pclk;               // 像素时钟
    
    // 图像配置
    ImageFormat format;         // 图像格式
    ImageResolution resolution; // 分辨率
    int jpeg_quality;           // JPEG质量 [0, 63] 值越小质量越高
    
    // 性能配置
    int fb_count;               // 帧缓冲数量 (1-2)
    bool psram_enable;          // 是否使用PSRAM
    
    // 图像处理
    int brightness;             // 亮度 [-2, 2]
    int contrast;               // 对比度 [-2, 2]
    int saturation;             // 饱和度 [-2, 2]
    bool hmirror;               // 水平镜像
    bool vflip;                 // 垂直翻转
    bool awb;                   // 自动白平衡
    bool aec;                   // 自动曝光
    
    CameraConfig() :
        pin_pwdn(-1),
        pin_reset(-1),
        pin_xclk(0),
        pin_siod(26),
        pin_sioc(27),
        pin_d0(5),
        pin_d1(18),
        pin_d2(19),
        pin_d3(21),
        pin_d4(36),
        pin_d5(39),
        pin_d6(34),
        pin_d7(35),
        pin_vsync(25),
        pin_href(23),
        pin_pclk(22),
        format(ImageFormat::JPEG),
        resolution(ImageResolution::VGA),
        jpeg_quality(12),
        fb_count(2),
        psram_enable(true),
        brightness(0),
        contrast(0),
        saturation(0),
        hmirror(false),
        vflip(false),
        awb(true),
        aec(true) {}
};

/**
 * @brief 摄像头统计信息
 */
struct CameraStats {
    uint32_t total_captures;        // 总拍摄次数
    uint32_t failed_captures;       // 失败次数
    float avg_capture_time_ms;      // 平均拍摄耗时
    float avg_image_size_kb;        // 平均图像大小
    uint32_t last_error_code;       // 最后错误码
};

/**
 * @brief 摄像头驱动类
 */
class CameraDriver {
public:
    CameraDriver();
    ~CameraDriver();
    
    /**
     * @brief 初始化摄像头
     * @param config 配置参数
     * @return true 成功, false 失败
     */
    bool init(const CameraConfig& config = CameraConfig());
    
    /**
     * @brief 反初始化(释放资源)
     */
    bool deinit();
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 图像采集 =====
    
    /**
     * @brief 拍摄一张照片
     * @param image 输出图像数据
     * @return true 成功, false 失败
     */
    bool capture(ImageData& image);
    
    /**
     * @brief 拍摄并保存到文件
     * @param filename 文件路径
     * @return true 成功, false 失败
     */
    bool captureToFile(const char* filename);
    
    /**
     * @brief 获取帧缓冲区(不复制,更快)
     * 注意: 使用后需要调用releaseFrameBuffer()
     */
    bool getFrameBuffer(uint8_t*& buffer, size_t& size);
    
    /**
     * @brief 释放帧缓冲区
     */
    void releaseFrameBuffer();
    
    // ===== 参数调整 =====
    
    /**
     * @brief 设置分辨率
     */
    bool setResolution(ImageResolution resolution);
    
    /**
     * @brief 设置JPEG质量
     * @param quality [0, 63] 值越小质量越高
     */
    bool setJpegQuality(int quality);
    
    /**
     * @brief 设置亮度
     * @param brightness [-2, 2]
     */
    bool setBrightness(int brightness);
    
    /**
     * @brief 设置对比度
     * @param contrast [-2, 2]
     */
    bool setContrast(int contrast);
    
    /**
     * @brief 设置饱和度
     * @param saturation [-2, 2]
     */
    bool setSaturation(int saturation);
    
    /**
     * @brief 设置水平镜像
     */
    bool setHMirror(bool enable);
    
    /**
     * @brief 设置垂直翻转
     */
    bool setVFlip(bool enable);
    
    /**
     * @brief 设置自动白平衡
     */
    bool setAutoWhiteBalance(bool enable);
    
    /**
     * @brief 设置自动曝光
     */
    bool setAutoExposure(bool enable);
    
    // ===== 状态查询 =====
    
    /**
     * @brief 获取当前配置
     */
    CameraConfig getConfig() const { return config_; }
    
    /**
     * @brief 获取统计信息
     */
    CameraStats getStats() const { return stats_; }
    
    /**
     * @brief 获取传感器ID
     */
    bool getSensorID(uint16_t& id);
    
    /**
     * @brief 获取帧率
     */
    float getFrameRate() const;
    
    // ===== 诊断 =====
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
    /**
     * @brief 重置摄像头
     */
    bool reset();
    
    /**
     * @brief 清空统计
     */
    void clearStats();
    
private:
    bool is_initialized_;
    CameraConfig config_;
    CameraStats stats_;
    
    // 当前帧缓冲
    void* current_frame_buffer_;
    bool frame_buffer_locked_;
    
    // ESP32摄像头句柄
    void* camera_handle_;
    
    // 内部辅助函数
    bool configureCamera();
    bool applySensorSettings();
    void updateStats(bool success, size_t image_size, uint32_t capture_time_ms);
    
    // 分辨率转换
    static void resolutionToSize(ImageResolution res, int& width, int& height);
};

#endif // CAMERA_DRIVER_H
