/**
 * @file web_server.cpp
 * @brief Web 服务器实现
 */

#include "web_server.h"
#include <cstring>
#include <cstdio>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_http_server.h"
static const char* TAG = "WebServer";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][WebServer] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][WebServer] " fmt "\n", ##__VA_ARGS__)
#endif

WebServer::WebServer() :
    is_running_(false),
    http_server_handle_(nullptr),
    ws_handler_(nullptr),
    ws_user_data_(nullptr)
{
}

WebServer::~WebServer() {
    stop();
}

bool WebServer::init(const WebServerConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing Web Server");
    LOG_INFO("  Port: %d", config_.port);
    LOG_INFO("  Max connections: %d", config_.max_connections);
    
    return true;
}

bool WebServer::start() {
    if (is_running_) {
        LOG_ERROR("Server already running");
        return false;
    }
    
#ifdef ESP_PLATFORM
    httpd_config_t server_config = HTTPD_DEFAULT_CONFIG();
    server_config.server_port = config_.port;
    server_config.max_open_sockets = config_.max_connections;
    server_config.lru_purge_enable = true;
    
    httpd_handle_t server = NULL;
    if (httpd_start(&server, &server_config) != ESP_OK) {
        LOG_ERROR("Failed to start HTTP server");
        return false;
    }
    
    http_server_handle_ = (void*)server;
    is_running_ = true;
    
    // 注册默认路由
    registerDefaultHandlers();
    
    LOG_INFO("Web Server started on port %d", config_.port);
    return true;
#else
    LOG_INFO("Web Server start (stub)");
    is_running_ = true;
    return true;
#endif
}

void WebServer::stop() {
    if (!is_running_) {
        return;
    }
    
#ifdef ESP_PLATFORM
    if (http_server_handle_) {
        httpd_stop((httpd_handle_t)http_server_handle_);
        http_server_handle_ = nullptr;
    }
#endif
    
    is_running_ = false;
    LOG_INFO("Web Server stopped");
}

bool WebServer::registerHandler(HttpMethod method, const std::string& uri,
                                HttpHandler handler, void* user_data) {
#ifdef ESP_PLATFORM
    if (!http_server_handle_) {
        return false;
    }
    
    httpd_uri_t uri_handler = {};
    uri_handler.uri = uri.c_str();
    uri_handler.user_ctx = this;
    uri_handler.handler = httpHandlerAdapter;
    
    // 映射方法
    switch (method) {
        case HTTP_GET:
            uri_handler.method = HTTP_GET;
            break;
        case HTTP_POST:
            uri_handler.method = HTTP_POST;
            break;
        case HTTP_PUT:
            uri_handler.method = HTTP_PUT;
            break;
        case HTTP_DELETE:
            uri_handler.method = HTTP_DELETE;
            break;
    }
    
    // 保存处理器
    HandlerEntry entry;
    entry.handler = handler;
    entry.user_data = user_data;
    handlers_[uri] = entry;
    
    if (httpd_register_uri_handler((httpd_handle_t)http_server_handle_, &uri_handler) != ESP_OK) {
        LOG_ERROR("Failed to register handler: %s", uri.c_str());
        return false;
    }
    
    LOG_INFO("Registered handler: %s %s", 
             method == HTTP_GET ? "GET" : 
             method == HTTP_POST ? "POST" : 
             method == HTTP_PUT ? "PUT" : "DELETE",
             uri.c_str());
    return true;
#else
    HandlerEntry entry;
    entry.handler = handler;
    entry.user_data = user_data;
    handlers_[uri] = entry;
    return true;
#endif
}

void WebServer::setWsMessageHandler(WsMessageHandler handler, void* user_data) {
    ws_handler_ = handler;
    ws_user_data_ = user_data;
}

bool WebServer::broadcastWs(const char* message, size_t length) {
#ifdef ESP_PLATFORM
    if (!http_server_handle_) {
        return false;
    }
    
    httpd_ws_frame_t ws_pkt;
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;
    ws_pkt.payload = (uint8_t*)message;
    ws_pkt.len = length;
    
    // 广播给所有客户端
    for (size_t i = 0; i < ws_clients_.size(); i++) {
        httpd_ws_send_frame_async((httpd_handle_t)http_server_handle_,
                                 ws_clients_[i], &ws_pkt);
    }
    
    return true;
#else
    return true;
#endif
}

bool WebServer::sendWs(int client_id, const char* message, size_t length) {
#ifdef ESP_PLATFORM
    if (!http_server_handle_) {
        return false;
    }
    
    httpd_ws_frame_t ws_pkt;
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;
    ws_pkt.payload = (uint8_t*)message;
    ws_pkt.len = length;
    
    return httpd_ws_send_frame_async((httpd_handle_t)http_server_handle_,
                                    client_id, &ws_pkt) == ESP_OK;
#else
    return true;
#endif
}

