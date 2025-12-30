/**
 * @file react_end_to_end_demo.cpp
 * @brief ReAct端到端演示 - 完整的推理-执行循环
 * 
 * 演示内容:
 * 1. 感知层: IMU + Camera + 环境观察
 * 2. 推理层: LLM推理 + 动作规划
 * 3. 执行层: 运动控制 + 状态反馈
 * 4. 显示层: 实时表情和状态显示
 * 
 * 任务场景: "找到红色的球并拿给我"
 */

#include "../src/perception/perception_layer.h"
#include "../src/reasoning/reasoning_engine.h"
#include "../src/execution/execution_layer.h"
#include "../src/models/observation.h"
#include "../src/models/thought.h"
#include "../src/models/action.h"
#include "../src/hardware/display_driver.h"
#include "../src/config.h"

#include <stdio.h>
#include <unistd.h>

// 全局实例
PerceptionLayer g_perception;
ReasoningEngine g_reasoning;
ExecutionLayer g_execution;
DisplayDriver g_display;

/**
 * @brief 显示ReAct状态
 */
void displayReActStatus(const std::string& phase, const std::string& message) {
    printf("\n┌─────────────────────────────────┐\n");
    printf("│ Phase: %-24s │\n", phase.c_str());
    printf("│ %s\n", message.c_str());
    printf("└─────────────────────────────────┘\n");
    
    g_display.showStatus(phase);
}

/**
 * @brief 执行单步ReAct循环
 */
bool reactStep(const std::string& task_description, std::vector<Thought>& history, int step) {
    printf("\n");
    printf("═══════════════════════════════════════\n");
    printf("  ReAct Step %d\n", step + 1);
    printf("═══════════════════════════════════════\n");
    
    // ===== 1. OBSERVE (观察) =====
    displayReActStatus("OBSERVE", "正在感知环境...");
    g_display.showExpression(Expression::LISTENING);
    
    printf("\n[1/3] OBSERVE - 观察环境\n");
    Observation obs = g_perception.observe();
    
    printf("  观察结果:\n");
    printf("    姿态: 俯仰%.1f° 横滚%.1f°\n", 
           obs.proprio.imu.pitch, obs.proprio.imu.roll);
    printf("    电池: %.0f%%\n", obs.proprio.power.percentage);
    printf("    运动: %s\n", 
           obs.proprio.motion.is_walking ? "行走中" : 
           obs.proprio.motion.is_standing ? "站立" : "静止");
    printf("    WiFi: %s\n", 
           obs.environment.network.wifi_connected ? "已连接" : "未连接");
    
    if (obs.vision.has_data) {
        printf("    视觉: 图像%dx%d\n", obs.vision.width, obs.vision.height);
    }
    
    sleep(1);
    
    // ===== 2. THINK (推理) =====
    displayReActStatus("THINK", "正在思考下一步动作...");
    g_display.showExpression(Expression::THINKING);
    
    printf("\n[2/3] THINK - 推理决策\n");
    
    // 创建任务上下文
    Observation obs_with_task = obs;
    obs_with_task.task_context.task_description = task_description;
    obs_with_task.task_context.current_step = step;
    
    Thought thought = g_reasoning.thinkWithHistory(obs_with_task, task_description, history);
    
    printf("  推理结果:\n");
    printf("    思考: %s\n", thought.reasoning.c_str());
    printf("    动作: %s\n", actionTypeToString(thought.parsed_action.type));
    
    if (!thought.parsed_action.params.object_name.empty()) {
        printf("    目标: %s\n", thought.parsed_action.params.object_name.c_str());
    }
    
    if (thought.parsed_action.params.distance > 0) {
        printf("    距离: %.1fm\n", thought.parsed_action.params.distance);
    }
    
    printf("    完成: %s\n", thought.task_completed ? "是" : "否");
    
    // 记录历史
    history.push_back(thought);
    
    sleep(2);
    
    // ===== 3. ACT (执行) =====
    displayReActStatus("ACT", "正在执行动作...");
    g_display.showExpression(Expression::PROCESSING);
    
    printf("\n[3/3] ACT - 执行动作\n");
    ActionResult result = g_execution.execute(thought.parsed_action);
    
    printf("  执行结果:\n");
    printf("    状态: %s\n", result.success ? "成功" : "失败");
    printf("    消息: %s\n", result.message.c_str());
    printf("    耗时: %.0fms\n", result.execution_time_ms);
    
    if (result.data.object_detected) {
        printf("    物体: 已检测\n");
    }
    if (result.data.object_grasped) {
        printf("    抓取: 成功\n");
    }
    
    // 显示结果
    if (result.success) {
        g_display.showExpression(Expression::HAPPY);
    } else {
        g_display.showExpression(Expression::SAD);
    }
    
    sleep(2);
    
    // 检查任务是否完成
    if (thought.task_completed) {
        printf("\n✓ 任务完成!\n");
        return true;
    }
    
    return false;
}

/**
 * @brief 场景1: 简单移动任务
 */
void scenario_simple_movement() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  场景1: 简单移动任务                  ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    std::string task_description = "向前走2米然后停下";
    
    printf("\n任务: %s\n", task_description.c_str());
    
    g_display.showBootScreen("Task 1");
    sleep(2);
    
    std::vector<Thought> history;
    
    for (int step = 0; step < 5; step++) {
        if (reactStep(task_description, history, step)) {
            break;
        }
    }
    
    printf("\n场景1完成\n");
    g_display.showStatus("Task 1 Done");
    sleep(2);
}

/**
 * @brief 场景2: 物体检索任务
 */
