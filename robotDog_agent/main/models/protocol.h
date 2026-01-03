/**
 * @file protocol.h
 * @brief 边端云统一协议定义
 * 
 * 定义 Robot/Task/Action/Event 四类核心对象的 C++ 结构
 * 与云端 Pydantic 模型和 App Dart 类保持字段一致
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <string>
#include <map>
#include <vector>

namespace RobotProtocol {

/**
 * @brief 命令请求（扩展版）
 * App → Agent 或 Cloud → Agent
 */
struct CommandRequest {
    std::string robot_id;      // 可选
    std::string task_id;       // 可选
    std::string action_id;     // 可选
    std::string action;        // 必填：walk / turn / standup 等
    std::map<std::string, float> params;  // 参数：speed, direction, rate 等
    std::string timestamp;     // ISO8601格式
};

/**
 * @brief 机器人观测数据（上报给云端）
 */
struct RobotObservation {
    std::string robot_id;
    std::string timestamp;     // ISO8601格式
    std::string task_id;       // 当前任务ID（可选）
    std::string state;         // standing / walking / sitting
    float battery;
    struct {
        float pitch;
        float roll;
        float yaw;
    } imu;
    float temperature;
    float current;
    struct {
        float x;
        float y;
        float z;
    } location;
    struct {
        float vx;
        float vy;
        float vz;
    } velocity;
};

/**
 * @brief 事件（Agent → Cloud 或 Cloud → App）
 */
struct RobotEvent {
    std::string event_id;
    std::string robot_id;
    std::string task_id;       // 可选
    std::string action_id;     // 可选
    std::string type;          // ROBOT_STATE_UPDATE / TASK_CREATED / ACTION_COMPLETED / ALERT_*
    std::string timestamp;
    std::map<std::string, std::string> payload;  // 事件载荷
};

/**
 * @brief 动作状态枚举
 */
enum ActionStatus {
    ACTION_PENDING = 0,
    ACTION_RUNNING = 1,
    ACTION_SUCCESS = 2,
    ACTION_FAILED = 3
};

/**
 * @brief 任务状态枚举
 */
enum TaskStatus {
    TASK_PENDING = 0,
    TASK_RUNNING = 1,
    TASK_COMPLETED = 2,
    TASK_FAILED = 3,
    TASK_CANCELLED = 4
};

/**
 * @brief 运行模式枚举
 */
enum RunMode {
    ONLINE_FULL = 0,        // 网络良好，云 LLM 可用，复杂任务开启
    ONLINE_DEGRADED = 1,    // 网络不稳定，仅做粗规划，细节本地决策
    OFFLINE_SAFE = 2        // 几乎无网络，仅允许安全动作，不接新任务
};

/**
 * @brief 告警级别
 */
enum AlertLevel {
    ALERT_INFO = 0,
    ALERT_WARNING = 1,
    ALERT_ERROR = 2,
    ALERT_CRITICAL = 3
};

/**
 * @brief 辅助：将 ActionStatus 转为字符串
 */
inline const char* actionStatusToString(ActionStatus status) {
    switch (status) {
        case ACTION_PENDING: return "PENDING";
        case ACTION_RUNNING: return "RUNNING";
        case ACTION_SUCCESS: return "SUCCESS";
        case ACTION_FAILED: return "FAILED";
        default: return "UNKNOWN";
    }
}

/**
 * @brief 辅助：将 TaskStatus 转为字符串
 */
inline const char* taskStatusToString(TaskStatus status) {
    switch (status) {
        case TASK_PENDING: return "PENDING";
        case TASK_RUNNING: return "RUNNING";
        case TASK_COMPLETED: return "COMPLETED";
        case TASK_FAILED: return "FAILED";
        case TASK_CANCELLED: return "CANCELLED";
        default: return "UNKNOWN";
    }
}

/**
 * @brief 辅助：将 RunMode 转为字符串
 */
inline const char* runModeToString(RunMode mode) {
    switch (mode) {
        case ONLINE_FULL: return "ONLINE_FULL";
        case ONLINE_DEGRADED: return "ONLINE_DEGRADED";
        case OFFLINE_SAFE: return "OFFLINE_SAFE";
        default: return "UNKNOWN";
    }
}

} // namespace RobotProtocol

#endif // PROTOCOL_H
