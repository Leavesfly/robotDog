/**
 * @file main.cpp
 * @brief 主程序入口 - ReAct智能体机器狗 (robotDog_agent专属架构)
 * 
 * 架构特点:
 * 1. WiFi独立初始化 (AI推理依赖网络)
 * 2. AgentCore封装三层初始化 (感知/推理/执行)
 * 3. 唤醒词检测 + 语音交互
 * 4. FreeRTOS双核任务架构
 */

#include <stdio.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#define LOG_INFO(fmt, ...)  ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  ESP_LOGW(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...)  printf("[INFO] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  printf("[WARN] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR] " fmt "\n", ##__VA_ARGS__)
#define vTaskDelay(x) 
#define pdMS_TO_TICKS(x) (x)
#define xTaskGetTickCount() 0
#define esp_get_free_heap_size() 0
#endif

#include "agent/agent_core.h"
#include "network/wifi_manager.h"
#include "reasoning/wakeword_detector.h"
#include "config.h"

static const char* TAG = "MAIN";

// ===== 全局对象 =====
static WiFiManager* g_wifi = nullptr;
static WakewordDetector* g_wakeword = nullptr;
// g_agent_core 已在 agent_core.cpp 中定义,这里通过 agent_core.h 的 extern 声明使用

// ===== 回调函数 =====

/**
 * @brief 日志回调函数
 */
void onAgentLog(const char* message) {
    LOG_INFO("%s", message);
}

/**
 * @brief 状态变化回调
 */
void onStateChange(AgentState old_state, AgentState new_state) {
    const char* state_names[] = {
        "IDLE", "INITIALIZING", "OBSERVING", "THINKING",
        "ACTING", "TASK_COMPLETED", "TASK_FAILED", "PAUSED", "ERROR"
    };
    
    int old_idx = static_cast<int>(old_state);
    int new_idx = static_cast<int>(new_state);
    
    const char* old_name = (old_idx >= 0 && old_idx < 9) ? state_names[old_idx] : "UNKNOWN";
    const char* new_name = (new_idx >= 0 && new_idx < 9) ? state_names[new_idx] : "UNKNOWN";
    
    LOG_INFO("[State] %s -> %s", old_name, new_name);
}

/**
 * @brief 进度更新回调
 */
void onProgressUpdate(const TaskProgress& progress) {
    LOG_INFO("[Progress] Step %d/%d (%.1f%%) - %s",
             progress.current_step,
             progress.total_steps,
             progress.completion_percent,
             progress.current_goal.c_str());
}

// ============================================================
//                    三阶段初始化
// ============================================================

/**
 * @brief 阶段1: 网络初始化
 * WiFi必须先于AgentCore初始化,因为AI推理依赖网络
 */
bool init_network() {
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("📡 阶段1: 网络初始化");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    
    g_wifi = new WiFiManager();
    
    if (!g_wifi->init()) {
        LOG_ERROR("WiFi管理器初始化失败");
        return false;
    }
    LOG_INFO("✓ WiFi管理器初始化完成");
    
    LOG_INFO("正在连接 %s ...", WIFI_SSID);
    if (!g_wifi->connect(WIFI_SSID, WIFI_PASSWORD)) {
        LOG_ERROR("WiFi连接失败");
        return false;
    }
    
    LOG_INFO("✓ WiFi已连接");
    LOG_INFO("  IP地址: %s", g_wifi->getIPAddress().c_str());
    LOG_INFO("  信号强度: %d dBm", g_wifi->getRSSI());
    
    return true;
}

/**
 * @brief 阶段2: 唤醒词检测器初始化
 * 独立的语音交互入口,允许失败(非致命)
 */
bool init_wakeword() {
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("🎤 阶段2: 唤醒词检测器初始化");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    
    g_wakeword = new WakewordDetector();
    
    WakewordConfig config;
    config.threshold = 0.7f;
    config.sample_rate = I2S_SAMPLE_RATE;
    config.use_deep_learning = false;  // 先用能量检测
    
    if (!g_wakeword->init(config)) {
        LOG_WARN("⚠ 唤醒词检测器初始化失败(非致命,继续运行)");
        delete g_wakeword;
        g_wakeword = nullptr;
        // 不返回false,允许无唤醒词运行
    } else {
        LOG_INFO("✓ 唤醒词检测器就绪");
        LOG_INFO("  支持唤醒词: \"Hi Dog\", \"Hey Robot\"");
    }
    
    return true;
}

/**
 * @brief 阶段3: ReAct智能体初始化
 * AgentCore.init()会级联初始化:
 *   - PerceptionLayer (摄像头/IMU/音频驱动)
 *   - ReasoningEngine (LLM客户端/Prompt构建器)
 *   - ExecutionLayer (运动控制器/机械臂)
 */
