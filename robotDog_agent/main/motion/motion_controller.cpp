/**
 * @file motion_controller.cpp
 * @brief 运动控制器实现
 */

#include "motion_controller.h"
#include <stdio.h>
#include <math.h>
#include <algorithm>

// ===== 机械参数(mm) =====
const float SHOULDER_LENGTH = 50.0f;   // 大腿长度
const float ELBOW_LENGTH = 80.0f;      // 小腿长度
const float BODY_WIDTH = 140.0f;       // 机身宽度
const float BODY_LENGTH = 180.0f;      // 机身长度
const float DEFAULT_BODY_HEIGHT = 120.0f;

// ===== 步态参数 =====
const float DEFAULT_GAIT_FREQ = 1.0f;      // 步频 1Hz
const float DEFAULT_STRIDE_LENGTH = 80.0f; // 步长 80mm
const float DEFAULT_STEP_HEIGHT = 30.0f;   // 抬腿高度 30mm

// ===== 构造和析构 =====

MotionController::MotionController() :
    servo_(NULL),
    imu_(NULL),
    is_initialized_(false),
    gait_phase_(0.0f),
    gait_frequency_(DEFAULT_GAIT_FREQ),
    stride_length_(DEFAULT_STRIDE_LENGTH),
    step_height_(DEFAULT_STEP_HEIGHT),
    body_height_(DEFAULT_BODY_HEIGHT)
{
}

MotionController::~MotionController() {
}

// ===== 初始化 =====

bool MotionController::init(ServoDriver* servo, IMUDriver* imu) {
    if (!servo) {
        printf("[Motion] 错误: 舵机驱动为空\n");
        return false;
    }
    
    servo_ = servo;
    imu_ = imu;
    
    // 初始化状态
    state_.current_gait = GaitType::STAND;
    state_.is_moving = false;
    state_.is_stable = true;
    state_.battery_level = 1.0f;
    
    gait_phase_ = 0.0f;
    
    is_initialized_ = true;
    
    printf("[Motion] 运动控制器初始化完成\n");
    return true;
}

// ===== 高级运动控制 =====

bool MotionController::stand(float height) {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 站立: 高度=%.1fmm\n", height);
    
    body_height_ = std::max(80.0f, std::min(150.0f, height));
    state_.current_gait = GaitType::STAND;
    state_.is_moving = false;
    
    // 设置所有腿到站立位置
    for (int i = 0; i < 4; i++) {
        Point3D foot_pos = standTrajectory((LegID)i);
        setLegPosition((LegID)i, foot_pos);
    }
    
    return true;
}

bool MotionController::sit() {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 坐下\n");
    
    state_.current_gait = GaitType::SIT;
    state_.is_moving = false;
    
    // 设置所有腿到坐姿
    for (int i = 0; i < 4; i++) {
        Point3D foot_pos = sitTrajectory((LegID)i);
        setLegPosition((LegID)i, foot_pos);
    }
    
    return true;
}

bool MotionController::lie() {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 躺下\n");
    
    state_.current_gait = GaitType::LIE;
    state_.is_moving = false;
    
    // 所有腿完全收缩
    LegAngles lie_angles(45, 135, 135);
    for (int i = 0; i < 4; i++) {
        setLegAngles((LegID)i, lie_angles);
    }
    
    return true;
}

bool MotionController::walk(float speed, float direction) {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 行走: 速度=%.2f, 方向=%.1f°\n", speed, direction);
    
    state_.current_gait = GaitType::TROT;
    state_.is_moving = true;
    state_.linear_velocity = speed;
    
    // 调整步频和步长
    gait_frequency_ = DEFAULT_GAIT_FREQ * std::max(0.1f, std::min(2.0f, speed));
    
    return true;
}

bool MotionController::turn(float rate) {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 转向: 速率=%.2f\n", rate);
    
    state_.current_gait = GaitType::TROT;
    state_.is_moving = true;
    state_.angular_velocity = rate;
    
    return true;
}

bool MotionController::stop() {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 停止\n");
    
    state_.current_gait = GaitType::STAND;
    state_.is_moving = false;
    state_.linear_velocity = 0;
    state_.angular_velocity = 0;
    
    return stand(body_height_);
}

