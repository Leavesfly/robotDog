/**
 * @file config.h
 * @brief 全局配置文件
 */

#ifndef CONFIG_H
#define CONFIG_H

// ===== 硬件配置 =====

// I2C配置
#define I2C_SDA_PIN             21
#define I2C_SCL_PIN             22
#define I2C_FREQ_HZ             100000

// 摄像头配置
#define CAM_PIN_PWDN            -1
#define CAM_PIN_RESET           -1
#define CAM_PIN_XCLK            15
#define CAM_PIN_SIOD            25
#define CAM_PIN_SIOC            23
#define CAM_PIN_D7              19
#define CAM_PIN_D6              36
#define CAM_PIN_D5              18
#define CAM_PIN_D4              39
#define CAM_PIN_D3              5
#define CAM_PIN_D2              34
#define CAM_PIN_D1              35
#define CAM_PIN_D0              32
#define CAM_PIN_VSYNC           25
#define CAM_PIN_HREF            26
#define CAM_PIN_PCLK            27

// 音频配置
#define I2S_WS_PIN              25
#define I2S_SD_PIN              26
#define I2S_SCK_PIN             27
#define I2S_SAMPLE_RATE         16000

// 舵机配置
#define SERVO_DRIVER_ADDR       0x40
#define SERVO_FREQ_HZ           50
#define SERVO_COUNT             12

// ===== WiFi配置 =====

#define WIFI_SSID               "your-wifi-ssid"
#define WIFI_PASSWORD           "your-wifi-password"
#define WIFI_MAX_RETRY          5

// ===== LLM配置 =====

// 选择LLM提供商
#define LLM_PROVIDER_QWEN       1
#define LLM_PROVIDER_OPENAI     0

#if LLM_PROVIDER_QWEN
    // 通义千问配置
    #define LLM_API_KEY         "sk-your-dashscope-key"
    #define LLM_BASE_URL        "https://dashscope.aliyuncs.com/compatible-mode/v1"
    #define LLM_MODEL           "qwen-vl-max"
    #define LLM_VISION_MODEL    "qwen-vl-max"
#elif LLM_PROVIDER_OPENAI
    // OpenAI配置
    #define LLM_API_KEY         "sk-your-openai-key"
    #define LLM_BASE_URL        "https://api.openai.com/v1"
    #define LLM_MODEL           "gpt-4o-mini"
    #define LLM_VISION_MODEL    "gpt-4o"
#endif

// ===== Agent配置 =====

// 推理配置
#define AGENT_MAX_STEPS         30
#define AGENT_TIMEOUT_SECONDS   300
#define AGENT_TEMPERATURE       0.7f
#define AGENT_MAX_TOKENS        500

// 安全配置
#define SAFETY_MIN_BATTERY      15.0f      // 最低电量(%)
#define SAFETY_MAX_PITCH        30.0f      // 最大俯仰角(度)
#define SAFETY_MAX_ROLL         30.0f      // 最大横滚角(度)

// 运行模式配置
#define MODE_DEGRADED_RSSI      -70        // RSSI阈值：低于此值进入 DEGRADED 模式
#define MODE_OFFLINE_RSSI       -85        // RSSI阈值：低于此值进入 OFFLINE_SAFE 模式
#define MODE_DEGRADED_RTT_MS    2000       // RTT阈值：大于此值进入 DEGRADED 模式
#define MODE_CHECK_INTERVAL_MS  10000      // 模式检查间隔(10秒)

// 各模式下的行为约束
#define OFFLINE_ALLOW_NEW_TASK  false      // OFFLINE_SAFE 模式是否允许新任务
#define DEGRADED_MAX_TASK_STEPS 10         // DEGRADED 模式最大任务步数

// 性能配置
#define PERCEPTION_CACHE_MS     500        // 感知缓存时间(毫秒)
#define LLM_TIMEOUT_MS          10000      // LLM超时(毫秒)
#define ACTION_TIMEOUT_MS       30000      // 动作超时(毫秒)

// ===== 调试配置 =====

// 日志级别
#define LOG_LEVEL_AGENT         3  // 0=None, 1=Error, 2=Warning, 3=Info, 4=Debug
#define LOG_LEVEL_PERCEPTION    3
#define LOG_LEVEL_REASONING     3
#define LOG_LEVEL_EXECUTION     3

// 调试开关
#define DEBUG_SAVE_IMAGES       0  // 是否保存调试图像
#define DEBUG_MOCK_LLM          0  // 是否使用模拟LLM(无需API)
#define DEBUG_MOCK_HARDWARE     1  // 是否使用模拟硬件(无需实际硬件)

// ===== 任务预设 =====

// 预定义任务描述
#define TASK_SIMPLE_MOVE        "向前走2米然后停下"
#define TASK_LOOK_AROUND        "环顾四周观察环境"
#define TASK_FIND_OBJECT        "找到红色的球"
#define TASK_PICKUP_OBJECT      "找到红色的球并拿给我"

#endif // CONFIG_H
