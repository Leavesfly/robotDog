/**
 * @file camera_driver.cpp
 * @brief 摄像头驱动实现 - OV2640
 */

#include "camera_driver.h"
#include <stdio.h>
#include <string.h>

// ESP32相关头文件
#ifdef ESP_PLATFORM
#include "esp_camera.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static const char* TAG = "CameraDriver";
#endif

// ===== 构造和析构 =====

CameraDriver::CameraDriver() :
    is_initialized_(false),
    current_frame_buffer_(NULL),
    frame_buffer_locked_(false),
    camera_handle_(NULL)
{
    memset(&stats_, 0, sizeof(stats_));
}

CameraDriver::~CameraDriver() {
    deinit();
}

// ===== 初始化 =====

bool CameraDriver::init(const CameraConfig& config) {
    if (is_initialized_) {
        printf("[Camera] 警告: 已经初始化,先反初始化\n");
        deinit();
    }
    
    config_ = config;
    
    printf("[Camera] 正在初始化 OV2640...\n");
    
#ifdef ESP_PLATFORM
    // ESP32摄像头配置
    camera_config_t cam_config = {};
    
    // 引脚配置
    cam_config.pin_pwdn = config.pin_pwdn;
    cam_config.pin_reset = config.pin_reset;
    cam_config.pin_xclk = config.pin_xclk;
    cam_config.pin_sccb_sda = config.pin_siod;
    cam_config.pin_sccb_scl = config.pin_sioc;
    
    cam_config.pin_d7 = config.pin_d7;
    cam_config.pin_d6 = config.pin_d6;
    cam_config.pin_d5 = config.pin_d5;
    cam_config.pin_d4 = config.pin_d4;
    cam_config.pin_d3 = config.pin_d3;
    cam_config.pin_d2 = config.pin_d2;
    cam_config.pin_d1 = config.pin_d1;
    cam_config.pin_d0 = config.pin_d0;
    
    cam_config.pin_vsync = config.pin_vsync;
    cam_config.pin_href = config.pin_href;
    cam_config.pin_pclk = config.pin_pclk;
    
    // 时钟配置
    cam_config.xclk_freq_hz = 20000000;  // 20MHz
    cam_config.ledc_timer = LEDC_TIMER_0;
    cam_config.ledc_channel = LEDC_CHANNEL_0;
    
    // 图像格式
    if (config.format == ImageFormat::JPEG) {
        cam_config.pixel_format = PIXFORMAT_JPEG;
    } else if (config.format == ImageFormat::RGB565) {
        cam_config.pixel_format = PIXFORMAT_RGB565;
    } else if (config.format == ImageFormat::RGB888) {
        cam_config.pixel_format = PIXFORMAT_RGB888;
    } else {
        cam_config.pixel_format = PIXFORMAT_GRAYSCALE;
    }
    
    // 分辨率
    int width, height;
    resolutionToSize(config.resolution, width, height);
    
    if (config.resolution == ImageResolution::QQVGA) {
        cam_config.frame_size = FRAMESIZE_QQVGA;
    } else if (config.resolution == ImageResolution::QVGA) {
        cam_config.frame_size = FRAMESIZE_QVGA;
    } else if (config.resolution == ImageResolution::VGA) {
        cam_config.frame_size = FRAMESIZE_VGA;
    } else if (config.resolution == ImageResolution::SVGA) {
        cam_config.frame_size = FRAMESIZE_SVGA;
    } else if (config.resolution == ImageResolution::XGA) {
        cam_config.frame_size = FRAMESIZE_XGA;
    } else if (config.resolution == ImageResolution::SXGA) {
        cam_config.frame_size = FRAMESIZE_SXGA;
    } else {
        cam_config.frame_size = FRAMESIZE_UXGA;
    }
    
    // JPEG质量
    cam_config.jpeg_quality = config.jpeg_quality;
    
    // 帧缓冲
    cam_config.fb_count = config.fb_count;
    cam_config.fb_location = config.psram_enable ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
    cam_config.grab_mode = CAMERA_GRAB_LATEST;
    
    // 初始化摄像头
    esp_err_t err = esp_camera_init(&cam_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "摄像头初始化失败: 0x%x", err);
        stats_.last_error_code = err;
        return false;
    }
    
    ESP_LOGI(TAG, "摄像头初始化成功");
    
    // 应用传感器设置
    if (!applySensorSettings()) {
        ESP_LOGW(TAG, "传感器设置应用失败");
    }
    