bool init_agent() {
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("🤖 阶段3: ReAct智能体初始化");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    
    g_agent_core = new AgentCore();
    
    // 设置回调(初始化前设置,以便捕获初始化日志)
    g_agent_core->setLogCallback(onAgentLog);
    g_agent_core->setStateCallback(onStateChange);
    g_agent_core->setProgressCallback(onProgressUpdate);
    
    // AgentCore.init() 内部会级联初始化三层
    if (!g_agent_core->init()) {
        LOG_ERROR("AgentCore初始化失败");
        return false;
    }
    
    LOG_INFO("✓ ReAct智能体核心就绪");
    LOG_INFO("  架构: Observe → Think → Act");
    LOG_INFO("  推理引擎: %s", LLM_MODEL);
    
    return true;
}

// ============================================================
//                    FreeRTOS 任务
// ============================================================

#ifdef ESP_PLATFORM

/**
 * @brief 唤醒词监听任务 (Core 0, 优先级3)
 * 持续监听音频,检测唤醒词后触发任务执行
 */
void wakeword_task(void* param) {
    LOG_INFO("▶ 唤醒词监听任务启动 (Core %d)", xPortGetCoreID());
    
    int16_t audio_buffer[480];  // 30ms @ 16kHz
    bool demo_executed = false;
    uint32_t start_time = xTaskGetTickCount();
    
    while (1) {
        // 检测唤醒词
        if (g_wakeword && g_wakeword->isInitialized()) {
            // TODO: 从PerceptionLayer获取音频数据
            // 这里简化处理,实际应从perception层获取
            memset(audio_buffer, 0, sizeof(audio_buffer));
            
            WakewordResult result = g_wakeword->detect(audio_buffer, 480);
            
            if (result.type != WAKEWORD_NONE && result.confidence > 0.7f) {
                LOG_INFO("🎤 检测到唤醒词! (类型: %d, 置信度: %.2f)", 
                        result.type, result.confidence);
                
                // TODO: 调用ASR获取用户语音指令
                // 这里使用示例任务
                std::string user_command = TASK_FIND_OBJECT;
                
                // 执行任务
                if (g_agent_core && !g_agent_core->isRunning()) {
                    LOG_INFO("🎯 开始执行任务: %s", user_command.c_str());
                    
                    TaskConfig config;
                    config.max_steps = 20;
                    config.timeout_seconds = 180;
                    config.enable_vision = true;
                    config.enable_safety_check = true;
                    config.verbose_logging = true;
                    
                    bool success = g_agent_core->executeTask(user_command, config);
                    
                    if (success) {
                        LOG_INFO("✅ 任务完成!");
                    } else {
                        LOG_WARN("❌ 任务失败");
                    }
                }
            }
        }
        
        // 演示模式: 5秒后自动执行一次测试任务
        if (!demo_executed && (xTaskGetTickCount() - start_time) > pdMS_TO_TICKS(5000)) {
            demo_executed = true;
            
            if (g_agent_core && !g_agent_core->isRunning()) {
                LOG_INFO("");
                LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
                LOG_INFO("🎯 演示模式: 自动执行测试任务");
                LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
                
                TaskConfig config;
                config.max_steps = 20;
                config.timeout_seconds = 180;
                config.enable_vision = true;
                config.enable_safety_check = true;
                config.verbose_logging = true;
                
                bool success = g_agent_core->executeTask(TASK_SIMPLE_MOVE, config);
                
                if (success) {
                    LOG_INFO("✅ 演示任务完成!");
                    
                    // 打印思考链
                    ThoughtChain chain = g_agent_core->getThoughtChain();
                    LOG_INFO("🧠 思考链: %s", chain.getSummary().c_str());
                } else {
                    LOG_WARN("❌ 演示任务失败");
                }
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(30));  // 30ms采样周期
    }
}

/**
 * @brief 运动更新任务 (Core 1, 高优先级)
 * 50Hz更新步态和运动控制
 */
void motion_task(void* param) {
    LOG_INFO("▶ 运动控制任务启动 (Core %d, 50Hz)", xPortGetCoreID());
    
    const TickType_t period = pdMS_TO_TICKS(20);  // 50Hz = 20ms
    TickType_t last_wake = xTaskGetTickCount();
    
    while (1) {
        // ExecutionLayer内部的MotionController会处理步态更新
        // 这里保持周期性调度,实际更新由ExecutionLayer内部管理
        
        // 如果需要主动触发更新,可以通过ExecutionLayer接口
        // 当前设计中,运动更新已集成在execute()调用中
        
        vTaskDelayUntil(&last_wake, period);
    }
}

/**
 * @brief 系统监控任务 (优先级2)
 * 定期检查系统状态,处理错误恢复
 */
void monitor_task(void* param) {
    LOG_INFO("▶ 系统监控任务启动");
    
    while (1) {
        // 1. 检查网络状态
        if (g_wifi && !g_wifi->isConnected()) {
            LOG_WARN("⚠ 网络断开,尝试重连...");
            if (g_wifi->connect(WIFI_SSID, WIFI_PASSWORD)) {
                LOG_INFO("✓ 网络重连成功");
            }
        }
        
        // 2. 打印系统状态
        if (g_agent_core) {
            LOG_INFO("[状态] Agent: %s | 内存: %lu bytes | WiFi: %s",
                    g_agent_core->getStateName(),
                    (unsigned long)esp_get_free_heap_size(),
                    (g_wifi && g_wifi->isConnected()) ? "已连接" : "断开");
        }
        
        vTaskDelay(pdMS_TO_TICKS(10000));  // 10秒检查一次
    }
}

#endif  // ESP_PLATFORM

// ============================================================
//                    主程序入口
// ============================================================

/**
 * @brief 应用程序主函数
 */
extern "C" void app_main(void) {
    printf("\n");
    printf("╔═══════════════════════════════════════════════════════╗\n");
    printf("║                                                       ║\n");
    printf("║   🤖 RobotDog Agent - ReAct具身智能体                ║\n");
    printf("║                                                       ║\n");
    printf("║   架构: Observe → Think → Act                        ║\n");
    printf("║   特点: 三层封装 | 唤醒词触发 | 双核调度              ║\n");
    printf("║                                                       ║\n");
    printf("╚═══════════════════════════════════════════════════════╝\n");
    printf("\n");
    
    // ===== 三阶段初始化 =====
    
    // 阶段1: WiFi (AI推理依赖网络,必须先初始化)
    if (!init_network()) {
        LOG_ERROR("❌ 网络初始化失败,系统停止");
        return;
    }
    
    // 阶段2: 唤醒词检测器 (可选,失败不影响运行)
    init_wakeword();
    
    // 阶段3: AgentCore (级联初始化感知/推理/执行三层)
    if (!init_agent()) {
        LOG_ERROR("❌ Agent初始化失败,系统停止");
        return;
    }
    
    printf("\n");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("✅ 系统初始化完成");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    printf("\n");
    
#ifdef ESP_PLATFORM
    // ===== 创建FreeRTOS任务 =====
    
    LOG_INFO("🚀 创建FreeRTOS任务...");
    
    // 唤醒词监听任务 - Core 0 (AI推理)
    xTaskCreatePinnedToCore(
        wakeword_task,      // 任务函数
        "wakeword",         // 任务名
        8192,               // 栈大小 (需要处理音频)
        NULL,               // 参数
        3,                  // 优先级
        NULL,               // 句柄
        0                   // Core 0
    );
    
    // 运动控制任务 - Core 1 (实时控制,高优先级)
    xTaskCreatePinnedToCore(
        motion_task,
        "motion",
        4096,
        NULL,
        10,                 // 高优先级
        NULL,
        1                   // Core 1
    );
    
    // 系统监控任务 - 任意核心
    xTaskCreate(
        monitor_task,
        "monitor",
        4096,
        NULL,
        2,
        NULL
    );
    
    LOG_INFO("✓ 所有任务已创建");
    printf("\n");
    LOG_INFO("╔═══════════════════════════════════════════════════╗");
    LOG_INFO("║   💡 说 \"Hi Dog\" 唤醒,或等待5秒自动演示        ║");
    LOG_INFO("╚═══════════════════════════════════════════════════╝");
    printf("\n");
    
    // 主循环保持运行
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
#else
    // ===== 非ESP平台: 简单演示模式 =====
    
    LOG_INFO("📋 非ESP平台演示模式");
    printf("\n");
    
    // 直接执行测试任务
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("🎯 执行演示任务: %s", TASK_SIMPLE_MOVE);
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    printf("\n");
    
    TaskConfig config;
    config.max_steps = 20;
    config.timeout_seconds = 180;
    config.enable_vision = true;
    config.enable_safety_check = true;
    config.verbose_logging = true;
    
    bool success = g_agent_core->executeTask(TASK_SIMPLE_MOVE, config);
    
    printf("\n");
    if (success) {
        LOG_INFO("✅ 任务完成!");
        
        // 打印思考链
        LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
        LOG_INFO("🧠 思考链回顾:");
        LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
        
        ThoughtChain chain = g_agent_core->getThoughtChain();
        printf("%s\n", chain.getSummary().c_str());
    } else {
        LOG_WARN("❌ 任务失败");
    }
    
    // 清理
    printf("\n");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    LOG_INFO("🔚 程序结束");
    LOG_INFO("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    
    delete g_agent_core;
    g_agent_core = nullptr;
    delete g_wakeword;
    g_wakeword = nullptr;
    delete g_wifi;
    g_wifi = nullptr;
    
#endif
}
