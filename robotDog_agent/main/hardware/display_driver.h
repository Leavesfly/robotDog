/**
 * @file display_driver.h
 * @brief 屏幕显示驱动 - SSD1306 OLED
 */

#ifndef DISPLAY_DRIVER_H
#define DISPLAY_DRIVER_H

#include <string>
#include <vector>
#include <stdint.h>

/**
 * @brief 显示配置
 */
struct DisplayConfig {
    uint8_t i2c_address;     // I2C地址 (默认0x3C)
    int width;               // 宽度 (默认128)
    int height;              // 高度 (默认64)
    uint8_t brightness;      // 亮度 [0, 255]
    bool auto_off;           // 自动息屏
    int auto_off_seconds;    // 自动息屏时间(秒)
    
    DisplayConfig() :
        i2c_address(0x3C),
        width(128),
        height(64),
        brightness(128),
        auto_off(true),
        auto_off_seconds(60) {}
};

/**
 * @brief 表情类型
 */
enum class Expression {
    HAPPY,       // 开心 😊
    SAD,         // 难过 😢
    ANGRY,       // 生气 😠
    SURPRISED,   // 惊讶 😲
    SLEEPING,    // 睡觉 😴
    THINKING,    // 思考 🤔
    HEART,       // 爱心 ❤️
    NEUTRAL,     // 中性 😐
    LISTENING,   // 聆听 👂
    PROCESSING   // 处理中 ⚙️
};

/**
 * @brief OLED显示驱动器 (SSD1306)
 */
class DisplayDriver {
public:
    DisplayDriver();
    ~DisplayDriver();
    
    /**
     * @brief 初始化显示屏
     */
    bool init(const DisplayConfig& config = DisplayConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 基础操作 =====
    
    /**
     * @brief 清空屏幕
     */
    void clear();
    
    /**
     * @brief 刷新显示(将缓冲区内容显示到屏幕)
     */
    void display();
    
    /**
     * @brief 设置亮度
     */
    void setBrightness(uint8_t brightness);
    
    /**
     * @brief 开关屏幕
     */
    void powerOn();
    void powerOff();
    
    // ===== 绘图功能 =====
    
    /**
     * @brief 绘制像素点
     */
    void drawPixel(int x, int y, bool color = true);
    
    /**
     * @brief 绘制线条
     */
    void drawLine(int x0, int y0, int x1, int y1);
    
    /**
     * @brief 绘制矩形
     */
    void drawRect(int x, int y, int w, int h, bool fill = false);
    
    /**
     * @brief 绘制圆形
     */
    void drawCircle(int x, int y, int r, bool fill = false);
    
    // ===== 文本显示 =====
    
    /**
     * @brief 显示文本
     * @param x X坐标
     * @param y Y坐标
     * @param text 文本内容
     * @param size 字体大小 (1=8x8, 2=16x16)
     */
    void drawText(int x, int y, const std::string& text, int size = 1);
    
    /**
     * @brief 显示居中文本
     */
    void drawCenteredText(int y, const std::string& text, int size = 1);
    
    // ===== 高级显示 =====
    
    /**
     * @brief 显示表情
     */
    void showExpression(Expression expr);
    
    /**
     * @brief 显示启动画面
     */
    void showBootScreen(const std::string& version);
    
    /**
     * @brief 显示错误信息
     */
    void showError(const std::string& error);
    
    /**
     * @brief 显示状态信息
     */
    void showStatus(const std::string& status);
    
    /**
     * @brief 显示电池电量
     * @param level 电量百分比 [0, 100]
     */
    void showBatteryLevel(int level);
    
    /**
     * @brief 显示WiFi状态
     */
    void showWiFiStatus(bool connected);
    
    /**
     * @brief 显示系统信息面板
     */
    void showSystemInfo(const std::string& status, int battery, bool wifi);
    
    // ===== 动画效果 =====
    
    /**
     * @brief 显示加载动画
     */
    void showLoadingAnimation();
    
    /**
     * @brief 显示心跳动画
     */
    void showHeartBeat();
    
    /**
     * @brief 播放帧动画
     */
    void playAnimation(const std::vector<const uint8_t*>& frames, int delay_ms = 100);
    
    // ===== 诊断 =====
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
    /**
     * @brief 测试显示(显示所有功能)
     */
    void test();
    
private:
    bool is_initialized_;
    DisplayConfig config_;
    
    // 显示缓冲区
    uint8_t* buffer_;
    int buffer_size_;
    
    // 自动息屏
    uint32_t last_activity_time_;
    bool screen_on_;
    
    // ===== 硬件操作 =====
    
    /**
     * @brief 发送命令
     */
    bool sendCommand(uint8_t cmd);
    
    /**
     * @brief 发送数据
     */
    bool sendData(const uint8_t* data, size_t len);
    
    /**
     * @brief 更新缓冲区到屏幕
     */
    void updateDisplay();
    
    // ===== 内部绘图 =====
    
    /**
     * @brief 绘制5x7字符
     */
    void drawChar(int x, int y, char c, int size);
    
    /**
     * @brief 绘制8x8位图
     */
    void drawBitmap(int x, int y, const uint8_t* bitmap, int w, int h);
    
    /**
     * @brief 获取表情位图
     */
    const uint8_t* getExpressionBitmap(Expression expr);
    
    /**
     * @brief 更新自动息屏定时器
     */
    void updateAutoOff();
};

#endif // DISPLAY_DRIVER_H
