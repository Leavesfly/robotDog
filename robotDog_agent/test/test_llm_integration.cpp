/**
 * @file test_llm_integration.cpp
 * @brief LLM集成测试示例
 * 
 * 本示例演示如何使用LLM模块进行推理
 * 编译方式: g++ -std=c++11 -I../src test_llm_integration.cpp
 */

#include <stdio.h>
#include "../src/reasoning/llm_client.h"
#include "../src/reasoning/prompt_builder.h"
#include "../src/reasoning/response_parser.h"
#include "../src/models/observation.h"
#include "../src/models/thought.h"

/**
 * @brief 测试1: LLM客户端配置
 */
void test_llm_config() {
    printf("\n=== 测试1: LLM客户端配置 ===\n");
    
    LLMConfig config;
    config.api_key = "sk-your-api-key-here";
    config.base_url = "https://dashscope.aliyuncs.com/compatible-mode";
    config.model = "qwen-vl-max";
    config.temperature = 0.7f;
    config.max_tokens = 500;
    
    LLMClient client;
    bool success = client.init(config);
    
    printf("初始化结果: %s\n", success ? "成功" : "失败");
    printf("模型: %s\n", client.getConfig().model.c_str());
    printf("温度: %.1f\n", client.getConfig().temperature);
}

/**
 * @brief 测试2: Prompt构建
 */
void test_prompt_building() {
    printf("\n=== 测试2: Prompt构建 ===\n");
    
    // 创建模拟观察
    Observation obs;
    obs.proprio.power.percentage = 85.0f;
    obs.proprio.motion.is_standing = true;
    obs.memory.last_action = "STAND";
    obs.memory.last_action_result = "成功";
    obs.memory.last_action_success = true;
    
    // 创建Prompt构建器
    PromptBuilder builder;
    
    // 构建Prompt
    std::string task = "向前走2米";
    std::vector<Thought> history;
    std::string prompt = builder.buildReActPrompt(obs, task, history);
    
    printf("生成的Prompt长度: %zu字符\n", prompt.length());
    printf("\n--- Prompt内容预览 ---\n");
    printf("%s\n", prompt.substr(0, 300).c_str());
    printf("...\n");
}

/**
 * @brief 测试3: 响应解析
 */
void test_response_parsing() {
    printf("\n=== 测试3: 响应解析 ===\n");
    
    // 模拟LLM响应(JSON格式)
    std::string mock_response = 
        "{\n"
        "  \"observation_summary\": \"当前电量85%,机器狗站立,准备执行任务\",\n"
        "  \"current_situation\": \"环境正常,无障碍物\",\n"
        "  \"reasoning\": \"任务要求向前走2米,当前状态正常,可以安全前进\",\n"
        "  \"next_goal\": \"向前移动2米\",\n"
        "  \"action\": \"MOVE_FORWARD\",\n"
        "  \"confidence\": 0.9,\n"
        "  \"task_completed\": false\n"
        "}";
    
    // 创建解析器
    ResponseParser parser;
    ParseResult result = parser.parse(mock_response);
    
    printf("解析结果: %s\n", result.success ? "成功" : "失败");
    
    if (result.success) {
        printf("推理过程: %s\n", result.thought.reasoning.c_str());
        printf("计划动作: %s\n", result.thought.planned_action_name.c_str());
        printf("置信度: %.2f\n", result.thought.confidence);
        printf("任务完成: %s\n", result.thought.task_completed ? "是" : "否");
    } else {
        printf("错误信息: %s\n", result.error_message.c_str());
    }
}

/**
 * @brief 测试4: 完整流程模拟
 */
void test_full_pipeline() {
    printf("\n=== 测试4: 完整推理流程 ===\n");
    
    // 1. 创建观察
    Observation obs;
    obs.proprio.power.percentage = 75.0f;
    obs.proprio.motion.is_standing = true;
    obs.environment.obstacle.detected = false;
    
    // 2. 构建Prompt
    PromptBuilder prompt_builder;
    std::string task = "绕着房间巡逻一圈";
    std::vector<Thought> history;
    std::string prompt = prompt_builder.buildReActPrompt(obs, task, history);
    
    printf("Step 1: Prompt已构建 (%zu字符)\n", prompt.length());
    
    // 3. 模拟LLM调用
    #ifdef DEBUG_MOCK_LLM
    std::string llm_response = 
        "{\n"
        "  \"observation_summary\": \"电量充足,准备巡逻\",\n"
        "  \"reasoning\": \"需要先环视一圈了解环境\",\n"
        "  \"action\": \"LOOK_AROUND\",\n"
        "  \"confidence\": 0.85\n"
        "}";
    printf("Step 2: 使用模拟LLM响应\n");
    #else
    // 真实LLM调用
    LLMClient client;
    LLMConfig config;
    config.api_key = "your-api-key";
    config.base_url = "https://api.openai.com/v1";
    config.model = "gpt-4o";
    client.init(config);
    
    LLMResponse llm_result = client.chat(prompt);
    std::string llm_response = llm_result.content;
    printf("Step 2: LLM调用完成 (耗时%.1fms)\n", llm_result.inference_time_ms);
    #endif
    
    // 4. 解析响应
    ResponseParser parser;
    ParseResult parse_result = parser.parse(llm_response);
    
    if (parse_result.success) {
        printf("Step 3: 解析成功\n");
        printf("  → 推理: %s\n", parse_result.thought.reasoning.c_str());
        printf("  → 动作: %s\n", parse_result.thought.planned_action_name.c_str());
        printf("  → 置信度: %.2f\n", parse_result.thought.confidence);
    } else {
        printf("Step 3: 解析失败 - %s\n", parse_result.error_message.c_str());
    }
}

/**
 * @brief 测试5: 视觉对话
 */
void test_vision_chat() {
    printf("\n=== 测试5: 视觉对话 ===\n");
    
    // 模拟图像数据(实际应该是JPEG/PNG字节)
    std::vector<uint8_t> image_data;
    for (int i = 0; i < 100; i++) {
        image_data.push_back(i);
    }
    
    printf("图像数据大小: %zu bytes\n", image_data.size());
    
    LLMClient client;
    LLMConfig config;
    config.api_key = "your-api-key";
    config.base_url = "https://dashscope.aliyuncs.com/compatible-mode";
    config.model = "qwen-vl-max";
    
    if (client.init(config)) {
        printf("LLM客户端初始化成功\n");
        printf("视觉对话接口已就绪\n");
        printf("(需要真实API Key才能调用)\n");
    }
}

/**
 * @brief 主函数
 */
int main() {
    printf("╔════════════════════════════════════════╗\n");
    printf("║    LLM集成测试套件                    ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    test_llm_config();
    test_prompt_building();
    test_response_parsing();
    test_full_pipeline();
    test_vision_chat();
    
    printf("\n=== 所有测试完成 ===\n");
    printf("\n💡 提示:\n");
    printf("1. 模拟模式(DEBUG_MOCK_LLM)无需API Key即可测试\n");
    printf("2. 真实模式需要配置通义千问或OpenAI的API Key\n");
    printf("3. 推荐先在模拟模式下验证Prompt和解析逻辑\n");
    printf("4. 确认无误后再切换到真实LLM进行测试\n");
    
    return 0;
}
