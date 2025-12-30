#include "arm_controller.h"
#include <cmath>
#include <stdio.h>
#include <algorithm>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#define LOG_INFO(fmt, ...) ESP_LOGI("ARM", fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) ESP_LOGW("ARM", fmt, ##__VA_ARGS__)
#define GET_TIME_MS() (xTaskGetTickCount() * portTICK_PERIOD_MS)
#else
#define LOG_INFO(fmt, ...) printf("[ARM INFO] " fmt "\n", ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) printf("[ARM WARN] " fmt "\n", ##__VA_ARGS__)
#define GET_TIME_MS() 0  // Mock mode
#endif

// 静态成员初始化
const float ArmController::SHOULDER_MIN = 0.0f;
const float ArmController::SHOULDER_MAX = 180.0f;
const float ArmController::ELBOW_MIN = 0.0f;
const float ArmController::ELBOW_MAX = 180.0f;
const float ArmController::WRIST_MIN = 0.0f;
const float ArmController::WRIST_MAX = 180.0f;

ArmController::ArmController()
    : l1_(100.0f), l2_(100.0f), l3_(50.0f),
      is_moving_(false),
      move_start_time_(0),
      move_duration_(0) {
}

ArmController::~ArmController() {
}

bool ArmController::init(float l1, float l2, float l3) {
    LOG_INFO("Initializing arm controller...");
    
    l1_ = l1;
    l2_ = l2;
    l3_ = l3;
    
    // 计算工作空间
    max_reach_ = l1_ + l2_ + l3_;
    min_reach_ = fabs(l1_ - l2_ - l3_);
    
    LOG_INFO("Arm parameters: L1=%.1f L2=%.1f L3=%.1f", l1, l2, l3);
    LOG_INFO("Workspace: min=%.1fmm max=%.1fmm", min_reach_, max_reach_);
    
    // 设置初始位置（HOME姿态）
    moveToPose(ARM_POSE_HOME);
    
    LOG_INFO("Arm controller initialized");
    return true;
}

// ===== 关节角度控制 =====

void ArmController::setJointAngles(const ArmJointAngles& angles) {
    setJointAngles(angles.shoulder, angles.elbow, angles.wrist);
}

void ArmController::setJointAngles(float shoulder, float elbow, float wrist) {
    setShoulder(shoulder);
    setElbow(elbow);
    setWrist(wrist);
}

void ArmController::setShoulder(float angle) {
    if (!isAngleSafe(angle, ARM_SHOULDER)) {
        LOG_WARN("Shoulder angle %.1f out of range, clamping", angle);
        angle = clampAngle(angle, SHOULDER_MIN, SHOULDER_MAX);
    }
    setServoAngle(ARM_SHOULDER, angle);
    current_angles_.shoulder = angle;
}

void ArmController::setElbow(float angle) {
    if (!isAngleSafe(angle, ARM_ELBOW)) {
        LOG_WARN("Elbow angle %.1f out of range, clamping", angle);
        angle = clampAngle(angle, ELBOW_MIN, ELBOW_MAX);
    }
    setServoAngle(ARM_ELBOW, angle);
    current_angles_.elbow = angle;
}

void ArmController::setWrist(float angle) {
    if (!isAngleSafe(angle, ARM_WRIST)) {
        LOG_WARN("Wrist angle %.1f out of range, clamping", angle);
        angle = clampAngle(angle, WRIST_MIN, WRIST_MAX);
    }
    setServoAngle(ARM_WRIST, angle);
    current_angles_.wrist = angle;
}

// ===== 预设姿态控制 =====

void ArmController::moveToPose(ArmPose pose) {
    ArmJointAngles angles = getPoseAngles(pose);
    LOG_INFO("Moving to pose %d: S=%.1f E=%.1f W=%.1f", 
             pose, angles.shoulder, angles.elbow, angles.wrist);
    
    // 使用平滑移动，1秒完成
    smoothMoveTo(angles, 1000);
}

// ===== 笛卡尔空间控制 =====

