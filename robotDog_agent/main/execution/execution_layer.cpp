/**
 * @file execution_layer.cpp
 * @brief 执行层实现 - 将高层决策转换为底层控制
 */

#include "execution_layer.h"
#include "../config.h"
#include "../motion/motion_controller.h"
#include "../motion/arm_controller.h"
#include "../hardware/servo_driver.h"
#include "../hardware/imu_driver.h"
#include "../hardware/camera_driver.h"
#include <stdio.h>
#include <string.h>

// ===== 构造和析构 =====

ExecutionLayer::ExecutionLayer() :
    is_initialized_(false),
    is_executing_(false),
    is_paused_(false),
    action_start_time_ms_(0)
{
    // 创建硬件控制器实例
    motion_.reset(new MotionController());
    arm_.reset(new ArmController());  // 机械臂控制器已实现
    // speech_.reset(new SpeechController()); // 已通过LLM客户端实现，无需重复
}

ExecutionLayer::~ExecutionLayer() {
    if (is_executing_) {
        stopCurrent();
    }
}

// ===== 初始化 =====

bool ExecutionLayer::init() {
    printf("[Execution] 正在初始化执行层...\n");
    
#if DEBUG_MOCK_HARDWARE
    printf("[Execution] 使用模拟硬件模式\n");
    
    // 即使是模拟模式,也初始化运动控制器
    if (motion_) {
        // 创建模拟的硬件驱动
        ServoDriver* servo = new ServoDriver();
        IMUDriver* imu = new IMUDriver();
        
        PCA9685Config servo_config;
        servo->init(servo_config);
        
        IMUConfig imu_config;
        imu->init(imu_config);
        
        if (!motion_->init(servo, imu)) {
            printf("[Execution] 警告: 运动控制器初始化失败\n");
        } else {
            printf("[Execution] 运动控制器已初始化\n");
        }
    }
    
    // 初始化机械臂控制器
    if (arm_) {
        if (!arm_->init()) {
            printf("[Execution] 警告: 机械臂控制器初始化失败\n");
        } else {
            printf("[Execution] 机械臂控制器已初始化\n");
        }
    }
    
    is_initialized_ = true;
    return true;
#else
    // 真实硬件模式
    printf("[Execution] 初始化真实硬件...\n");
    
    if (motion_) {
        // 创建真实的硬件驱动
        ServoDriver* servo = new ServoDriver();
        IMUDriver* imu = new IMUDriver();
        
        // 使用ESP32默认配置
        PCA9685Config servo_config;
        servo_config.i2c_sda_pin = 21;
        servo_config.i2c_scl_pin = 22;
        
        IMUConfig imu_config;
        imu_config.i2c_sda_pin = 21;
        imu_config.i2c_scl_pin = 22;
        
        if (!servo->init(servo_config)) {
            printf("[Execution] 错误: 舵机驱动初始化失败\n");
            return false;
        }
        
        if (!imu->init(imu_config)) {
            printf("[Execution] 警告: IMU初始化失败\n");
        }
        
        if (!motion_->init(servo, imu)) {
            printf("[Execution] 错误: 运动控制器初始化失败\n");
            return false;
        }
        
        printf("[Execution] 硬件初始化成功\n");
    }
    
    is_initialized_ = true;
    return true;
#endif
}

// ===== 核心功能 =====

ActionResult ExecutionLayer::execute(const Action& action) {
    if (!is_initialized_) {
        return createResult(false, "执行层未初始化", 0);
    }
    
    if (is_executing_) {
        return createResult(false, "已有动作正在执行", 0);
    }
    
    // 记录开始时间
    is_executing_ = true;
    current_action_ = action;
    action_start_time_ms_ = 0; // TODO: 获取实际时间
    
    ActionResult result;
    
    // 根据动作类型分发执行
    if (action.isMovementAction()) {
        result = executeMovement(action);
    } else if (action.type >= ActionType::STAND && action.type <= ActionType::CROUCH) {
        result = executePose(action);
    } else if (action.type >= ActionType::ARM_HOME && action.type <= ActionType::ARM_WAVE) {
        result = executeArmAction(action);
    } else if (action.type >= ActionType::TAKE_PHOTO && action.type <= ActionType::LISTEN) {
        result = executeSensing(action);
    } else if (action.type >= ActionType::SPEAK && action.type <= ActionType::ASK_HELP) {
        result = executeInteraction(action);
    } else if (action.type >= ActionType::TASK_COMPLETE && action.type <= ActionType::EMERGENCY_STOP) {
        result = executeControl(action);
    } else if (action.isCompositeAction()) {
        // 复合动作特殊处理
        if (action.type == ActionType::APPROACH_OBJECT) {
            result = executeApproachObject(action);
        } else if (action.type == ActionType::PICKUP_OBJECT) {
            result = executePickupObject(action);
        } else if (action.type == ActionType::DELIVER_TO_USER) {
            result = executeDeliverToUser(action);
        }
    } else {
        result = createResult(false, "未知动作类型", 0);
    }
    
    // 更新状态
    is_executing_ = false;
    last_result_ = result;
    updateExecutionState(result);
    logExecution(action, result);
    
    return result;
}