bool MotionController::moveTo(const Point3D& target, float heading) {
    if (!is_initialized_) {
        return false;
    }
    
    printf("[Motion] 移动到: (%.1f, %.1f, %.1f), 朝向=%.1f°\n",
           target.x, target.y, target.z, heading);
    
    // TODO: 实现完整的导航逻辑
    // 这里简化为直接行走
    return walk(0.5f, 0.0f);
}

bool MotionController::executeCommand(const MotionCommand& cmd) {
    if (cmd.type == MotionCommand::POSE) {
        setGait(cmd.gait);
        
        if (cmd.gait == GaitType::STAND) {
            return stand(body_height_);
        } else if (cmd.gait == GaitType::SIT) {
            return sit();
        } else if (cmd.gait == GaitType::LIE) {
            return lie();
        }
    } else if (cmd.type == MotionCommand::VELOCITY) {
        if (cmd.linear_velocity > 0) {
            return walk(cmd.linear_velocity, cmd.direction);
        } else if (cmd.angular_velocity != 0) {
            return turn(cmd.angular_velocity);
        } else {
            return stop();
        }
    } else if (cmd.type == MotionCommand::POSITION) {
        return moveTo(cmd.target_position, cmd.target_heading);
    }
    
    return false;
}

// ===== 步态控制 =====

void MotionController::setGait(GaitType gait) {
    state_.current_gait = gait;
    gait_phase_ = 0.0f;
}

void MotionController::setGaitFrequency(float freq) {
    gait_frequency_ = std::max(0.1f, std::min(3.0f, freq));
}

void MotionController::setStrideLength(float length) {
    stride_length_ = std::max(20.0f, std::min(120.0f, length));
}

void MotionController::setStepHeight(float height) {
    step_height_ = std::max(10.0f, std::min(60.0f, height));
}

void MotionController::update(float dt) {
    if (!is_initialized_) {
        return;
    }
    
    // 性能优化: 减少不必要的计算
    if (!state_.is_moving && state_.current_gait != GaitType::TROT) {
        return;  // 非移动状态且非步态控制,跳过更新
    }
    
    // 更新步态相位
    if (state_.is_moving && state_.current_gait == GaitType::TROT) {
        gait_phase_ += gait_frequency_ * dt;
        if (gait_phase_ >= 1.0f) {
            gait_phase_ -= 1.0f;
        }
        
        // 性能优化: 预计算轨迹,批量更新
        Point3D foot_positions[4];
        for (int i = 0; i < 4; i++) {
            foot_positions[i] = trotTrajectory((LegID)i, gait_phase_);
        }
        
        // 批量设置足端位置(减少函数调用开销)
        for (int i = 0; i < 4; i++) {
            setLegPosition((LegID)i, foot_positions[i]);
        }
    }
    
    // 性能优化: 降低平衡控制频率(20Hz而非50Hz)
    static int balance_counter = 0;
    if (imu_ && (++balance_counter % 3 == 0)) {  // 每3次更新一次平衡
        updateBalance();
    }
    
    // 性能优化: 降低稳定性检查频率(10Hz)
    static int stability_counter = 0;
    if (++stability_counter % 5 == 0) {  // 每5次更新一次稳定性
        checkStability();
    }
}

// ===== 状态查询 =====

MotionState MotionController::getState() const {
    return state_;
}

// ===== 低级控制 =====

bool MotionController::setLegPosition(LegID leg, const Point3D& position) {
    if (!is_initialized_) {
        return false;
    }
    
    // 逆运动学解算
    LegAngles angles;
    if (!inverseKinematics(leg, position, angles)) {
        printf("[Motion] 警告: IK失败 leg=%d\n", (int)leg);
        return false;
    }
    
    return setLegAngles(leg, angles);
}

bool MotionController::setLegAngles(LegID leg, const LegAngles& angles) {
    if (!is_initialized_ || !servo_) {
        return false;
    }
    
    // 转换为舵机ID
    ServoID shoulder, elbow, wrist;
    legToServoIDs(leg, shoulder, elbow, wrist);
    
    // 设置舵机角度
    servo_->setAngle(shoulder, angles.shoulder, 0);
    servo_->setAngle(elbow, angles.elbow, 0);
    servo_->setAngle(wrist, angles.wrist, 0);
    
    return true;
}

bool MotionController::setAllLegAngles(const LegAngles angles[4]) {
    bool success = true;
    
    for (int i = 0; i < 4; i++) {
        if (!setLegAngles((LegID)i, angles[i])) {
            success = false;
        }
    }
    
    return success;
}

