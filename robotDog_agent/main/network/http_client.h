/**
 * @file http_client.h
 * @brief HTTP客户端(用于API调用)
 */

#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <string>
#include <map>

/**
 * @brief HTTP响应
 */
struct HTTPResponse {
    int status_code;
    std::string body;
    std::map<std::string, std::string> headers;
    
    HTTPResponse() : status_code(0) {}
    
    bool isSuccess() const { return status_code >= 200 && status_code < 300; }
};

/**
 * @brief HTTP客户端
 */
class HTTPClient {
public:
    HTTPClient();
    ~HTTPClient();
    
    /**
     * @brief GET请求
     */
    HTTPResponse get(const std::string& url);
    HTTPResponse get(const std::string& url,
                    const std::map<std::string, std::string>& headers);
    
    /**
     * @brief POST请求
     */
    HTTPResponse post(const std::string& url, const std::string& body);
    HTTPResponse post(const std::string& url,
                     const std::string& body,
                     const std::map<std::string, std::string>& headers);
    
    /**
     * @brief 设置超时时间(毫秒)
     */
    void setTimeout(int timeout_ms) { timeout_ms_ = timeout_ms; }
    
    /**
     * @brief 设置User-Agent
     */
    void setUserAgent(const std::string& ua) { user_agent_ = ua; }
    
private:
    int timeout_ms_;
    std::string user_agent_;
    
    HTTPResponse request(const std::string& method,
                        const std::string& url,
                        const std::string& body,
                        const std::map<std::string, std::string>& headers);
};

#endif // HTTP_CLIENT_H