bool ExecutionLayer::executeAsync(const Action& action) {
    // TODO: 实现异步执行
    printf("[Execution] 异步执行暂未实现,使用同步模式\n");
    last_result_ = execute(action);
    return last_result_.success;
}

bool ExecutionLayer::isAsyncActionComplete() const {
    return !is_executing_;
}

ActionResult ExecutionLayer::getAsyncResult() {
    return last_result_;
}

// ===== 控制功能 =====

void ExecutionLayer::stopCurrent() {
    if (!is_executing_) {
        return;
    }
    
    printf("[Execution] 停止当前动作\n");
    
    // TODO: 停止硬件动作
    is_executing_ = false;
}

void ExecutionLayer::emergencyStop() {
    printf("[Execution] ⚠️ 紧急停止所有动作!\n");
    
    // 立即停止所有硬件
    if (motion_) {
        motion_->stop();
    }
    if (arm_) {
        arm_->emergencyStop();
    }
    
    is_executing_ = false;
    is_paused_ = false;
}

void ExecutionLayer::pause() {
    if (!is_executing_) {
        return;
    }
    
    is_paused_ = true;
    printf("[Execution] 暂停动作执行\n");
}

void ExecutionLayer::resume() {
    if (!is_paused_) {
        return;
    }
    
    is_paused_ = false;
    printf("[Execution] 恢复动作执行\n");
}

// ===== 预检查 =====

ExecutionLayer::PreCheckResult ExecutionLayer::preCheck(const Action& action) {
    PreCheckResult result;
    result.feasible = true;
    result.estimated_time_ms = 1000.0f; // 默认预估1秒
    result.risk_level = 0.0f;
    
    // 简单的可行性检查
    if (action.type == ActionType::UNKNOWN) {
        result.feasible = false;
        result.reason = "未知动作类型";
        return result;
    }
    
    // 根据动作类型预估时间
    if (action.isMovementAction()) {
        result.estimated_time_ms = action.params.duration_ms > 0 ? 
                                   action.params.duration_ms : 2000.0f;
    } else if (action.isCompositeAction()) {
        result.estimated_time_ms = 10000.0f; // 复合动作预估10秒
        result.risk_level = 0.5f;
    }
    
    result.reason = "可执行";
    return result;
}

// ===== 能力查询 =====

bool ExecutionLayer::isActionSupported(ActionType type) const {
    // 目前所有基础动作都支持(模拟模式)
    return type != ActionType::UNKNOWN;
}

std::vector<ActionType> ExecutionLayer::getSupportedActions() const {
    std::vector<ActionType> actions;
    // TODO: 返回实际支持的动作列表
    return actions;
}

std::string ExecutionLayer::getCapabilitySummary() const {
    return "模拟模式: 支持所有基础动作";
}

// ===== 基础动作执行 =====

