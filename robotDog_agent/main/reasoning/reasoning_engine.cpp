/**
 * @file reasoning_engine.cpp
 * @brief 推理引擎实现 - 基于LLM的决策推理
 */

#include "reasoning_engine.h"
#include "llm_client.h"
#include "prompt_builder.h"
#include "response_parser.h"
#include "../config.h"
#include <stdio.h>
#include <sstream>

// ===== 构造和析构 =====

ReasoningEngine::ReasoningEngine() :
    is_initialized_(false),
    last_inference_time_ms_(0.0f)
{
    // 在init()中创建子模块
}

ReasoningEngine::~ReasoningEngine() {
    // std::unique_ptr会自动释放
}

// ===== 初始化 =====

bool ReasoningEngine::init(const std::string& api_key,
                          const std::string& base_url,
                          const ReasoningConfig& config) {
    printf("[Reasoning] 正在初始化推理引擎...\n");
    
    config_ = config;
    
    // 创建LLM客户端
    llm_client_.reset(new LLMClient());
    
    LLMConfig llm_config;
    llm_config.api_key = api_key;
    llm_config.base_url = base_url;
    llm_config.model = config.llm_model;
    llm_config.temperature = config.temperature;
    llm_config.max_tokens = config.max_tokens;
    
    if (!llm_client_->init(llm_config)) {
        printf("[Reasoning] LLM客户端初始化失败\n");
        return false;
    }
    
    // 创建Prompt构建器
    prompt_builder_.reset(new PromptBuilder());
    
    PromptConfig prompt_config;
    prompt_config.include_vision = config.include_vision;
    prompt_config.include_history = config.include_thought_history;
    prompt_config.max_history_steps = config.max_history_steps;
    prompt_config.enable_few_shot = config.enable_few_shot;
    prompt_config.enable_chain_of_thought = config.enable_chain_of_thought;
    prompt_config.strict_json_format = config.strict_json_output;
    prompt_builder_->setConfig(prompt_config);
    
    // 创建响应解析器
    parser_.reset(new ResponseParser());
    
    // 设置默认系统提示词
    setSystemPrompt("你是一个四足机器狗embodied agent,名叫旺财。"
                   "你的任务是理解环境观察,进行推理,并决定下一步行动。"
                   "你需要使用ReAct范式:观察(Observe)→推理(Think)→行动(Act)。");
    
    is_initialized_ = true;
    printf("[Reasoning] 初始化成功: model=%s\n", config.llm_model.c_str());
    
    return true;
}

// ===== 核心功能 =====

Thought ReasoningEngine::think(const Observation& obs, 
                               const std::string& task_description) {
    std::vector<Thought> empty_history;
    return thinkWithHistory(obs, task_description, empty_history);
}

Thought ReasoningEngine::thinkWithHistory(const Observation& obs,
                                         const std::string& task_description,
                                         const std::vector<Thought>& thought_history) {
    if (!is_initialized_) {
        printf("[Reasoning] 错误: 推理引擎未初始化\n");
        Thought empty_thought;
        empty_thought.task_failed = true;
        empty_thought.failure_reason = "推理引擎未初始化";
        return empty_thought;
    }
    
    printf("[Reasoning] 开始推理...\n");
    
    // 1. 构建Prompt
    std::string prompt = prompt_builder_->buildReActPrompt(obs, task_description, thought_history);
    last_prompt_ = prompt;
    
    printf("[Reasoning] Prompt已构建 (%zu字符)\n", prompt.length());
    
    // 2. 调用LLM
    float start_time = 0; // TODO: 获取实际时间
    
    LLMResponse llm_response;
    if (config_.include_vision && obs.vision.has_data) {
        llm_response = llm_client_->visionChat(obs.vision.image_data, prompt);
    } else {
        llm_response = llm_client_->chat(prompt);
    }
    
    float end_time = 0; // TODO: 获取实际时间
    
    if (!llm_response.success) {
        printf("[Reasoning] LLM调用失败: %s\n", llm_response.error_message.c_str());
        Thought failed_thought;
        failed_thought.task_failed = true;
        failed_thought.failure_reason = "LLM调用失败: " + llm_response.error_message;
        return failed_thought;
    }
    
    last_raw_response_ = llm_response.content;
    last_inference_time_ms_ = llm_response.inference_time_ms;
    
    printf("[Reasoning] LLM响应成功 (耗时%.1fms)\n", last_inference_time_ms_);
    
    // 3. 解析响应
    ParseResult parse_result = parser_->parse(llm_response.content);
    
    if (!parse_result.success) {
        printf("[Reasoning] 响应解析失败: %s\n", parse_result.error_message.c_str());
        Thought failed_thought;
        failed_thought.task_failed = true;
        failed_thought.failure_reason = "响应解析失败: " + parse_result.error_message;
        return failed_thought;
    }
    
    Thought thought = parse_result.thought;
    thought.llm_inference_time_ms = last_inference_time_ms_;
    
    // 4. 后处理
    postProcessThought(thought);
    
    printf("[Reasoning] 推理完成: action=%s, confidence=%.2f\n",
           thought.planned_action_name.c_str(), thought.confidence);
    
    return thought;
}

