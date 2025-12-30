/**
 * @file action.cpp
 * @brief 动作数据结构实现
 */

#include "action.h"
#include <sstream>
#include <map>
#include <vector>

// ===== 动作类型与字符串映射 =====

static std::map<ActionType, const char*> initActionTypeNames() {
    std::map<ActionType, const char*> names;
    
    // 运动类
    names[ActionType::MOVE_FORWARD] = "MOVE_FORWARD";
    names[ActionType::MOVE_BACKWARD] = "MOVE_BACKWARD";
    names[ActionType::TURN_LEFT] = "TURN_LEFT";
    names[ActionType::TURN_RIGHT] = "TURN_RIGHT";
    names[ActionType::ROTATE_TO_ANGLE] = "ROTATE_TO_ANGLE";
    names[ActionType::STOP] = "STOP";
    
    // 姿态类
    names[ActionType::STAND] = "STAND";
    names[ActionType::SIT] = "SIT";
    names[ActionType::LIE] = "LIE";
    names[ActionType::CROUCH] = "CROUCH";
    
    // 机械臂类
    names[ActionType::ARM_HOME] = "ARM_HOME";
    names[ActionType::ARM_REACH] = "ARM_REACH";
    names[ActionType::ARM_GRASP] = "ARM_GRASP";
    names[ActionType::ARM_RELEASE] = "ARM_RELEASE";
    names[ActionType::ARM_LIFT] = "ARM_LIFT";
    names[ActionType::ARM_LOWER] = "ARM_LOWER";
    names[ActionType::ARM_WAVE] = "ARM_WAVE";
    
    // 感知类
    names[ActionType::TAKE_PHOTO] = "TAKE_PHOTO";
    names[ActionType::LOOK_AROUND] = "LOOK_AROUND";
    names[ActionType::FOCUS_ON] = "FOCUS_ON";
    names[ActionType::LISTEN] = "LISTEN";
    
    // 交互类
    names[ActionType::SPEAK] = "SPEAK";
    names[ActionType::WAIT] = "WAIT";
    names[ActionType::ASK_HELP] = "ASK_HELP";
    
    // 复合类
    names[ActionType::APPROACH_OBJECT] = "APPROACH_OBJECT";
    names[ActionType::PICKUP_OBJECT] = "PICKUP_OBJECT";
    names[ActionType::DELIVER_TO_USER] = "DELIVER_TO_USER";
    
    // 控制类
    names[ActionType::TASK_COMPLETE] = "TASK_COMPLETE";
    names[ActionType::TASK_FAIL] = "TASK_FAIL";
    names[ActionType::EMERGENCY_STOP] = "EMERGENCY_STOP";
    
    names[ActionType::UNKNOWN] = "UNKNOWN";
    
    return names;
}

static const std::map<ActionType, const char*> ACTION_TYPE_NAMES = initActionTypeNames();

const char* actionTypeToString(ActionType type) {
    auto it = ACTION_TYPE_NAMES.find(type);
    if (it != ACTION_TYPE_NAMES.end()) {
        return it->second;
    }
    return "UNKNOWN";
}

ActionType stringToActionType(const std::string& str) {
    for (const auto& pair : ACTION_TYPE_NAMES) {
        if (str == pair.second) {
            return pair.first;
        }
    }
    return ActionType::UNKNOWN;
}

// ===== ActionParameters 实现 =====

std::string ActionParameters::toString() const {
    std::ostringstream oss;
    oss << "(";
    
    bool first = true;
    if (duration_ms > 0) {
        oss << "duration=" << duration_ms << "ms";
        first = false;
    }
    if (speed > 0) {
        if (!first) oss << ", ";
        oss << "speed=" << speed;
        first = false;
    }
    if (distance > 0) {
        if (!first) oss << ", ";
        oss << "distance=" << distance << "m";
        first = false;
    }
    if (angle != 0) {
        if (!first) oss << ", ";
        oss << "angle=" << angle << "°";
        first = false;
    }
    if (!text.empty()) {
        if (!first) oss << ", ";
        oss << "text=\"" << text << "\"";
        first = false;
    }
    if (!object_name.empty()) {
        if (!first) oss << ", ";
        oss << "object=\"" << object_name << "\"";
        first = false;
    }
    
    oss << ")";
    return oss.str();
}

// ===== ActionResult 实现 =====

std::string ActionResult::toString() const {
    std::ostringstream oss;
    oss << (success ? "✓" : "✗") << " " << message;
    oss << " (" << execution_time_ms << "ms)";
    
    if (data.actual_distance > 0) {
        oss << " [移动:" << data.actual_distance << "m]";
    }
    if (data.actual_angle != 0) {
        oss << " [转动:" << data.actual_angle << "°]";
    }
    if (data.object_grasped) {
        oss << " [已抓取]";
    }
    
    return oss.str();
}

// ===== Action 实现 =====

std::string Action::toString() const {
    std::ostringstream oss;
    oss << actionTypeToString(type);
    oss << params.toString();
    return oss.str();
}

Action Action::fromString(const std::string& str) {
    // 简单解析: "ACTION_NAME(params)"
    Action action;
    
    size_t pos = str.find('(');
    if (pos != std::string::npos) {
        std::string type_str = str.substr(0, pos);
        action.type = stringToActionType(type_str);
        
        // TODO: 解析参数部分
        // 这里简化处理,实际应该解析括号内的参数
    } else {
        action.type = stringToActionType(str);
    }
    
    return action;
}

std::string Action::toJSON() const {
    std::ostringstream oss;
    oss << "{";
    oss << "\"type\":\"" << actionTypeToString(type) << "\"";
    oss << ",\"description\":\"" << description << "\"";
    
    // 参数
    oss << ",\"params\":{";
    oss << "\"duration_ms\":" << params.duration_ms;
    oss << ",\"speed\":" << params.speed;
    oss << ",\"distance\":" << params.distance;
    oss << ",\"angle\":" << params.angle;
    if (!params.text.empty()) {
        oss << ",\"text\":\"" << params.text << "\"";
    }
    if (!params.object_name.empty()) {
        oss << ",\"object_name\":\"" << params.object_name << "\"";
    }
    oss << "}";
    
    oss << "}";
    return oss.str();
}

Action Action::fromJSON(const std::string& json) {
    // TODO: 实现完整的JSON解析
    // 这里需要使用JSON库(如nlohmann/json)
    Action action;
    action.type = ActionType::UNKNOWN;
    return action;
}

// ===== 工具函数 =====

std::vector<std::string> getAllAvailableActions() {
    std::vector<std::string> actions;
    for (const auto& pair : ACTION_TYPE_NAMES) {
        if (pair.first != ActionType::UNKNOWN) {
            actions.push_back(pair.second);
        }
    }
    return actions;
}

std::string getActionCategory(ActionType type) {
    if (type >= ActionType::MOVE_FORWARD && type <= ActionType::STOP) {
        return "运动";
    } else if (type >= ActionType::STAND && type <= ActionType::CROUCH) {
        return "姿态";
    } else if (type >= ActionType::ARM_HOME && type <= ActionType::ARM_WAVE) {
        return "机械臂";
    } else if (type >= ActionType::TAKE_PHOTO && type <= ActionType::LISTEN) {
        return "感知";
    } else if (type >= ActionType::SPEAK && type <= ActionType::ASK_HELP) {
        return "交互";
    } else if (type >= ActionType::APPROACH_OBJECT && type <= ActionType::DELIVER_TO_USER) {
        return "复合";
    } else if (type >= ActionType::TASK_COMPLETE && type <= ActionType::EMERGENCY_STOP) {
        return "控制";
    }
    return "未知";
}
