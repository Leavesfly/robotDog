#ifndef KINEMATICS_H
#define KINEMATICS_H

#include <cmath>

// 3D点结构
struct Point3D {
    float x, y, z;
    
    Point3D() : x(0), y(0), z(0) {}
    Point3D(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}
};

// 关节角度
struct JointAngles {
    float hip;    // 髋关节 (度)
    float thigh;  // 大腿 (度)
    float calf;   // 小腿 (度)
    
    JointAngles() : hip(0), thigh(0), calf(0) {}
    JointAngles(float h, float t, float c) : hip(h), thigh(t), calf(c) {}
};

// 腿部ID
enum LegID {
    LEG_FL = 0,  // Front Left
    LEG_FR = 1,  // Front Right
    LEG_RL = 2,  // Rear Left
    LEG_RR = 3   // Rear Right
};

class Kinematics {
public:
    Kinematics(float l1, float l2);
    
    // 正运动学: 关节角度 -> 足端位置
    Point3D forwardKinematics(const JointAngles& angles);
    
    // 逆运动学: 足端位置 -> 关节角度
    JointAngles inverseKinematics(const Point3D& foot_pos);
    
    // 获取腿部安装位置偏移
    static Point3D getLegOffset(LegID leg);
    
    // 检查目标位置是否可达
    bool isReachable(const Point3D& foot_pos);
    
private:
    float l1_;  // 大腿长度
    float l2_;  // 小腿长度
};

#endif // KINEMATICS_H
