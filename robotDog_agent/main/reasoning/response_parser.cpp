/**
 * @file response_parser.cpp
 * @brief 响应解析器实现
 */

#include "response_parser.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

// ===== 构造和析构 =====

ResponseParser::ResponseParser() {
}

ResponseParser::~ResponseParser() {
}

// ===== 核心功能 =====

ParseResult ResponseParser::parse(const std::string& response) {
    printf("[Parser] 开始解析响应...\n");
    
    // 先尝试JSON解析
    ParseResult result = parseJSON(response);
    
    if (!result.success) {
        printf("[Parser] JSON解析失败,尝试文本解析\n");
        result = parseText(response);
    }
    
    if (result.success) {
        // 提取动作
        result.thought.parsed_action = extractAction(result.thought);
        
        // 验证
        if (!validate(result.thought)) {
            printf("[Parser] 验证失败\n");
            result.success = false;
            result.error_message = "解析结果验证失败";
        }
    }
    
    return result;
}

Action ResponseParser::extractAction(const Thought& thought) {
    Action action;
    
    // 从动作名称解析类型
    action.type = stringToActionType(thought.planned_action_name);
    action.description = thought.next_goal;
    
    // TODO: 从thought中提取完整参数
    // 这里简化处理,使用默认参数
    action.params.speed = 0.5f;
    action.params.duration_ms = 2000;
    action.params.distance = 1.0f;
    action.params.angle = 90.0f;
    
    return action;
}

bool ResponseParser::validate(const Thought& thought) {
    // 1. 检查必填字段
    if (thought.reasoning.empty()) {
        printf("[Parser] 警告: reasoning为空\n");
        return false;
    }
    
    if (thought.planned_action_name.empty()) {
        printf("[Parser] 错误: action为空\n");
        return false;
    }
    
    // 2. 检查动作是否有效
    if (thought.parsed_action.type == ActionType::UNKNOWN) {
        printf("[Parser] 错误: 无效的动作类型 '%s'\n", 
               thought.planned_action_name.c_str());
        return false;
    }
    
    // 3. 检查置信度范围
    if (thought.confidence < 0.0f || thought.confidence > 1.0f) {
        printf("[Parser] 警告: confidence超出范围 %.2f\n", thought.confidence);
        // 不算致命错误,继续
    }
    
    return true;
}

// ===== 内部实现 =====

ParseResult ResponseParser::parseJSON(const std::string& response) {
    ParseResult result;
    
    // 查找JSON起始位置
    size_t json_start = response.find('{');
    size_t json_end = response.rfind('}');
    
    if (json_start == std::string::npos || json_end == std::string::npos) {
        result.error_message = "未找到JSON格式";
        return result;
    }
    
    std::string json = response.substr(json_start, json_end - json_start + 1);
    json = cleanJSONString(json);
    
    // 提取各个字段
    result.thought.observation_summary = extractJSONField(json, "observation_summary");
    result.thought.current_situation = extractJSONField(json, "current_situation");
    result.thought.reasoning = extractJSONField(json, "reasoning");
    result.thought.next_goal = extractJSONField(json, "next_goal");
    result.thought.planned_action_name = extractJSONField(json, "action");
    
    result.thought.confidence = extractFloatField(json, "confidence", 0.8f);
    result.thought.task_completed = extractBoolField(json, "task_completed", false);
    result.thought.task_failed = extractBoolField(json, "task_failed", false);
    
    // 如果没有提取到关键字段,解析失败
    if (result.thought.reasoning.empty() || result.thought.planned_action_name.empty()) {
        result.error_message = "JSON字段不完整";
        return result;
    }
    
    result.success = true;
    printf("[Parser] JSON解析成功: action=%s\n", 
           result.thought.planned_action_name.c_str());
    
    return result;
}

ParseResult ResponseParser::parseText(const std::string& response) {
    ParseResult result;
    
    // 简单的文本解析
    // 尝试从文本中提取关键信息
    
    result.thought.reasoning = response; // 将整个响应作为推理过程
    
    // 尝试提取动作名称
    result.thought.planned_action_name = extractActionName(response);
    
    if (result.thought.planned_action_name.empty()) {
        result.error_message = "无法从文本中提取动作";
        return result;
    }
    
    result.thought.confidence = 0.5f; // 文本解析置信度较低
    result.thought.current_situation = "基于文本解析";
    result.thought.next_goal = "执行推断的动作";
    
    result.success = true;
    printf("[Parser] 文本解析成功: action=%s\n", 
           result.thought.planned_action_name.c_str());
    
    return result;
}

