/**
 * @file mcp_client.cpp
 * @brief MCP 客户端实现
 */

#include "mcp_client.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_random.h"
static const char* TAG = "MCP";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][MCP] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][MCP] " fmt "\n", ##__VA_ARGS__)
#endif

// 前向声明
void mcpHandleError(void* user_data, const char* error);

// JSON 解析辅助函数 (简化版)
std::string MCPClient::extractJsonString(const std::string& json, const char* key) {
    size_t pos = json.find(std::string("\"") + key + "\":");
    if (pos == std::string::npos) return "";
    
    pos = json.find("\"", pos + strlen(key) + 3);
    if (pos == std::string::npos) return "";
    
    size_t end = json.find("\"", pos + 1);
    if (end == std::string::npos) return "";
    
    return json.substr(pos + 1, end - pos - 1);
}

MCPClient::MCPClient() :
    state_(MCPState::DISCONNECTED),
    on_tool_call_complete_(nullptr),
    tool_call_user_data_(nullptr)
{
    memset(&stats_, 0, sizeof(stats_));
}

MCPClient::~MCPClient() {
    disconnect();
}

bool MCPClient::init(const MCPConfig& config) {
    config_ = config;
    
    LOG_INFO("Initializing MCP Client");
    LOG_INFO("  Client: %s v%s", config_.client_name.c_str(), 
             config_.client_version.c_str());
    LOG_INFO("  Server: %s", config_.server_url.c_str());
    
    // 设置 WebSocket 回调
    ws_client_.setMessageCallback(handleMessage, this);
    ws_client_.setErrorCallback(mcpHandleError, this);
    
    LOG_INFO("MCP Client initialized");
    return true;
}

bool MCPClient::connect() {
    if (state_ != MCPState::DISCONNECTED) {
        LOG_ERROR("Already connected or connecting");
        return false;
    }
    
    LOG_INFO("Connecting to MCP server...");
    state_ = MCPState::CONNECTING;
    
    // 连接 WebSocket
    WebSocketConfig ws_config;
    ws_config.auto_reconnect = true;
    ws_config.max_reconnect_attempts = 5;
    
    if (!ws_client_.connect(config_.server_url, ws_config)) {
        LOG_ERROR("Failed to connect to MCP server");
        state_ = MCPState::ERROR;
        return false;
    }
    
    // 等待连接建立
    int retry = 0;
    while (!ws_client_.isConnected() && retry++ < 50) {
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(100));
#endif
    }
    
    if (!ws_client_.isConnected()) {
        LOG_ERROR("Connection timeout");
        state_ = MCPState::ERROR;
        return false;
    }
    
    state_ = MCPState::CONNECTED;
    
    // 发送握手消息
    if (!sendHandshake()) {
        LOG_ERROR("Handshake failed");
        state_ = MCPState::ERROR;
        return false;
    }
    
    state_ = MCPState::READY;
    LOG_INFO("MCP Client connected and ready");
    return true;
}

void MCPClient::disconnect() {
    if (state_ == MCPState::DISCONNECTED) {
        return;
    }
    
    LOG_INFO("Disconnecting from MCP server...");
    
    ws_client_.disconnect();
    
    state_ = MCPState::DISCONNECTED;
    cloud_tools_.clear();
    pending_calls_.clear();
    
    LOG_INFO("MCP Client disconnected");
}

bool MCPClient::registerTool(const std::string& name,
                             const std::string& description,
                             const std::string& parameters_schema,
                             MCPTool::ToolCallback callback,
                             void* user_data) {
    if (device_tools_.find(name) != device_tools_.end()) {
        LOG_ERROR("Tool '%s' already registered", name.c_str());
        return false;
    }
    
    MCPTool tool;
    tool.name = name;
    tool.description = description;
    tool.parameters_schema = parameters_schema;
    tool.callback = callback;
    tool.user_data = user_data;
    
    device_tools_[name] = tool;
    stats_.tools_registered++;
    
    LOG_INFO("Tool registered: %s", name.c_str());
    
    // 如果已连接，通知服务器
    if (isConnected()) {
        char notify[512];
        snprintf(notify, sizeof(notify),
                 "{\"type\":\"tool_register\","
                 "\"name\":\"%s\","
                 "\"description\":\"%s\"}",
                 name.c_str(), description.c_str());
        ws_client_.sendText(notify);
    }
    
    return true;
}

