/**
 * @file motion_integration_example.cpp
 * @brief 运动学与步态控制集成示例
 * 
 * 演示如何使用新补充的kinematics和gait_controller模块
 */

#include "../src/motion/kinematics.h"
#include "../src/motion/gait_controller.h"
#include "../src/hardware/servo_driver.h"
#include <stdio.h>

// ===== 配置参数 =====
const float LEG_L1 = 40.0f;  // 大腿长度 (mm)
const float LEG_L2 = 80.0f;  // 小腿长度 (mm)
const float CONTROL_FREQ = 50.0f;  // 控制频率 (Hz)
const float DELTA_T = 1.0f / CONTROL_FREQ;  // 时间步长 (s)

/**
 * @brief 运动学测试示例
 */
void example_kinematics_test() {
    printf("===== 运动学测试 =====\n");
    
    // 创建运动学对象
    Kinematics kinematics(LEG_L1, LEG_L2);
    
    // 示例1: 逆运动学 - 目标位置 -> 关节角度
    Point3D target_pos(60.0f, 50.0f, -120.0f);
    
    // 检查是否可达
    if (kinematics.isReachable(target_pos)) {
        printf("目标位置可达: (%.1f, %.1f, %.1f)\n", 
               target_pos.x, target_pos.y, target_pos.z);
        
        // 计算逆运动学
        JointAngles angles = kinematics.inverseKinematics(target_pos);
        printf("关节角度: hip=%.2f°, thigh=%.2f°, calf=%.2f°\n",
               angles.hip, angles.thigh, angles.calf);
        
        // 示例2: 正运动学验证 - 关节角度 -> 位置
        Point3D verify_pos = kinematics.forwardKinematics(angles);
        printf("验证位置: (%.1f, %.1f, %.1f)\n",
               verify_pos.x, verify_pos.y, verify_pos.z);
    } else {
        printf("目标位置不可达!\n");
    }
    
    // 示例3: 获取腿部偏移
    Point3D offset_fl = Kinematics::getLegOffset(LEG_FL);
    printf("前左腿偏移: (%.1f, %.1f, %.1f)\n\n",
           offset_fl.x, offset_fl.y, offset_fl.z);
}

/**
 * @brief 步态控制示例
 */
void example_gait_control() {
    printf("===== 步态控制示例 =====\n");
    
    // 创建步态控制器
    GaitController gait;
    gait.init();
    
    // 设置步态参数
    gait.setFrequency(1.0f);      // 1 Hz 步频
    gait.setStrideLength(80.0f);  // 80mm 步长
    gait.setStepHeight(30.0f);    // 30mm 抬腿高度
    
    // 示例1: 站立姿态
    printf("\n1. 站立姿态\n");
    gait.setPose(POSE_STAND);
    for (int leg = LEG_FL; leg <= LEG_RR; leg++) {
        Point3D pos = gait.getFootPosition((LegID)leg);
        printf("  腿%d: (%.1f, %.1f, %.1f)\n", leg, pos.x, pos.y, pos.z);
    }
    
    // 示例2: 前进步态（模拟5个控制周期）
    printf("\n2. 前进步态 (5个周期)\n");
    gait.move(1.0f, 0.0f);  // 速度1.0, 方向0度
    
    for (int i = 0; i < 5; i++) {
        gait.update(DELTA_T);
        float phase = gait.getPhase();
        printf("  周期%d (相位=%.2f):\n", i+1, phase);
        
        for (int leg = LEG_FL; leg <= LEG_RR; leg++) {
            Point3D pos = gait.getFootPosition((LegID)leg);
            printf("    腿%d: (%.1f, %.1f, %.1f)\n", leg, pos.x, pos.y, pos.z);
        }
    }
    
    // 示例3: 转向
    printf("\n3. 转向步态\n");
    gait.turn(0.5f);  // 转向速率 0.5
    gait.update(DELTA_T);
    printf("  转向相位=%.2f\n", gait.getPhase());
    
    // 停止
    gait.stop();
    printf("\n步态已停止\n\n");
}

/**
 * @brief 完整集成示例 - 步态控制 + 运动学 + 舵机驱动
 */
