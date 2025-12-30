/**
 * @file action.h
 * @brief 动作数据结构 - ReAct架构的Act步骤输入
 * 
 * 定义了智能体可执行的所有动作类型及其参数
 */

#ifndef ACTION_H
#define ACTION_H

#include <string>
#include <map>
#include <vector>
#include <cstdint>

/**
 * @brief 动作类型枚举
 */
enum class ActionType {
    // ===== 基础运动动作 (6种) =====
    MOVE_FORWARD,       // 前进
    MOVE_BACKWARD,      // 后退
    TURN_LEFT,          // 左转
    TURN_RIGHT,         // 右转
    ROTATE_TO_ANGLE,    // 旋转到指定角度
    STOP,               // 停止运动
    
    // ===== 姿态控制动作 (4种) =====
    STAND,              // 站立
    SIT,                // 坐下
    LIE,                // 趴下
    CROUCH,             // 蹲下
    
    // ===== 机械臂动作 (7种) =====
    ARM_HOME,           // 机械臂归位
    ARM_REACH,          // 伸向目标位置
    ARM_GRASP,          // 抓取
    ARM_RELEASE,        // 释放
    ARM_LIFT,           // 举起
    ARM_LOWER,          // 放下
    ARM_WAVE,           // 挥手(示意动作)
    
    // ===== 感知动作 (4种) =====
    TAKE_PHOTO,         // 拍照
    LOOK_AROUND,        // 环顾四周(旋转360度观察)
    FOCUS_ON,           // 聚焦观察特定方向
    LISTEN,             // 主动监听(录音)
    
    // ===== 交互动作 (3种) =====
    SPEAK,              // 语音播报
    WAIT,               // 等待(延时)
    ASK_HELP,           // 请求人类帮助
    
    // ===== 复合动作 (3种) =====
    APPROACH_OBJECT,    // 接近物体(视觉伺服)
    PICKUP_OBJECT,      // 拾取物体(检测+接近+抓取)
    DELIVER_TO_USER,    // 递送给用户(寻人+接近+释放)
    
    // ===== 控制动作 (3种) =====
    TASK_COMPLETE,      // 声明任务完成
    TASK_FAIL,          // 声明任务失败
    EMERGENCY_STOP,     // 紧急停止
    
    UNKNOWN             // 未知动作
};

/**
 * @brief 动作参数
 */
struct ActionParameters {
    // 通用参数
    int duration_ms;            // 持续时间(毫秒)
    float speed;                // 速度 [0.0, 1.0]
    float distance;             // 距离(米)
    float angle;                // 角度(度)
    
    // 3D位置参数(用于机械臂)
    struct Position3D {
        float x, y, z;
        Position3D() : x(0), y(0), z(0) {}
    } target_position;
    
    // 文本参数(用于语音)
    std::string text;
    
    // 物体描述(用于视觉任务)
    std::string object_name;        // 物体名称
    std::string object_color;       // 物体颜色
    std::string object_position;    // 相对位置 ("left"/"center"/"right")
    
    // 方向参数
    std::string direction;          // 方向 ("forward"/"backward"/"left"/"right")
    
    // 重复次数
    int repeat_count;
    
    // 默认构造函数
    ActionParameters() : 
        duration_ms(0), 
        speed(0.5f), 
        distance(0.0f), 
        angle(0.0f),
        repeat_count(1) {}
    
    /**
     * @brief 序列化为字符串
     */
    std::string toString() const;
};

/**
 * @brief 动作执行结果
 */
struct ActionResult {
    bool success;                   // 是否成功
    std::string message;            // 结果描述
    float execution_time_ms;        // 实际执行时间(毫秒)
    
    // 额外数据
    struct {
        float actual_distance;      // 实际移动距离(米)
        float actual_angle;         // 实际转动角度(度)
        bool object_grasped;        // 是否成功抓到物体
        bool object_detected;       // 是否检测到目标物体
        std::string error_code;     // 错误代码(如有)
    } data;
    
    // 传感器反馈(动作执行后的状态)
    struct {
        float battery_after;        // 执行后电量
        bool obstacle_detected;     // 是否遇到障碍
        bool fallen;                // 是否跌倒
    } feedback;
    
    // 默认构造函数
    ActionResult() : 
        success(false), 
        execution_time_ms(0.0f) {
        data.actual_distance = 0.0f;
        data.actual_angle = 0.0f;
        data.object_grasped = false;
        data.object_detected = false;
        feedback.battery_after = 0.0f;
        feedback.obstacle_detected = false;
        feedback.fallen = false;
    }
    
    /**
     * @brief 序列化为字符串
     */
    std::string toString() const;
};

/**
 * @brief 动作定义
 */
struct Action {
    ActionType type;                // 动作类型
    ActionParameters params;        // 动作参数
    std::string description;        // 人类可读描述
    
    // 元数据
    uint32_t timestamp_ms;          // 创建时间戳
    int priority;                   // 优先级 [0-10]
    bool is_blocking;               // 是否阻塞(等待完成)
    
    // 默认构造函数
    Action(ActionType t = ActionType::UNKNOWN) : 
        type(t), 
        timestamp_ms(0),
        priority(5),
        is_blocking(true) {}
    
    /**
     * @brief 序列化为字符串
     * @return 格式: "ACTION_NAME(param1=value1, param2=value2)"
     */
    std::string toString() const;
    
    /**
     * @brief 从字符串解析
     * @param str 动作字符串
     * @return 解析出的Action对象
     */
    static Action fromString(const std::string& str);
    
    /**
     * @brief 序列化为JSON
     */
    std::string toJSON() const;
    
    /**
     * @brief 从JSON解析
     */
    static Action fromJSON(const std::string& json);
    
    /**
     * @brief 检查动作是否有效
     */
    bool isValid() const {
        return type != ActionType::UNKNOWN;
    }
    
    /**
     * @brief 判断是否为运动类动作
     */
    bool isMovementAction() const {
        return type >= ActionType::MOVE_FORWARD && 
               type <= ActionType::STOP;
    }
    
    /**
     * @brief 判断是否为感知类动作
     */
    bool isPerceptionAction() const {
        return type >= ActionType::TAKE_PHOTO && 
               type <= ActionType::LISTEN;
    }
    
    /**
     * @brief 判断是否为复合动作
     */
    bool isCompositeAction() const {
        return type >= ActionType::APPROACH_OBJECT && 
               type <= ActionType::DELIVER_TO_USER;
    }
    
    /**
     * @brief 判断是否为终结动作
     */
    bool isTerminalAction() const {
        return type == ActionType::TASK_COMPLETE || 
               type == ActionType::TASK_FAIL ||
               type == ActionType::EMERGENCY_STOP;
    }
};

/**
 * @brief 动作类型与字符串转换
 */
const char* actionTypeToString(ActionType type);
ActionType stringToActionType(const std::string& str);

/**
 * @brief 获取所有可用动作列表
 */
std::vector<std::string> getAllAvailableActions();

/**
 * @brief 获取动作类别
 */
std::string getActionCategory(ActionType type);

#endif // ACTION_H