ActionResult ExecutionLayer::executeMovement(const Action& action) {
    printf("[Execution] 执行运动: %s\n", actionTypeToString(action.type));
    
#if DEBUG_MOCK_HARDWARE
    // 模拟执行
    float duration_ms = action.params.duration_ms > 0 ? 
                       action.params.duration_ms : 1000.0f;
    
    // TODO: 实际应该调用硬件控制
    // motion_->move(action.type, action.params);
    
    ActionResult result = createResult(true, "模拟执行成功", duration_ms);
    
    if (action.type == ActionType::MOVE_FORWARD || 
        action.type == ActionType::MOVE_BACKWARD) {
        result.data.actual_distance = action.params.distance;
    } else if (action.type == ActionType::TURN_LEFT || 
               action.type == ActionType::TURN_RIGHT) {
        result.data.actual_angle = action.params.angle;
    }
    
    return result;
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executePose(const Action& action) {
    printf("[Execution] 执行姿态: %s\n", actionTypeToString(action.type));
    
#if DEBUG_MOCK_HARDWARE
    return createResult(true, "姿态切换成功", 500.0f);
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executeArmAction(const Action& action) {
    printf("[Execution] 执行机械臂动作: %s\n", actionTypeToString(action.type));
    
    if (!arm_) {
        printf("[Execution] 警告: 机械臂控制器未初始化\n");
        return createResult(true, "机械臂模拟执行", 1000.0f);
    }
    
    // 根据action.params设置机械臂姿态
    // 如果param有指定姿态，使用之；否则使用默认姿态
    arm_->moveToPose(ARM_POSE_READY);  // 默认姿态
    
    ActionResult result = createResult(true, "机械臂动作完成", 1000.0f);
    
    if (action.type == ActionType::ARM_GRASP) {
        result.data.object_grasped = true;
        result.message = "模拟抓取成功";
    }
    
    return result;
}

ActionResult ExecutionLayer::executeSensing(const Action& action) {
    printf("[Execution] 执行感知动作: %s\n", actionTypeToString(action.type));
    
#if DEBUG_MOCK_HARDWARE
    if (action.type == ActionType::TAKE_PHOTO) {
        return createResult(true, "模拟拍照完成", 200.0f);
    } else if (action.type == ActionType::LOOK_AROUND) {
        return createResult(true, "模拟环顾完成", 3000.0f);
    }
    return createResult(true, "感知动作完成", 500.0f);
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executeInteraction(const Action& action) {
    printf("[Execution] 执行交互动作: %s\n", actionTypeToString(action.type));
    
#if DEBUG_MOCK_HARDWARE
    if (action.type == ActionType::SPEAK) {
        printf("[Execution] 模拟语音: \"%s\"\n", action.params.text.c_str());
        return createResult(true, "语音播报完成", 1000.0f);
    } else if (action.type == ActionType::WAIT) {
        float wait_time = action.params.duration_ms > 0 ? 
                         action.params.duration_ms : 1000.0f;
        return createResult(true, "等待完成", wait_time);
    }
    return createResult(true, "交互动作完成", 500.0f);
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executeControl(const Action& action) {
    printf("[Execution] 执行控制动作: %s\n", actionTypeToString(action.type));
    
    if (action.type == ActionType::TASK_COMPLETE) {
        return createResult(true, "任务完成标记", 0);
    } else if (action.type == ActionType::TASK_FAIL) {
        return createResult(false, "任务失败标记", 0);
    } else if (action.type == ActionType::EMERGENCY_STOP) {
        emergencyStop();
        return createResult(true, "紧急停止", 0);
    }
    
    return createResult(false, "未知控制动作", 0);
}

// ===== 复合动作执行 =====

ActionResult ExecutionLayer::executeApproachObject(const Action& action) {
    printf("[Execution] 执行复合动作: 接近物体 '%s'\n", 
           action.params.object_name.c_str());
    
#if DEBUG_MOCK_HARDWARE
    // 模拟复合动作流程
    printf("[Execution]   - 检测物体位置\n");
    printf("[Execution]   - 转向物体\n");
    printf("[Execution]   - 前进接近\n");
    
    ActionResult result = createResult(true, "已接近目标物体", 5000.0f);
    result.data.object_detected = true;
    result.data.actual_distance = 0.5f; // 模拟距离0.5米
    return result;
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executePickupObject(const Action& action) {
    printf("[Execution] 执行复合动作: 拾取物体 '%s'\n", 
           action.params.object_name.c_str());
    
#if DEBUG_MOCK_HARDWARE
    printf("[Execution]   - 检测物体\n");
    printf("[Execution]   - 接近物体\n");
    printf("[Execution]   - 伸出机械臂\n");
    printf("[Execution]   - 抓取物体\n");
    
    ActionResult result = createResult(true, "拾取成功", 8000.0f);
    result.data.object_grasped = true;
    return result;
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

ActionResult ExecutionLayer::executeDeliverToUser(const Action& action) {
    printf("[Execution] 执行复合动作: 递送物体给用户\n");
    
#if DEBUG_MOCK_HARDWARE
    printf("[Execution]   - 寻找用户\n");
    printf("[Execution]   - 接近用户\n");
    printf("[Execution]   - 释放物体\n");
    
    return createResult(true, "递送完成", 10000.0f);
#else
    return createResult(false, "真实硬件未实现", 0);
#endif
}

// ===== 辅助函数 =====

ActionResult ExecutionLayer::createResult(bool success, 
                                         const std::string& message,
                                         float execution_time_ms) {
    ActionResult result;
    result.success = success;
    result.message = message;
    result.execution_time_ms = execution_time_ms;
    return result;
}

void ExecutionLayer::updateExecutionState(const ActionResult& result) {
    // TODO: 更新内部状态
}

void ExecutionLayer::logExecution(const Action& action, const ActionResult& result) {
    if (result.success) {
        printf("[Execution] ✓ %s 成功 (%.0fms)\n", 
               actionTypeToString(action.type), 
               result.execution_time_ms);
    } else {
        printf("[Execution] ✗ %s 失败: %s\n", 
               actionTypeToString(action.type),
               result.message.c_str());
    }
}
