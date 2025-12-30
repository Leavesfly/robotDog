/**
 * @file http_client.cpp
 * @brief HTTP客户端实现
 */

#include "http_client.h"
#include <stdio.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_http_client.h"
#include "esp_log.h"

static const char* TAG = "HTTP";

// HTTP事件处理
static esp_err_t http_event_handler(esp_http_client_event_t *evt) {
    switch(evt->event_id) {
        case HTTP_EVENT_ON_DATA:
            if (!esp_http_client_is_chunked_response(evt->client)) {
                // 非分块响应,直接追加数据
                std::string* response = (std::string*)evt->user_data;
                response->append((char*)evt->data, evt->data_len);
            }
            break;
        default:
            break;
    }
    return ESP_OK;
}
#endif

// ===== 构造和析构 =====

HTTPClient::HTTPClient() :
    timeout_ms_(5000),
    user_agent_("RobotDog-Agent/1.0")
{
}

HTTPClient::~HTTPClient() {
}

// ===== GET请求 =====

HTTPResponse HTTPClient::get(const std::string& url) {
    std::map<std::string, std::string> empty_headers;
    return get(url, empty_headers);
}

HTTPResponse HTTPClient::get(const std::string& url,
                             const std::map<std::string, std::string>& headers) {
    return request("GET", url, "", headers);
}

// ===== POST请求 =====

HTTPResponse HTTPClient::post(const std::string& url, const std::string& body) {
    std::map<std::string, std::string> headers;
    headers["Content-Type"] = "application/json";
    return post(url, body, headers);
}

HTTPResponse HTTPClient::post(const std::string& url,
                              const std::string& body,
                              const std::map<std::string, std::string>& headers) {
    return request("POST", url, body, headers);
}

// ===== 核心请求方法 =====

HTTPResponse HTTPClient::request(const std::string& method,
                                 const std::string& url,
                                 const std::string& body,
                                 const std::map<std::string, std::string>& headers) {
    HTTPResponse response;
    
    printf("[HTTP] %s %s\n", method.c_str(), url.c_str());
    
#ifdef ESP_PLATFORM
    esp_http_client_config_t config;
    memset(&config, 0, sizeof(config));
    config.url = url.c_str();
    config.event_handler = http_event_handler;
    config.user_data = &response.body;
    config.timeout_ms = timeout_ms_;
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "初始化HTTP客户端失败");
        return response;
    }
    
    // 设置方法
    if (method == "POST") {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
    } else if (method == "GET") {
        esp_http_client_set_method(client, HTTP_METHOD_GET);
    }
    
    // 设置User-Agent
    if (!user_agent_.empty()) {
        esp_http_client_set_header(client, "User-Agent", user_agent_.c_str());
    }
    
    // 设置自定义headers
    for (const auto& header : headers) {
        esp_http_client_set_header(client, header.first.c_str(), header.second.c_str());
    }
    
    // 设置POST数据
    if (!body.empty()) {
        esp_http_client_set_post_field(client, body.c_str(), body.length());
    }
    
    // 执行请求
    esp_err_t err = esp_http_client_perform(client);
    
    if (err == ESP_OK) {
        response.status_code = esp_http_client_get_status_code(client);
        int content_length = esp_http_client_get_content_length(client);
        
        ESP_LOGI(TAG, "状态码: %d, 长度: %d", response.status_code, content_length);
    } else {
        ESP_LOGE(TAG, "请求失败: %s", esp_err_to_name(err));
        response.status_code = 0;
    }
    
    esp_http_client_cleanup(client);
#else
    // 模拟模式
    printf("[HTTP] 模拟模式: %s成功\n", method.c_str());
    response.status_code = 200;
    response.body = "{\"status\":\"ok\",\"message\":\"simulated response\"}";
#endif
    
    return response;
}
