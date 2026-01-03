/**
 * @file agent_core.h
 * @brief Agent核心 - ReAct具身智能体的大脑
 * 
 * 协调完整的 Observe → Think → Act 循环
 * 这是机器狗智能体的核心控制器
 */

#ifndef AGENT_CORE_H
#define AGENT_CORE_H

#include <memory>
#include <vector>
#include <cstdint>
#include "../models/observation.h"
#include "../models/thought.h"
#include "../models/action.h"

// 前向声明
class PerceptionLayer;
class ReasoningEngine;
class ExecutionLayer;

/**
 * @brief Agent运行状态
 */
enum class AgentState {
    IDLE,               // 空闲,等待任务
    INITIALIZING,       // 正在初始化
    OBSERVING,          // 正在感知环境
    THINKING,           // 正在推理(等待LLM响应)
    ACTING,             // 正在执行动作
    TASK_COMPLETED,     // 任务完成
    TASK_FAILED,        // 任务失败
    PAUSED,             // 已暂停
    ERROR               // 错误状态
};

/**
 * @brief 任务配置
 */
struct TaskConfig {
    std::string task_id;                // 任务ID（云端分配，可选）
    std::string task_description;       // 任务描述(自然语言)
    int max_steps;                      // 最大允许步数
    int timeout_seconds;                // 超时时间(秒)
    
    // 感知配置
    bool enable_vision;                 // 是否启用视觉
    bool enable_audio;                  // 是否启用音频
    bool vision_every_step;             // 是否每步都拍照(false=按需拍照)
    
    // 安全配置
    bool enable_safety_check;           // 是否启用安全检查
    float min_battery_level;            // 最低电量要求(%)
    float max_pitch_angle;              // 最大俯仰角(度)
    bool allow_risky_actions;           // 是否允许高风险动作
    
    // 推理配置
    float confidence_threshold;         // 最低置信度阈值
    int max_retry_on_failure;          // 失败后最大重试次数
    bool enable_alternative_plans;      // 是否启用备选方案
    
    // 日志配置
    bool verbose_logging;               // 是否详细日志
    bool save_thought_chain;            // 是否保存思考链
    
    // 默认构造
    TaskConfig() : 
        task_id(""),
        max_steps(30),
        timeout_seconds(300),
        enable_vision(true),
        enable_audio(false),
        vision_every_step(false),
        enable_safety_check(true),
        min_battery_level(15.0f),
        max_pitch_angle(30.0f),
        allow_risky_actions(false),
        confidence_threshold(0.3f),
        max_retry_on_failure(2),
        enable_alternative_plans(true),
        verbose_logging(true),
        save_thought_chain(true) {}
};

/**
 * @brief 任务进度信息
 */
struct TaskProgress {
    int current_step;                   // 当前步数
    int total_steps;                    // 总步数(max_steps)
    float completion_percent;           // 完成百分比 [0, 100]
    std::string current_goal;           // 当前子目标
    uint32_t elapsed_time_ms;           // 已用时间(毫秒)
    uint32_t remaining_time_ms;         // 剩余时间(毫秒)
    AgentState state;                   // 当前状态
};

/**
 * @brief 执行历史记录
 */
struct ExecutionHistory {
    std::vector<Observation> observations;      // 观察历史
    std::vector<Thought> thoughts;              // 思考历史
    std::vector<ActionResult> action_results;   // 执行结果历史
    
    /**
     * @brief 清空历史
     */
    void clear() {
        observations.clear();
        thoughts.clear();
        action_results.clear();
    }
    
    /**
     * @brief 获取总步数
     */
    size_t size() const {
        return thoughts.size();
    }
};

/**
 * @brief Agent核心类
 * 
 * 这是ReAct智能体的"大脑",负责:
 * 1. 协调完整的 Observe → Think → Act 循环
 * 2. 管理任务生命周期
 * 3. 记录执行历史和思考链
 * 4. 提供安全保障机制
 */
class AgentCore {
public:
    AgentCore();
    ~AgentCore();
    
    // ===== 初始化 =====
    
    /**
     * @brief 初始化Agent
     * @return true 成功, false 失败
     */
    bool init();
    
    /**
     * @brief 检查Agent是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 任务执行 =====
    
    /**
     * @brief 执行任务(主入口)
     * @param task_desc 任务描述(自然语言)
     * @param config 任务配置
     * @return true 成功完成, false 失败
     */
    bool executeTask(const std::string& task_desc, 
                    const TaskConfig& config = TaskConfig());
    
    /**
     * @brief 执行单步ReAct循环
     * 用于手动控制或调试
     * @return true 继续执行, false 停止(任务完成/失败)
     */
    bool reactStep();
    
    /**
     * @brief 停止当前任务
     */
    void stopTask();
    
    /**
     * @brief 紧急停止(立即中断所有动作)
     */
    void emergencyStop();
    
    /**
     * @brief 暂停任务
     */
    void pauseTask();
    