#else
    printf("[Camera] 模拟模式: 摄像头初始化\n");
    
    int width, height;
    resolutionToSize(config.resolution, width, height);
#endif
    
    is_initialized_ = true;
    clearStats();
    
    int final_width, final_height;
    resolutionToSize(config.resolution, final_width, final_height);
    printf("[Camera] 初始化完成: %dx%d, JPEG质量=%d\n",
           final_width, final_height, config.jpeg_quality);
    
    return true;
}

bool CameraDriver::deinit() {
    if (!is_initialized_) {
        return true;
    }
    
#ifdef ESP_PLATFORM
    esp_err_t err = esp_camera_deinit();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "摄像头反初始化失败: 0x%x", err);
        return false;
    }
    ESP_LOGI(TAG, "摄像头已关闭");
#endif
    
    is_initialized_ = false;
    current_frame_buffer_ = NULL;
    frame_buffer_locked_ = false;
    
    return true;
}

// ===== 图像采集 =====

bool CameraDriver::capture(ImageData& image) {
    if (!is_initialized_) {
        printf("[Camera] 错误: 未初始化\n");
        return false;
    }
    
    uint32_t start_time = 0;  // TODO: 获取实际时间
    
#ifdef ESP_PLATFORM
    // 获取帧缓冲
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
        ESP_LOGE(TAG, "获取帧缓冲失败");
        updateStats(false, 0, 0);
        return false;
    }
    
    // 复制数据
    image.data.resize(fb->len);
    memcpy(image.data.data(), fb->buf, fb->len);
    image.size = fb->len;
    image.width = fb->width;
    image.height = fb->height;
    image.format = config_.format;
    
    // 释放帧缓冲
    esp_camera_fb_return(fb);
    
    ESP_LOGI(TAG, "拍摄成功: %dx%d, %zu bytes",
             image.width, image.height, image.size);
    
#else
    // 模拟模式: 生成空图像
    int width, height;
    resolutionToSize(config_.resolution, width, height);
    
    image.width = width;
    image.height = height;
    image.format = config_.format;
    image.size = width * height / 10;  // 模拟JPEG压缩
    image.data.resize(image.size);
    memset(image.data.data(), 0, image.size);
    
    printf("[Camera] 模拟拍摄: %dx%d\n", width, height);
#endif
    
    uint32_t end_time = 0;  // TODO: 获取实际时间
    image.timestamp_ms = end_time;
    
    updateStats(true, image.size, end_time - start_time);
    
    return true;
}

bool CameraDriver::captureToFile(const char* filename) {
    ImageData image;
    if (!capture(image)) {
        return false;
    }
    
    // 保存到文件
    FILE* f = fopen(filename, "wb");
    if (!f) {
        printf("[Camera] 错误: 无法创建文件 %s\n", filename);
        return false;
    }
    
    fwrite(image.data.data(), 1, image.size, f);
    fclose(f);
    
    printf("[Camera] 图像已保存: %s (%zu bytes)\n", filename, image.size);
    return true;
}

bool CameraDriver::getFrameBuffer(uint8_t*& buffer, size_t& size) {
    if (!is_initialized_) {
        return false;
    }
    
    if (frame_buffer_locked_) {
        printf("[Camera] 警告: 帧缓冲已被占用\n");
        return false;
    }
    
#ifdef ESP_PLATFORM
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
        ESP_LOGE(TAG, "获取帧缓冲失败");
        return false;
    }
    
    current_frame_buffer_ = fb;
    buffer = fb->buf;
    size = fb->len;
    frame_buffer_locked_ = true;
    
    return true;
#else
    // 模拟模式
    return false;
