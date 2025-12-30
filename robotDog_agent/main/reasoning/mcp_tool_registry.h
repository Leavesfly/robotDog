/**
 * @file mcp_tool_registry.h
 * @brief MCP 工具注册器 - 将机器狗功能注册为 MCP 工具
 * 
 * 设计思路:
 * - 将运动控制、感知等功能封装为标准 MCP 工具
 * - LLM 可通过 MCP 协议直接调用机器狗功能
 * - 替代原有的硬编码动作映射机制
 * 
 * 技术优势:
 * 1. 标准化: 遵循 MCP 规范
 * 2. 可扩展: 新增功能只需注册即可
 * 3. 解耦: LLM 和执行层解耦
 * 4. 双向调用: 支持设备调用云端工具
 * 
 * @date 2025-12-29
 */

#ifndef MCP_TOOL_REGISTRY_H
#define MCP_TOOL_REGISTRY_H

#include <string>
#include "../network/mcp_client.h"

// 前向声明
class MotionController;
class PerceptionLayer;
class ExecutionLayer;

/**
 * @brief MCP 工具注册器
 * 
 * 负责将机器狗功能注册为 MCP 工具:
 * - 运动控制: 前进、后退、转向、跳跃等
 * - 手臂控制: 抓取、放置、挥手等
 * - 感知查询: 获取传感器数据
 * - 系统控制: 状态查询、模式切换等
 */
class MCPToolRegistry {
public:
    MCPToolRegistry();
    ~MCPToolRegistry();
    
    /**
     * @brief 初始化工具注册器
     * @param mcp_client MCP 客户端
     * @param motion 运动控制器
     * @param perception 感知层
     * @param execution 执行层
     */
    bool init(MCPClient* mcp_client,
             MotionController* motion,
             PerceptionLayer* perception,
             ExecutionLayer* execution);
    
    /**
     * @brief 注册所有工具
     */
    bool registerAllTools();
    
    /**
     * @brief 注销所有工具
     */
    void unregisterAllTools();
    
    /**
     * @brief 获取已注册工具数量
     */
    int getRegisteredToolCount() const { return tool_count_; }
    
private:
    MCPClient* mcp_client_;
    MotionController* motion_;
    PerceptionLayer* perception_;
    ExecutionLayer* execution_;
    
    int tool_count_;
    
    // ===== 工具回调函数 =====
    
    // 运动控制工具
    static const char* toolMoveForward(void* user_data, const char* params);
    static const char* toolMoveBackward(void* user_data, const char* params);
    static const char* toolTurnLeft(void* user_data, const char* params);
    static const char* toolTurnRight(void* user_data, const char* params);
    static const char* toolJump(void* user_data, const char* params);
    static const char* toolStop(void* user_data, const char* params);
    
    // 手臂控制工具
    static const char* toolGrabObject(void* user_data, const char* params);
    static const char* toolReleaseObject(void* user_data, const char* params);
    static const char* toolWaveHand(void* user_data, const char* params);
    
    // 感知工具
    static const char* toolGetSensorData(void* user_data, const char* params);
    static const char* toolDetectObject(void* user_data, const char* params);
    
    // 系统工具
    static const char* toolGetStatus(void* user_data, const char* params);
    static const char* toolSetMode(void* user_data, const char* params);
    
    // ===== 辅助函数 =====
    
    /**
     * @brief 解析距离参数
     */
    static float parseDistance(const char* params);
    
    /**
     * @brief 解析角度参数
     */
    static float parseAngle(const char* params);
    
    /**
     * @brief 解析字符串参数
     */
    static std::string parseString(const char* params, const char* key);
    
    /**
     * @brief 构建成功响应
     */
    static const char* successResponse(const char* message = nullptr);
    
    /**
     * @brief 构建错误响应
     */
    static const char* errorResponse(const char* message);
};

#endif // MCP_TOOL_REGISTRY_H
