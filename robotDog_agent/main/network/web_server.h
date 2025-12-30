/**
 * @file web_server.h
 * @brief Web 配置服务器 - 浏览器配置和监控机器狗
 * 
 * 功能:
 * - WiFi 配置
 * - 系统参数设置
 * - 实时状态监控
 * - 日志查看
 * - OTA 固件升级
 * 
 * API 端点:
 * - GET  /api/status          - 系统状态
 * - GET  /api/battery         - 电池状态
 * - GET  /api/sensors         - 传感器数据
 * - POST /api/config/wifi     - WiFi 配置
 * - POST /api/config/motion   - 运动参数
 * - POST /api/control/move    - 运动控制
 * - POST /api/ota/upload      - OTA 升级
 * - GET  /ws                  - WebSocket 实时推送
 * 
 * @date 2025-12-29
 */

#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <string>
#include <map>
#include <vector>
#include <stdint.h>

/**
 * @brief HTTP 请求方法
 */
enum HttpMethod {
    HTTP_GET = 0,
    HTTP_POST = 1,
    HTTP_PUT = 2,
    HTTP_DELETE = 3
};

/**
 * @brief HTTP 请求
 */
struct HttpRequest {
    HttpMethod method;
    std::string uri;
    std::string query;
    std::string body;
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;
};

/**
 * @brief HTTP 响应
 */
struct HttpResponse {
    int status_code;
    std::string content_type;
    std::string body;
    std::map<std::string, std::string> headers;
    
    HttpResponse() : status_code(200), content_type("application/json") {}
};

/**
 * @brief Web 服务器配置
 */
struct WebServerConfig {
    int port;
    int max_connections;
    bool enable_cors;
    std::string username;
    std::string password;
    
    WebServerConfig() :
        port(80),
        max_connections(4),
        enable_cors(true),
        username(""),
        password("") {}
};

/**
 * @brief Web 服务器
 */
class WebServer {
public:
    // HTTP 处理器
    typedef void (*HttpHandler)(void* user_data, const HttpRequest& request, HttpResponse& response);
    
    // WebSocket 消息处理器
    typedef void (*WsMessageHandler)(void* user_data, int client_id, const char* message, size_t length);
    
    WebServer();
    ~WebServer();
    
    /**
     * @brief 初始化服务器
     */
    bool init(const WebServerConfig& config);
    
    /**
     * @brief 启动服务器
     */
    bool start();
    
    /**
     * @brief 停止服务器
     */
    void stop();
    
    /**
     * @brief 是否正在运行
     */
    bool isRunning() const { return is_running_; }
    
    // ===== HTTP API 注册 =====
    
    /**
     * @brief 注册 HTTP 处理器
     */
    bool registerHandler(HttpMethod method, const std::string& uri,
                        HttpHandler handler, void* user_data = nullptr);
    
    /**
     * @brief 注册静态文件目录
     */
    bool registerStaticFiles(const std::string& uri_prefix, const std::string& local_path);
    
    // ===== WebSocket =====
    
    /**
     * @brief 设置 WebSocket 消息处理器
     */
    void setWsMessageHandler(WsMessageHandler handler, void* user_data = nullptr);
    
    /**
     * @brief 向所有 WebSocket 客户端广播
     */
    bool broadcastWs(const char* message, size_t length);
    
    /**
     * @brief 向指定客户端发送消息
     */
    bool sendWs(int client_id, const char* message, size_t length);
    
    // ===== 辅助方法 =====
    
    /**
     * @brief 解析 URL 查询参数
     */
    static std::map<std::string, std::string> parseQuery(const std::string& query);
    
    /**
     * @brief 解析 JSON 请求体
     */
    static bool parseJson(const std::string& json, std::map<std::string, std::string>& data);
    
    /**
     * @brief 生成 JSON 响应
     */
    static std::string jsonResponse(const std::map<std::string, std::string>& data);
    
    /**
     * @brief 错误响应
     */
    static void errorResponse(HttpResponse& response, int code, const std::string& message);
    
private:
    WebServerConfig config_;
    bool is_running_;
    void* http_server_handle_;  // esp_http_server 句柄
    
    // 处理器映射
    struct HandlerEntry {
        HttpHandler handler;
        void* user_data;
    };
    std::map<std::string, HandlerEntry> handlers_;
    
    // WebSocket
    WsMessageHandler ws_handler_;
    void* ws_user_data_;
    std::vector<int> ws_clients_;
    
    /**
     * @brief ESP-IDF HTTP 处理器适配器
     */
    static int httpHandlerAdapter(void* req);
    
    /**
     * @brief WebSocket 处理器适配器
     */
    static int wsHandlerAdapter(void* req);
    
    /**
     * @brief 注册默认处理器
     */
    void registerDefaultHandlers();
};

#endif // WEB_SERVER_H
