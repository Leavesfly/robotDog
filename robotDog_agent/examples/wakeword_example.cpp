/**
 * @file wakeword_example.cpp
 * @brief 唤醒词检测使用示例 - ESP-SR 增强版本
 * 
 * 更新日期: 2025-12-29
 * 版本: v2.0 - 集成 ESP-SR 库
 */

#include "reasoning/wakeword_detector.h"
#include "reasoning/wakeword_detector_dl.h"
#include "hardware/audio_driver.h"
#include <stdio.h>

/**
 * @brief 示例1: 使用 ESP-SR 唤醒词检测 (推荐)
 */
void example_esp_sr_wakeword() {
    printf("===== ESP-SR 唤醒词检测示例 =====\n");
    
    // 1. 创建检测器
    WakewordDetector detector;
    
    // 2. 配置 ESP-SR 参数
    WakewordConfig config;
    config.use_esp_sr = true;           // 启用 ESP-SR
    config.model_name = "hilexin";      // 使用 "Hi 乐鑫" 模型
    config.threshold = 0.7f;            // 阈值
    config.sample_rate = 16000;         // 16kHz
    config.frame_size = 480;            // 30ms帧
    config.vad_mode = 2;                // VAD 正常模式
    
    // 3. 初始化
    if (!detector.init(config)) {
        printf("初始化失败!\n");
        return;
    }
    
    printf("检测模式: %s\n", detector.getMode());
    printf("开始监听唤醒词...\n\n");
    
    // 4. 模拟音频数据（实际应从麦克风读取）
    int16_t audio_data[480];
    for (int i = 0; i < 480; i++) {
        // 模拟语音信号
        audio_data[i] = (i % 100 < 50) ? 15000 : -15000;
    }
    
    // 5. 检测
    WakewordResult result = detector.detect(audio_data, 480);
    
    // 6. 处理结果
    if (result.type != WAKEWORD_NONE) {
        printf("✅ ESP-SR 检测到唤醒词!\n");
        printf("   类型: %d\n", result.type);
        printf("   置信度: %.2f\n", result.confidence);
    } else {
        printf("❌ 未检测到唤醒词\n");
    }
    
    printf("\n");
}

/**
 * @brief 示例2: 能量检测（回退方案）
 */
void example_basic_wakeword() {
    printf("===== 基础唤醒词检测示例 =====\n");
    
    // 1. 创建检测器
    WakewordDetector detector;
    
    // 2. 配置参数（不使用 ESP-SR）
    WakewordConfig config;
    config.use_esp_sr = false;        // 关闭 ESP-SR
    config.threshold = 0.7f;          // 检测阈值
    config.sample_rate = 16000;       // 16kHz采样率
    config.frame_size = 480;          // 30ms帧
    
    // 3. 初始化
    if (!detector.init(config)) {
        printf("初始化失败!\n");
        return;
    }
    
    printf("检测模式: %s\n", detector.getMode());
    
    // 4. 模拟音频数据（实际应从麦克风读取）
    int16_t audio_data[480];
    for (int i = 0; i < 480; i++) {
        // 模拟一段有能量的音频（实际应从麦克风读取）
        audio_data[i] = (i % 2 == 0) ? 10000 : -10000;
    }
    
    // 5. 检测
    WakewordResult result = detector.detect(audio_data, 480);
    
    // 6. 处理结果
    if (result.type != WAKEWORD_NONE) {
        printf("✅ 检测到唤醒词!\n");
        printf("   类型: %d\n", result.type);
        printf("   置信度: %.2f\n", result.confidence);
    } else {
        printf("❌ 未检测到唤醒词\n");
    }
    
    printf("\n");
}

/**
 * @brief 示例2: 集成麦克风的实时检测
 */
void example_realtime_detection() {
    printf("===== 实时唤醒词检测示例 =====\n");
    
    // 1. 初始化麦克风
    MicrophoneDriver microphone;
    MicrophoneConfig mic_config;
    mic_config.format.sample_rate = 16000;
    mic_config.format.channels = 1;
    
    if (!microphone.init(mic_config)) {
        printf("麦克风初始化失败!\n");
        return;
    }
    
    // 2. 初始化唤醒词检测器
    WakewordDetector detector;
    WakewordConfig ww_config;
    ww_config.threshold = 0.6f;  // 较低的阈值，提高灵敏度
    detector.init(ww_config);
    
    // 3. 开始录音
    microphone.startRecording();
    printf("开始监听唤醒词...\n");
    
    // 4. 实时检测循环
    int16_t audio_buffer[480];
    int detection_count = 0;
    
    for (int i = 0; i < 100; i++) {  // 模拟100帧
        // 读取音频
        int samples_read = microphone.read(audio_buffer, 480);
        
        if (samples_read > 0) {
            // 检测唤醒词
            WakewordResult result = detector.detect(audio_buffer, samples_read);
            
            if (result.type != WAKEWORD_NONE) {
                detection_count++;
                printf("  [帧%d] 检测到唤醒词! 置信度: %.2f\n", 
                       i, result.confidence);
                
                // 触发后续动作
                // triggerVoiceAssistant();
                break;
            }
        }
        
        // delay(20);  // 等待20ms（模拟实时处理）
    }
    
    // 5. 停止录音
    microphone.stopRecording();
    
    printf("检测完成，共检测到 %d 次唤醒词\n", detection_count);
    printf("\n");
}

/**
 * @brief 示例3: 深度学习检测器（需要TFLite Micro）
 */