Thought ReasoningEngine::thinkMock(const Observation& obs, 
                                  const std::string& mock_response) {
    ParseResult parse_result = parser_->parse(mock_response);
    
    if (!parse_result.success) {
        Thought failed_thought;
        failed_thought.task_failed = true;
        failed_thought.failure_reason = "模拟响应解析失败";
        return failed_thought;
    }
    
    return parse_result.thought;
}

// ===== 配置管理 =====

void ReasoningEngine::setSystemPrompt(const std::string& prompt) {
    system_prompt_ = prompt;
    
    if (llm_client_) {
        llm_client_->setSystemPrompt(prompt);
    }
    
    printf("[Reasoning] 系统提示词已设置\n");
}

std::string ReasoningEngine::getSystemPrompt() const {
    return system_prompt_;
}

// ===== 工具函数 =====

bool ReasoningEngine::validateAction(const Action& action) const {
    return action.type != ActionType::UNKNOWN;
}

std::vector<std::string> ReasoningEngine::getAvailableActions() const {
    return getAllAvailableActions();
}

float ReasoningEngine::evaluateThoughtQuality(const Thought& thought) const {
    float quality = 0.0f;
    
    // 根据多个因素评分
    if (!thought.reasoning.empty()) quality += 0.3f;
    if (!thought.current_situation.empty()) quality += 0.2f;
    if (!thought.next_goal.empty()) quality += 0.2f;
    if (thought.confidence > 0.5f) quality += 0.3f;
    
    return quality;
}

// ===== 内部函数 =====

std::string ReasoningEngine::buildPrompt(const Observation& obs,
                                        const std::string& task_description,
                                        const std::vector<Thought>& history) {
    // 委托给PromptBuilder
    if (prompt_builder_) {
        return prompt_builder_->buildReActPrompt(obs, task_description, history);
    }
    
    // 降级方案:简单的Prompt
    std::ostringstream oss;
    oss << "任务: " << task_description << "\n";
    oss << "电量: " << obs.proprio.power.percentage << "%\n";
    oss << "请决定下一步行动。\n";
    return oss.str();
}

std::string ReasoningEngine::callLLM(const std::string& prompt,
                                    const std::vector<uint8_t>& image_data) {
    // 委托给LLMClient
    if (!llm_client_) {
        return "";
    }
    
    LLMResponse response;
    if (!image_data.empty()) {
        response = llm_client_->visionChat(image_data, prompt);
    } else {
        response = llm_client_->chat(prompt);
    }
    
    return response.success ? response.content : "";
}

Thought ReasoningEngine::parseResponse(const std::string& response,
                                      const Observation& obs) {
    // 委托给ResponseParser
    if (!parser_) {
        Thought failed_thought;
        failed_thought.task_failed = true;
        failed_thought.failure_reason = "解析器未初始化";
        return failed_thought;
    }
    
    ParseResult result = parser_->parse(response);
    
    if (!result.success) {
        Thought failed_thought;
        failed_thought.task_failed = true;
        failed_thought.failure_reason = result.error_message;
        return failed_thought;
    }
    
    return result.thought;
}

Action ReasoningEngine::extractAction(const Thought& thought) {
    // 委托给ResponseParser
    if (parser_) {
        return parser_->extractAction(thought);
    }
    
    // 降级方案
    Action action;
    action.type = stringToActionType(thought.planned_action_name);
    action.description = thought.next_goal;
    return action;
}

void ReasoningEngine::postProcessThought(Thought& thought) {
    // 验证动作有效性
    if (!validateAction(thought.parsed_action)) {
        printf("[Reasoning] 警告: 无效动作,使用WAIT替代\n");
        thought.parsed_action.type = ActionType::WAIT;
        thought.confidence *= 0.5f; // 降低置信度
    }
    
    // 确保置信度在有效范围
    if (thought.confidence < 0.0f) thought.confidence = 0.0f;
    if (thought.confidence > 1.0f) thought.confidence = 1.0f;
}