bool ArmController::moveToPosition(const Point3D& target_pos) {
    ArmJointAngles solution;
    
    if (!inverseKinematics(target_pos, solution)) {
        LOG_WARN("Target position (%.1f, %.1f, %.1f) unreachable", 
                 target_pos.x, target_pos.y, target_pos.z);
        return false;
    }
    
    LOG_INFO("Moving to position (%.1f, %.1f, %.1f)", 
             target_pos.x, target_pos.y, target_pos.z);
    
    smoothMoveTo(solution, 1000);
    return true;
}

Point3D ArmController::getCurrentPosition() {
    return forwardKinematics(current_angles_);
}

bool ArmController::isReachable(const Point3D& pos) {
    float distance = sqrt(pos.x * pos.x + pos.y * pos.y + pos.z * pos.z);
    return distance >= min_reach_ && distance <= max_reach_;
}

// ===== 平滑运动 =====

void ArmController::smoothMoveTo(const ArmJointAngles& target, uint32_t duration_ms) {
    start_angles_ = current_angles_;
    target_angles_ = target;
    move_start_time_ = GET_TIME_MS();
    move_duration_ = duration_ms;
    is_moving_ = true;
    
    LOG_INFO("Smooth move started: %dms", duration_ms);
}

void ArmController::update() {
    if (!is_moving_) return;
    
    uint32_t current_time = GET_TIME_MS();
    uint32_t elapsed = current_time - move_start_time_;
    
    if (elapsed >= move_duration_) {
        // 移动完成
        setJointAngles(target_angles_);
        is_moving_ = false;
        LOG_INFO("Smooth move completed");
        return;
    }
    
    // 计算插值系数 (0.0 ~ 1.0)
    float t = (float)elapsed / (float)move_duration_;
    
    // 使用缓动函数（ease-in-out）
    t = t * t * (3.0f - 2.0f * t);
    
    // 插值计算当前角度
    ArmJointAngles current;
    current.shoulder = interpolate(start_angles_.shoulder, target_angles_.shoulder, t);
    current.elbow = interpolate(start_angles_.elbow, target_angles_.elbow, t);
    current.wrist = interpolate(start_angles_.wrist, target_angles_.wrist, t);
    
    setJointAngles(current);
}

// ===== 安全控制 =====

void ArmController::emergencyStop() {
    is_moving_ = false;
    LOG_WARN("Emergency stop triggered");
    // 保持当前位置
}

bool ArmController::isAngleSafe(float angle, ArmServoID servo_id) {
    switch (servo_id) {
        case ARM_SHOULDER:
            return angle >= SHOULDER_MIN && angle <= SHOULDER_MAX;
        case ARM_ELBOW:
            return angle >= ELBOW_MIN && angle <= ELBOW_MAX;
        case ARM_WRIST:
            return angle >= WRIST_MIN && angle <= WRIST_MAX;
        default:
            return false;
    }
}

void ArmController::getWorkspace(float& min_reach, float& max_reach) {
    min_reach = min_reach_;
    max_reach = max_reach_;
}

// ===== 内部方法 =====

ArmJointAngles ArmController::getPoseAngles(ArmPose pose) {
    switch (pose) {
        case ARM_POSE_HOME:
            // 初始位置：垂直向上
            return ArmJointAngles(90, 90, 90);
            
        case ARM_POSE_READY:
            // 准备姿态：略微前伸
            return ArmJointAngles(90, 60, 90);
            
        case ARM_POSE_PICKUP:
            // 拾取姿态：向前下方伸展
            return ArmJointAngles(90, 120, 45);
            
        case ARM_POSE_HANDSHAKE:
            // 握手姿态：水平前伸
            return ArmJointAngles(90, 90, 120);
            
        case ARM_POSE_WAVE:
            // 挥手姿态：高举手臂
            return ArmJointAngles(90, 45, 135);
            
        case ARM_POSE_POINT:
            // 指向姿态：水平前伸，腕部伸直
            return ArmJointAngles(90, 75, 180);
            
        case ARM_POSE_REST:
            // 收起姿态：完全收回
            return ArmJointAngles(90, 150, 90);
            
        default:
            return ArmJointAngles(90, 90, 90);
    }
}

