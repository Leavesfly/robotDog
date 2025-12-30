/**
 * @file prompt_builder.h
 * @brief Prompt构建器 - 生成ReAct提示词
 */

#ifndef PROMPT_BUILDER_H
#define PROMPT_BUILDER_H

#include <string>
#include <vector>
#include "../models/observation.h"
#include "../models/thought.h"

/**
 * @brief Prompt模板配置
 */
struct PromptConfig {
    bool include_vision;            // 是否包含视觉描述
    bool include_history;           // 是否包含历史
    int max_history_steps;          // 最大历史步数
    bool enable_few_shot;           // 是否启用Few-shot
    bool enable_chain_of_thought;   // 是否启用CoT
    bool strict_json_format;        // 是否严格JSON格式
    
    PromptConfig() :
        include_vision(true),
        include_history(true),
        max_history_steps(3),
        enable_few_shot(true),
        enable_chain_of_thought(true),
        strict_json_format(true) {}
};

/**
 * @brief Prompt构建器
 */
class PromptBuilder {
public:
    PromptBuilder();
    ~PromptBuilder();
    
    /**
     * @brief 设置系统提示词
     */
    void setSystemPrompt(const std::string& prompt);
    
    /**
     * @brief 获取系统提示词
     */
    std::string getSystemPrompt() const { return system_prompt_; }
    
    /**
     * @brief 设置配置
     */
    void setConfig(const PromptConfig& config) { config_ = config; }
    
    /**
     * @brief 构建完整的ReAct Prompt
     * @param obs 当前观察
     * @param task_description 任务描述
     * @param history 历史思考链
     * @return 完整的Prompt字符串
     */
    std::string buildReActPrompt(const Observation& obs,
                                 const std::string& task_description,
                                 const std::vector<Thought>& history);
    
    /**
     * @brief 构建观察部分
     */
    std::string buildObservationSection(const Observation& obs);
    
    /**
     * @brief 构建历史部分
     */
    std::string buildHistorySection(const std::vector<Thought>& history);
    
    /**
     * @brief 构建动作列表部分
     */
    std::string buildActionListSection();
    
    /**
     * @brief 构建Few-shot示例
     */
    std::string buildFewShotExamples();
    
    /**
     * @brief 构建输出格式说明
     */
    std::string buildOutputFormatSection();
    
private:
    std::string system_prompt_;
    PromptConfig config_;
    
    // 默认系统提示词
    static const char* DEFAULT_SYSTEM_PROMPT;
    
    // Few-shot示例
    struct FewShotExample {
        std::string task;
        std::string observation;
        std::string reasoning;
        std::string action;
    };
    std::vector<FewShotExample> few_shot_examples_;
    
    void initializeFewShotExamples();
};

#endif // PROMPT_BUILDER_H