void example_full_integration() {
    printf("===== 完整集成示例 =====\n");
    
    // 1. 初始化模块
    Kinematics kinematics(LEG_L1, LEG_L2);
    GaitController gait;
    ServoDriver servo;
    
    gait.init();
    
    // 初始化舵机驱动
    PCA9685Config servo_config;
    servo_config.i2c_address = 0x40;  // PCA9685 I2C地址
    servo_config.i2c_sda_pin = 21;    // SDA引脚
    servo_config.i2c_scl_pin = 22;    // SCL引脚
    servo_config.i2c_freq_hz = 400000; // I2C频率
    servo_config.pwm_freq_hz = 50;    // PWM频率 (50Hz适用于舵机)
    
    if (!servo.init(servo_config)) {
        printf("⚠️  舵机初始化失败，使用模拟模式\n");
    } else {
        printf("✅ 舵机初始化成功\n");
        // 舵机全部归位
        servo.homeAll();
    }
    
    // 2. 设置行走参数
    gait.move(1.0f, 0.0f);
    
    // 3. 控制循环（模拟10个周期）
    printf("开始行走控制循环...常n");
    for (int cycle = 0; cycle < 10; cycle++) {
        // 更新步态
        gait.update(DELTA_T);
            
        // 对每条腿进行控制
        for (int leg_id = LEG_FL; leg_id <= LEG_RR; leg_id++) {
            LegID leg = (LegID)leg_id;
                
            // 获取目标足端位置
            Point3D foot_pos = gait.getFootPosition(leg);
                
            // 计算关节角度
            JointAngles angles = kinematics.inverseKinematics(foot_pos);
                
            // 发送到舵机（3个舵机/腿）
            if (servo.isInitialized()) {
                int servo_base = leg_id * 3;
                servo.setAngle((ServoID)(servo_base + 0), angles.hip);
                servo.setAngle((ServoID)(servo_base + 1), angles.thigh);
                servo.setAngle((ServoID)(servo_base + 2), angles.calf);
            }
                
            if (cycle % 5 == 0) {  // 每5个周期打印一次
                printf("  周期%d 腿%d: pos(%.1f,%.1f,%.1f) -> angles(%.1f,%.1f,%.1f)常n",
                       cycle, leg_id, 
                       foot_pos.x, foot_pos.y, foot_pos.z,
                       angles.hip, angles.thigh, angles.calf);
            }
        }
    }
    
    gait.stop();
    printf("控制循环结束\n\n");
}

/**
 * @brief ReAct Agent集成示例
 */
void example_react_integration() {
    printf("===== ReAct Agent集成示例 =====\n");
    printf("演示如何在ReAct框架中使用运动控制\n\n");
    
    // 伪代码示例
    printf("// 在ExecutionLayer中集成:\n");
    printf("bool ExecutionLayer::executeMove(const Action& action) {\n");
    printf("    // 解析动作参数\n");
    printf("    float speed = action.parameters[\"speed\"];\n");
    printf("    float direction = action.parameters[\"direction\"];\n");
    printf("    \n");
    printf("    // 使用步态控制器\n");
    printf("    gait_controller_->move(speed, direction);\n");
    printf("    \n");
    printf("    // 控制循环\n");
    printf("    while (!isActionComplete()) {\n");
    printf("        gait_controller_->update(dt);\n");
    printf("        updateServos();  // 使用运动学计算\n");
    printf("    }\n");
    printf("    \n");
    printf("    return true;\n");
    printf("}\n\n");
}

/**
 * @brief 主函数
 */
int main() {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════╗\n");
    printf("║   robotDog_agent 运动控制模块使用示例                ║\n");
    printf("║   Kinematics + GaitController Integration            ║\n");
    printf("╚════════════════════════════════════════════════════════╝\n");
    printf("\n");
    
    // 运行示例
    example_kinematics_test();
    example_gait_control();
    example_full_integration();
    example_react_integration();
    
    printf("╔════════════════════════════════════════════════════════╗\n");
    printf("║   所有示例运行完成                                    ║\n");
    printf("╚════════════════════════════════════════════════════════╝\n");
    
    return 0;
}

/* 
 * 编译说明:
 * 
 * 1. 添加到CMakeLists.txt:
 *    "examples/motion_integration_example.cpp"
 * 
 * 2. 包含头文件目录:
 *    "src/motion"
 * 
 * 3. 编译命令 (ESP-IDF):
 *    idf.py build
 * 
 * 4. 运行:
 *    idf.py -p /dev/ttyUSB0 flash monitor
 */