bool MCPClient::unregisterTool(const std::string& name) {
    if (device_tools_.find(name) == device_tools_.end()) {
        LOG_ERROR("Tool '%s' not found", name.c_str());
        return false;
    }
    
    device_tools_.erase(name);
    stats_.tools_registered--;
    
    LOG_INFO("Tool unregistered: %s", name.c_str());
    
    // 通知服务器
    if (isConnected()) {
        char notify[256];
        snprintf(notify, sizeof(notify),
                 "{\"type\":\"tool_unregister\",\"name\":\"%s\"}",
                 name.c_str());
        ws_client_.sendText(notify);
    }
    
    return true;
}

bool MCPClient::callCloudTool(const std::string& name,
                              const std::string& params,
                              std::string& result) {
    if (!isConnected()) {
        LOG_ERROR("Not connected to MCP server");
        return false;
    }
    
    // 生成请求 ID
    std::string request_id = generateRequestId();
    
    // 构建请求 JSON
    char request[1024];
    snprintf(request, sizeof(request),
             "{"
             "\"jsonrpc\":\"2.0\","
             "\"method\":\"tools/call\","
             "\"params\":{"
             "\"name\":\"%s\","
             "\"arguments\":%s"
             "},"
             "\"id\":\"%s\""
             "}",
             name.c_str(),
             params.c_str(),
             request_id.c_str());
    
    // 注册待处理请求
    pending_calls_[request_id] = &result;
    
    // 发送请求
    if (!ws_client_.sendText(request)) {
        LOG_ERROR("Failed to send tool call request");
        pending_calls_.erase(request_id);
        return false;
    }
    
    LOG_INFO("Calling cloud tool: %s", name.c_str());
    stats_.tools_called++;
    
    // 等待响应 (简化处理 - 实际应该使用异步机制)
    int timeout = config_.timeout_ms / 100;
    while (pending_calls_.find(request_id) != pending_calls_.end() && timeout-- > 0) {
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(100));
#endif
    }
    
    if (pending_calls_.find(request_id) != pending_calls_.end()) {
        // 超时
        LOG_ERROR("Tool call timeout");
        pending_calls_.erase(request_id);
        stats_.calls_failed++;
        return false;
    }
    
    stats_.calls_success++;
    return true;
}

std::vector<std::string> MCPClient::getDeviceTools() const {
    std::vector<std::string> tools;
    for (std::map<std::string, MCPTool>::const_iterator it = device_tools_.begin();
         it != device_tools_.end(); ++it) {
        tools.push_back(it->first);
    }
    return tools;
}

std::vector<std::string> MCPClient::getCloudTools() const {
    return cloud_tools_;
}

bool MCPClient::sendHandshake() {
    // 构建设备工具列表
    std::string tools_json = "[";
    bool first = true;
    for (std::map<std::string, MCPTool>::const_iterator it = device_tools_.begin();
         it != device_tools_.end(); ++it) {
        if (!first) tools_json += ",";
        tools_json += "{\"name\":\"" + it->second.name + "\",";
        tools_json += "\"description\":\"" + it->second.description + "\"}";
        first = false;
    }
    tools_json += "]";
    
    // 构建握手消息
    char handshake[2048];
    snprintf(handshake, sizeof(handshake),
             "{"
             "\"type\":\"handshake\","
             "\"client\":{"
             "\"name\":\"%s\","
             "\"version\":\"%s\""
             "},"
             "\"tools\":%s"
             "}",
             config_.client_name.c_str(),
             config_.client_version.c_str(),
             tools_json.c_str());
    
    return ws_client_.sendText(handshake);
}

