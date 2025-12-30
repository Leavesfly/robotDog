/**
 * @file object_retrieval_demo.cpp  
 * @brief 物体检索任务演示 - 简化版ReAct任务流程
 * 
 * 任务场景:
 * 用户要求: "帮我找到红色的球并拿过来"
 * 
 * ReAct流程:
 * 1. 观察环境 → 2. 推理分析 → 3. 执行动作 → 4. 重复直到完成
 */

#include "../src/agent/agent_core.h"
#include "../src/models/observation.h"
#include "../src/models/thought.h"
#include "../src/models/action.h"
#include "../src/utils/timer.h"

#include <stdio.h>
#include <string>

// ===== 任务阶段 =====

enum TaskPhase {
    PHASE_INIT = 0,
    PHASE_SCAN = 1,
    PHASE_ANALYZE = 2,
    PHASE_PLAN = 3,
    PHASE_MOVE = 4,
    PHASE_GRAB = 5,
    PHASE_RETURN = 6,
    PHASE_DELIVER = 7,
    PHASE_COMPLETE = 8,
    PHASE_FAILED = 9
};

const char* phaseToString(TaskPhase phase) {
    const char* names[] = {
        "初始化", "扫描环境", "分析场景", "规划路径",
        "移动到目标", "抓取物体", "返回起点", "交付物体",
        "完成", "失败"
    };
    return names[phase];
}

// ===== 物体检索任务管理器 =====

class ObjectRetrievalTask {
public:
    ObjectRetrievalTask(AgentCore* agent) :
        agent_(agent),
        phase_(PHASE_INIT),
        step_(0),
        max_retries_(3),
        retry_count_(0)
    {
    }
    
    /**
     * @brief 执行任务
     */
    bool execute(const std::string& target_object) {
        printf("\n╔════════════════════════════════════════╗\n");
        printf("║   物体检索任务: %s\n", target_object.c_str());
        printf("╚════════════════════════════════════════╝\n\n");
        
        Stopwatch timer;
        timer.start();
        
        while (phase_ != PHASE_COMPLETE && phase_ != PHASE_FAILED) {
            step_++;
            printf("\n[Step %d] ────────────────────────\n", step_);
            printf("阶段: %s\n", phaseToString(static_cast<TaskPhase>(phase_)));
            
            if (!executePhase(target_object)) {
                retry_count_++;
                if (retry_count_ >= max_retries_) {
                    phase_ = PHASE_FAILED;
                    printf("[错误] 任务失败,已达最大重试次数\n");
                    break;
                }
                printf("[警告] 阶段失败,重试 %d/%d\n", retry_count_, max_retries_);
            } else {
                retry_count_ = 0;
                phase_++;
            }
            
            Timer::delay(1000);
        }
        
        timer.stop();
        
        // 任务总结
        printf("\n╔════════════════════════════════════════╗\n");
        if (phase_ == PHASE_COMPLETE) {
            printf("║   ✓ 任务成功完成\n");
        } else {
            printf("║   ✗ 任务失败\n");
        }
        printf("║   总步数: %d\n", step_);
        printf("║   总耗时: %.1f 秒\n", timer.elapsedSeconds());
        printf("╚════════════════════════════════════════╝\n\n");
        
        return phase_ == PHASE_COMPLETE;
    }
    
private:
    bool executePhase(const std::string& target) {
        if (phase_ == PHASE_INIT) {
            printf("  → 初始化硬件和传感器...\n");
            Timer::delay(500);
            return true;
        }
        else if (phase_ == PHASE_SCAN) {
            printf("  → 360度环境扫描...\n");
            for (int i = 0; i < 6; i++) {
                printf("    扫描角度: %d°\n", i * 60);
                Timer::delay(300);
            }
            return true;
        }
        else if (phase_ == PHASE_ANALYZE) {
            printf("  → 使用视觉LLM分析图像...\n");
            printf("  → 找到目标物体: %s\n", target.c_str());
            printf("  → 位置: 前方1.5m, 右侧0.3m\n");
            return true;
        }
        else if (phase_ == PHASE_PLAN) {
            printf("  → 计算移动路径...\n");
            printf("  → 距离: 1.53m, 角度: 11.3°\n");
            return true;
        }
        else if (phase_ == PHASE_MOVE) {
            printf("  → 执行移动...\n");
            printf("  → 到达目标位置\n");
            return true;
        }
        else if (phase_ == PHASE_GRAB) {
            printf("  → 执行抓取动作...\n");
            printf("    1. 准备抓取姿态\n");
            Timer::delay(500);
            printf("    2. 移动到拾取位置\n");
            Timer::delay(500);
            printf("    3. 关闭夹爪\n");
            Timer::delay(300);
            printf("    4. 抬起物体\n");
            Timer::delay(500);
            printf("  → 物体已抓取\n");
            return true;
        }
        else if (phase_ == PHASE_RETURN) {
            printf("  → 带着物体返回起点...\n");
            Timer::delay(1000);
            printf("  → 已返回起点\n");
            return true;
        }
        else if (phase_ == PHASE_DELIVER) {
            printf("  → 放置物体...\n");
            printf("    1. 伸出手臂\n");
            Timer::delay(500);
            printf("    2. 松开夹爪\n");
            Timer::delay(300);
            printf("    3. 归位\n");
            Timer::delay(500);
            printf("  → 物体已交付\n");
            return true;
        }
        
        return false;
    }
    
private:
    AgentCore* agent_;
    int phase_;
    int step_;
    int max_retries_;
    int retry_count_;
};

// ===== 主程序 =====

int main() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║   物体检索任务演示程序                 ║\n");
    printf("║   Object Retrieval Demo                ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    // 创建Agent
    AgentCore agent;
    
    // 初始化
    printf("[系统] 正在初始化Agent...\n");
    if (!agent.init()) {
        printf("[错误] Agent初始化失败\n");
        return 1;
    }
    printf("[成功] Agent初始化完成\n");
    
    // 执行任务
    ObjectRetrievalTask task(&agent);
    bool success = task.execute("红色的球");
    
    return success ? 0 : 1;
}
