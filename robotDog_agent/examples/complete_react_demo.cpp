/**
 * @file complete_react_demo.cpp
 * @brief 完整的ReAct循环演示
 * 
 * 本示例展示从观察→推理→执行的完整流程
 * 演示任务: "向前走2米,然后转身"
 */

#include "../src/agent/agent_core.h"
#include "../src/perception/perception_layer.h"
#include "../src/reasoning/reasoning_engine.h"
#include "../src/execution/execution_layer.h"
#include "../src/config.h"
#include <stdio.h>
#include <unistd.h>
#include <fstream>
#include <string>

/**
 * @brief 加载API配置
 * @param api_key 输出API key
 * @param api_url 输出API URL
 * @return true 加载成功, false 失败
 */
bool loadApiConfig(std::string& api_key, std::string& api_url) {
    // 1. 优先尝试从环境变量读取
    const char* env_key = getenv("QWEN_API_KEY");
    const char* env_url = getenv("QWEN_API_URL");
    
    if (env_key) {
        api_key = env_key;
        api_url = env_url ? env_url : "https://dashscope.aliyuncs.com/compatible-mode";
        printf("[配置] 从环境变量加载API配置成功常n");
        return true;
    }
    
    // 2. 尝试从配置文件读取
    std::ifstream config_file(".env");
    if (!config_file.is_open()) {
        config_file.open("../../../.env");  // 尝试上一级目录
    }
    
    if (config_file.is_open()) {
        std::string line;
        while (std::getline(config_file, line)) {
            // 跳过注释和空行
            if (line.empty() || line[0] == '#') continue;
            
            // 解析 KEY=VALUE 格式
            size_t pos = line.find('=');
            if (pos != std::string::npos) {
                std::string key = line.substr(0, pos);
                std::string value = line.substr(pos + 1);
                
                // 移除前后空格
                key.erase(0, key.find_first_not_of(" \t"));
                key.erase(key.find_last_not_of(" \t") + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);
                
                // 移除引号
                if (value.size() >= 2 && value[0] == '"' && value[value.size()-1] == '"') {
                    value = value.substr(1, value.size() - 2);
                }
                
                if (key == "QWEN_API_KEY") {
                    api_key = value;
                } else if (key == "QWEN_API_URL") {
                    api_url = value;
                }
            }
        }
        config_file.close();
        
        if (!api_key.empty()) {
            if (api_url.empty()) {
                api_url = "https://dashscope.aliyuncs.com/compatible-mode";
            }
            printf("[配置] 从配置文件加载API配置成功常n");
            return true;
        }
    }
    
    // 3. 都没有找到，返回默认配置
    printf("⚠️  警告: 未找到API配置，使用默认值常n");
    printf("提示: 请设置环境变量 QWEN_API_KEY 或创建 .env 文件常n");
    api_key = "your-api-key-here";
    api_url = "https://dashscope.aliyuncs.com/compatible-mode";
    return false;
}

/**
 * @brief 状态变化回调
 */
void onStateChange(AgentState old_state, AgentState new_state) {
    const char* state_names[] = {
        "IDLE", "INITIALIZING", "OBSERVING", "THINKING", 
        "ACTING", "TASK_COMPLETED", "TASK_FAILED", "EMERGENCY_STOP"
    };
    
    printf("\n[状态变化] %s → %s\n", 
           state_names[(int)old_state], 
           state_names[(int)new_state]);
}

/**
 * @brief 观察完成回调
 */
void onObservationComplete(const Observation& obs) {
    printf("[观察完成] 电量=%.1f%%, 姿态=%s\n",
           obs.proprio.power.percentage,
           obs.proprio.motion.is_standing ? "站立" : "其他");
}

/**
 * @brief 思考完成回调
 */
void onThoughtComplete(const Thought& thought) {
    printf("[思考完成]\n");
    printf("  推理: %s\n", thought.reasoning.c_str());
    printf("  动作: %s\n", thought.planned_action_name.c_str());
    printf("  置信度: %.2f\n", thought.confidence);
}

/**
 * @brief 动作完成回调
 */
void onActionComplete(const ActionResult& result) {
    printf("[动作完成] 结果=%s, 耗时=%dms\n",
           result.success ? "成功" : "失败",
           result.execution_time_ms);
}

/**
 * @brief 任务完成回调
 */
void onTaskComplete(bool success, const char* message) {
    printf("\n╔════════════════════════════════════════╗\n");
    if (success) {
        printf("║  ✅ 任务成功完成!                      ║\n");
    } else {
        printf("║  ❌ 任务失败!                          ║\n");
    }
    printf("║  消息: %-28s║\n", message);
    printf("╚════════════════════════════════════════╝\n");
}

/**
 * @brief 创建测试观察
 */
