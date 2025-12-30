/**
 * @file execution_layer.h
 * @brief 执行层 - ReAct架构的Act模块
 * 
 * 负责将高层决策转换为底层硬件控制命令
 */

#ifndef EXECUTION_LAYER_H
#define EXECUTION_LAYER_H

#include "../models/action.h"
#include <memory>
#include <map>

// 前向声明硬件控制器类
class MotionController;
class ArmController;
// class SpeechController;  // 已通过LLM客户端实现，无需重复

/**
 * @brief 执行层管理器
 * 
 * 负责:
 * 1. 接收高层Action命令
 * 2. 转换为底层硬件控制
 * 3. 监控执行过程
 * 4. 返回执行结果
 */
class ExecutionLayer {
public:
    ExecutionLayer();
    ~ExecutionLayer();
    
    /**
     * @brief 初始化执行层
     * @return true 成功, false 失败
     */
    bool init();
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 核心功能 =====
    
    /**
     * @brief 执行动作(ReAct的Act步骤)
     * @param action 要执行的动作
     * @return 执行结果
     */
    ActionResult execute(const Action& action);
    
    /**
     * @brief 异步执行动作(非阻塞)
     * @param action 要执行的动作
     * @return true 已开始执行, false 失败
     */
    bool executeAsync(const Action& action);
    
    /**
     * @brief 检查异步动作是否完成
     */
    bool isAsyncActionComplete() const;
    
    /**
     * @brief 获取异步动作结果
     */
    ActionResult getAsyncResult();
    
    // ===== 控制功能 =====
    
    /**
     * @brief 停止当前动作
     */
    void stopCurrent();
    
    /**
     * @brief 紧急停止所有动作
     */
    void emergencyStop();
    
    /**
     * @brief 暂停当前动作
     */
    void pause();
    
    /**
     * @brief 恢复暂停的动作
     */
    void resume();
    
    // ===== 状态查询 =====
    
    /**
     * @brief 检查是否正在执行动作
     */
    bool isBusy() const { return is_executing_; }
    
    /**
     * @brief 获取当前执行的动作
     */
    Action getCurrentAction() const { return current_action_; }
    
    /**
     * @brief 获取上次执行结果
     */
    ActionResult getLastResult() const { return last_result_; }
    
    // ===== 预检查 =====
    
    /**
     * @brief 预检查结果
     */
    struct PreCheckResult {
        bool feasible;              // 是否可行
        std::string reason;         // 原因说明
        float estimated_time_ms;    // 预估耗时
        float risk_level;           // 风险等级 [0.0, 1.0]
    };
    
    /**
     * @brief 动作预检查(不实际执行)
     * 检查动作是否可行,预估执行时间等
     */
    PreCheckResult preCheck(const Action& action);
    
    /**
     * @brief 批量预检查
     */
    std::map<std::string, PreCheckResult> preCheckBatch(
        const std::vector<Action>& actions);
    
    // ===== 能力查询 =====
    
    /**
     * @brief 检查动作是否支持
     */
    bool isActionSupported(ActionType type) const;
    
    /**
     * @brief 获取所有支持的动作类型
     */
    std::vector<ActionType> getSupportedActions() const;
    
    /**
     * @brief 获取硬件能力摘要
     */
    std::string getCapabilitySummary() const;
    
private:
    // ===== 硬件控制器实例 =====
    std::unique_ptr<MotionController> motion_;      // 运动控制
    std::unique_ptr<ArmController> arm_;            // 机械臂控制
    // std::unique_ptr<SpeechController> speech_;   // 语音控制(已通过LLM实现)
    
    // ===== 状态 =====
    bool is_initialized_;
    bool is_executing_;                             // 是否正在执行
    bool is_paused_;                                // 是否暂停
    Action current_action_;                         // 当前动作
    ActionResult last_result_;                      // 上次结果
    uint32_t action_start_time_ms_;                 // 动作开始时间
    
    // ===== 基础动作执行 =====
    
    /**
     * @brief 执行运动类动作
     */
    ActionResult executeMovement(const Action& action);
    
    /**
     * @brief 执行姿态类动作
     */
    ActionResult executePose(const Action& action);
    
    /**
     * @brief 执行机械臂动作
     */
    ActionResult executeArmAction(const Action& action);
    
    /**
     * @brief 执行感知类动作
     */
    ActionResult executeSensing(const Action& action);
    
    /**
     * @brief 执行交互类动作
     */
    ActionResult executeInteraction(const Action& action);
    
    /**
     * @brief 执行控制类动作
     */
    ActionResult executeControl(const Action& action);
    
    // ===== 复合动作执行 =====
    
    /**
     * @brief 执行接近物体动作
     * 使用视觉伺服逐步接近目标
     */
    ActionResult executeApproachObject(const Action& action);
    
    /**
     * @brief 执行拾取物体动作
     * 复合流程: 检测 → 接近 → 抓取
     */
    ActionResult executePickupObject(const Action& action);
    
    /**
     * @brief 执行递送动作
     * 复合流程: 寻人 → 接近 → 释放
     */
    ActionResult executeDeliverToUser(const Action& action);
    
    // ===== 辅助函数 =====
    
    /**
     * @brief 创建执行结果
     */
    ActionResult createResult(bool success, 
                             const std::string& message,
                             float execution_time_ms);
    
    /**
     * @brief 更新执行状态
     */
    void updateExecutionState(const ActionResult& result);
    
    /**
     * @brief 记录执行日志
     */
    void logExecution(const Action& action, const ActionResult& result);
};

#endif // EXECUTION_LAYER_H
