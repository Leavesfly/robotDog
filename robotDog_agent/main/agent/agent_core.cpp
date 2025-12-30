/**
 * @file agent_core.cpp
 * @brief Agent核心实现 - ReAct循环主控制器
 */

#include "agent_core.h"
#include "../perception/perception_layer.h"
#include "../reasoning/reasoning_engine.h"
#include "../execution/execution_layer.h"
#include "../config.h"
#include <stdio.h>
#include <stdarg.h>

// 全局Agent实例
AgentCore* g_agent_core = nullptr;

// ===== 构造和析构 =====

AgentCore::AgentCore() :
    is_initialized_(false),
    state_(AgentState::IDLE),
    current_step_(0),
    task_start_time_ms_(0),
    is_paused_(false),
    log_callback_(nullptr),
    state_callback_(nullptr),
    progress_callback_(nullptr)
{
    // 创建三大核心组件
    perception_.reset(new PerceptionLayer());
    reasoning_.reset(new ReasoningEngine());
    execution_.reset(new ExecutionLayer());
}

AgentCore::~AgentCore() {
    if (isRunning()) {
        stopTask();
    }
}

// ===== 初始化 =====

bool AgentCore::init() {
    logInfo("正在初始化Agent核心...");
    
    // 1. 初始化感知层
    if (!perception_->init()) {
        logError("感知层初始化失败");
        return false;
    }
    logInfo("✓ 感知层初始化完成");
    
    // 2. 初始化推理引擎
    if (!reasoning_->init(LLM_API_KEY, LLM_BASE_URL)) {
        logError("推理引擎初始化失败");
        return false;
    }
    logInfo("✓ 推理引擎初始化完成");
    
    // 3. 初始化执行层
    if (!execution_->init()) {
        logError("执行层初始化失败");
        return false;
    }
    logInfo("✓ 执行层初始化完成");
    
    is_initialized_ = true;
    changeState(AgentState::IDLE);
    
    logInfo("✅ Agent核心初始化成功!");
    return true;
}

// ===== 任务执行 =====