Observation createMockObservation(int step) {
    Observation obs;
    
    // 本体感知
    obs.proprio.power.percentage = 85.0f - step * 5.0f;  // 电量逐渐下降
    obs.proprio.power.voltage = 11.8f;
    obs.proprio.power.is_charging = false;
    
    obs.proprio.motion.is_standing = true;
    obs.proprio.motion.is_walking = (step > 0);
    // current_speed字段不存在,已移除
    
    obs.proprio.imu.pitch = 0.5f;
    obs.proprio.imu.roll = -0.2f;
    obs.proprio.imu.yaw = 45.0f * step;  // 方向逐渐改变
    
    // 环境感知
    obs.environment.obstacle.detected = false;
    obs.environment.obstacle.distance = 200.0f;
    obs.environment.network.wifi_connected = true;
    
    // 记忆
    if (step > 0) {
        obs.memory.last_action = "MOVE_FORWARD";
        obs.memory.last_action_result = "已前进1米";
        obs.memory.last_action_success = true;
        obs.memory.total_action_count = step;
    }
    
    // 任务上下文
    obs.task_context.task_description = "向前走2米,然后转身";
    obs.task_context.current_step = step;
    obs.task_context.max_steps = 10;
    
    return obs;
}

/**
 * @brief 手动执行一个完整的ReAct循环
 */
void manualReActLoop() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  手动ReAct循环演示                    ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // 1. 创建三层组件
    PerceptionLayer perception;
    ReasoningEngine reasoning;
    ExecutionLayer execution;
    
    // 2. 初始化(无需配置参数)
    perception.init();
    
    ReasoningConfig reason_config;
    reason_config.llm_model = "qwen-vl-max";
    reason_config.temperature = 0.7f;
    reason_config.include_vision = false;
    reason_config.strict_json_output = true;
    
#ifdef DEBUG_MOCK_LLM
    printf("[模式] 使用模拟LLM模式常n");
    reasoning.init("mock-api-key", "mock-url", reason_config);
#else
    printf("[模式] 使用真实LLM模式常n");
    std::string api_key, api_url;
    loadApiConfig(api_key, api_url);
    reasoning.init(api_key.c_str(), api_url.c_str(), reason_config);
