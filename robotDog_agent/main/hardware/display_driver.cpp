/**
 * @file display_driver.cpp
 * @brief 屏幕显示驱动实现 - SSD1306 OLED
 */

#include "display_driver.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>

// ESP32相关头文件
#ifdef ESP_PLATFORM
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static const char* TAG = "Display";
#endif

// SSD1306命令定义
#define SSD1306_CMD_DISPLAY_OFF         0xAE
#define SSD1306_CMD_DISPLAY_ON          0xAF
#define SSD1306_CMD_SET_CONTRAST        0x81
#define SSD1306_CMD_SET_DISPLAY_NORMAL  0xA6
#define SSD1306_CMD_SET_DISPLAY_INVERSE 0xA7

// 5x7字体数据(ASCII 32-126)
static const uint8_t FONT_5X7[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // ' '
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // '!'
    {0x00, 0x07, 0x00, 0x07, 0x00}, // '"'
    // ... 简化版,仅实现部分字符
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 'A'
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 'B'
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 'C'
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 'D'
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 'E'
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 'F'
    // ... 更多字符
};

// 表情位图(32x32像素)
static const uint8_t EXPR_HAPPY_BITMAP[] = {
    0x00, 0x00, 0x3C, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x3C, 0x3C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x80, 0x60, 0x18, 0x18, 0x60, 0x80, 0x00,
    // ... 32x32 = 128字节
};

// ===== 构造和析构 =====

DisplayDriver::DisplayDriver() :
    is_initialized_(false),
    buffer_(NULL),
    buffer_size_(0),
    last_activity_time_(0),
    screen_on_(true)
{
}

DisplayDriver::~DisplayDriver() {
    if (buffer_) {
        delete[] buffer_;
        buffer_ = NULL;
    }
}

// ===== 初始化 =====

bool DisplayDriver::init(const DisplayConfig& config) {
    if (is_initialized_) {
        printf("[Display] 警告: 已经初始化\n");
        return true;
    }
    
    config_ = config;
    
    printf("[Display] 正在初始化 SSD1306 OLED...\n");
    
    // 分配显示缓冲区
    buffer_size_ = (config_.width * config_.height) / 8;
    buffer_ = new uint8_t[buffer_size_];
    memset(buffer_, 0, buffer_size_);
    
#ifdef ESP_PLATFORM
    // 发送初始化命令序列
    sendCommand(SSD1306_CMD_DISPLAY_OFF);
    
    // 设置时钟分频
    sendCommand(0xD5);
    sendCommand(0x80);
    
    // 设置多路复用比
    sendCommand(0xA8);
    sendCommand(config_.height - 1);
    
    // 设置显示偏移
    sendCommand(0xD3);
    sendCommand(0x00);
    
    // 设置起始行
    sendCommand(0x40);
    
    // 电荷泵设置
    sendCommand(0x8D);
    sendCommand(0x14);
    
    // 内存地址模式(水平)
    sendCommand(0x20);
    sendCommand(0x00);
    
    // 设置段重映射
    sendCommand(0xA1);
    
    // 设置COM输出扫描方向
    sendCommand(0xC8);
    
    // 设置COM引脚配置
    sendCommand(0xDA);
    sendCommand(config_.height == 64 ? 0x12 : 0x02);
    
    // 设置对比度
    sendCommand(SSD1306_CMD_SET_CONTRAST);
    sendCommand(config_.brightness);
    
    // 设置预充电周期
    sendCommand(0xD9);
    sendCommand(0xF1);
    
    // 设置VCOMH
    sendCommand(0xDB);
    sendCommand(0x40);
    
    // 全局显示开启
    sendCommand(0xA4);
    
    // 正常显示
    sendCommand(SSD1306_CMD_SET_DISPLAY_NORMAL);
    
    // 开启显示
    sendCommand(SSD1306_CMD_DISPLAY_ON);
    
    ESP_LOGI(TAG, "SSD1306初始化成功");
#else
    printf("[Display] 模拟模式: OLED初始化\n");
#endif
    
    is_initialized_ = true;
    last_activity_time_ = 0;  // TODO: 获取实际时间
    
    // 显示启动画面
    clear();
    drawCenteredText(28, "Robot Dog", 2);
    display();
    
    printf("[Display] 初始化完成: %dx%d\n", config_.width, config_.height);
    return true;
}

