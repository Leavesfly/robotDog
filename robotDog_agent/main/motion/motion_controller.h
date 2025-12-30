/**
 * @file motion_controller.h
 * @brief 运动控制器 - 高级运动控制接口
 */

#ifndef MOTION_CONTROLLER_H
#define MOTION_CONTROLLER_H

#include "../hardware/servo_driver.h"
#include "../hardware/imu_driver.h"
#include "kinematics.h"  // 使用kinematics.h中的Point3D定义
#include <string>
#include <vector>

// ===== 数据结构 =====
// 注意：Point3D和LegID已在kinematics.h中定义

/**
 * @brief 关节角度(一条腿3个关节)
 */
struct LegAngles {
    float shoulder;  // 肩关节 (度)
    float elbow;     // 肘关节 (度)
    float wrist;     // 腕关节 (度)
    
    LegAngles() : shoulder(90), elbow(90), wrist(90) {}
    LegAngles(float s, float e, float w) : shoulder(s), elbow(e), wrist(w) {}
};

/**
 * @brief 步态类型
 */
enum class GaitType {
    STAND,   // 站立
    WALK,    // 行走
    TROT,    // 小跑
    SIT,     // 坐下
    LIE      // 躺下
};

/**
 * @brief 运动命令
 */
struct MotionCommand {
    enum Type {
        POSE,      // 姿态控制
        VELOCITY,  // 速度控制
        POSITION   // 位置控制
    };
    
    Type type;
    GaitType gait;
    
    // 速度控制参数
    float linear_velocity;   // 线速度 (m/s) [-1.0, 1.0]
    float angular_velocity;  // 角速度 (rad/s) [-1.0, 1.0]
    float direction;         // 方向角 (度) [0, 360]
    
    // 位置控制参数
    Point3D target_position;
    float target_heading;    // 目标朝向 (度)
    
    MotionCommand() : 
        type(POSE), 
        gait(GaitType::STAND),
        linear_velocity(0),
        angular_velocity(0),
        direction(0),
        target_heading(0) {}
};

/**
 * @brief 运动状态
 */
struct MotionState {
    GaitType current_gait;
    Point3D position;         // 当前位置
    float heading;            // 当前朝向 (度)
    float linear_velocity;    // 当前线速度
    float angular_velocity;   // 当前角速度
    bool is_moving;
    bool is_stable;           // 姿态是否稳定
    float battery_level;      // 电池电量 [0.0, 1.0]
    
    MotionState() :
        current_gait(GaitType::STAND),
        heading(0),
        linear_velocity(0),
        angular_velocity(0),
        is_moving(false),
        is_stable(true),
        battery_level(1.0f) {}
};

// ===== 运动控制器 =====

/**
 * @brief 运动控制器
 * 
 * 负责:
 * 1. 步态生成(站立、行走、小跑)
 * 2. 逆运动学解算(足端位置→关节角度)
 * 3. 姿态平衡控制(基于IMU)
 * 4. 与舵机/IMU的硬件接口
 */
class MotionController {
public:
    MotionController();
    ~MotionController();
    
    /**
     * @brief 初始化(绑定硬件驱动)
     * @param servo 舵机驱动
     * @param imu IMU驱动
     */
    bool init(ServoDriver* servo, IMUDriver* imu);
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    // ===== 高级运动控制 =====
    
    /**
     * @brief 站立
     * @param height 身高 (mm) [80, 150]
     */
    bool stand(float height = 120.0f);
    
    /**
     * @brief 坐下
     */
    bool sit();
    
    /**
     * @brief 躺下
     */
    bool lie();
    
    /**
     * @brief 行走
     * @param speed 速度 [0.0, 1.0]
     * @param direction 方向角 (度) [0, 360]
     */
    bool walk(float speed, float direction = 0.0f);
    
    /**
     * @brief 转向
     * @param rate 转向速率 [-1.0, 1.0] (负=左转,正=右转)
     */
    bool turn(float rate);
    
    /**
     * @brief 停止运动
     */
    bool stop();
    
    /**
     * @brief 移动到指定位置
     * @param target 目标位置
     * @param heading 目标朝向 (度)
     */
    bool moveTo(const Point3D& target, float heading = 0.0f);
    
    /**
     * @brief 执行运动命令
     */
    bool executeCommand(const MotionCommand& cmd);
    
