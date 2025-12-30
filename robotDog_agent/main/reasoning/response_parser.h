/**
 * @file response_parser.h
 * @brief 响应解析器 - 解析LLM响应为结构化数据
 */

#ifndef RESPONSE_PARSER_H
#define RESPONSE_PARSER_H

#include <string>
#include "../models/thought.h"
#include "../models/action.h"

/**
 * @brief 解析结果
 */
struct ParseResult {
    bool success;               // 是否解析成功
    std::string error_message;  // 错误信息
    Thought thought;            // 解析出的思考
    
    ParseResult() : success(false) {}
};

/**
 * @brief 响应解析器
 */
class ResponseParser {
public:
    ResponseParser();
    ~ResponseParser();
    
    /**
     * @brief 解析LLM响应
     * @param response LLM返回的文本
     * @return 解析结果
     */
    ParseResult parse(const std::string& response);
    
    /**
     * @brief 从思考中提取动作
     * @param thought 思考对象
     * @return 动作对象
     */
    Action extractAction(const Thought& thought);
    
    /**
     * @brief 验证解析结果的有效性
     * @param thought 思考对象
     * @return true 有效, false 无效
     */
    bool validate(const Thought& thought);
    
private:
    /**
     * @brief 尝试解析JSON格式
     */
    ParseResult parseJSON(const std::string& response);
    
    /**
     * @brief 尝试解析纯文本格式
     */
    ParseResult parseText(const std::string& response);
    
    /**
     * @brief 提取JSON字段
     */
    std::string extractJSONField(const std::string& json, 
                                 const std::string& field);
    
    /**
     * @brief 提取浮点数字段
     */
    float extractFloatField(const std::string& json,
                           const std::string& field,
                           float default_value = 0.0f);
    
    /**
     * @brief 提取布尔字段
     */
    bool extractBoolField(const std::string& json,
                         const std::string& field,
                         bool default_value = false);
    
    /**
     * @brief 清理JSON字符串
     */
    std::string cleanJSONString(const std::string& str);
    
    /**
     * @brief 从文本中提取动作名称
     */
    std::string extractActionName(const std::string& text);
    
    /**
     * @brief 解析动作参数
     */
    ActionParameters parseActionParameters(const std::string& json);
};

#endif // RESPONSE_PARSER_H