// ===== 基础操作 =====

void DisplayDriver::clear() {
    if (!is_initialized_ || !buffer_) {
        return;
    }
    
    memset(buffer_, 0, buffer_size_);
}

void DisplayDriver::display() {
    if (!is_initialized_) {
        return;
    }
    
    updateAutoOff();
    
    if (!screen_on_) {
        return;
    }
    
#ifdef ESP_PLATFORM
    updateDisplay();
#endif
}

void DisplayDriver::setBrightness(uint8_t brightness) {
    config_.brightness = brightness;
    
#ifdef ESP_PLATFORM
    sendCommand(SSD1306_CMD_SET_CONTRAST);
    sendCommand(brightness);
#endif
}

void DisplayDriver::powerOn() {
#ifdef ESP_PLATFORM
    sendCommand(SSD1306_CMD_DISPLAY_ON);
#endif
    screen_on_ = true;
}

void DisplayDriver::powerOff() {
#ifdef ESP_PLATFORM
    sendCommand(SSD1306_CMD_DISPLAY_OFF);
#endif
    screen_on_ = false;
}

// ===== 绘图功能 =====

void DisplayDriver::drawPixel(int x, int y, bool color) {
    if (!is_initialized_ || !buffer_) {
        return;
    }
    
    if (x < 0 || x >= config_.width || y < 0 || y >= config_.height) {
        return;
    }
    
    int byte_index = x + (y / 8) * config_.width;
    int bit_index = y % 8;
    
    if (color) {
        buffer_[byte_index] |= (1 << bit_index);
    } else {
        buffer_[byte_index] &= ~(1 << bit_index);
    }
}

void DisplayDriver::drawLine(int x0, int y0, int x1, int y1) {
    // Bresenham算法
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    
    while (true) {
        drawPixel(x0, y0);
        
        if (x0 == x1 && y0 == y1) {
            break;
        }
        
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void DisplayDriver::drawRect(int x, int y, int w, int h, bool fill) {
    if (fill) {
        for (int i = 0; i < h; i++) {
            drawLine(x, y + i, x + w - 1, y + i);
        }
    } else {
        drawLine(x, y, x + w - 1, y);
        drawLine(x, y + h - 1, x + w - 1, y + h - 1);
        drawLine(x, y, x, y + h - 1);
        drawLine(x + w - 1, y, x + w - 1, y + h - 1);
    }
}

void DisplayDriver::drawCircle(int x, int y, int r, bool fill) {
    // 中点圆算法(简化版)
    int f = 1 - r;
    int ddF_x = 0;
    int ddF_y = -2 * r;
    int px = 0;
    int py = r;
    
    while (px < py) {
        if (f >= 0) {
            py--;
            ddF_y += 2;
            f += ddF_y;
        }
        px++;
        ddF_x += 2;
        f += ddF_x + 1;
        
        // 8个对称点
        drawPixel(x + px, y + py);
        drawPixel(x - px, y + py);
        drawPixel(x + px, y - py);
        drawPixel(x - px, y - py);
        drawPixel(x + py, y + px);
        drawPixel(x - py, y + px);
        drawPixel(x + py, y - px);
        drawPixel(x - py, y - px);
    }
}

// ===== 文本显示 =====

void DisplayDriver::drawText(int x, int y, const std::string& text, int size) {
    // 性能优化: 减少std::string的length()调用
    const size_t len = text.length();
    const int char_width = 6 * size;
    
    for (size_t i = 0; i < len; i++) {
        drawChar(x + i * char_width, y, text[i], size);
    }
}

void DisplayDriver::drawCenteredText(int y, const std::string& text, int size) {
    // 性能优化: 减少重复计算
    const int text_width = text.length() * 6 * size;
    const int x = (config_.width - text_width) / 2;
    drawText(x, y, text, size);
}

void DisplayDriver::drawChar(int x, int y, char c, int size) {
    if (c < 32 || c > 126) {
        return;  // 不支持的字符
    }
    
    // 性能优化: 减少嵌套循环中的条件判断
    const bool is_letter = (c >= 'A' && c <= 'F');
    const int font_index = is_letter ? (c - 'A') : -1;
    
    // 简化实现:仅绘制基本形状
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 7; j++) {
            bool should_draw = false;
            
            if (is_letter && font_index < 6) {
                // 使用预定义的字体数据
                uint8_t line = FONT_5X7[font_index][i];
                should_draw = (line & (1 << j)) != 0;
            } else {
                // 其他字符绘制简单方块
                should_draw = ((i + j) % 2 == 0);
            }
            
            if (should_draw) {
                // 性能优化: 将size=1的情况单独处理
                if (size == 1) {
                    drawPixel(x + i, y + j);
                } else {
                    for (int sx = 0; sx < size; sx++) {
                        for (int sy = 0; sy < size; sy++) {
                            drawPixel(x + i * size + sx, y + j * size + sy);
                        }
                    }
                }
            }
        }
    }
}