Point3D ArmController::forwardKinematics(const ArmJointAngles& angles) {
    // 转换为弧度
    float shoulder_rad = angles.shoulder * M_PI / 180.0f;
    float elbow_rad = angles.elbow * M_PI / 180.0f;
    float wrist_rad = angles.wrist * M_PI / 180.0f;
    
    // 计算各段在XZ平面的投影
    // 假设肩关节控制水平旋转(Y轴)，肘/腕控制俯仰(Z轴)
    
    // 第一段（肩-肘）
    float x1 = l1_ * cos(elbow_rad);
    float z1 = l1_ * sin(elbow_rad);
    
    // 第二段（肘-腕）相对于第一段
    float x2 = l2_ * cos(elbow_rad + wrist_rad - M_PI);
    float z2 = l2_ * sin(elbow_rad + wrist_rad - M_PI);
    
    // 第三段（腕-末端）
    float x3 = l3_ * cos(elbow_rad + wrist_rad - M_PI);
    float z3 = l3_ * sin(elbow_rad + wrist_rad - M_PI);
    
    // 总体坐标（先在XZ平面计算，再旋转到肩关节角度）
    float r = x1 + x2 + x3;  // 径向距离
    float z = z1 + z2 + z3;  // 高度
    
    // 应用肩关节旋转
    float x = r * cos(shoulder_rad);
    float y = r * sin(shoulder_rad);
    
    return Point3D(x, y, z);
}

bool ArmController::inverseKinematics(const Point3D& target_pos, ArmJointAngles& solution_out) {
    // 检查是否可达
    if (!isReachable(target_pos)) {
        LOG_WARN("Target position (%.1f, %.1f, %.1f) out of workspace", 
                 target_pos.x, target_pos.y, target_pos.z);
        return false;
    }
    
    // 1. 计算肩关节角度（水平旋转）
    float shoulder_angle = atan2(target_pos.y, target_pos.x) * 180.0f / M_PI;
    
    // 2. 计算在XZ平面的目标距离
    float r = sqrt(target_pos.x * target_pos.x + target_pos.y * target_pos.y);
    float z = target_pos.z;
    
    // 3. 简化的二连杆逆运动学（暂不考虑腕关节影响）
    float d = sqrt(r * r + z * z);  // 到目标的直线距离
    
    // 余弦定理计算肘关节角度
    float cos_elbow = (l1_ * l1_ + l2_ * l2_ - d * d) / (2.0f * l1_ * l2_);
    
    // 检查是否有解
    if (cos_elbow < -1.0f || cos_elbow > 1.0f) {
        LOG_WARN("No IK solution for target distance %.1f", d);
        return false;
    }
    
    float elbow_angle = acos(cos_elbow) * 180.0f / M_PI;
    
    // 计算肩关节俯仰角
    float alpha = atan2(z, r);
    float beta = acos((l1_ * l1_ + d * d - l2_ * l2_) / (2.0f * l1_ * d));
    float shoulder_pitch = (alpha + beta) * 180.0f / M_PI;
    
    // 4. 腕关节角度（简化处理：保持水平）
    float wrist_angle = 180.0f - shoulder_pitch - elbow_angle;
    
    solution_out.shoulder = shoulder_angle;
    solution_out.elbow = shoulder_pitch;
    solution_out.wrist = wrist_angle;
    
    LOG_INFO("IK solution: S=%.1f E=%.1f W=%.1f", 
             shoulder_angle, shoulder_pitch, wrist_angle);
    
    return true;
}

float ArmController::clampAngle(float angle, float min_angle, float max_angle) {
    if (angle < min_angle) return min_angle;
    if (angle > max_angle) return max_angle;
    return angle;
}

float ArmController::interpolate(float start, float end, float t) {
    return start + (end - start) * t;
}

void ArmController::setServoAngle(ArmServoID servo_id, float angle) {
    // TODO: 集成实际的舵机驱动
    // 在ESP32环境下，这里应该调用ServoDriver或通过硬件驱动设置PWM
    
#ifdef ESP_PLATFORM
    // 示例：调用硬件驱动
    // servo_driver_->setAngle(servo_id, angle);
    LOG_INFO("Setting servo %d to %.1f degrees", servo_id, angle);
#else
    // Mock模式
    printf("[ARM] Servo %d -> %.1f degrees\n", servo_id, angle);
#endif
}
