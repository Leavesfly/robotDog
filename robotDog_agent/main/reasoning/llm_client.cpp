/**
 * @file llm_client.cpp
 * @brief LLM客户端实现
 */

#include "llm_client.h"
#include <stdio.h>
#include <string.h>
#include <sstream>

// ESP32相关头文件(仅在ESP-IDF环境下编译)
#ifdef ESP_PLATFORM
#include "esp_http_client.h"
#include "esp_log.h"
#include "mbedtls/base64.h"
static const char* TAG = "LLMClient";
#endif

// ===== 构造和析构 =====

LLMClient::LLMClient() : is_initialized_(false) {
}

LLMClient::~LLMClient() {
}

// ===== 初始化 =====

bool LLMClient::init(const LLMConfig& config) {
    config_ = config;
    
    // 基本验证
    if (config_.api_key.empty()) {
        printf("[LLMClient] 错误: API密钥为空\n");
        return false;
    }
    
    if (config_.base_url.empty()) {
        printf("[LLMClient] 错误: 基础URL为空\n");
        return false;
    }
    
    is_initialized_ = true;
    printf("[LLMClient] 初始化成功: model=%s\n", config_.model.c_str());
    
    return true;
}

// ===== 核心功能 =====

LLMResponse LLMClient::chat(const std::string& prompt) {
    if (!is_initialized_) {
        LLMResponse response;
        response.error_message = "LLM客户端未初始化";
        return response;
    }
    
    std::string json_body = buildChatJSON(prompt);
    std::string endpoint = config_.base_url + "/v1/chat/completions";
    
    return sendRequest(endpoint, json_body);
}

LLMResponse LLMClient::visionChat(const std::vector<uint8_t>& image_data,
                                  const std::string& prompt) {
    if (!is_initialized_) {
        LLMResponse response;
        response.error_message = "LLM客户端未初始化";
        return response;
    }
    
    std::string json_body = buildVisionChatJSON(image_data, prompt);
    std::string endpoint = config_.base_url + "/v1/chat/completions";
    
    return sendRequest(endpoint, json_body);
}

LLMResponse LLMClient::chatWithSystem(const std::string& system_prompt,
                                      const std::string& user_prompt) {
    setSystemPrompt(system_prompt);
    return chat(user_prompt);
}

void LLMClient::setSystemPrompt(const std::string& prompt) {
    system_prompt_ = prompt;
}

void LLMClient::updateConfig(const LLMConfig& config) {
    config_ = config;
}

bool LLMClient::testConnection() {
    if (!is_initialized_) {
        return false;
    }
    
    LLMResponse response = chat("Hello");
    return response.success;
}

// ===== 内部实现 =====

LLMResponse LLMClient::sendRequest(const std::string& endpoint,
                                   const std::string& json_body) {
    LLMResponse response;
    
#ifdef DEBUG_MOCK_LLM
    // 模拟模式: 返回固定响应
    printf("[LLMClient] DEBUG模式: 返回模拟响应\n");
    response.success = true;
    response.content = "{\n"
                      "  \"observation_summary\": \"模拟观察总结\",\n"
                      "  \"reasoning\": \"这是模拟的推理过程\",\n"
                      "  \"action\": \"MOVE_FORWARD\",\n"
                      "  \"confidence\": 0.9\n"
                      "}";
    response.inference_time_ms = 100.0f;
    return response;
#endif
    
    // 构建HTTP headers
    std::string headers = 
        "Authorization: Bearer " + config_.api_key + "\r\n"
        "Content-Type: application/json\r\n";
    
    // 发送请求
    std::string response_body = httpPost(endpoint, headers, json_body, config_.timeout_ms);
    
    if (response_body.empty()) {
        response.error_message = "HTTP请求失败或超时";
        return response;
    }
    
    // 解析响应
    response = parseResponse(response_body);
    
    return response;
}

std::string LLMClient::buildChatJSON(const std::string& prompt) {
    std::ostringstream oss;
    
    oss << "{\n";
    oss << "  \"model\": \"" << config_.model << "\",\n";
    oss << "  \"messages\": [\n";
    
    // 系统提示词
    if (!system_prompt_.empty()) {
        oss << "    {\"role\": \"system\", \"content\": \"" << system_prompt_ << "\"},\n";
    }
    
    // 用户提示词
    oss << "    {\"role\": \"user\", \"content\": \"" << prompt << "\"}\n";
    
    oss << "  ],\n";
    oss << "  \"temperature\": " << config_.temperature << ",\n";
    oss << "  \"max_tokens\": " << config_.max_tokens << "\n";
    oss << "}";
    
    return oss.str();
}