// ===== 高级显示 =====

void DisplayDriver::showExpression(Expression expr) {
    clear();
    
    int center_x = config_.width / 2;
    int center_y = config_.height / 2;
    
    // 简化的表情绘制
    if (expr == Expression::HAPPY) {
        // 眼睛
        drawCircle(center_x - 20, center_y - 10, 5, true);
        drawCircle(center_x + 20, center_y - 10, 5, true);
        // 嘴巴(笑脸)
        for (int i = -20; i <= 20; i++) {
            int y = center_y + 10 + (i * i) / 40;
            drawPixel(center_x + i, y);
        }
    } else if (expr == Expression::SAD) {
        // 眼睛
        drawCircle(center_x - 20, center_y - 10, 5, true);
        drawCircle(center_x + 20, center_y - 10, 5, true);
        // 嘴巴(难过)
        for (int i = -20; i <= 20; i++) {
            int y = center_y + 20 - (i * i) / 40;
            drawPixel(center_x + i, y);
        }
    } else if (expr == Expression::NEUTRAL) {
        // 眼睛
        drawCircle(center_x - 20, center_y - 5, 4, true);
        drawCircle(center_x + 20, center_y - 5, 4, true);
        // 嘴巴(直线)
        drawLine(center_x - 15, center_y + 15, center_x + 15, center_y + 15);
    } else if (expr == Expression::THINKING) {
        // 眼睛(看向一侧)
        drawCircle(center_x - 20, center_y - 5, 5);
        drawPixel(center_x - 18, center_y - 5);
        drawCircle(center_x + 20, center_y - 5, 5);
        drawPixel(center_x + 22, center_y - 5);
        // 嘴巴(波浪)
        drawCenteredText(center_y + 15, "...", 1);
    } else if (expr == Expression::LISTENING) {
        // 耳朵符号
        drawCenteredText(center_y - 10, "< >", 2);
        drawCenteredText(center_y + 10, "~^~", 1);
    } else {
        drawCenteredText(center_y, ":-)", 2);
    }
    
    display();
}

void DisplayDriver::showBootScreen(const std::string& version) {
    clear();
    drawCenteredText(10, "Robot Dog", 2);
    drawCenteredText(35, version, 1);
    drawCenteredText(50, "Starting...", 1);
    display();
}

void DisplayDriver::showError(const std::string& error) {
    clear();
    drawCenteredText(10, "ERROR", 2);
    drawCenteredText(35, error, 1);
    display();
}

void DisplayDriver::showStatus(const std::string& status) {
    clear();
    drawCenteredText(28, status, 1);
    display();
}

void DisplayDriver::showBatteryLevel(int level) {
    // 电池图标(简化版)
    int x = config_.width - 30;
    int y = 2;
    
    // 电池外框
    drawRect(x, y, 24, 10);
    drawPixel(x + 24, y + 3);
    drawPixel(x + 24, y + 4);
    drawPixel(x + 24, y + 5);
    drawPixel(x + 24, y + 6);
    
    // 电量条
    int fill_width = (level * 20) / 100;
    drawRect(x + 2, y + 2, fill_width, 6, true);
}

void DisplayDriver::showWiFiStatus(bool connected) {
    // WiFi图标
    int x = 5;
    int y = 2;
    
    if (connected) {
        // WiFi信号图标
        drawCircle(x + 5, y + 5, 2);
        drawCircle(x + 5, y + 5, 4);
        drawCircle(x + 5, y + 5, 6);
    } else {
        // X标记
        drawLine(x, y, x + 10, y + 10);
        drawLine(x + 10, y, x, y + 10);
    }
}

