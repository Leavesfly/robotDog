/**
 * @file llm_client.h
 * @brief LLM客户端 - 与大模型API交互
 */

#ifndef LLM_CLIENT_H
#define LLM_CLIENT_H

#include <string>
#include <vector>
#include <cstdint>

/**
 * @brief LLM配置
 */
struct LLMConfig {
    std::string api_key;        // API密钥
    std::string base_url;       // 基础URL
    std::string model;          // 模型名称
    float temperature;          // 温度参数 [0.0, 1.0]
    int max_tokens;             // 最大token数
    int timeout_ms;             // 超时时间(毫秒)
    int max_retries;            // 最大重试次数
    
    LLMConfig() : 
        temperature(0.7f),
        max_tokens(500),
        timeout_ms(10000),
        max_retries(3) {}
};

/**
 * @brief LLM响应结果
 */
struct LLMResponse {
    bool success;               // 是否成功
    std::string content;        // 响应内容
    std::string error_message;  // 错误信息
    int status_code;            // HTTP状态码
    float inference_time_ms;    // 推理耗时
    int token_count;            // 消耗token数
    
    LLMResponse() : 
        success(false),
        status_code(0),
        inference_time_ms(0.0f),
        token_count(0) {}
};

/**
 * @brief LLM客户端
 * 支持通义千问和OpenAI API
 */
class LLMClient {
public:
    LLMClient();
    ~LLMClient();
    
    /**
     * @brief 初始化LLM客户端
     * @param config LLM配置
     * @return true 成功, false 失败
     */
    bool init(const LLMConfig& config);
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 文本对话(纯文本)
     * @param prompt 提示词
     * @return LLM响应
     */
    LLMResponse chat(const std::string& prompt);
    
    /**
     * @brief 视觉对话(图像+文本)
     * @param image_data 图像数据(JPEG/PNG)
     * @param prompt 提示词
     * @return LLM响应
     */
    LLMResponse visionChat(const std::vector<uint8_t>& image_data,
                          const std::string& prompt);
    
    /**
     * @brief 带系统提示词的对话
     * @param system_prompt 系统提示词
     * @param user_prompt 用户提示词
     * @return LLM响应
     */
    LLMResponse chatWithSystem(const std::string& system_prompt,
                              const std::string& user_prompt);
    
    /**
     * @brief 设置系统提示词
     */
    void setSystemPrompt(const std::string& prompt);
    
    /**
     * @brief 获取配置
     */
    LLMConfig getConfig() const { return config_; }
    
    /**
     * @brief 更新配置
     */
    void updateConfig(const LLMConfig& config);
    
    /**
     * @brief 测试连接
     * @return true 连接正常, false 连接失败
     */
    bool testConnection();
    
private:
    bool is_initialized_;
    LLMConfig config_;
    std::string system_prompt_;
    
    // 内部实现
    LLMResponse sendRequest(const std::string& endpoint,
                           const std::string& json_body);
    
    std::string buildChatJSON(const std::string& prompt);
    std::string buildVisionChatJSON(const std::vector<uint8_t>& image_data,
                                   const std::string& prompt);
    
    std::string base64Encode(const std::vector<uint8_t>& data);
    LLMResponse parseResponse(const std::string& response_body);
    
    // HTTP工具函数
    std::string httpPost(const std::string& url,
                        const std::string& headers,
                        const std::string& body,
                        int timeout_ms);
};

#endif // LLM_CLIENT_H