bool AgentCore::executeTask(const std::string& task_desc, const TaskConfig& config) {
    if (!is_initialized_) {
        logError("Agent未初始化");
        return false;
    }
    
    if (isRunning()) {
        logError("已有任务正在执行");
        return false;
    }
    
    // 保存任务配置
    current_task_description_ = task_desc;
    current_config_ = config;
    current_step_ = 0;
    task_start_time_ms_ = 0; // TODO: 使用实际时间
    
    // 清空历史
    clearHistory();
    
    // 设置任务上下文
    perception_->setTaskContext(task_desc, "初始化");
    
    logInfo("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    logInfo("开始执行任务: %s", task_desc.c_str());
    logInfo("最大步数: %d, 超时: %ds", config.max_steps, config.timeout_seconds);
    logInfo("━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    
    changeState(AgentState::OBSERVING);
    
    // 主循环
    while (!isTaskComplete() && !isTaskFailed() && !isTimeout()) {
        if (is_paused_) {
            // 暂停状态,等待恢复
            continue;
        }
        
        // 执行单步ReAct循环
        if (!reactStep()) {
            break;
        }
        
        current_step_++;
        
        // 检查步数限制
        if (current_step_ >= config.max_steps) {
            logWarning("达到最大步数限制 (%d)", config.max_steps);
            handleTaskFailure("超过最大步数");
            break;
        }
    }
    
    // 任务结束
    if (state_ == AgentState::TASK_COMPLETED) {
        logInfo("✅ 任务成功完成! 总步数: %d", current_step_);
        return true;
    } else {
        logError("❌ 任务失败! 总步数: %d", current_step_);
        return false;
    }
}

bool AgentCore::reactStep() {
    logInfo("\n━━━ Step %d ━━━", current_step_ + 1);
    
    // 1. Observe (观察)
    changeState(AgentState::OBSERVING);
    Observation obs = observe();
    recordObservation(obs);
    
    // 2. Think (推理)
    changeState(AgentState::THINKING);
    Thought thought = think(obs);
    recordThought(thought);
    
    // 检查任务是否完成
    if (thought.task_completed) {
        logInfo("Agent判断任务已完成");
        changeState(AgentState::TASK_COMPLETED);
        return false;
    }
    
    // 检查任务是否失败
    if (thought.task_failed) {
        logWarning("Agent判断任务失败: %s", thought.failure_reason.c_str());
        handleTaskFailure(thought.failure_reason);
        return false;
    }
    
    // 3. Safety Check (安全检查)
    if (current_config_.enable_safety_check) {
        if (!safetyCheck(thought.parsed_action)) {
            logWarning("动作未通过安全检查,跳过执行");
            handleUnsafeAction(thought.parsed_action);
            return true; // 继续下一步
        }
    }
    
    // 4. Act (执行)
    changeState(AgentState::ACTING);
    ActionResult result = act(thought.parsed_action);
    recordActionResult(result);
    
    // 5. Update Task State
    updateTaskState(result);
    
    return true;
}

void AgentCore::stopTask() {
    if (!isRunning()) {
        return;
    }
    
    logInfo("停止当前任务");
    execution_->stopCurrent();
    changeState(AgentState::IDLE);
}

void AgentCore::emergencyStop() {
    logError("紧急停止!");
    execution_->emergencyStop();
    changeState(AgentState::ERROR);
}

void AgentCore::pauseTask() {
    if (!isRunning()) {
        return;
    }
    
    is_paused_ = true;
    execution_->pause();
    changeState(AgentState::PAUSED);
    logInfo("任务已暂停");
}

void AgentCore::resumeTask() {
    if (state_ != AgentState::PAUSED) {
        return;
    }
    
    is_paused_ = false;
    execution_->resume();
    changeState(AgentState::OBSERVING);
    logInfo("任务已恢复");
}

// ===== ReAct核心流程 =====

Observation AgentCore::observe() {
    logInfo("[Observe] 正在观察环境...");
    
    bool include_vision = current_config_.enable_vision;
    bool include_audio = current_config_.enable_audio;
    
    // 如果不是每步都拍照,则根据需要决定
    if (!current_config_.vision_every_step && current_step_ > 0) {
        // TODO: 智能判断是否需要拍照
        include_vision = false;
    }
    
    Observation obs = perception_->observe(include_vision, include_audio);
    
    logInfo("[Observe] 电量: %.1f%%, IMU: (%.1f°, %.1f°)", 
            obs.proprio.power.percentage,
            obs.proprio.imu.pitch,
            obs.proprio.imu.roll);
    
    return obs;
}

Thought AgentCore::think(const Observation& obs) {
    logInfo("[Think] 正在推理决策...");
    
    // 获取历史思考链
    std::vector<Thought> history = thought_chain_.getRecent(
        current_config_.max_steps  // 使用配置的历史步数
    );
    
    Thought thought = reasoning_->thinkWithHistory(
        obs, 
        current_task_description_,
        history
    );
    
    logInfo("[Think] 推理: %s", thought.reasoning.c_str());
    logInfo("[Think] 动作: %s (置信度: %.2f)", 
            thought.planned_action_name.c_str(),
            thought.confidence);
    
    return thought;
}

ActionResult AgentCore::act(const Action& action) {
    logInfo("[Act] 执行动作: %s", action.toString().c_str());
    
    ActionResult result = execution_->execute(action);
    
    if (result.success) {
        logInfo("[Act] ✓ 成功: %s", result.message.c_str());
    } else {
        logWarning("[Act] ✗ 失败: %s", result.message.c_str());
    }
    
    // 更新感知层记忆
    perception_->updateMemory(
        action.toString(),
        result.message,
        result.success
    );
    
    return result;
}

// ===== 辅助功能 =====

bool AgentCore::safetyCheck(const Action& action) {
    // 获取当前状态
    float battery = perception_->getBatteryLevel();
    bool fallen = perception_->isFallen();
    bool obstacle = perception_->isObstacleDetected();
    
    // 1. 电量检查
    if (battery < current_config_.min_battery_level) {
        if (action.isMovementAction() || action.type == ActionType::APPROACH_OBJECT) {
            logWarning("电量过低 (%.1f%%), 禁止运动动作", battery);
            return false;
        }
    }
    
    // 2. 跌倒检查
    if (fallen) {
        logWarning("检测到跌倒,禁止动作");
        return false;
    }
    
    // 3. 障碍物检查
    if (obstacle && action.type == ActionType::MOVE_FORWARD) {
        logWarning("前方有障碍物,禁止前进");
        return false;
    }
    
    // 4. 高风险动作检查
    if (!current_config_.allow_risky_actions && action.isCompositeAction()) {
        logWarning("配置禁止高风险复合动作");
        return false;
    }
    
    return true;
}

bool AgentCore::isTaskComplete() const {
    return state_ == AgentState::TASK_COMPLETED;
}

bool AgentCore::isTaskFailed() const {
    return state_ == AgentState::TASK_FAILED || 
           state_ == AgentState::ERROR;
}

bool AgentCore::isTimeout() const {
    // TODO: 实现超时检查
    return false;
}

void AgentCore::updateTaskState(const ActionResult& result) {
    // 如果动作是终结动作
    if (result.success) {
        // 检查是否完成
        // TODO: 更智能的完成判断
    }
}

// ===== 状态管理 =====

void AgentCore::changeState(AgentState new_state) {
    if (new_state == state_) {
        return;
    }
    
    AgentState old_state = state_;
    state_ = new_state;
    
    // 调用回调
    if (state_callback_) {
        state_callback_(old_state, new_state);
    }
}

const char* AgentCore::getStateName() const {
    if (state_ == AgentState::IDLE) return "IDLE";
    if (state_ == AgentState::INITIALIZING) return "INITIALIZING";
    if (state_ == AgentState::OBSERVING) return "OBSERVING";
    if (state_ == AgentState::THINKING) return "THINKING";
    if (state_ == AgentState::ACTING) return "ACTING";
    if (state_ == AgentState::TASK_COMPLETED) return "COMPLETED";
    if (state_ == AgentState::TASK_FAILED) return "FAILED";
    if (state_ == AgentState::PAUSED) return "PAUSED";
    if (state_ == AgentState::ERROR) return "ERROR";
    return "UNKNOWN";
}

TaskProgress AgentCore::getProgress() const {
    TaskProgress progress;
    progress.current_step = current_step_;
    progress.total_steps = current_config_.max_steps;
    progress.completion_percent = (float)current_step_ / current_config_.max_steps * 100.0f;
    progress.current_goal = ""; // TODO: 从当前thought获取
    progress.elapsed_time_ms = 0; // TODO: 计算实际时间
    progress.remaining_time_ms = 0;
    progress.state = state_;
    return progress;
}

// ===== 历史记录 =====

void AgentCore::recordObservation(const Observation& obs) {
    history_.observations.push_back(obs);
}

void AgentCore::recordThought(const Thought& thought) {
    history_.thoughts.push_back(thought);
    thought_chain_.addThought(thought);
}

void AgentCore::recordActionResult(const ActionResult& result) {
    history_.action_results.push_back(result);
}

void AgentCore::clearHistory() {
    history_.clear();
    thought_chain_.clear();
}



std::string AgentCore::getRecentSummary(int n) const {
    return thought_chain_.getRecent(n).size() > 0 ? 
           "最近" + std::to_string(n) + "步摘要" : "无历史";
}

// ===== 错误处理 =====

void AgentCore::handleUnsafeAction(const Action& action) {
    logWarning("不安全的动作被拦截: %s", action.toString().c_str());
    // TODO: 可以尝试备选方案
}

void AgentCore::handleTaskFailure(const std::string& reason) {
    logError("任务失败: %s", reason.c_str());
    changeState(AgentState::TASK_FAILED);
}

// ===== 日志输出 =====

void AgentCore::logInfo(const char* format, ...) {
    if (!current_config_.verbose_logging) {
        return;
    }
    
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    if (log_callback_) {
        log_callback_(buffer);
    } else {
        printf("[Agent] %s\n", buffer);
    }
}

void AgentCore::logWarning(const char* format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    if (log_callback_) {
        log_callback_(buffer);
    } else {
        printf("[Agent WARNING] %s\n", buffer);
    }
}

void AgentCore::logError(const char* format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    
    if (log_callback_) {
        log_callback_(buffer);
    } else {
        printf("[Agent ERROR] %s\n", buffer);
    }
}