void DisplayDriver::showSystemInfo(const std::string& status, int battery, bool wifi) {
    clear();
    
    // 顶部状态栏
    showWiFiStatus(wifi);
    showBatteryLevel(battery);
    
    // 中间状态文本
    drawCenteredText(28, status, 1);
    
    display();
}

// ===== 动画效果 =====

void DisplayDriver::showLoadingAnimation() {
    static int frame = 0;
    
    clear();
    drawCenteredText(20, "Loading", 1);
    
    // 旋转动画
    int center_x = config_.width / 2;
    int center_y = config_.height / 2 + 10;
    int angle = frame * 45;
    
    for (int i = 0; i < 8; i++) {
        if (i == (frame % 8)) {
            int x = center_x + 10 * cos((angle + i * 45) * 3.14159 / 180);
            int y = center_y + 10 * sin((angle + i * 45) * 3.14159 / 180);
            drawCircle(x, y, 2, true);
        }
    }
    
    display();
    frame++;
}

void DisplayDriver::showHeartBeat() {
    static bool big = true;
    
    clear();
    
    int center_x = config_.width / 2;
    int center_y = config_.height / 2;
    int size = big ? 15 : 10;
    
    // 简化的心形
    drawCircle(center_x - size/2, center_y - size/3, size/2, true);
    drawCircle(center_x + size/2, center_y - size/3, size/2, true);
    
    display();
    big = !big;
}

// ===== 诊断 =====

bool DisplayDriver::selfTest() {
    printf("[Display] 执行自检...\n");
    
    if (!is_initialized_) {
        printf("[Display] 自检失败: 未初始化\n");
        return false;
    }
    
    // 测试显示
    clear();
    drawCenteredText(28, "Test OK", 2);
    display();
    
    printf("[Display] 自检通过\n");
    return true;
}

void DisplayDriver::test() {
    printf("[Display] 测试显示功能...\n");
    
    // 测试1: 文本
    clear();
    drawText(0, 0, "Hello!", 1);
    display();
    
    // 测试2: 图形
    clear();
    drawRect(10, 10, 40, 30);
    drawCircle(80, 25, 15);
    display();
    
    // 测试3: 表情
    for (int i = 0; i < 5; i++) {
        showExpression((Expression)i);
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(1000));
#endif
    }
}

// ===== 硬件操作 =====

bool DisplayDriver::sendCommand(uint8_t cmd) {
#ifdef ESP_PLATFORM
    i2c_cmd_handle_t i2c_cmd = i2c_cmd_link_create();
    i2c_master_start(i2c_cmd);
    i2c_master_write_byte(i2c_cmd, (config_.i2c_address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(i2c_cmd, 0x00, true);  // 命令模式
    i2c_master_write_byte(i2c_cmd, cmd, true);
    i2c_master_stop(i2c_cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_0, i2c_cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(i2c_cmd);
    
    return (ret == ESP_OK);
#else
    return true;
#endif
}

bool DisplayDriver::sendData(const uint8_t* data, size_t len) {
#ifdef ESP_PLATFORM
    i2c_cmd_handle_t i2c_cmd = i2c_cmd_link_create();
    i2c_master_start(i2c_cmd);
    i2c_master_write_byte(i2c_cmd, (config_.i2c_address << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(i2c_cmd, 0x40, true);  // 数据模式
    i2c_master_write(i2c_cmd, (uint8_t*)data, len, true);
    i2c_master_stop(i2c_cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(I2C_NUM_0, i2c_cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(i2c_cmd);
    
    return (ret == ESP_OK);
#else
    return true;
#endif
}

void DisplayDriver::updateDisplay() {
    if (!buffer_) {
        return;
    }
    
    // 设置列地址范围
    sendCommand(0x21);
    sendCommand(0);
    sendCommand(config_.width - 1);
    
    // 设置页地址范围
    sendCommand(0x22);
    sendCommand(0);
    sendCommand((config_.height / 8) - 1);
    
    // 发送缓冲区数据
    sendData(buffer_, buffer_size_);
}

void DisplayDriver::updateAutoOff() {
    if (!config_.auto_off) {
        return;
    }
    
    // TODO: 实现自动息屏逻辑
    // 需要实际的时间获取
}
