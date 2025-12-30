#ifndef GAIT_CONTROLLER_H
#define GAIT_CONTROLLER_H

#include "kinematics.h"

// 步态类型
enum GaitType {
    GAIT_TROT,   // 对角步态
    GAIT_WALK,   // 行走步态
    GAIT_STAND   // 站立
};

// 姿态
enum Pose {
    POSE_STAND,
    POSE_SIT,
    POSE_LIE,
    POSE_CUSTOM
};

// 步态参数
struct GaitParams {
    float phase;         // 步态相位 0.0-1.0
    float frequency;     // 步频 Hz
    float stride_length; // 步长 mm
    float step_height;   // 抬腿高度 mm
    float direction;     // 方向角度 0-360
    float turn_rate;     // 转向速率 -1.0~1.0
    bool running;
    
    GaitParams() : phase(0), frequency(1.0f), stride_length(80.0f),
                   step_height(30.0f), direction(0), turn_rate(0), 
                   running(false) {}
};

class GaitController {
public:
    GaitController();
    
    // 初始化
    void init();
    
    // 设置步态类型
    void setGait(GaitType type);
    
    // 设置姿态
    void setPose(Pose pose);
    
    // 更新步态 (在控制循环中调用)
    void update(float dt);
    
    // 获取指定腿的目标足端位置
    Point3D getFootPosition(LegID leg);
    
    // 移动控制
    void move(float speed, float direction);
    void turn(float rate);
    void stop();
    
    // 设置步态参数
    void setFrequency(float freq) { params_.frequency = freq; }
    void setStrideLength(float len) { params_.stride_length = len; }
    void setStepHeight(float h) { params_.step_height = h; }
    
    // 获取当前相位
    float getPhase() const { return params_.phase; }
    
private:
    GaitType current_gait_;
    Pose current_pose_;
    GaitParams params_;
    float body_height_;
    
    // Trot步态轨迹生成
    Point3D trotTrajectory(LegID leg, float phase);
    
    // 站立姿态
    Point3D standPosition(LegID leg);
    
    // 坐姿
    Point3D sitPosition(LegID leg);
    
    // 判断腿是否处于摆动相
    bool isSwingPhase(LegID leg, float phase);
    
    // 抛物线轨迹
    float parabolicTrajectory(float t);
};

#endif // GAIT_CONTROLLER_H