#endif
}

void CameraDriver::releaseFrameBuffer() {
#ifdef ESP_PLATFORM
    if (current_frame_buffer_) {
        esp_camera_fb_return((camera_fb_t*)current_frame_buffer_);
        current_frame_buffer_ = NULL;
    }
#endif
    frame_buffer_locked_ = false;
}

// ===== 参数调整 =====

bool CameraDriver::setResolution(ImageResolution resolution) {
    config_.resolution = resolution;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        return false;
    }
    
    framesize_t framesize;
    if (resolution == ImageResolution::QQVGA) {
        framesize = FRAMESIZE_QQVGA;
    } else if (resolution == ImageResolution::QVGA) {
        framesize = FRAMESIZE_QVGA;
    } else if (resolution == ImageResolution::VGA) {
        framesize = FRAMESIZE_VGA;
    } else if (resolution == ImageResolution::SVGA) {
        framesize = FRAMESIZE_SVGA;
    } else if (resolution == ImageResolution::XGA) {
        framesize = FRAMESIZE_XGA;
    } else if (resolution == ImageResolution::SXGA) {
        framesize = FRAMESIZE_SXGA;
    } else {
        framesize = FRAMESIZE_UXGA;
    }
    
    if (s->set_framesize(s, framesize) != 0) {
        ESP_LOGE(TAG, "设置分辨率失败");
        return false;
    }
    
    ESP_LOGI(TAG, "分辨率已更新");
    return true;
#else
    return true;
#endif
}

bool CameraDriver::setJpegQuality(int quality) {
    if (quality < 0 || quality > 63) {
        printf("[Camera] 错误: JPEG质量超出范围 [0, 63]\n");
        return false;
    }
    
    config_.jpeg_quality = quality;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        return false;
    }
    
    if (s->set_quality(s, quality) != 0) {
        ESP_LOGE(TAG, "设置JPEG质量失败");
        return false;
    }
    
    ESP_LOGI(TAG, "JPEG质量已更新: %d", quality);
    return true;
#else
    return true;
#endif
}

bool CameraDriver::setBrightness(int brightness) {
    if (brightness < -2 || brightness > 2) {
        return false;
    }
    
    config_.brightness = brightness;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_brightness) {
        s->set_brightness(s, brightness);
    }
#endif
    
    return true;
}

bool CameraDriver::setContrast(int contrast) {
    if (contrast < -2 || contrast > 2) {
        return false;
    }
    
    config_.contrast = contrast;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_contrast) {
        s->set_contrast(s, contrast);
    }
#endif
    
    return true;
}

bool CameraDriver::setSaturation(int saturation) {
    if (saturation < -2 || saturation > 2) {
        return false;
    }
    
    config_.saturation = saturation;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_saturation) {
        s->set_saturation(s, saturation);
    }
#endif
    
    return true;
}

bool CameraDriver::setHMirror(bool enable) {
    config_.hmirror = enable;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_hmirror) {
        s->set_hmirror(s, enable ? 1 : 0);
    }
#endif
    
    return true;
}

bool CameraDriver::setVFlip(bool enable) {
    config_.vflip = enable;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_vflip) {
        s->set_vflip(s, enable ? 1 : 0);
    }
#endif
    
    return true;
}

bool CameraDriver::setAutoWhiteBalance(bool enable) {
    config_.awb = enable;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_whitebal) {
        s->set_whitebal(s, enable ? 1 : 0);
    }
#endif
    
    return true;
}

bool CameraDriver::setAutoExposure(bool enable) {
    config_.aec = enable;
    
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (s && s->set_exposure_ctrl) {
        s->set_exposure_ctrl(s, enable ? 1 : 0);
    }
#endif
    
    return true;
}

// ===== 状态查询 =====

bool CameraDriver::getSensorID(uint16_t& id) {
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        return false;
    }
    
    id = s->id.PID;
    return true;
#else
    id = 0x2640;  // OV2640
    return true;
#endif
}

