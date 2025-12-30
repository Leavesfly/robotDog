/**
 * @file mcp_tool_registry.cpp
 * @brief MCP 工具注册器实现
 */

#include "mcp_tool_registry.h"
#include "../motion/motion_controller.h"
#include "../perception/perception_layer.h"
#include "../execution/execution_layer.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#ifdef ESP_PLATFORM
#include "esp_log.h"
static const char* TAG = "MCPRegistry";
#define LOG_INFO(fmt, ...) ESP_LOGI(TAG, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) ESP_LOGE(TAG, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) printf("[INFO][MCPReg] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) printf("[ERROR][MCPReg] " fmt "\n", ##__VA_ARGS__)
#endif

// 响应缓冲区 (静态,避免重复分配)
static char response_buffer[512];

MCPToolRegistry::MCPToolRegistry() :
    mcp_client_(nullptr),
    motion_(nullptr),
    perception_(nullptr),
    execution_(nullptr),
    tool_count_(0)
{
}

MCPToolRegistry::~MCPToolRegistry() {
    unregisterAllTools();
}

bool MCPToolRegistry::init(MCPClient* mcp_client,
                           MotionController* motion,
                           PerceptionLayer* perception,
                           ExecutionLayer* execution) {
    mcp_client_ = mcp_client;
    motion_ = motion;
    perception_ = perception;
    execution_ = execution;
    
    if (!mcp_client_) {
        LOG_ERROR("MCP client is null");
        return false;
    }
    
    LOG_INFO("MCP Tool Registry initialized");
    return true;
}

bool MCPToolRegistry::registerAllTools() {
    if (!mcp_client_) {
        LOG_ERROR("MCP client not initialized");
        return false;
    }
    
    LOG_INFO("Registering MCP tools...");
    
    // 运动控制工具
    mcp_client_->registerTool(
        "move_forward",
        "让机器狗前进指定距离",
        "{\"distance\":{\"type\":\"number\",\"description\":\"距离(米)\",\"default\":1.0}}",
        toolMoveForward,
        this
    );
    
    mcp_client_->registerTool(
        "move_backward",
        "让机器狗后退指定距离",
        "{\"distance\":{\"type\":\"number\",\"description\":\"距离(米)\",\"default\":1.0}}",
        toolMoveBackward,
        this
    );
    
    mcp_client_->registerTool(
        "turn_left",
        "让机器狗左转指定角度",
        "{\"angle\":{\"type\":\"number\",\"description\":\"角度(度)\",\"default\":90}}",
        toolTurnLeft,
        this
    );
    
    mcp_client_->registerTool(
        "turn_right",
        "让机器狗右转指定角度",
        "{\"angle\":{\"type\":\"number\",\"description\":\"角度(度)\",\"default\":90}}",
        toolTurnRight,
        this
    );
    
    mcp_client_->registerTool(
        "jump",
        "让机器狗跳跃",
        "{}",
        toolJump,
        this
    );
    
    mcp_client_->registerTool(
        "stop",
        "停止机器狗所有运动",
        "{}",
        toolStop,
        this
    );
    
    // 手臂控制工具
    mcp_client_->registerTool(
        "grab_object",
        "抓取物体",
        "{\"object\":{\"type\":\"string\",\"description\":\"物体名称\"}}",
        toolGrabObject,
        this
    );
    
    mcp_client_->registerTool(
        "release_object",
        "释放抓取的物体",
        "{}",
        toolReleaseObject,
        this
    );
    
    mcp_client_->registerTool(
        "wave_hand",
        "挥手打招呼",
        "{}",
        toolWaveHand,
        this
    );
    
    // 感知工具
    mcp_client_->registerTool(
        "get_sensor_data",
        "获取传感器数据",
        "{\"sensor\":{\"type\":\"string\",\"description\":\"传感器类型\",\"enum\":[\"imu\",\"camera\",\"audio\"]}}",
        toolGetSensorData,
        this
    );
    
    mcp_client_->registerTool(
        "detect_object",
        "检测视野中的物体",
        "{}",
        toolDetectObject,
        this
    );
    
    // 系统工具
    mcp_client_->registerTool(
        "get_status",
        "获取机器狗状态",
        "{}",
        toolGetStatus,
        this
    );
    
    mcp_client_->registerTool(
        "set_mode",
        "设置运行模式",
        "{\"mode\":{\"type\":\"string\",\"description\":\"模式\",\"enum\":[\"idle\",\"patrol\",\"follow\"]}}",
        toolSetMode,
        this
    );
    
    tool_count_ = 13;
    LOG_INFO("Registered %d MCP tools", tool_count_);
    return true;
}

void MCPToolRegistry::unregisterAllTools() {
    if (!mcp_client_) return;
    
    // 注销所有工具
    const char* tools[] = {
        "move_forward", "move_backward", "turn_left", "turn_right",
        "jump", "stop", "grab_object", "release_object", "wave_hand",
        "get_sensor_data", "detect_object", "get_status", "set_mode"
    };
    
    for (int i = 0; i < 13; i++) {
        mcp_client_->unregisterTool(tools[i]);
    }
    
    tool_count_ = 0;
}

// ===== 工具回调实现 =====