std::string MCPClient::generateRequestId() {
    char id[32];
#ifdef ESP_PLATFORM
    uint32_t random = esp_random();
    snprintf(id, sizeof(id), "req_%lu", (unsigned long)random);
#else
    static int counter = 0;
    snprintf(id, sizeof(id), "req_%d", ++counter);
#endif
    return std::string(id);
}

void MCPClient::handleMessage(void* user_data, const char* message, size_t length) {
    MCPClient* self = (MCPClient*)user_data;
    
    std::string msg(message, length);
    
    // 判断消息类型
    std::string type = extractJsonString(msg, "type");
    std::string method = extractJsonString(msg, "method");
    
    if (type == "handshake_response") {
        // 握手响应 - 提取云端工具列表
        LOG_INFO("Handshake complete");
        
    } else if (method == "tools/call") {
        // 工具调用请求 (云端调用设备工具)
        self->handleToolCallRequest(msg);
        
    } else if (!method.empty()) {
        // 工具调用响应 (设备调用云端工具的返回)
        self->handleToolCallResponse(msg);
    }
}

void MCPClient::handleToolCallRequest(const std::string& message) {
    // 提取工具名称和参数
    std::string tool_name = extractJsonString(message, "name");
    std::string request_id = extractJsonString(message, "id");
    
    // 查找工具
    if (device_tools_.find(tool_name) == device_tools_.end()) {
        LOG_ERROR("Tool not found: %s", tool_name.c_str());
        
        // 发送错误响应
        char response[512];
        snprintf(response, sizeof(response),
                 "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32601,"
                 "\"message\":\"Tool not found\"},\"id\":\"%s\"}",
                 request_id.c_str());
        ws_client_.sendText(response);
        return;
    }
    
    MCPTool& tool = device_tools_[tool_name];
    
    // 提取参数 (简化 - 实际需要完整的JSON解析)
    size_t args_pos = message.find("\"arguments\":");
    std::string params = "{}";
    if (args_pos != std::string::npos) {
        size_t start = message.find("{", args_pos);
        if (start != std::string::npos) {
            int depth = 1;
            size_t end = start + 1;
            while (end < message.length() && depth > 0) {
                if (message[end] == '{') depth++;
                else if (message[end] == '}') depth--;
                end++;
            }
            params = message.substr(start, end - start);
        }
    }
    
    // 调用工具
    LOG_INFO("Calling device tool: %s", tool_name.c_str());
    const char* result = tool.callback(tool.user_data, params.c_str());
    
    // 发送响应
    char response[1024];
    snprintf(response, sizeof(response),
             "{\"jsonrpc\":\"2.0\",\"result\":%s,\"id\":\"%s\"}",
             result ? result : "{\"status\":\"success\"}",
             request_id.c_str());
    ws_client_.sendText(response);
    
    stats_.tools_called++;
    stats_.calls_success++;
}

void MCPClient::handleToolCallResponse(const std::string& message) {
    std::string request_id = extractJsonString(message, "id");
    
    // 查找待处理请求
    if (pending_calls_.find(request_id) == pending_calls_.end()) {
        return;  // 不是我们的请求
    }
    
    std::string* result_ptr = pending_calls_[request_id];
    
    // 提取结果
    size_t result_pos = message.find("\"result\":");
    if (result_pos != std::string::npos) {
        size_t start = message.find("{", result_pos);
        if (start != std::string::npos) {
            int depth = 1;
            size_t end = start + 1;
            while (end < message.length() && depth > 0) {
                if (message[end] == '{') depth++;
                else if (message[end] == '}') depth--;
                end++;
            }
            *result_ptr = message.substr(start, end - start);
        }
    }
    
    // 移除待处理请求
    pending_calls_.erase(request_id);
}

// 错误回调
void mcpHandleError(void* user_data, const char* error) {
    MCPClient* self = (MCPClient*)user_data;
    (void)self;
    LOG_ERROR("MCP error: %s", error);
}