std::string LLMClient::buildVisionChatJSON(const std::vector<uint8_t>& image_data,
                                          const std::string& prompt) {
    std::ostringstream oss;
    
    // Base64编码图像
    std::string base64_image = base64Encode(image_data);
    
    oss << "{\n";
    oss << "  \"model\": \"" << config_.model << "\",\n";
    oss << "  \"messages\": [\n";
    
    if (!system_prompt_.empty()) {
        oss << "    {\"role\": \"system\", \"content\": \"" << system_prompt_ << "\"},\n";
    }
    
    oss << "    {\n";
    oss << "      \"role\": \"user\",\n";
    oss << "      \"content\": [\n";
    oss << "        {\"type\": \"text\", \"text\": \"" << prompt << "\"},\n";
    oss << "        {\"type\": \"image_url\", \"image_url\": {\"url\": \"data:image/jpeg;base64," << base64_image << "\"}}\n";
    oss << "      ]\n";
    oss << "    }\n";
    oss << "  ],\n";
    oss << "  \"temperature\": " << config_.temperature << ",\n";
    oss << "  \"max_tokens\": " << config_.max_tokens << "\n";
    oss << "}";
    
    return oss.str();
}

std::string LLMClient::base64Encode(const std::vector<uint8_t>& data) {
#ifdef ESP_PLATFORM
    // ESP32环境: 使用mbedtls
    size_t olen = 0;
    mbedtls_base64_encode(NULL, 0, &olen, data.data(), data.size());
    
    std::vector<unsigned char> encoded(olen);
    mbedtls_base64_encode(encoded.data(), encoded.size(), &olen, 
                         data.data(), data.size());
    
    return std::string((char*)encoded.data(), olen);
#else
    // 非ESP32环境: 简单实现
    static const char* base64_chars = 
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";
    
    std::string encoded;
    int val = 0, valb = -6;
    
    for (unsigned char c : data) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            encoded.push_back(base64_chars[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    
    if (valb > -6) {
        encoded.push_back(base64_chars[((val << 8) >> (valb + 8)) & 0x3F]);
    }
    
    while (encoded.size() % 4) {
        encoded.push_back('=');
    }
    
    return encoded;
#endif
}

LLMResponse LLMClient::parseResponse(const std::string& response_body) {
    LLMResponse response;
    
    // 简单的JSON解析(查找content字段)
    size_t content_start = response_body.find("\"content\"");
    if (content_start == std::string::npos) {
        response.error_message = "响应中未找到content字段";
        return response;
    }
    
    size_t value_start = response_body.find(":", content_start);
    if (value_start == std::string::npos) {
        response.error_message = "响应格式错误";
        return response;
    }
    
    value_start = response_body.find("\"", value_start);
    if (value_start == std::string::npos) {
        response.error_message = "响应格式错误";
        return response;
    }
    value_start++; // 跳过引号
    
    size_t value_end = value_start;
    int escape_count = 0;
    while (value_end < response_body.length()) {
        if (response_body[value_end] == '\\') {
            escape_count++;
            value_end++;
            continue;
        }
        if (response_body[value_end] == '"' && escape_count % 2 == 0) {
            break;
        }
        escape_count = 0;
        value_end++;
    }
    
    if (value_end >= response_body.length()) {
        response.error_message = "响应格式错误";
        return response;
    }
    
    response.content = response_body.substr(value_start, value_end - value_start);
    response.success = true;
    response.status_code = 200;
    
    // 处理转义字符
    size_t pos = 0;
    while ((pos = response.content.find("\\n", pos)) != std::string::npos) {
        response.content.replace(pos, 2, "\n");
        pos++;
    }
    
    return response;
}

std::string LLMClient::httpPost(const std::string& url,
                               const std::string& headers,
                               const std::string& body,
                               int timeout_ms) {
#ifdef ESP_PLATFORM
    // ESP32环境: 使用esp_http_client
    std::string response_body;
    
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.method = HTTP_METHOD_POST;
    config.timeout_ms = timeout_ms;
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    
    // 设置headers
    esp_http_client_set_header(client, "Content-Type", "application/json");
    std::string auth_header = "Bearer " + config_.api_key;
    esp_http_client_set_header(client, "Authorization", auth_header.c_str());
    
    // 设置body
    esp_http_client_set_post_field(client, body.c_str(), body.length());
    
    // 执行请求
    esp_err_t err = esp_http_client_perform(client);
    
    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        int content_length = esp_http_client_get_content_length(client);
        
        ESP_LOGI(TAG, "HTTP POST Status = %d, content_length = %d", 
                status_code, content_length);
        
        if (status_code == 200 && content_length > 0) {
            char* buffer = (char*)malloc(content_length + 1);
            int read_len = esp_http_client_read(client, buffer, content_length);
            buffer[read_len] = '\0';
            response_body = std::string(buffer, read_len);
            free(buffer);
        }
    } else {
        ESP_LOGE(TAG, "HTTP POST request failed: %s", esp_err_to_name(err));
    }
    
    esp_http_client_cleanup(client);
    
    return response_body;
#else
    // 非ESP32环境: 返回空(需要其他HTTP库支持)
    printf("[LLMClient] 警告: 非ESP32环境,HTTP请求未实现\n");
    printf("[LLMClient] URL: %s\n", url.c_str());
    printf("[LLMClient] Body length: %zu\n", body.length());
    return "";
#endif
}