    /**
     * @brief 恢复任务
     */
    void resumeTask();
    
    // ===== 状态查询 =====
    
    /**
     * @brief 获取当前状态
     */
    AgentState getState() const { return state_; }
    
    /**
     * @brief 获取状态名称
     */
    const char* getStateName() const;
    
    /**
     * @brief 检查是否正在运行任务
     */
    bool isRunning() const { 
        return state_ != AgentState::IDLE && 
               state_ != AgentState::TASK_COMPLETED &&
               state_ != AgentState::TASK_FAILED;
    }
    
    /**
     * @brief 获取任务进度
     */
    TaskProgress getProgress() const;
    
    /**
     * @brief 获取当前任务描述
     */
    std::string getCurrentTask() const { return current_task_description_; }
    
    // ===== 历史记录 =====
    
    /**
     * @brief 获取思考链
     */
    ThoughtChain getThoughtChain() const { return thought_chain_; }
    
    /**
     * @brief 获取完整执行历史
     */
    ExecutionHistory getExecutionHistory() const { return history_; }
    
    /**
     * @brief 清空历史(用于新任务)
     */
    void clearHistory();
    
    /**
     * @brief 获取最近N步的摘要
     */
    std::string getRecentSummary(int n = 3) const;
    
    // ===== 回调与监控 =====
    
    /**
     * @brief 日志回调函数类型
     */
    typedef void (*LogCallback)(const char* message);
    
    /**
     * @brief 设置日志回调
     */
    void setLogCallback(LogCallback callback) { log_callback_ = callback; }
    
    /**
     * @brief 状态变化回调函数类型
     */
    typedef void (*StateCallback)(AgentState old_state, AgentState new_state);
    
    /**
     * @brief 设置状态变化回调
     */
    void setStateCallback(StateCallback callback) { state_callback_ = callback; }
    
    /**
     * @brief 进度更新回调函数类型
     */
    typedef void (*ProgressCallback)(const TaskProgress& progress);
    
    /**
     * @brief 设置进度回调
     */
    void setProgressCallback(ProgressCallback callback) { progress_callback_ = callback; }
    
private:
    // ===== 核心组件 =====
    std::unique_ptr<PerceptionLayer> perception_;       // 感知层
    std::unique_ptr<ReasoningEngine> reasoning_;        // 推理引擎
    std::unique_ptr<ExecutionLayer> execution_;         // 执行层
    
    // ===== 状态 =====
    bool is_initialized_;                               // 是否已初始化
    AgentState state_;                                  // 当前状态
    TaskConfig current_config_;                         // 当前任务配置
    std::string current_task_description_;              // 当前任务描述
    int current_step_;                                  // 当前步数
    uint32_t task_start_time_ms_;                       // 任务开始时间
    bool is_paused_;                                    // 是否暂停
    
    // ===== 历史记录 =====
    ExecutionHistory history_;                          // 完整执行历史
    ThoughtChain thought_chain_;                        // 思考链
    
    // ===== 回调函数 =====
    LogCallback log_callback_;
    StateCallback state_callback_;
    ProgressCallback progress_callback_;
    
    // ===== ReAct核心流程 =====
    
    /**
     * @brief Observe阶段
     * 收集当前环境的多模态观察
     */
    Observation observe();
    
    /**
     * @brief Think阶段
     * 基于观察进行推理,决定下一步行动
     */
    Thought think(const Observation& obs);
    
    /**
     * @brief Act阶段
     * 执行思考结果决定的动作
     */
    ActionResult act(const Action& action);
    
    // ===== 辅助功能 =====
    
    /**
     * @brief 安全检查
     * @return true 安全, false 不安全
     */
    bool safetyCheck(const Action& action);
    
    /**
     * @brief 检查任务是否完成
     */
    bool isTaskComplete() const;
    
    /**
     * @brief 检查任务是否失败
     */
    bool isTaskFailed() const;
    
    /**
     * @brief 检查是否超时
     */
    bool isTimeout() const;
    
    /**
     * @brief 更新任务状态
     */
    void updateTaskState(const ActionResult& result);
    
    /**
     * @brief 改变状态
     */
    void changeState(AgentState new_state);
    
    /**
     * @brief 记录观察
     */
    void recordObservation(const Observation& obs);
    
    /**
     * @brief 记录思考
     */
    void recordThought(const Thought& thought);
    
    /**
     * @brief 记录动作结果
     */
    void recordActionResult(const ActionResult& result);
    
    /**
     * @brief 处理不安全动作
     */
    void handleUnsafeAction(const Action& action);
    
    /**
     * @brief 处理任务失败
     */
    void handleTaskFailure(const std::string& reason);
    
    /**
     * @brief 日志输出
     */
    void logInfo(const char* format, ...);
    void logWarning(const char* format, ...);
    void logError(const char* format, ...);
};

/**
 * @brief 全局Agent实例(单例)
 * 方便在整个程序中访问
 */
extern AgentCore* g_agent_core;

#endif // AGENT_CORE_H
