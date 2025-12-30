/**
 * @file reasoning_engine.h
 * @brief 推理引擎 - ReAct架构的Think模块
 * 
 * 负责基于观察进行推理决策,生成下一步行动计划
 */

#ifndef REASONING_ENGINE_H
#define REASONING_ENGINE_H

#include "../models/observation.h"
#include "../models/thought.h"
#include "../models/action.h"
#include <memory>
#include <string>

// 前向声明
class LLMClient;
class PromptBuilder;
class ResponseParser;

/**
 * @brief 推理配置
 */
struct ReasoningConfig {
    // LLM配置
    std::string llm_model;              // 模型名称 ("qwen-vl-max", "gpt-4o", etc.)
    float temperature;                  // 温度参数 [0.0, 1.0]
    int max_tokens;                     // 最大token数
    
    // Prompt配置
    bool include_vision;                // 是否包含视觉信息
    bool include_thought_history;       // 是否包含思考历史
    int max_history_steps;              // 最大历史步数
    
    // 推理配置
    bool enable_few_shot;               // 是否启用few-shot示例
    bool enable_chain_of_thought;       // 是否启用思考链
    bool strict_json_output;            // 是否强制JSON输出
    
    // 默认构造
    ReasoningConfig() :
        llm_model("qwen-vl-max"),
        temperature(0.7f),
        max_tokens(500),
        include_vision(true),
        include_thought_history(true),
        max_history_steps(3),
        enable_few_shot(true),
        enable_chain_of_thought(true),
        strict_json_output(true) {}
};

/**
 * @brief 推理引擎
 * 
 * 核心流程:
 * 1. 构建ReAct Prompt (观察 + 任务 + 历史)
 * 2. 调用LLM进行推理
 * 3. 解析LLM响应为结构化的Thought
 * 4. 提取Action并验证合法性
 */
class ReasoningEngine {
public:
    ReasoningEngine();
    ~ReasoningEngine();
    
    /**
     * @brief 初始化推理引擎
     * @param api_key LLM API密钥
     * @param base_url API基础URL
     * @param config 推理配置
     * @return true 成功, false 失败
     */
    bool init(const std::string& api_key,
             const std::string& base_url,
             const ReasoningConfig& config = ReasoningConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 核心功能 =====
    
    /**
     * @brief 推理决策(ReAct的Think步骤)
     * @param obs 当前观察
     * @param task_description 任务描述
     * @return 思考结果
     */
    Thought think(const Observation& obs, 
                 const std::string& task_description);
    
    /**
     * @brief 推理决策(带历史)
     * @param obs 当前观察
     * @param task_description 任务描述
     * @param thought_history 历史思考链
     * @return 思考结果
     */
    Thought thinkWithHistory(const Observation& obs,
                            const std::string& task_description,
                            const std::vector<Thought>& thought_history);
    
    /**
     * @brief 测试推理(不调用LLM,用于调试)
     * @param obs 观察
     * @param mock_response 模拟的LLM响应
     * @return 思考结果
     */
    Thought thinkMock(const Observation& obs, 
                     const std::string& mock_response);
    
    // ===== 配置管理 =====
    
    /**
     * @brief 设置推理配置
     */
    void setConfig(const ReasoningConfig& config) { config_ = config; }
    
    /**
     * @brief 获取推理配置
     */
    ReasoningConfig getConfig() const { return config_; }
    
    /**
     * @brief 设置系统提示词
     */
    void setSystemPrompt(const std::string& prompt);
    
    /**
     * @brief 获取系统提示词
     */
    std::string getSystemPrompt() const;
    
    // ===== 工具函数 =====
    
    /**
     * @brief 验证动作是否有效
     * @param action 要验证的动作
     * @return true 有效, false 无效
     */
    bool validateAction(const Action& action) const;
    
    /**
     * @brief 获取所有可用动作列表
     */
    std::vector<std::string> getAvailableActions() const;
    
    /**
     * @brief 评估推理质量
     * @param thought 思考结果
     * @return 质量分数 [0.0, 1.0]
     */
    float evaluateThoughtQuality(const Thought& thought) const;
    
    // ===== 调试与监控 =====
    
    /**
     * @brief 获取上次使用的Prompt
     */
    std::string getLastPrompt() const { return last_prompt_; }
    
    /**
     * @brief 获取上次的LLM原始响应
     */
    std::string getLastRawResponse() const { return last_raw_response_; }
    
    /**
     * @brief 获取上次推理耗时(毫秒)
     */
    float getLastInferenceTime() const { return last_inference_time_ms_; }
    
private:
    // ===== 核心组件 =====
    std::unique_ptr<LLMClient> llm_client_;         // LLM客户端
    std::unique_ptr<PromptBuilder> prompt_builder_; // Prompt构建器
    std::unique_ptr<ResponseParser> parser_;        // 响应解析器
    
    // ===== 配置 =====
    bool is_initialized_;
    ReasoningConfig config_;
    std::string system_prompt_;
    
    // ===== 调试信息 =====
    std::string last_prompt_;
    std::string last_raw_response_;
    float last_inference_time_ms_;
    
    // ===== 内部函数 =====
    
    /**
     * @brief 构建完整的ReAct Prompt
     */
    std::string buildPrompt(const Observation& obs,
                           const std::string& task_description,
                           const std::vector<Thought>& history);
    
    /**
     * @brief 调用LLM推理
     */
    std::string callLLM(const std::string& prompt,
                       const std::vector<uint8_t>& image_data);
    
    /**
     * @brief 解析LLM响应
     */
    Thought parseResponse(const std::string& response,
                         const Observation& obs);
    
    /**
     * @brief 提取动作
     */
    Action extractAction(const Thought& thought);
    
    /**
     * @brief 后处理思考结果
     */
    void postProcessThought(Thought& thought);
};

#endif // REASONING_ENGINE_H
