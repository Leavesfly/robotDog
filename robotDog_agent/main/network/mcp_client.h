/**
 * @file mcp_client.h
 * @brief MCP (Model Context Protocol) 客户端
 * 
 * MCP 协议简介:
 * - Anthropic 提出的标准化设备控制协议
 * - 允许 LLM 直接调用设备功能 (类似 Function Calling)
 * - 支持工具注册、参数校验、异步调用
 * 
 * 技术优势:
 * 1. 标准化: 遵循 MCP 规范，易于集成
 * 2. 动态扩展: 运行时注册/注销工具
 * 3. 类型安全: JSON Schema 参数校验
 * 4. 双向通信: 设备端和云端都可调用
 * 
 * 对比传统方案:
 * 方案           扩展性    标准化    维护成本
 * 硬编码JSON     差        无        高
 * Function Call  中等      部分      中等
 * MCP协议        优秀      标准      低
 * 
 * 使用示例:
 * MCPClient mcp;
 * 
 * // 注册设备端工具
 * mcp.registerTool("move_forward", "让机器狗前进",
 *     "{\"distance\":{\"type\":\"number\",\"description\":\"距离(米)\"}}", 
 *     [](const char* params) {
 *         // 执行前进动作
 *         float distance = parseDistance(params);
 *         motor.forward(distance);
 *         return "{\"status\":\"success\"}";
 *     });
 * 
 * mcp.connect("ws://server:8080/mcp");
 * 
 * @date 2025-12-29
 */

#ifndef MCP_CLIENT_H
#define MCP_CLIENT_H

#include <string>
#include <map>
#include <vector>
#include <stdint.h>
#include "../network/websocket_client.h"

/**
 * @brief MCP 工具定义
 */
struct MCPTool {
    std::string name;               // 工具名称
    std::string description;        // 工具描述
    std::string parameters_schema;  // 参数 JSON Schema
    
    // 工具回调函数: 参数JSON -> 结果JSON
    typedef const char* (*ToolCallback)(void* user_data, const char* params);
    ToolCallback callback;
    void* user_data;
    
    MCPTool() : callback(nullptr), user_data(nullptr) {}
};

/**
 * @brief MCP 连接状态
 */
enum class MCPState {
    DISCONNECTED = 0,   // 未连接
    CONNECTING = 1,     // 连接中
    CONNECTED = 2,      // 已连接
    READY = 3,          // 就绪 (已交换能力)
    ERROR = 4           // 错误
};

/**
 * @brief MCP 配置
 */
struct MCPConfig {
    std::string server_url;     // MCP 服务器 URL
    std::string client_name;    // 客户端名称
    std::string client_version; // 客户端版本
    bool enable_cloud_tools;    // 启用云端工具
    int timeout_ms;             // 超时时间 (毫秒)
    
    MCPConfig() :
        server_url(""),
        client_name("RobotDog"),
        client_version("1.0.0"),
        enable_cloud_tools(true),
        timeout_ms(30000) {}
};

/**
 * @brief MCP 客户端
 * 
 * 工作流程:
 * 1. 连接 MCP 服务器 (WebSocket)
 * 2. 握手: 交换能力信息
 *    - 客户端发送: 支持的工具列表
 *    - 服务器发送: 支持的云端工具
 * 3. 工具调用:
 *    - 设备端 → 云端: 调用云端工具 (搜索、智能家居等)
 *    - 云端 → 设备端: 调用设备工具 (运动、抓取等)
 * 4. 响应返回: JSON-RPC 格式
 * 
 * 支持的功能:
 * - 工具注册/注销
 * - 工具列表查询
 * - 同步/异步调用
 * - 参数校验
 * - 错误处理
 */
class MCPClient {
public:
    MCPClient();
    ~MCPClient();
    
    /**
     * @brief 初始化 MCP 客户端
     */
    bool init(const MCPConfig& config);
    
    /**
     * @brief 连接到 MCP 服务器
     */
    bool connect();
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const { return state_ == MCPState::CONNECTED || state_ == MCPState::READY; }
    
    /**
     * @brief 获取当前状态
     */
    MCPState getState() const { return state_; }
    
    /**
     * @brief 注册设备端工具
     * @param name 工具名称 (唯一标识)
     * @param description 工具描述
     * @param parameters_schema 参数 JSON Schema
     * @param callback 工具回调函数
     * @param user_data 用户数据
     * @return 成功返回 true
     */
    bool registerTool(const std::string& name,
                     const std::string& description,
                     const std::string& parameters_schema,
                     MCPTool::ToolCallback callback,
                     void* user_data = nullptr);
    
    /**
     * @brief 注销工具
     */
    bool unregisterTool(const std::string& name);
    
    /**
     * @brief 调用云端工具
     * @param name 工具名称
     * @param params 参数 JSON
     * @param result 返回结果 JSON (输出参数)
     * @return 成功返回 true
     */
    bool callCloudTool(const std::string& name,
                      const std::string& params,
                      std::string& result);
    
    /**
     * @brief 获取设备端工具列表
     */
    std::vector<std::string> getDeviceTools() const;
    
    /**
     * @brief 获取云端工具列表
     */
    std::vector<std::string> getCloudTools() const;
    
    /**
     * @brief 设置工具调用完成回调
     */
    typedef void (*ToolCallCompleteCallback)(void* user_data, 
                                            const char* tool_name,
                                            const char* result,
                                            bool success);
    
    void setToolCallCompleteCallback(ToolCallCompleteCallback callback, 
                                    void* user_data = nullptr) {
        on_tool_call_complete_ = callback;
        tool_call_user_data_ = user_data;
    }
    
    /**
     * @brief 获取统计信息
     */
    struct Stats {
        uint32_t tools_registered;      // 已注册工具数
        uint32_t tools_called;          // 工具调用次数
        uint32_t calls_success;         // 成功次数
        uint32_t calls_failed;          // 失败次数
        int64_t avg_call_time_ms;       // 平均调用时间
    };
    
    Stats getStats() const { return stats_; }
    
private:
    MCPState state_;
    MCPConfig config_;
    Stats stats_;
    
    WebSocketClient ws_client_;
    
    // 设备端工具注册表
    std::map<std::string, MCPTool> device_tools_;
    
    // 云端工具列表
    std::vector<std::string> cloud_tools_;
    
    // 待处理的调用请求 (request_id -> pending_result)
    std::map<std::string, std::string*> pending_calls_;
    
    // 回调函数
    ToolCallCompleteCallback on_tool_call_complete_;
    void* tool_call_user_data_;
    
    /**
     * @brief 处理 WebSocket 消息
     */
    static void handleMessage(void* user_data, const char* message, size_t length);
    
    /**
     * @brief 处理工具调用请求 (云端调用设备工具)
     */
    void handleToolCallRequest(const std::string& message);
    
    /**
     * @brief 处理工具调用响应 (设备调用云端工具的返回)
     */
    void handleToolCallResponse(const std::string& message);
    
    /**
     * @brief 发送握手消息
     */
    bool sendHandshake();
    
    /**
     * @brief 生成唯一请求 ID
     */
    std::string generateRequestId();
    
    /**
     * @brief 简化的 JSON 解析
     */
    static std::string extractJsonString(const std::string& json, const char* key);
    
    // 友元函数用于错误回调
    friend void mcpHandleError(void* user_data, const char* error);
};

#endif // MCP_CLIENT_H