std::map<std::string, std::string> WebServer::parseQuery(const std::string& query) {
    std::map<std::string, std::string> params;
    
    size_t start = 0;
    while (start < query.length()) {
        size_t eq_pos = query.find('=', start);
        size_t amp_pos = query.find('&', start);
        
        if (eq_pos == std::string::npos) {
            break;
        }
        
        std::string key = query.substr(start, eq_pos - start);
        std::string value;
        
        if (amp_pos == std::string::npos) {
            value = query.substr(eq_pos + 1);
            start = query.length();
        } else {
            value = query.substr(eq_pos + 1, amp_pos - eq_pos - 1);
            start = amp_pos + 1;
        }
        
        params[key] = value;
    }
    
    return params;
}

bool WebServer::parseJson(const std::string& json, std::map<std::string, std::string>& data) {
    // 简化的 JSON 解析 (仅支持简单的 key-value)
    // 实际应用应使用完整的 JSON 库
    
    size_t pos = 0;
    while (pos < json.length()) {
        // 查找 key
        size_t key_start = json.find('"', pos);
        if (key_start == std::string::npos) break;
        
        size_t key_end = json.find('"', key_start + 1);
        if (key_end == std::string::npos) break;
        
        std::string key = json.substr(key_start + 1, key_end - key_start - 1);
        
        // 查找 value
        size_t value_start = json.find('"', key_end + 1);
        if (value_start == std::string::npos) break;
        
        size_t value_end = json.find('"', value_start + 1);
        if (value_end == std::string::npos) break;
        
        std::string value = json.substr(value_start + 1, value_end - value_start - 1);
        
        data[key] = value;
        pos = value_end + 1;
    }
    
    return !data.empty();
}

std::string WebServer::jsonResponse(const std::map<std::string, std::string>& data) {
    std::string json = "{";
    
    bool first = true;
    for (std::map<std::string, std::string>::const_iterator it = data.begin();
         it != data.end(); ++it) {
        if (!first) {
            json += ",";
        }
        json += "\"" + it->first + "\":\"" + it->second + "\"";
        first = false;
    }
    
    json += "}";
    return json;
}

void WebServer::errorResponse(HttpResponse& response, int code, const std::string& message) {
    response.status_code = code;
    response.content_type = "application/json";
    
    std::map<std::string, std::string> error_data;
    error_data["error"] = message;
    response.body = jsonResponse(error_data);
}

#ifdef ESP_PLATFORM
int WebServer::httpHandlerAdapter(void* req) {
    httpd_req_t* http_req = (httpd_req_t*)req;
    WebServer* server = (WebServer*)http_req->user_ctx;
    
    // 查找处理器
    std::string uri = http_req->uri;
    if (server->handlers_.find(uri) == server->handlers_.end()) {
        httpd_resp_send_404(http_req);
        return ESP_OK;
    }
    
    HandlerEntry& entry = server->handlers_[uri];
    
    // 构建请求
    HttpRequest request;
    request.uri = uri;
    
    // 读取请求体
    if (http_req->content_len > 0) {
        char* buf = new char[http_req->content_len + 1];
        int ret = httpd_req_recv(http_req, buf, http_req->content_len);
        if (ret > 0) {
            buf[ret] = '\0';
            request.body = buf;
        }
        delete[] buf;
    }
    
    // 调用处理器
    HttpResponse response;
    if (entry.handler) {
        entry.handler(entry.user_data, request, response);
    }
    
    // 发送响应
    httpd_resp_set_type(http_req, response.content_type.c_str());
    httpd_resp_set_status(http_req, 
        response.status_code == 200 ? "200 OK" :
        response.status_code == 404 ? "404 Not Found" :
        response.status_code == 500 ? "500 Internal Server Error" : "200 OK");
    
    httpd_resp_send(http_req, response.body.c_str(), response.body.length());
    
    return ESP_OK;
}

int WebServer::wsHandlerAdapter(void* req) {
    httpd_req_t* http_req = (httpd_req_t*)req;
    WebServer* server = (WebServer*)http_req->user_ctx;
    
    if (http_req->method == HTTP_GET) {
        // WebSocket 握手
        return ESP_OK;
    }
    
    // 接收 WebSocket 帧
    httpd_ws_frame_t ws_pkt;
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    
    esp_err_t ret = httpd_ws_recv_frame(http_req, &ws_pkt, 0);
    if (ret != ESP_OK) {
        return ret;
    }
    
    if (ws_pkt.len > 0) {
        uint8_t* buf = new uint8_t[ws_pkt.len];
        ws_pkt.payload = buf;
        ret = httpd_ws_recv_frame(http_req, &ws_pkt, ws_pkt.len);
        
        if (ret == ESP_OK && server->ws_handler_) {
            server->ws_handler_(server->ws_user_data_, 
                              httpd_req_to_sockfd(http_req),
                              (const char*)buf, ws_pkt.len);
        }
        
        delete[] buf;
    }
    
    return ESP_OK;
}

void WebServer::registerDefaultHandlers() {
    // 注册默认 API
    // 这里可以注册一些默认的端点，如状态查询等
}
#else
int WebServer::httpHandlerAdapter(void* req) {
    return 0;
}

int WebServer::wsHandlerAdapter(void* req) {
    return 0;
}

void WebServer::registerDefaultHandlers() {
}
#endif
