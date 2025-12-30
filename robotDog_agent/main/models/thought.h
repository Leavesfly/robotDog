/**
 * @file thought.h
 * @brief 思考数据结构 - ReAct架构的Think步骤输出
 * 
 * 定义了智能体推理决策的结果
 */

#ifndef THOUGHT_H
#define THOUGHT_H

#include <string>
#include <vector>
#include <cstdint>
#include "action.h"

/**
 * @brief 思考结果
 * 智能体基于观察进行推理后的输出
 */
struct Thought {
    // ===== 核心推理内容 =====
    
    /**
     * @brief 观察总结
     * 对当前观察的简要描述
     * 示例: "画面中看到红色球体在左侧, 电量85%, 当前静止"
     */
    std::string observation_summary;
    
    /**
     * @brief 当前情况判断
     * 对当前状态的分析
     * 示例: "目标物体已在视野中, 距离约2米, 可以接近"
     */
    std::string current_situation;
    
    /**
     * @brief 推理过程
     * 详细的思考链(Chain of Thought)
     * 示例: "任务是找红球, 现在看到了, 需要先接近它才能抓取, 
     *       当前电量充足且无障碍物, 可以安全前进"
     */
    std::string reasoning;
    
    /**
     * @brief 下一步目标
     * 当前要达成的子目标
     * 示例: "接近红球到50cm范围内"
     */
    std::string next_goal;
    
    /**
     * @brief 计划的动作名称
     * 要执行的动作类型
     * 示例: "APPROACH_OBJECT"
     */
    std::string planned_action_name;
    
    // ===== 决策元数据 =====
    
    /**
     * @brief 置信度
     * 对这个决策的信心程度 [0.0, 1.0]
     * >0.8: 高置信度, 可直接执行
     * 0.5-0.8: 中等置信度, 可能需要确认
     * <0.5: 低置信度, 建议请求帮助
     */
    float confidence;
    
    /**
     * @brief 是否需要更多观察
     * true: 信息不足, 需要额外观察
     * false: 信息充足, 可以行动
     */
    bool need_more_observation;
    
    /**
     * @brief 任务是否已完成
     * true: 任务目标已达成
     * false: 任务仍在进行中
     */
    bool task_completed;
    
    /**
     * @brief 任务是否失败
     * true: 无法完成任务, 需要中止
     * false: 任务仍可继续
     */
    bool task_failed;
    
    /**
     * @brief 失败原因(仅当task_failed=true时有效)
     */
    std::string failure_reason;
    
    // ===== 解析后的动作 =====
    
    /**
     * @brief 解析后的动作对象
     * 从planned_action_name和参数中解析出的Action
     */
    Action parsed_action;
    
    // ===== 备选方案 =====
    
    /**
     * @brief 备选动作列表
     * 如果主动作失败可以尝试的备选方案
     */
    std::vector<Action> alternative_actions;
    
    // ===== 安全评估 =====
    
    /**
     * @brief 风险评估
     * 对计划动作的风险评级
     * 0: 无风险
     * 1: 低风险
     * 2: 中风险
     * 3: 高风险(需要额外确认)
     */
    int risk_level;
    
    /**
     * @brief 风险说明
     */
    std::string risk_description;
    
    // ===== 时间戳 =====
    
    /**
     * @brief 思考完成时间戳(毫秒)
     */
    uint32_t timestamp_ms;
    
    /**
     * @brief LLM推理耗时(毫秒)
     */
    float llm_inference_time_ms;
    
    // ===== 构造函数 =====
    Thought() : confidence(0.0f), 
                need_more_observation(false),
                task_completed(false),
                task_failed(false),
                risk_level(0),
                timestamp_ms(0),
                llm_inference_time_ms(0.0f) {}
    
    // ===== 成员函数 =====
    
    /**
     * @brief 序列化为JSON字符串
     * @return JSON格式的思考数据
     */
    std::string toJSON() const;
    
    /**
     * @brief 生成简要摘要
     * @return 单行摘要字符串
     * 示例: "[Step 3] 推理: 接近红球 → 动作: APPROACH_OBJECT (置信度: 0.92)"
     */
    std::string toSummary() const;
    
    /**
     * @brief 生成详细的思考链文本
     * @return 多行格式化的思考链
     */
    std::string toDetailedChain() const;
    
    /**
     * @brief 检查思考结果是否有效
     * @return true 有效, false 无效
     */
    bool isValid() const;
    
    /**
     * @brief 判断是否可以安全执行
     * @return true 可执行, false 风险过高
     */
    bool isSafeToExecute() const {
        return risk_level < 3 && confidence > 0.3f;
    }
};

/**
 * @brief 思考链历史
 * 记录完整的推理过程
 */
struct ThoughtChain {
    std::vector<Thought> thoughts;      // 按时间顺序的思考记录
    
    /**
     * @brief 添加新的思考
     */
    void addThought(const Thought& thought) {
        thoughts.push_back(thought);
    }
    
    /**
     * @brief 获取最近N步的思考
     */
    std::vector<Thought> getRecent(int n) const {
        int start = std::max(0, (int)thoughts.size() - n);
        return std::vector<Thought>(
            thoughts.begin() + start, 
            thoughts.end()
        );
    }
    
    /**
     * @brief 获取思考链摘要
     */
    std::string getSummary() const {
        std::string summary;
        for (size_t i = 0; i < thoughts.size(); i++) {
            summary += "[Step " + std::to_string(i+1) + "] " 
                      + thoughts[i].toSummary() + "\n";
        }
        return summary;
    }
    
    /**
     * @brief 清空历史
     */
    void clear() {
        thoughts.clear();
    }
    
    /**
     * @brief 获取总步数
     */
    size_t size() const {
        return thoughts.size();
    }
};

#endif // THOUGHT_H