std::string ResponseParser::extractJSONField(const std::string& json, 
                                            const std::string& field) {
    // 简单的字段提取(不依赖JSON库)
    std::string search_key = "\"" + field + "\"";
    size_t key_pos = json.find(search_key);
    
    if (key_pos == std::string::npos) {
        return "";
    }
    
    // 找到冒号
    size_t colon_pos = json.find(':', key_pos);
    if (colon_pos == std::string::npos) {
        return "";
    }
    
    // 跳过空白
    size_t value_start = colon_pos + 1;
    while (value_start < json.length() && isspace(json[value_start])) {
        value_start++;
    }
    
    if (value_start >= json.length()) {
        return "";
    }
    
    // 提取值
    std::string value;
    
    if (json[value_start] == '"') {
        // 字符串值
        value_start++; // 跳过引号
        size_t value_end = json.find('"', value_start);
        if (value_end != std::string::npos) {
            value = json.substr(value_start, value_end - value_start);
        }
    } else {
        // 数字或布尔值
        size_t value_end = value_start;
        while (value_end < json.length() && 
               json[value_end] != ',' && 
               json[value_end] != '}' &&
               json[value_end] != '\n') {
            value_end++;
        }
        value = json.substr(value_start, value_end - value_start);
        
        // 去除尾部空白
        while (!value.empty() && isspace(value.back())) {
            value.pop_back();
        }
    }
    
    return value;
}

float ResponseParser::extractFloatField(const std::string& json,
                                       const std::string& field,
                                       float default_value) {
    std::string value_str = extractJSONField(json, field);
    if (value_str.empty()) {
        return default_value;
    }
    
    float value = default_value;
    sscanf(value_str.c_str(), "%f", &value);
    return value;
}

bool ResponseParser::extractBoolField(const std::string& json,
                                      const std::string& field,
                                      bool default_value) {
    std::string value_str = extractJSONField(json, field);
    if (value_str.empty()) {
        return default_value;
    }
    
    // 转为小写
    for (char& c : value_str) {
        c = tolower(c);
    }
    
    if (value_str == "true" || value_str == "1") {
        return true;
    } else if (value_str == "false" || value_str == "0") {
        return false;
    }
    
    return default_value;
}

std::string ResponseParser::cleanJSONString(const std::string& str) {
    // 移除markdown代码块标记
    std::string cleaned = str;
    
    size_t code_start = cleaned.find("```json");
    if (code_start != std::string::npos) {
        cleaned = cleaned.substr(code_start + 7);
    }
    
    size_t code_end = cleaned.find("```");
    if (code_end != std::string::npos) {
        cleaned = cleaned.substr(0, code_end);
    }
    
    return cleaned;
}

std::string ResponseParser::extractActionName(const std::string& text) {
    // 尝试匹配已知的动作名称
    std::vector<std::string> known_actions = getAllAvailableActions();
    
    for (const std::string& action : known_actions) {
        if (text.find(action) != std::string::npos) {
            return action;
        }
    }
    
    // 尝试常见的中文关键词映射
    if (text.find("前进") != std::string::npos || text.find("向前") != std::string::npos) {
        return "MOVE_FORWARD";
    } else if (text.find("后退") != std::string::npos || text.find("向后") != std::string::npos) {
        return "MOVE_BACKWARD";
    } else if (text.find("左转") != std::string::npos) {
        return "TURN_LEFT";
    } else if (text.find("右转") != std::string::npos) {
        return "TURN_RIGHT";
    } else if (text.find("停止") != std::string::npos || text.find("停下") != std::string::npos) {
        return "STOP";
    } else if (text.find("站立") != std::string::npos) {
        return "STAND";
    } else if (text.find("坐下") != std::string::npos) {
        return "SIT";
    } else if (text.find("抓取") != std::string::npos) {
        return "ARM_GRASP";
    } else if (text.find("拍照") != std::string::npos) {
        return "TAKE_PHOTO";
    } else if (text.find("环顾") != std::string::npos) {
        return "LOOK_AROUND";
    } else if (text.find("完成") != std::string::npos) {
        return "TASK_COMPLETE";
    }
    
    return ""; // 未找到
}

ActionParameters ResponseParser::parseActionParameters(const std::string& json) {
    ActionParameters params;
    
    // TODO: 完整实现参数解析
    params.distance = extractFloatField(json, "distance", 0.0f);
    params.speed = extractFloatField(json, "speed", 0.5f);
    params.angle = extractFloatField(json, "angle", 0.0f);
    params.duration_ms = (int)(extractFloatField(json, "duration", 0.0f) * 1000);
    
    return params;
}