#endif
    
    execution.init();
    
    // 3. 执行ReAct循环
    std::string task = "向前走2米,然后转身";
    std::vector<Thought> history;
    
    for (int step = 0; step < 5; step++) {
        printf("\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
        printf("  ReAct循环 - 步骤 %d\n", step + 1);
        printf("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
        
        // Step 1: Observe (观察)
        printf("\n[1] 📷 观察阶段\n");
        Observation obs = createMockObservation(step);
        printf("  - 电量: %.1f%%\n", obs.proprio.power.percentage);
        printf("  - 姿态: %s\n", obs.proprio.motion.is_standing ? "站立" : "其他");
        printf("  - 方向: %.1f°\n", obs.proprio.imu.yaw);
        if (step > 0) {
            printf("  - 上次动作: %s\n", obs.memory.last_action.c_str());
        }
        
        // Step 2: Think (推理)
        printf("\n[2] 🧠 推理阶段\n");
        Thought thought = reasoning.thinkWithHistory(obs, task, history);
        
        printf("  - 推理: %s\n", thought.reasoning.c_str());
        printf("  - 目标: %s\n", thought.next_goal.c_str());
        printf("  - 动作: %s\n", thought.planned_action_name.c_str());
        printf("  - 置信度: %.2f\n", thought.confidence);
        
        // 检查任务完成
        if (thought.task_completed) {
            printf("\n✅ 推理引擎判断任务已完成!\n");
            break;
        }
        
        if (thought.task_failed) {
            printf("\n❌ 推理引擎判断任务失败: %s\n", 
                   thought.failure_reason.c_str());
            break;
        }
        
        // Step 3: Act (执行)
        printf("\n[3] 🦾 执行阶段\n");
        Action action = thought.parsed_action;
        ActionResult result = execution.execute(action);
        
        printf("  - 执行结果: %s\n", result.success ? "成功" : "失败");
        printf("  - 消息: %s\n", result.message.c_str());
        printf("  - 耗时: %dms\n", result.execution_time_ms);
        
        // 记录到历史
        history.push_back(thought);
        
        // 限制历史长度
        if (history.size() > 3) {
            history.erase(history.begin());
        }
        
        // 模拟延迟
        usleep(500000);  // 0.5秒
    }
    
    printf("\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
    printf("  ReAct循环演示完成\n");
    printf("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
}

/**
 * @brief 使用AgentCore自动执行任务
 */
void automaticReActLoop() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  自动ReAct循环演示 (AgentCore)        ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // 创建Agent
    AgentCore agent;
    
    // 注意: 当前AgentCore不支持回调,这部分仅用于演示
    // 实际使用时通过reactStep()手动控制
    
    // 初始化配置
    TaskConfig task_config;
    task_config.max_steps = 10;
    task_config.timeout_seconds = 60;  // 60秒超时
    task_config.enable_vision = false;
    task_config.enable_safety_check = true;
    
#ifdef DEBUG_MOCK_LLM
    printf("[模式] 使用模拟LLM模式\n\n");
    if (!agent.init()) {
        printf("❌ Agent初始化失败!\n");
        return;
    }
#else
    printf("[模式] 使用真实LLM模式\n\n");
    printf("⚠️  注意: Agent.init()需要在内部配置LLM API\n\n");
    if (!agent.init()) {
        printf("❌ Agent初始化失败!\n");
        return;
    }
#endif
    
    // 执行任务
    std::string task = "向前走2米,然后向左转90度";
    printf("任务: %s\n\n", task.c_str());
    
    bool success = agent.executeTask(task, task_config);
    
    // 显示结果
    printf("\n任务执行%s\n", success ? "成功" : "失败");
}

/**
 * @brief 测试Prompt质量
 */
void testPromptQuality() {
    printf("\n╔════════════════════════════════════════╗\n");
    printf("║  Prompt质量测试                        ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    PerceptionLayer perception;
    perception.init();
    
    ReasoningEngine reasoning;
    ReasoningConfig reason_config;
    reasoning.init("mock-key", "mock-url", reason_config);
    
    // 测试不同场景的Prompt
    struct TestCase {
        std::string task;
        int battery;
        bool has_obstacle;
        std::string expected_action;
    };
    
    TestCase cases[] = {
        {"向前走", 90, false, "MOVE_FORWARD"},
        {"向前走", 10, false, "可能需要充电"},
        {"向前走", 90, true, "可能需要避障"},
        {"拍一张照片", 80, false, "TAKE_PHOTO"},
        {"找到红色的球", 80, false, "LOOK_AROUND"},
    };
    
    for (size_t i = 0; i < sizeof(cases) / sizeof(TestCase); i++) {
        printf("\n--- 测试用例 %zu ---\n", i + 1);
        printf("任务: %s\n", cases[i].task.c_str());
        printf("电量: %d%%\n", cases[i].battery);
        printf("障碍物: %s\n", cases[i].has_obstacle ? "有" : "无");
        
        // 创建观察
        Observation obs;
        obs.proprio.power.percentage = (float)cases[i].battery;
        obs.environment.obstacle.detected = cases[i].has_obstacle;
        
        // 获取Prompt
        std::string prompt = reasoning.getLastPrompt();
        if (prompt.empty()) {
            // 触发一次推理来生成Prompt
            reasoning.think(obs, cases[i].task);
            prompt = reasoning.getLastPrompt();
        }
        
        printf("Prompt长度: %zu字符\n", prompt.length());
        printf("预期动作: %s\n", cases[i].expected_action.c_str());
    }
}

/**
 * @brief 主函数
 */
int main(int argc, char** argv) {
    printf("╔════════════════════════════════════════╗\n");
    printf("║  ReAct智能体完整演示                  ║\n");
    printf("║  版本: 1.0                             ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // 解析参数
    int demo_mode = 0;  // 0=all, 1=manual, 2=automatic, 3=prompt_test
    
    if (argc > 1) {
        demo_mode = atoi(argv[1]);
    }
    
    switch (demo_mode) {
        case 1:
            manualReActLoop();
            break;
        case 2:
            automaticReActLoop();
            break;
        case 3:
            testPromptQuality();
            break;
        default:
            printf("\n选择演示模式:\n");
            printf("1. 手动ReAct循环 (逐步展示)\n");
            printf("2. 自动ReAct循环 (AgentCore)\n");
            printf("3. Prompt质量测试\n");
            printf("0. 全部运行\n");
            printf("\n请选择 (0-3): ");
            
            scanf("%d", &demo_mode);
            
            if (demo_mode == 0) {
                manualReActLoop();
                printf("\n\n");
                automaticReActLoop();
                printf("\n\n");
                testPromptQuality();
            } else {
                main(1, &argv[0]);
            }
            break;
    }
    
    printf("\n\n╔════════════════════════════════════════╗\n");
    printf("║  演示完成                              ║\n");
    printf("╠════════════════════════════════════════╣\n");
    printf("║  💡 提示:                              ║\n");
    printf("║  1. 模拟模式无需API Key即可运行        ║\n");
    printf("║  2. 设置环境变量启用真实LLM:           ║\n");
    printf("║     export QWEN_API_KEY='your-key'     ║\n");
    printf("║  3. 观察Prompt质量和LLM响应            ║\n");
    printf("║  4. 调整温度参数优化决策稳定性         ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    return 0;
}