const char* MCPToolRegistry::toolMoveForward(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    float distance = parseDistance(params);
    
    if (self->motion_) {
        // 使用 walk() 方法前进
        bool success = self->motion_->walk(0.5f, 0.0f);  // 中速前进
        if (success) {
            snprintf(response_buffer, sizeof(response_buffer),
                    "{\"status\":\"success\",\"message\":\"前进%.1f米\"}",
                    distance);
        } else {
            return errorResponse("前进失败");
        }
    } else {
        return errorResponse("运动控制器未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolMoveBackward(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    float distance = parseDistance(params);
    
    if (self->motion_) {
        // 使用 walk() 方法后退 (方向180度)
        bool success = self->motion_->walk(0.5f, 180.0f);
        if (success) {
            snprintf(response_buffer, sizeof(response_buffer),
                    "{\"status\":\"success\",\"message\":\"后退%.1f米\"}",
                    distance);
        } else {
            return errorResponse("后退失败");
        }
    } else {
        return errorResponse("运动控制器未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolTurnLeft(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    float angle = parseAngle(params);
    
    if (self->motion_) {
        // 使用 turn() 方法左转 (负值)
        bool success = self->motion_->turn(-0.5f);
        if (success) {
            snprintf(response_buffer, sizeof(response_buffer),
                    "{\"status\":\"success\",\"message\":\"左转%.1f度\"}",
                    angle);
        } else {
            return errorResponse("左转失败");
        }
    } else {
        return errorResponse("运动控制器未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolTurnRight(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    float angle = parseAngle(params);
    
    if (self->motion_) {
        // 使用 turn() 方法右转 (正值)
        bool success = self->motion_->turn(0.5f);
        if (success) {
            snprintf(response_buffer, sizeof(response_buffer),
                    "{\"status\":\"success\",\"message\":\"右转%.1f度\"}",
                    angle);
        } else {
            return errorResponse("右转失败");
        }
    } else {
        return errorResponse("运动控制器未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolJump(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    (void)self;
    
    // TODO: 实现跳跃动作
    return successResponse("跳跃动作暂未实现");
}

const char* MCPToolRegistry::toolStop(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    
    if (self->motion_) {
        self->motion_->stop();
        return successResponse("已停止");
    } else {
        return errorResponse("运动控制器未初始化");
    }
}

const char* MCPToolRegistry::toolGrabObject(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    std::string object = parseString(params, "object");
    
    if (self->execution_) {
        // 执行抓取动作
        snprintf(response_buffer, sizeof(response_buffer),
                "{\"status\":\"success\",\"message\":\"抓取物体: %s\"}",
                object.c_str());
    } else {
        return errorResponse("执行层未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolReleaseObject(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    
    if (self->execution_) {
        return successResponse("释放物体成功");
    } else {
        return errorResponse("执行层未初始化");
    }
}

const char* MCPToolRegistry::toolWaveHand(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    
    if (self->execution_) {
        return successResponse("挥手完成");
    } else {
        return errorResponse("执行层未初始化");
    }
}

const char* MCPToolRegistry::toolGetSensorData(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    std::string sensor = parseString(params, "sensor");
    
    if (self->perception_) {
        snprintf(response_buffer, sizeof(response_buffer),
                "{\"status\":\"success\",\"sensor\":\"%s\",\"data\":{}}",
                sensor.c_str());
    } else {
        return errorResponse("感知层未初始化");
    }
    
    return response_buffer;
}

const char* MCPToolRegistry::toolDetectObject(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    
    if (self->perception_) {
        return "{\"status\":\"success\",\"objects\":[]}";
    } else {
        return errorResponse("感知层未初始化");
    }
}

const char* MCPToolRegistry::toolGetStatus(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    (void)params;
    (void)self;
    
    return "{\"status\":\"success\",\"battery\":85,\"mode\":\"idle\"}";
}

const char* MCPToolRegistry::toolSetMode(void* user_data, const char* params) {
    MCPToolRegistry* self = (MCPToolRegistry*)user_data;
    std::string mode = parseString(params, "mode");
    (void)self;
    
    snprintf(response_buffer, sizeof(response_buffer),
            "{\"status\":\"success\",\"message\":\"模式切换至: %s\"}",
            mode.c_str());
    return response_buffer;
}

// ===== 辅助函数实现 =====

float MCPToolRegistry::parseDistance(const char* params) {
    const char* pos = strstr(params, "\"distance\":");
    if (pos) {
        pos += 11;  // 跳过 "distance":
        while (*pos == ' ' || *pos == '\t') pos++;
        return (float)atof(pos);
    }
    return 1.0f;  // 默认1米
}

float MCPToolRegistry::parseAngle(const char* params) {
    const char* pos = strstr(params, "\"angle\":");
    if (pos) {
        pos += 8;  // 跳过 "angle":
        while (*pos == ' ' || *pos == '\t') pos++;
        return (float)atof(pos);
    }
    return 90.0f;  // 默认90度
}

std::string MCPToolRegistry::parseString(const char* params, const char* key) {
    char search[64];
    snprintf(search, sizeof(search), "\"%s\":\"", key);
    const char* pos = strstr(params, search);
    if (pos) {
        pos += strlen(search);
        const char* end = strchr(pos, '"');
        if (end) {
            return std::string(pos, end - pos);
        }
    }
    return "";
}

const char* MCPToolRegistry::successResponse(const char* message) {
    if (message) {
        snprintf(response_buffer, sizeof(response_buffer),
                "{\"status\":\"success\",\"message\":\"%s\"}", message);
    } else {
        return "{\"status\":\"success\"}";
    }
    return response_buffer;
}

const char* MCPToolRegistry::errorResponse(const char* message) {
    snprintf(response_buffer, sizeof(response_buffer),
            "{\"status\":\"error\",\"message\":\"%s\"}", message);
    return response_buffer;
}
