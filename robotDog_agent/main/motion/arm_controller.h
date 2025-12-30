#ifndef ARM_CONTROLLER_H
#define ARM_CONTROLLER_H

#include <stdint.h>
#include "kinematics.h"  // 使用已有的Point3D定义

// 机械臂舵机ID定义 (使用PCA9685剩余通道)
enum ArmServoID {
    ARM_SHOULDER = 12,  // 肩关节 (底座旋转，左右转动)
    ARM_ELBOW = 13,     // 肘关节 (上下俯仰)
    ARM_WRIST = 14      // 腕关节 (末端抓取/旋转)
};

// 机械臂关节角度结构
struct ArmJointAngles {
    float shoulder;  // 肩关节角度 (0-180度)
    float elbow;     // 肘关节角度 (0-180度)
    float wrist;     // 腕关节角度 (0-180度)
    
    ArmJointAngles() : shoulder(90), elbow(90), wrist(90) {}
    ArmJointAngles(float s, float e, float w) : shoulder(s), elbow(e), wrist(w) {}
};

// 机械臂预设姿态
enum ArmPose {
    ARM_POSE_HOME,      // 初始位置
    ARM_POSE_READY,     // 准备姿态
    ARM_POSE_PICKUP,    // 拾取姿态
    ARM_POSE_HANDSHAKE, // 握手姿态
    ARM_POSE_WAVE,      // 挥手姿态
    ARM_POSE_POINT,     // 指向姿态
    ARM_POSE_REST       // 收起姿态
};

/**
 * @brief 机械臂控制器
 * 整合了驱动和运动学，提供高层控制接口
 */
class ArmController {
public:
    ArmController();
    ~ArmController();
    
    /**
     * @brief 初始化机械臂
     * @param l1 肩-肘长度 (mm)
     * @param l2 肘-腕长度 (mm)
     * @param l3 腕-末端长度 (mm)
     */
    bool init(float l1 = 100.0f, float l2 = 100.0f, float l3 = 50.0f);
    
    // ===== 关节角度控制 =====
    
    /**
     * @brief 设置关节角度
     */
    void setJointAngles(const ArmJointAngles& angles);
    void setJointAngles(float shoulder, float elbow, float wrist);
    
    /**
     * @brief 单独设置某个关节
     */
    void setShoulder(float angle);
    void setElbow(float angle);
    void setWrist(float angle);
    
    /**
     * @brief 获取当前关节角度
     */
    ArmJointAngles getCurrentAngles() const { return current_angles_; }
    
    // ===== 预设姿态控制 =====
    
    /**
     * @brief 切换到预设姿态
     */
    void moveToPose(ArmPose pose);
    
    // ===== 笛卡尔空间控制 =====
    
    /**
     * @brief 移动末端到目标位置（使用逆运动学）
     * @param target_pos 目标位置 (x,y,z)
     * @return true 成功, false 目标不可达
     */
    bool moveToPosition(const Point3D& target_pos);
    
    /**
     * @brief 获取当前末端位置（使用正运动学）
     */
    Point3D getCurrentPosition();
    
    /**
     * @brief 检查位置是否可达
     */
    bool isReachable(const Point3D& pos);
    
    // ===== 平滑运动 =====
    
    /**
     * @brief 平滑移动到目标角度
     * @param target 目标关节角度
     * @param duration_ms 运动时间(毫秒)
     */
    void smoothMoveTo(const ArmJointAngles& target, uint32_t duration_ms);
    
    /**
     * @brief 更新函数 (在主循环中调用，处理平滑运动)
     */
    void update();
    
    // ===== 安全控制 =====
    
    /**
     * @brief 急停
     */
    void emergencyStop();
    
    /**
     * @brief 检查角度是否在安全范围
     */
    bool isAngleSafe(float angle, ArmServoID servo_id);
    
    /**
     * @brief 获取工作空间范围
     */
    void getWorkspace(float& min_reach, float& max_reach);
    
private:
    // 当前状态
    ArmJointAngles current_angles_;
    ArmJointAngles target_angles_;
    
    // 运动学参数
    float l1_, l2_, l3_;  // 连杆长度
    float max_reach_;     // 最大伸展距离
    float min_reach_;     // 最小伸展距离
    
    // 平滑运动相关
    bool is_moving_;
    uint32_t move_start_time_;
    uint32_t move_duration_;
    ArmJointAngles start_angles_;
    
    // 角度限制 (度)
    static const float SHOULDER_MIN;
    static const float SHOULDER_MAX;
    static const float ELBOW_MIN;
    static const float ELBOW_MAX;
    static const float WRIST_MIN;
    static const float WRIST_MAX;
    
    // ===== 内部方法 =====
    
    // 预设姿态角度
    ArmJointAngles getPoseAngles(ArmPose pose);
    
    // 正运动学
    Point3D forwardKinematics(const ArmJointAngles& angles);
    
    // 逆运动学
    bool inverseKinematics(const Point3D& target_pos, ArmJointAngles& solution_out);
    
    // 角度限幅
    float clampAngle(float angle, float min_angle, float max_angle);
    
    // 插值计算
    float interpolate(float start, float end, float t);
    
    // 实际设置舵机角度（需要硬件驱动支持）
    void setServoAngle(ArmServoID servo_id, float angle);
};

#endif // ARM_CONTROLLER_H