    // ===== 步态控制 =====
    
    /**
     * @brief 设置步态类型
     */
    void setGait(GaitType gait);
    
    /**
     * @brief 设置步态参数
     */
    void setGaitFrequency(float freq);      // 步频 (Hz)
    void setStrideLength(float length);     // 步长 (mm)
    void setStepHeight(float height);       // 抬腿高度 (mm)
    
    /**
     * @brief 更新步态(需周期调用,建议20ms)
     */
    void update(float dt);
    
    // ===== 状态查询 =====
    
    /**
     * @brief 获取运动状态
     */
    MotionState getState() const;
    
    /**
     * @brief 检查是否正在移动
     */
    bool isMoving() const { return state_.is_moving; }
    
    /**
     * @brief 检查姿态是否稳定
     */
    bool isStable() const { return state_.is_stable; }
    
    /**
     * @brief 获取当前步态
     */
    GaitType getCurrentGait() const { return state_.current_gait; }
    
    // ===== 低级控制 =====
    
    /**
     * @brief 设置单条腿的目标位置(足端坐标)
     * @param leg 腿ID
     * @param position 目标位置(相对于髋关节)
     */
    bool setLegPosition(LegID leg, const Point3D& position);
    
    /**
     * @brief 设置单条腿的关节角度
     */
    bool setLegAngles(LegID leg, const LegAngles& angles);
    
    /**
     * @brief 设置所有腿的关节角度
     */
    bool setAllLegAngles(const LegAngles angles[4]);
    
    // ===== 安全功能 =====
    
    /**
     * @brief 紧急停止
     */
    void emergencyStop();
    
    /**
     * @brief 归位(所有关节回到90度)
     */
    bool home();
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
private:
    // ===== 硬件接口 =====
    ServoDriver* servo_;
    IMUDriver* imu_;
    
    // ===== 状态 =====
    bool is_initialized_;
    MotionState state_;
    
    // ===== 步态生成 =====
    float gait_phase_;           // 步态相位 [0.0, 1.0]
    float gait_frequency_;       // 步频 (Hz)
    float stride_length_;        // 步长 (mm)
    float step_height_;          // 抬腿高度 (mm)
    float body_height_;          // 身高 (mm)
    
    // ===== 步态算法 =====
    
    /**
     * @brief 生成站立姿态的足端位置
     */
    Point3D standTrajectory(LegID leg);
    
    /**
     * @brief 生成Trot步态的足端位置
     * @param leg 腿ID
     * @param phase 相位 [0.0, 1.0]
     */
    Point3D trotTrajectory(LegID leg, float phase);
    
    /**
     * @brief 生成坐姿的足端位置
     */
    Point3D sitTrajectory(LegID leg);
    
    /**
     * @brief 判断腿是否处于摆动相
     */
    bool isSwingPhase(LegID leg, float phase);
    
    /**
     * @brief 抛物线轨迹(用于抬腿)
     * @param t 归一化时间 [0.0, 1.0]
     * @return 高度系数 [0.0, 1.0]
     */
    float parabolicCurve(float t);
    
    // ===== 逆运动学 =====
    
    /**
     * @brief 逆运动学解算
     * @param leg 腿ID
     * @param target_pos 目标足端位置(相对于髋关节)
     * @param result 输出关节角度
     * @return true 成功, false 失败(超出工作空间)
     */
    bool inverseKinematics(LegID leg, const Point3D& target_pos, 
                          LegAngles& result);
    
    /**
     * @brief 获取腿的基准偏移(髋关节位置)
     */
    Point3D getLegOffset(LegID leg);
    
    // ===== 平衡控制 =====
    
    /**
     * @brief 更新平衡控制(基于IMU)
     */
    void updateBalance();
    
    /**
     * @brief 检查姿态稳定性
     */
    void checkStability();
    
    // ===== 辅助函数 =====
    
    /**
     * @brief 腿ID转换为舵机ID
     */
    void legToServoIDs(LegID leg, ServoID& shoulder, ServoID& elbow, 
                      ServoID& wrist);
    
    /**
     * @brief 限制角度范围
     */
    float clampAngle(float angle, float min_val, float max_val);
    
    /**
     * @brief 平滑插值
     */
    float lerp(float a, float b, float t);
};

#endif // MOTION_CONTROLLER_H
