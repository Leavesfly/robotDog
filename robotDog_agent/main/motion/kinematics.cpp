#include "kinematics.h"
#include "../config.h"
#include <cmath>

// 默认腿部参数（可从config.h读取）
#ifndef LEG_L1
#define LEG_L1 40.0f
#endif
#ifndef LEG_L2
#define LEG_L2 80.0f
#endif

// 默认腿部位置偏移
#ifndef LEG_FL_X
#define LEG_FL_X  60.0f
#define LEG_FL_Y  50.0f
#define LEG_FR_X  60.0f
#define LEG_FR_Y -50.0f
#define LEG_RL_X -60.0f
#define LEG_RL_Y  50.0f
#define LEG_RR_X -60.0f
#define LEG_RR_Y -50.0f
#endif

Kinematics::Kinematics(float l1, float l2) : l1_(l1), l2_(l2) {
}

Point3D Kinematics::forwardKinematics(const JointAngles& angles) {
    // 转换为弧度
    float hip_rad = angles.hip * M_PI / 180.0f;
    float thigh_rad = angles.thigh * M_PI / 180.0f;
    float calf_rad = angles.calf * M_PI / 180.0f;
    
    // 计算腿平面内的投影
    float L = l1_ * cosf(thigh_rad) + l2_ * cosf(thigh_rad + calf_rad);
    float H = l1_ * sinf(thigh_rad) + l2_ * sinf(thigh_rad + calf_rad);
    
    Point3D foot;
    foot.x = L * cosf(hip_rad);
    foot.y = L * sinf(hip_rad);
    foot.z = -H;  // 向下为负
    
    return foot;
}

JointAngles Kinematics::inverseKinematics(const Point3D& foot_pos) {
    JointAngles angles;
    
    // 1. 髋关节角度
    angles.hip = atan2f(foot_pos.y, foot_pos.x) * 180.0f / M_PI;
    
    // 2. 腿平面内的投影长度
    float L_proj = sqrtf(foot_pos.x * foot_pos.x + foot_pos.y * foot_pos.y);
    float H = -foot_pos.z;
    
    // 3. 足端到髋关节的距离
    float D = sqrtf(L_proj * L_proj + H * H);
    
    // 检查是否可达
    if (D > l1_ + l2_) {
        D = l1_ + l2_;
    }
    if (D < fabsf(l1_ - l2_)) {
        D = fabsf(l1_ - l2_);
    }
    
    // 4. 使用余弦定理计算大腿角度
    float cos_thigh = (l1_*l1_ + D*D - l2_*l2_) / (2 * l1_ * D);
    if (cos_thigh > 1.0f) cos_thigh = 1.0f;
    if (cos_thigh < -1.0f) cos_thigh = -1.0f;
    
    float alpha = acosf(cos_thigh);
    float beta = atan2f(H, L_proj);
    angles.thigh = (beta - alpha) * 180.0f / M_PI;
    
    // 5. 计算小腿角度
    float cos_calf = (l1_*l1_ + l2_*l2_ - D*D) / (2 * l1_ * l2_);
    if (cos_calf > 1.0f) cos_calf = 1.0f;
    if (cos_calf < -1.0f) cos_calf = -1.0f;
    
    angles.calf = acosf(cos_calf) * 180.0f / M_PI - 180.0f;
    
    return angles;
}

Point3D Kinematics::getLegOffset(LegID leg) {
    Point3D offset;
    
    switch(leg) {
        case LEG_FL:
            offset.x = LEG_FL_X;
            offset.y = LEG_FL_Y;
            break;
        case LEG_FR:
            offset.x = LEG_FR_X;
            offset.y = LEG_FR_Y;
            break;
        case LEG_RL:
            offset.x = LEG_RL_X;
            offset.y = LEG_RL_Y;
            break;
        case LEG_RR:
            offset.x = LEG_RR_X;
            offset.y = LEG_RR_Y;
            break;
    }
    offset.z = 0;
    
    return offset;
}

bool Kinematics::isReachable(const Point3D& foot_pos) {
    float L_proj = sqrtf(foot_pos.x * foot_pos.x + foot_pos.y * foot_pos.y);
    float H = -foot_pos.z;
    float D = sqrtf(L_proj * L_proj + H * H);
    
    return (D <= l1_ + l2_) && (D >= fabsf(l1_ - l2_));
}