// ===== 安全功能 =====

void MotionController::emergencyStop() {
    printf("[Motion] 紧急停止!\n");
    
    state_.is_moving = false;
    state_.linear_velocity = 0;
    state_.angular_velocity = 0;
    
    if (servo_) {
        servo_->emergencyStop();
    }
}

bool MotionController::home() {
    printf("[Motion] 归位\n");
    
    if (!is_initialized_ || !servo_) {
        return false;
    }
    
    return servo_->homeAll();
}

bool MotionController::selfTest() {
    printf("[Motion] 执行自检...\n");
    
    if (!is_initialized_) {
        printf("[Motion] 自检失败: 未初始化\n");
        return false;
    }
    
    // 测试站立
    if (!stand(120.0f)) {
        printf("[Motion] 自检失败: 无法站立\n");
        return false;
    }
    
    printf("[Motion] 自检通过\n");
    return true;
}

// ===== 步态算法 =====

Point3D MotionController::standTrajectory(LegID leg) {
    Point3D offset = getLegOffset(leg);
    Point3D foot;
    
    foot.x = offset.x;
    foot.y = offset.y;
    foot.z = -body_height_;
    
    return foot;
}

Point3D MotionController::trotTrajectory(LegID leg, float phase) {
    Point3D offset = getLegOffset(leg);
    Point3D foot;
    
    // Trot步态: LF+RB一组, RF+LB一组
    bool swing = isSwingPhase(leg, phase);
    
    // 计算局部相位
    float local_phase = phase;
    if (leg == LEG_LF || leg == LEG_RB) {
        local_phase = phase;
    } else {
        local_phase = phase + 0.5f;
        if (local_phase >= 1.0f) {
            local_phase -= 1.0f;
        }
    }
    
    // 摆动相或支撑相
    if (swing) {
        // 摆动相: 前摆+抬腿
        float swing_progress = local_phase * 2.0f;  // [0, 1]
        
        float x_offset = stride_length_ * (swing_progress - 0.5f);
        float z_lift = step_height_ * parabolicCurve(swing_progress);
        
        foot.x = offset.x + x_offset;
        foot.y = offset.y;
        foot.z = -body_height_ + z_lift;
    } else {
        // 支撑相: 后退
        float support_progress = (local_phase - 0.5f) * 2.0f;  // [0, 1]
        
        float x_offset = stride_length_ * (0.5f - support_progress);
        
        foot.x = offset.x + x_offset;
        foot.y = offset.y;
        foot.z = -body_height_;
    }
    
    // 应用转向
    if (state_.angular_velocity != 0) {
        float turn_factor = 1.0f;
        
        if (leg == LEG_LF || leg == LEG_LB) {
            // 左侧腿
            turn_factor = 1.0f - fabsf(state_.angular_velocity) * 0.3f;
        } else {
            // 右侧腿
            turn_factor = 1.0f + fabsf(state_.angular_velocity) * 0.3f;
        }
        
        foot.x *= turn_factor;
    }
    
    return foot;
}

Point3D MotionController::sitTrajectory(LegID leg) {
    Point3D offset = getLegOffset(leg);
    Point3D foot;
    
    foot.x = offset.x;
    foot.y = offset.y;
    
    // 后腿蹲下
    if (leg == LEG_LB || leg == LEG_RB) {
        foot.z = -body_height_ * 0.5f;
    } else {
        foot.z = -body_height_;
    }
    
    return foot;
}

bool MotionController::isSwingPhase(LegID leg, float phase) {
    // Trot步态: LF+RB一组 在前半周期摆动
    if (leg == LEG_LF || leg == LEG_RB) {
        return phase < 0.5f;
    } else {
        return phase >= 0.5f;
    }
}

float MotionController::parabolicCurve(float t) {
    // 抛物线: y = -4(t-0.5)^2 + 1
    return -4.0f * (t - 0.5f) * (t - 0.5f) + 1.0f;
}

// ===== 逆运动学 =====