float CameraDriver::getFrameRate() const {
    if (stats_.total_captures == 0) {
        return 0.0f;
    }
    
    // 简化计算,假设平均每张100ms
    return 1000.0f / stats_.avg_capture_time_ms;
}

// ===== 诊断 =====

bool CameraDriver::selfTest() {
    printf("[Camera] 执行自检...\n");
    
    if (!is_initialized_) {
        printf("[Camera] 自检失败: 未初始化\n");
        return false;
    }
    
    // 测试拍摄
    ImageData image;
    if (!capture(image)) {
        printf("[Camera] 自检失败: 无法拍摄\n");
        return false;
    }
    
    if (image.size == 0) {
        printf("[Camera] 自检失败: 图像大小为0\n");
        return false;
    }
    
    printf("[Camera] 自检通过: %dx%d, %zu bytes\n",
           image.width, image.height, image.size);
    
    return true;
}

bool CameraDriver::reset() {
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        return false;
    }
    
    if (s->reset) {
        s->reset(s);
        vTaskDelay(pdMS_TO_TICKS(100));
        
        // 重新应用设置
        applySensorSettings();
        
        ESP_LOGI(TAG, "摄像头已重置");
        return true;
    }
#endif
    
    return false;
}

void CameraDriver::clearStats() {
    stats_.total_captures = 0;
    stats_.failed_captures = 0;
    stats_.avg_capture_time_ms = 0;
    stats_.avg_image_size_kb = 0;
    stats_.last_error_code = 0;
}

// ===== 内部实现 =====

bool CameraDriver::applySensorSettings() {
#ifdef ESP_PLATFORM
    sensor_t* s = esp_camera_sensor_get();
    if (!s) {
        return false;
    }
    
    // 应用所有配置
    if (s->set_brightness) s->set_brightness(s, config_.brightness);
    if (s->set_contrast) s->set_contrast(s, config_.contrast);
    if (s->set_saturation) s->set_saturation(s, config_.saturation);
    if (s->set_hmirror) s->set_hmirror(s, config_.hmirror ? 1 : 0);
    if (s->set_vflip) s->set_vflip(s, config_.vflip ? 1 : 0);
    if (s->set_whitebal) s->set_whitebal(s, config_.awb ? 1 : 0);
    if (s->set_exposure_ctrl) s->set_exposure_ctrl(s, config_.aec ? 1 : 0);
    
    ESP_LOGI(TAG, "传感器设置已应用");
    return true;
#else
    return true;
#endif
}

void CameraDriver::updateStats(bool success, size_t image_size, uint32_t capture_time_ms) {
    stats_.total_captures++;
    
    if (!success) {
        stats_.failed_captures++;
        return;
    }
    
    // 更新平均值(简单移动平均)
    float alpha = 0.1f;  // 平滑系数
    
    if (stats_.avg_capture_time_ms == 0) {
        stats_.avg_capture_time_ms = (float)capture_time_ms;
        stats_.avg_image_size_kb = image_size / 1024.0f;
    } else {
        stats_.avg_capture_time_ms = (1 - alpha) * stats_.avg_capture_time_ms + 
                                     alpha * capture_time_ms;
        stats_.avg_image_size_kb = (1 - alpha) * stats_.avg_image_size_kb + 
                                   alpha * (image_size / 1024.0f);
    }
}

void CameraDriver::resolutionToSize(ImageResolution res, int& width, int& height) {
    // C++98/03不支持enum class在switch中,使用if-else
    if (res == ImageResolution::QQVGA) {
        width = 160; height = 120;
    } else if (res == ImageResolution::QVGA) {
        width = 320; height = 240;
    } else if (res == ImageResolution::VGA) {
        width = 640; height = 480;
    } else if (res == ImageResolution::SVGA) {
        width = 800; height = 600;
    } else if (res == ImageResolution::XGA) {
        width = 1024; height = 768;
    } else if (res == ImageResolution::SXGA) {
        width = 1280; height = 1024;
    } else if (res == ImageResolution::UXGA) {
        width = 1600; height = 1200;
    } else {
        width = 640; height = 480;  // 默认VGA
    }
}