void example_dl_detection() {
    printf("===== 深度学习唤醒词检测示例 =====\n");
    
    // 1. 创建深度学习检测器
    WakewordDetectorDL detector;
    
    // 2. 初始化（需要TFLite Micro支持）
    if (!detector.init()) {
        printf("深度学习检测器初始化失败（可能缺少TFLite Micro）\n");
        printf("回退到能量检测模式\n\n");
        return;
    }
    
    // 3. 处理音频流
    printf("使用深度学习模型检测唤醒词...\n");
    
    int16_t audio_frame[480];
    for (int i = 0; i < 50; i++) {  // 50帧 = 1.5秒
        // 模拟音频输入
        // 实际应从麦克风读取
        
        // 处理音频帧
        WakewordResult result = detector.processAudio(audio_frame, 480);
        
        if (result.type != WAKEWORD_NONE) {
            printf("  检测到唤醒词: %s (置信度: %.2f)\n",
                   result.type == WAKEWORD_HI_DOG ? "Hi Dog" : "Hey Robot",
                   result.confidence);
            break;
        }
    }
    
    printf("\n");
}

/**
 * @brief 示例4: 在ReAct Agent中集成
 */
void example_react_integration() {
    printf("===== ReAct Agent集成示例 =====\n");
    printf("演示如何在ReAct框架中使用唤醒词检测\n\n");
    
    printf("// 在AgentCore中集成:\n");
    printf("class AgentCore {\n");
    printf("private:\n");
    printf("    WakewordDetector wakeword_detector_;\n");
    printf("    MicrophoneDriver microphone_;\n");
    printf("    \n");
    printf("public:\n");
    printf("    void waitForWakeword() {\n");
    printf("        microphone_.startRecording();\n");
    printf("        \n");
    printf("        while (true) {\n");
    printf("            int16_t audio[480];\n");
    printf("            int samples = microphone_.read(audio, 480);\n");
    printf("            \n");
    printf("            WakewordResult result = wakeword_detector_.detect(audio, samples);\n");
    printf("            \n");
    printf("            if (result.type != WAKEWORD_NONE) {\n");
    printf("                ESP_LOGI(TAG, \"Wakeword detected, starting task...\");\n");
    printf("                \n");
    printf("                // 播放提示音\n");
    printf("                playBeep();\n");
    printf("                \n");
    printf("                // 开始语音识别和任务执行\n");
    printf("                startVoiceTask();\n");
    printf("                break;\n");
    printf("            }\n");
    printf("        }\n");
    printf("        \n");
    printf("        microphone_.stopRecording();\n");
    printf("    }\n");
    printf("};\n\n");
}

/**
 * @brief 示例5: 参数调优
 */
void example_parameter_tuning() {
    printf("===== 参数调优示例 =====\n");
    
    WakewordDetector detector;
    WakewordConfig config;
    
    // 测试不同阈值
    printf("测试不同检测阈值:\n");
    float thresholds[] = {0.5f, 0.6f, 0.7f, 0.8f, 0.9f};
    
    for (int i = 0; i < 5; i++) {
        config.threshold = thresholds[i];
        detector.init(config);
        
        printf("  阈值 %.1f: ", config.threshold);
        
        // 模拟测试
        int16_t audio[480];
        // ... 填充测试数据 ...
        
        WakewordResult result = detector.detect(audio, 480);
        printf("%s (置信度: %.2f)\n",
               result.type != WAKEWORD_NONE ? "检测到" : "未检测",
               result.confidence);
    }
    
    printf("\n调优建议:\n");
    printf("  - 阈值过低: 容易误触发（噪声敏感）\n");
    printf("  - 阈值过高: 不容易触发（需要大声）\n");
    printf("  - 推荐范围: 0.6 - 0.8\n");
    printf("  - 环境噪声大: 提高阈值到 0.8+\n");
    printf("  - 安静环境: 可降低到 0.5-0.6\n");
    printf("\n");
}

/**
 * @brief 主函数
 */
int main() {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════╗\n");
    printf("║   robotDog_agent 唤醒词检测使用示例 (ESP-SR)        ║\n");
    printf("║   Wakeword Detection Examples (ESP-SR Enhanced)        ║\n");
    printf("╚════════════════════════════════════════════════════════╝\n");
    printf("\n");
    
    // 运行示例
    example_esp_sr_wakeword();  // 新增: ESP-SR 示例
    example_basic_wakeword();
    // example_realtime_detection();  // 需要实际硬件
    example_dl_detection();
    example_react_integration();
    example_parameter_tuning();
    
    printf("╔════════════════════════════════════════════════════════╗\n");
    printf("║   所有示例运行完成                                    ║\n");
    printf("╚════════════════════════════════════════════════════════╝\n");
    
    return 0;
}

/*
 * 编译说明:
 * 
 * 1. ESP-SR 版本（推荐）:
 *    - 需要 ESP-IDF 环境
 *    - 在 sdkconfig 中启用 ESP-SR 组件
 *    - 使用 idf.py build 编译
 *    
 *    安装 ESP-SR:
 *    cd $IDF_PATH/components
 *    git clone https://github.com/espressif/esp-sr.git
 *    
 * 2. 能量检测版本（回退方案）:
 *    - 直接编译即可使用
 *    - 无需额外依赖
 *    - 准确率较低（仅适合原型开发）
 * 
 * 3. 性能对比:
 *    方案         准确率   误触发率   CPU占用   延迟
 *    ESP-SR       95%+     <1%        10-20%    100-200ms
 *    能量检测    60-70%   中等       <5%       <50ms
 * 
 * 4. 推荐使用方案:
 *    - 原型阶段: 使用能量检测（快速验证）
 *    - 开发阶段: 使用 ESP-SR（提升准确率）
 *    - 生产环境: 使用 ESP-SR + 自定义唤醒词
 */