bool MotionController::inverseKinematics(LegID leg, const Point3D& target_pos,
                                         LegAngles& result) {
    // 简化的2D逆运动学(XZ平面)
    float x = target_pos.x;
    float z = target_pos.z;
    
    // 计算到目标的距离
    float r = sqrtf(x * x + z * z);
    
    // 检查是否在工作空间内
    float max_reach = SHOULDER_LENGTH + ELBOW_LENGTH;
    float min_reach = fabsf(SHOULDER_LENGTH - ELBOW_LENGTH);
    
    if (r > max_reach || r < min_reach) {
        // 超出工作空间,截断到边界
        if (r > max_reach) {
            r = max_reach - 5.0f;  // 留5mm余量
        } else {
            r = min_reach + 5.0f;
        }
    }
    
    // 余弦定理求肘关节角度
    float cos_elbow = (SHOULDER_LENGTH * SHOULDER_LENGTH + 
                       ELBOW_LENGTH * ELBOW_LENGTH - r * r) /
                      (2.0f * SHOULDER_LENGTH * ELBOW_LENGTH);
    
    cos_elbow = std::max(-1.0f, std::min(1.0f, cos_elbow));  // 限制范围
    float elbow_angle = acosf(cos_elbow) * 180.0f / M_PI;
    
    // 求肩关节角度
    float alpha = atan2f(-z, x) * 180.0f / M_PI;
    
    float cos_beta = (SHOULDER_LENGTH * SHOULDER_LENGTH + r * r - 
                     ELBOW_LENGTH * ELBOW_LENGTH) /
                    (2.0f * SHOULDER_LENGTH * r);
    cos_beta = std::max(-1.0f, std::min(1.0f, cos_beta));
    float beta = acosf(cos_beta) * 180.0f / M_PI;
    
    float shoulder_angle = alpha + beta;
    
    // 腕关节保持水平
    float wrist_angle = 180.0f - elbow_angle;
    
    // 限制角度范围
    result.shoulder = clampAngle(shoulder_angle, 0, 180);
    result.elbow = clampAngle(elbow_angle, 0, 180);
    result.wrist = clampAngle(wrist_angle, 0, 180);
    
    return true;
}

Point3D MotionController::getLegOffset(LegID leg) {
    Point3D offset;
    
    float half_width = BODY_WIDTH / 2.0f;
    float half_length = BODY_LENGTH / 2.0f;
    
    if (leg == LEG_LF) {
        offset.x = half_length;
        offset.y = half_width;
    } else if (leg == LEG_RF) {
        offset.x = half_length;
        offset.y = -half_width;
    } else if (leg == LEG_LB) {
        offset.x = -half_length;
        offset.y = half_width;
    } else {  // LEG_RB
        offset.x = -half_length;
        offset.y = -half_width;
    }
    
    offset.z = 0;
    return offset;
}

// ===== 平衡控制 =====

void MotionController::updateBalance() {
    if (!imu_) {
        return;
    }
    
    IMUAttitude attitude;
    if (!imu_->readAttitude(attitude)) {
        return;
    }
    
    // TODO: 实现完整的平衡控制算法
    // 根据俯仰角和横滚角调整足端位置
    
    // 简化版:仅检测跌倒
    if (imu_->isFallen()) {
        printf("[Motion] 警告: 检测到跌倒!\n");
        state_.is_stable = false;
        emergencyStop();
    }
}

void MotionController::checkStability() {
    if (!imu_) {
        state_.is_stable = true;
        return;
    }
    
    state_.is_stable = imu_->isStable(15.0f, 15.0f);
}

// ===== 辅助函数 =====

void MotionController::legToServoIDs(LegID leg, ServoID& shoulder, 
                                     ServoID& elbow, ServoID& wrist) {
    if (leg == LEG_LF) {
        shoulder = ServoID::LF_SHOULDER;
        elbow = ServoID::LF_ELBOW;
        wrist = ServoID::LF_WRIST;
    } else if (leg == LEG_RF) {
        shoulder = ServoID::RF_SHOULDER;
        elbow = ServoID::RF_ELBOW;
        wrist = ServoID::RF_WRIST;
    } else if (leg == LEG_LB) {
        shoulder = ServoID::LB_SHOULDER;
        elbow = ServoID::LB_ELBOW;
        wrist = ServoID::LB_WRIST;
    } else {  // LEG_RB
        shoulder = ServoID::RB_SHOULDER;
        elbow = ServoID::RB_ELBOW;
        wrist = ServoID::RB_WRIST;
    }
}

float MotionController::clampAngle(float angle, float min_val, float max_val) {
    return std::max(min_val, std::min(max_val, angle));
}

float MotionController::lerp(float a, float b, float t) {
    return a + (b - a) * t;
}
