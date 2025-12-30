/**
 * @file prompt_builder.cpp
 * @brief Prompt构建器实现
 */

#include "prompt_builder.h"
#include <sstream>
#include <stdio.h>

// 默认系统提示词
const char* PromptBuilder::DEFAULT_SYSTEM_PROMPT = 
    "你是一个四足机器狗embodied agent,名叫旺财。\n"
    "你的任务是理解环境观察,进行推理,并决定下一步行动。\n"
    "你需要使用ReAct范式:观察(Observe)→推理(Think)→行动(Act)。";

// ===== 构造和析构 =====

PromptBuilder::PromptBuilder() {
    system_prompt_ = DEFAULT_SYSTEM_PROMPT;
    initializeFewShotExamples();
}

PromptBuilder::~PromptBuilder() {
}

// ===== 配置管理 =====

void PromptBuilder::setSystemPrompt(const std::string& prompt) {
    system_prompt_ = prompt;
}

// ===== 核心功能 =====

std::string PromptBuilder::buildReActPrompt(const Observation& obs,
                                           const std::string& task_description,
                                           const std::vector<Thought>& history) {
    std::ostringstream oss;
    
    // 1. 系统提示词
    if (!system_prompt_.empty()) {
        oss << system_prompt_ << "\n\n";
    }
    
    // 2. 任务描述
    oss << "# 当前任务\n";
    oss << task_description << "\n\n";
    
    // 3. Few-shot示例
    if (config_.enable_few_shot && few_shot_examples_.size() > 0) {
        oss << buildFewShotExamples();
        oss << "\n";
    }
    
    // 4. 当前观察
    oss << buildObservationSection(obs);
    oss << "\n";
    
    // 5. 历史思考链
    if (config_.include_history && !history.empty()) {
        oss << buildHistorySection(history);
        oss << "\n";
    }
    
    // 6. 可用动作列表
    oss << buildActionListSection();
    oss << "\n";
    
    // 7. 输出格式要求
    oss << buildOutputFormatSection();
    
    return oss.str();
}

std::string PromptBuilder::buildObservationSection(const Observation& obs) {
    std::ostringstream oss;
    
    oss << "# 当前观察\n";
    
    // 本体感知
    oss << "## 本体状态\n";
    oss << "- 电量: " << obs.proprio.power.percentage << "%";
    if (obs.proprio.power.percentage < 20) {
        oss << " ⚠️ 低电量";
    }
    oss << "\n";
    
    oss << "- 姿态: ";
    if (obs.proprio.motion.is_standing) {
        oss << "站立";
    } else if (obs.proprio.motion.is_sitting) {
        oss << "坐下";
    } else if (obs.proprio.motion.is_walking) {
        oss << "行走中";
    } else if (obs.proprio.motion.is_fallen) {
        oss << "跌倒 ⚠️";
    } else {
        oss << "其他";
    }
    oss << "\n";
    
    oss << "- IMU: 俯仰=" << obs.proprio.imu.pitch << "° "
        << "横滚=" << obs.proprio.imu.roll << "°\n";
    
    // 机械臂状态
    if (obs.proprio.arm.available) {
        oss << "- 机械臂: ";
        if (obs.proprio.arm.has_object) {
            oss << "已抓取物体";
        } else if (obs.proprio.arm.is_grasping) {
            oss << "正在抓取";
        } else {
            oss << "空闲";
        }
        oss << "\n";
    }
    
    // 环境感知
    oss << "## 环境状态\n";
    if (obs.environment.obstacle.detected) {
        oss << "- 障碍物: 检测到,距离 " << obs.environment.obstacle.distance << "cm\n";
    } else {
        oss << "- 障碍物: 无\n";
    }
    
    oss << "- 网络: " << (obs.environment.network.wifi_connected ? "已连接" : "未连接") << "\n";
    
    // 视觉观察
    if (config_.include_vision && obs.vision.has_data) {
        oss << "## 视觉信息\n";
        oss << "- 图像: " << obs.vision.width << "x" << obs.vision.height 
            << " (" << obs.vision.image_data.size() << " bytes)\n";
        oss << "- 注: 图像已提供,请结合视觉内容分析\n";
    }
    
    // 记忆
    if (!obs.memory.last_action.empty()) {
        oss << "## 短期记忆\n";
        oss << "- 上次动作: " << obs.memory.last_action << "\n";
        oss << "- 执行结果: " << obs.memory.last_action_result;
        if (obs.memory.last_action_success) {
            oss << " ✓";
        } else {
            oss << " ✗";
        }
        oss << "\n";
        oss << "- 总动作数: " << obs.memory.total_action_count << "\n";
    }
    
    // 任务进度
    if (!obs.task_context.task_description.empty()) {
        oss << "## 任务进度\n";
        oss << "- 当前步数: " << obs.task_context.current_step 
            << "/" << obs.task_context.max_steps << "\n";
        if (!obs.task_context.current_goal.empty()) {
            oss << "- 当前目标: " << obs.task_context.current_goal << "\n";
        }
    }
    
    return oss.str();
}

std::string PromptBuilder::buildHistorySection(const std::vector<Thought>& history) {
    std::ostringstream oss;
    
    oss << "# 历史思考链\n";
    
    // 限制历史步数
    int max_steps = config_.max_history_steps;
    int start = history.size() > max_steps ? history.size() - max_steps : 0;
    
    for (size_t i = start; i < history.size(); i++) {
        const Thought& t = history[i];
        oss << "[Step " << (i+1) << "] ";
        
        if (config_.enable_chain_of_thought && !t.reasoning.empty()) {
            oss << t.reasoning;
        } else if (!t.current_situation.empty()) {
            oss << t.current_situation;
        }
        
        oss << " → " << t.planned_action_name;
        oss << " (置信度: " << t.confidence << ")";
        oss << "\n";
    }
    
    return oss.str();
}

