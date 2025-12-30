#include "gait_controller.h"
#include "../config.h"
#include <cmath>

// 默认参数（从config.h读取）
#ifndef BODY_HEIGHT
#define BODY_HEIGHT 120.0f
#endif
#ifndef STRIDE_LENGTH
#define STRIDE_LENGTH 80.0f
#endif
#ifndef STEP_HEIGHT
#define STEP_HEIGHT 30.0f
#endif
#ifndef DEFAULT_GAIT_FREQ
#define DEFAULT_GAIT_FREQ 1.0f
#endif

GaitController::GaitController() 
    : current_gait_(GAIT_STAND), current_pose_(POSE_STAND), 
      body_height_(BODY_HEIGHT) {
}

void GaitController::init() {
    params_.frequency = DEFAULT_GAIT_FREQ;
    params_.stride_length = STRIDE_LENGTH;
    params_.step_height = STEP_HEIGHT;
    params_.phase = 0;
    params_.running = false;
}

void GaitController::setGait(GaitType type) {
    current_gait_ = type;
}

void GaitController::setPose(Pose pose) {
    current_pose_ = pose;
    params_.running = false;
}

void GaitController::update(float dt) {
    if (!params_.running && current_gait_ != GAIT_STAND) {
        return;
    }
    
    // 更新相位
    params_.phase += params_.frequency * dt;
    if (params_.phase >= 1.0f) {
        params_.phase -= 1.0f;
    }
}

Point3D GaitController::getFootPosition(LegID leg) {
    switch (current_gait_) {
        case GAIT_TROT:
            return trotTrajectory(leg, params_.phase);
        case GAIT_STAND:
            return standPosition(leg);
        default:
            return standPosition(leg);
    }
}

bool GaitController::isSwingPhase(LegID leg, float phase) {
    // Trot步态: FL+RR一组, FR+RL一组
    if (leg == LEG_FL || leg == LEG_RR) {
        return phase < 0.5f;
    } else {
        return phase >= 0.5f;
    }
}

float GaitController::parabolicTrajectory(float t) {
    // 抛物线: y = -4(t-0.5)^2 + 1
    return -4.0f * (t - 0.5f) * (t - 0.5f) + 1.0f;
}

Point3D GaitController::trotTrajectory(LegID leg, float phase) {
    Point3D offset = Kinematics::getLegOffset(leg);
    Point3D foot;
    
    bool swing = isSwingPhase(leg, phase);
    float local_phase = swing ? (phase * 2.0f) : ((phase - 0.5f) * 2.0f);
    if (leg == LEG_FR || leg == LEG_RL) {
        local_phase = swing ? ((phase - 0.5f) * 2.0f) : (phase * 2.0f);
    }
    
    if (swing) {
        // 摆动相: 抛物线轨迹
        float x_offset = params_.stride_length * (local_phase - 0.5f);
        float z_lift = params_.step_height * parabolicTrajectory(local_phase);
        
        foot.x = offset.x + x_offset;
        foot.y = offset.y;
        foot.z = -body_height_ + z_lift;
    } else {
        // 支撑相: 直线后退
        float x_offset = params_.stride_length * (0.5f - local_phase);
        
        foot.x = offset.x + x_offset;
        foot.y = offset.y;
        foot.z = -body_height_;
    }
    
    // 应用转向
    if (params_.turn_rate != 0) {
        float turn_factor = (leg == LEG_FL || leg == LEG_RL) ? 
                           (1.0f - fabsf(params_.turn_rate) * 0.3f) :
                           (1.0f + fabsf(params_.turn_rate) * 0.3f);
        foot.x *= turn_factor;
    }
    
    return foot;
}

Point3D GaitController::standPosition(LegID leg) {
    Point3D offset = Kinematics::getLegOffset(leg);
    Point3D foot;
    
    foot.x = offset.x;
    foot.y = offset.y;
    foot.z = -body_height_;
    
    return foot;
}

Point3D GaitController::sitPosition(LegID leg) {
    Point3D offset = Kinematics::getLegOffset(leg);
    Point3D foot;
    
    foot.x = offset.x;
    foot.y = offset.y;
    
    // 后腿蹲下
    if (leg == LEG_RL || leg == LEG_RR) {
        foot.z = -body_height_ * 0.5f;
    } else {
        foot.z = -body_height_;
    }
    
    return foot;
}

void GaitController::move(float speed, float direction) {
    params_.frequency = speed;
    params_.direction = direction;
    params_.running = true;
    current_gait_ = GAIT_TROT;
}

void GaitController::turn(float rate) {
    params_.turn_rate = rate;
    params_.running = true;
    current_gait_ = GAIT_TROT;
}

void GaitController::stop() {
    params_.running = false;
    current_gait_ = GAIT_STAND;
}