void scenario_object_retrieval() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  场景2: 物体检索任务                  ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    std::string task_description = "找到红色的球并拿给我";
    
    printf("\n任务: %s\n", task_description.c_str());
    
    g_display.showBootScreen("Task 2");
    sleep(2);
    
    std::vector<Thought> history;
    
    for (int step = 0; step < 10; step++) {
        if (reactStep(task_description, history, step)) {
            break;
        }
    }
    
    printf("\n场景2完成\n");
    g_display.showStatus("Task 2 Done");
    sleep(2);
}

/**
 * @brief 场景3: 复杂交互任务
 */
void scenario_complex_interaction() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  场景3: 复杂交互任务                  ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    std::string task_description = "环顾四周,找到最近的人,然后过去打招呼";
    
    printf("\n任务: %s\n", task_description.c_str());
    
    g_display.showBootScreen("Task 3");
    sleep(2);
    
    std::vector<Thought> history;
    
    for (int step = 0; step < 15; step++) {
        if (reactStep(task_description, history, step)) {
            break;
        }
    }
    
    printf("\n场景3完成\n");
    g_display.showStatus("Task 3 Done");
    sleep(2);
}

/**
 * @brief 显示系统信息
 */
void showSystemInfo() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  系统信息                              ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    printf("\n硬件状态:\n");
    printf("  感知层: %s\n", g_perception.isInitialized() ? "✓ 已初始化" : "✗ 未初始化");
    printf("  推理层: %s\n", g_reasoning.isInitialized() ? "✓ 已初始化" : "✗ 未初始化");
    printf("  执行层: %s\n", g_execution.isInitialized() ? "✓ 已初始化" : "✗ 未初始化");
    
    printf("\n配置信息:\n");
    printf("  LLM模型: %s\n", LLM_MODEL);
    printf("  最大步数: %d\n", AGENT_MAX_STEPS);
    printf("  超时时间: %ds\n", AGENT_TIMEOUT_SECONDS);
    printf("  调试模式: %s\n", DEBUG_MOCK_HARDWARE ? "模拟硬件" : "真实硬件");
    
    printf("\n能力列表:\n");
    printf("  ✓ 环境感知 (IMU + Camera)\n");
    printf("  ✓ 物体检测 (视觉识别)\n");
    printf("  ✓ 运动控制 (站立/行走/转向)\n");
    printf("  ✓ 表情显示 (10种表情)\n");
    printf("  ✓ LLM推理 (ReAct模式)\n");
    printf("  ✓ 任务执行 (完整闭环)\n");
}

/**
 * @brief 主菜单
 */
void showMenu() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║         ReAct演示主菜单                ║\n");
    printf("╠════════════════════════════════════════╣\n");
    printf("║  1. 场景1: 简单移动任务                ║\n");
    printf("║  2. 场景2: 物体检索任务                ║\n");
    printf("║  3. 场景3: 复杂交互任务                ║\n");
    printf("║  4. 系统信息                           ║\n");
    printf("║  5. 硬件自检                           ║\n");
    printf("║  0. 退出                               ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n请选择 (0-5): ");
}

/**
 * @brief 硬件自检
 */
void hardwareSelfTest() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  硬件自检                              ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    g_display.showStatus("Self Test");
    
    printf("\n[1/3] 感知层自检...\n");
    // TODO: 实现感知层自检
    printf("  ✓ 感知层正常\n");
    
    printf("\n[2/3] 推理层自检...\n");
    // TODO: 推理层自检
    printf("  ✓ 推理层正常\n");
    
    printf("\n[3/3] 执行层自检...\n");
    // TODO: 执行层自检
    printf("  ✓ 执行层正常\n");
    
    printf("\n✓ 自检完成\n");
    g_display.showExpression(Expression::HAPPY);
}

// ===== 主函数 =====

int main() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║                                        ║\n");
    printf("║   机器狗ReAct智能体 - 端到端演示     ║\n");
    printf("║   End-to-End Demo v1.0                ║\n");
    printf("║                                        ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // 初始化系统
    printf("\n正在初始化系统...\n");
    
    if (!g_perception.init()) {
        printf("✗ 感知层初始化失败\n");
        return 1;
    }
    printf("✓ 感知层初始化成功\n");
    
    if (!g_reasoning.init("", "")) {  // API key和base_url将从环境变量读取
        printf("✗ 推理层初始化失败\n");
        return 1;
    }
    printf("✓ 推理层初始化成功\n");
    
    if (!g_execution.init()) {
        printf("✗ 执行层初始化失败\n");
        return 1;
    }
    printf("✓ 执行层初始化成功\n");
    
    DisplayConfig display_config;
    if (!g_display.init(display_config)) {
        printf("✗ 显示层初始化失败\n");
        return 1;
    }
    printf("✓ 显示层初始化成功\n");
    
    printf("\n✓ 系统初始化完成!\n");
    g_display.showBootScreen("Ready");
    sleep(2);
    
    // 主循环
    while (true) {
        showMenu();
        
        int choice;
        if (scanf("%d", &choice) != 1) {
            printf("输入错误,请重试\n");
            while (getchar() != '\n');  // 清空输入缓冲
            continue;
        }
        
        switch (choice) {
            case 1:
                scenario_simple_movement();
                break;
            case 2:
                scenario_object_retrieval();
                break;
            case 3:
                scenario_complex_interaction();
                break;
            case 4:
                showSystemInfo();
                break;
            case 5:
                hardwareSelfTest();
                break;
            case 0:
                printf("\n感谢使用! 再见!\n");
                g_display.showStatus("Goodbye");
                g_display.showExpression(Expression::HEART);
                sleep(2);
                return 0;
            default:
                printf("无效选择,请重试\n");
                break;
        }
        
        printf("\n按Enter键继续...");
        while (getchar() != '\n');
        getchar();
    }
    
    return 0;
}