std::string PromptBuilder::buildActionListSection() {
    std::ostringstream oss;
    
    oss << "# 可用动作\n";
    oss << "你可以选择以下动作之一:\n\n";
    
    oss << "**运动类**:\n";
    oss << "- MOVE_FORWARD: 向前移动(需要参数: distance, speed)\n";
    oss << "- MOVE_BACKWARD: 向后移动\n";
    oss << "- TURN_LEFT: 左转(需要参数: angle)\n";
    oss << "- TURN_RIGHT: 右转(需要参数: angle)\n";
    oss << "- STOP: 停止运动\n\n";
    
    oss << "**姿态类**:\n";
    oss << "- STAND: 站立\n";
    oss << "- SIT: 坐下\n";
    oss << "- LIE: 趴下\n\n";
    
    oss << "**机械臂类**:\n";
    oss << "- ARM_GRASP: 抓取物体\n";
    oss << "- ARM_RELEASE: 释放物体\n";
    oss << "- ARM_REACH: 伸向目标位置\n";
    oss << "- ARM_HOME: 机械臂归位\n\n";
    
    oss << "**感知类**:\n";
    oss << "- TAKE_PHOTO: 拍照观察\n";
    oss << "- LOOK_AROUND: 环顾四周(360度观察)\n";
    oss << "- FOCUS_ON: 聚焦特定方向\n\n";
    
    oss << "**交互类**:\n";
    oss << "- SPEAK: 语音播报(需要参数: text)\n";
    oss << "- WAIT: 等待(需要参数: duration_ms)\n";
    oss << "- ASK_HELP: 请求人类帮助\n\n";
    
    oss << "**复合动作**:\n";
    oss << "- APPROACH_OBJECT: 接近物体(需要参数: object_name)\n";
    oss << "- PICKUP_OBJECT: 拾取物体(需要参数: object_name)\n";
    oss << "- DELIVER_TO_USER: 递送给用户\n\n";
    
    oss << "**控制类**:\n";
    oss << "- TASK_COMPLETE: 声明任务完成\n";
    oss << "- TASK_FAIL: 声明任务失败\n";
    
    return oss.str();
}

std::string PromptBuilder::buildFewShotExamples() {
    std::ostringstream oss;
    
    oss << "# 示例参考\n";
    oss << "以下是一些推理示例,供你参考:\n\n";
    
    for (size_t i = 0; i < few_shot_examples_.size() && i < 2; i++) {
        const FewShotExample& ex = few_shot_examples_[i];
        oss << "**示例" << (i+1) << "**:\n";
        oss << "- 任务: " << ex.task << "\n";
        oss << "- 观察: " << ex.observation << "\n";
        oss << "- 推理: " << ex.reasoning << "\n";
        oss << "- 动作: " << ex.action << "\n\n";
    }
    
    return oss.str();
}

std::string PromptBuilder::buildOutputFormatSection() {
    std::ostringstream oss;
    
    oss << "# 请进行推理\n";
    
    if (config_.strict_json_format) {
        oss << "请严格按照以下JSON格式输出你的思考和决策:\n\n";
        oss << "```json\n";
        oss << "{\n";
        oss << "  \"observation_summary\": \"对当前观察的简要总结\",\n";
        oss << "  \"current_situation\": \"当前情况分析\",\n";
        oss << "  \"reasoning\": \"详细的推理过程(Chain of Thought)\",\n";
        oss << "  \"next_goal\": \"下一步要达成的目标\",\n";
        oss << "  \"action\": \"动作名称(从可用动作列表中选择)\",\n";
        oss << "  \"parameters\": {\n";
        oss << "    \"distance\": 1.0,  // 如果需要\n";
        oss << "    \"speed\": 0.5,     // 如果需要\n";
        oss << "    \"angle\": 90       // 如果需要\n";
        oss << "  },\n";
        oss << "  \"confidence\": 0.9,  // 置信度(0.0-1.0)\n";
        oss << "  \"task_completed\": false  // 任务是否已完成\n";
        oss << "}\n";
        oss << "```\n\n";
        oss << "**重要**: 只输出JSON,不要有其他文字。\n";
    } else {
        oss << "请分析当前情况,推理下一步行动,并说明原因。\n";
    }
    
    return oss.str();
}

// ===== 内部实现 =====

void PromptBuilder::initializeFewShotExamples() {
    // 示例1: 简单移动
    FewShotExample ex1;
    ex1.task = "向前走2米";
    ex1.observation = "当前站立,电量85%,前方无障碍";
    ex1.reasoning = "任务要求前进2米,当前状态正常,无障碍物,可以安全前进";
    ex1.action = "MOVE_FORWARD(distance=2.0, speed=0.5)";
    few_shot_examples_.push_back(ex1);
    
    // 示例2: 物体检索
    FewShotExample ex2;
    ex2.task = "找到红色的球";
    ex2.observation = "当前站立,视野中未见红球";
    ex2.reasoning = "需要找红球但视野中没有,应该环顾四周寻找";
    ex2.action = "LOOK_AROUND";
    few_shot_examples_.push_back(ex2);
    
    // 示例3: 任务完成判断
    FewShotExample ex3;
    ex3.task = "坐下";
    ex3.observation = "当前已坐下,姿态稳定";
    ex3.reasoning = "任务要求坐下,当前已经是坐姿,任务完成";
    ex3.action = "TASK_COMPLETE";
    few_shot_examples_.push_back(ex3);
}
