/**
 * @file hardware_integration_test.cpp
 * @brief 硬件集成测试 - 验证所有硬件驱动协同工作
 * 
 * 测试内容:
 * 1. 硬件初始化测试 (IMU + Camera + Servo + Display)
 * 2. 运动控制测试 (站立/行走/转向)
 * 3. 表情显示测试 (10种表情循环)
 * 4. 姿态感知测试 (IMU数据读取)
 * 5. 综合演示 (运动 + 显示 + 平衡)
 */

#include "../src/hardware/imu_driver.h"
#include "../src/hardware/camera_driver.h"
#include "../src/hardware/servo_driver.h"
#include "../src/hardware/display_driver.h"
#include "../src/motion/motion_controller.h"
#include "../src/config.h"

#include <stdio.h>
#include <unistd.h>

// 全局硬件实例
IMUDriver g_imu;
CameraDriver g_camera;
ServoDriver g_servo;
DisplayDriver g_display;
MotionController g_motion;

// ===== 测试函数 =====

/**
 * @brief 测试1: 硬件初始化
 */
bool test_hardware_init() {
    printf("\n=== 测试1: 硬件初始化 ===\n");
    
    bool all_success = true;
    
    // 1. 初始化IMU
    printf("[1/4] 初始化IMU...\n");
    IMUConfig imu_config;
    if (g_imu.init(imu_config)) {
        printf("  ✓ IMU初始化成功\n");
    } else {
        printf("  ✗ IMU初始化失败\n");
        all_success = false;
    }
    
    // 2. 初始化摄像头
    printf("[2/4] 初始化摄像头...\n");
    CameraConfig cam_config;
    cam_config.resolution = ImageResolution::VGA;
    cam_config.jpeg_quality = 12;
    if (g_camera.init(cam_config)) {
        printf("  ✓ 摄像头初始化成功 (640x480)\n");
    } else {
        printf("  ✗ 摄像头初始化失败\n");
        all_success = false;
    }
    
    // 3. 初始化舵机
    printf("[3/4] 初始化舵机驱动...\n");
    PCA9685Config servo_config;
    if (g_servo.init(servo_config)) {
        printf("  ✓ 舵机驱动初始化成功 (12通道)\n");
    } else {
        printf("  ✗ 舵机驱动初始化失败\n");
        all_success = false;
    }
    
    // 4. 初始化显示屏
    printf("[4/4] 初始化显示屏...\n");
    DisplayConfig display_config;
    if (g_display.init(display_config)) {
        printf("  ✓ 显示屏初始化成功 (128x64 OLED)\n");
    } else {
        printf("  ✗ 显示屏初始化失败\n");
        all_success = false;
    }
    
    // 5. 初始化运动控制器
    printf("[5/5] 初始化运动控制器...\n");
    if (g_motion.init(&g_servo, &g_imu)) {
        printf("  ✓ 运动控制器初始化成功\n");
    } else {
        printf("  ✗ 运动控制器初始化失败\n");
        all_success = false;
    }
    
    if (all_success) {
        printf("\n✓ 所有硬件初始化成功!\n");
        g_display.showBootScreen("Test v1.0");
    } else {
        printf("\n✗ 部分硬件初始化失败\n");
        g_display.showError("Init Failed");
    }
    
    sleep(2);
    return all_success;
}

/**
 * @brief 测试2: 显示屏表情测试
 */
void test_display_expressions() {
    printf("\n=== 测试2: 显示屏表情测试 ===\n");
    
    const Expression expressions[] = {
        Expression::HAPPY,
        Expression::SAD,
        Expression::NEUTRAL,
        Expression::ANGRY,
        Expression::SURPRISED,
        Expression::SLEEPING,
        Expression::THINKING,
        Expression::HEART,
        Expression::LISTENING,
        Expression::PROCESSING
    };
    
    const char* expr_names[] = {
        "开心", "难过", "中性", "生气", "惊讶",
        "睡觉", "思考", "爱心", "聆听", "处理中"
    };
    
    for (int i = 0; i < 10; i++) {
        printf("  显示表情: %s\n", expr_names[i]);
        g_display.showExpression(expressions[i]);
        sleep(1);
    }
    
    printf("✓ 表情测试完成\n");
}

/**
 * @brief 测试3: IMU姿态感知测试
 */
void test_imu_attitude() {
    printf("\n=== 测试3: IMU姿态感知测试 ===\n");
    
    g_display.showExpression(Expression::LISTENING);
    
    printf("  读取10次姿态数据...\n");
    for (int i = 0; i < 10; i++) {
        g_imu.update();  // 更新传感器融合
        
        IMUAttitude attitude;
        if (g_imu.readAttitude(attitude)) {
            printf("  [%d] 俯仰:%.1f° 横滚:%.1f° 偏航:%.1f°\n",
                   i + 1, attitude.pitch, attitude.roll, attitude.yaw);
            
            // 检查稳定性
            if (g_imu.isStable()) {
                printf("      状态: 稳定\n");
            } else {
                printf("      状态: 不稳定!\n");
            }
            
            // 检查跌倒
            if (g_imu.isFallen()) {
                printf("      警告: 检测到跌倒!\n");
                g_display.showError("Fallen!");
            }
        }
        
        usleep(100000);  // 100ms
    }
    
    printf("✓ IMU测试完成\n");
}

/**
 * @brief 测试4: 摄像头拍照测试
 */
void test_camera_capture() {
    printf("\n=== 测试4: 摄像头拍照测试 ===\n");
    
    g_display.showExpression(Expression::PROCESSING);
    
    printf("  拍摄5张照片...\n");
    for (int i = 0; i < 5; i++) {
        ImageData image;
        if (g_camera.capture(image)) {
            printf("  [%d] 拍摄成功: %dx%d, %zu bytes\n",
                   i + 1, image.width, image.height, image.size);
        } else {
            printf("  [%d] 拍摄失败\n", i + 1);
        }
        
        sleep(1);
    }
    
    // 获取统计信息
    CameraStats stats = g_camera.getStats();
    printf("  统计: 总拍摄%d次, 失败%d次\n", 
           stats.total_captures, stats.failed_captures);
    printf("  平均: 耗时%.0fms, 大小%.1fKB\n",
           stats.avg_capture_time_ms, stats.avg_image_size_kb);
    
    printf("✓ 摄像头测试完成\n");
}

/**
 * @brief 测试5: 运动控制基础测试
 */
void test_motion_basic() {
    printf("\n=== 测试5: 运动控制基础测试 ===\n");
    
    // 5.1 站立测试
    printf("  [1/4] 站立测试...\n");
    g_display.showStatus("Standing");
    if (g_motion.stand(120.0f)) {
        printf("    ✓ 站立成功 (高度120mm)\n");
    }
    sleep(2);
    
    // 5.2 坐下测试
    printf("  [2/4] 坐下测试...\n");
    g_display.showStatus("Sitting");
    if (g_motion.sit()) {
        printf("    ✓ 坐下成功\n");
    }
    sleep(2);
    
    // 5.3 躺下测试
    printf("  [3/4] 躺下测试...\n");
    g_display.showStatus("Lying");
    if (g_motion.lie()) {
        printf("    ✓ 躺下成功\n");
    }
    sleep(2);
    
    // 5.4 回到站立
    printf("  [4/4] 回到站立...\n");
    g_display.showStatus("Standing");
    if (g_motion.stand(120.0f)) {
        printf("    ✓ 站立成功\n");
    }
    sleep(1);
    
    printf("✓ 基础运动测试完成\n");
}

/**
 * @brief 测试6: 步态行走测试
 */
void test_motion_walking() {
    printf("\n=== 测试6: 步态行走测试 ===\n");
    
    // 6.1 原地踏步(测试步态生成)
    printf("  [1/3] 原地踏步5秒...\n");
    g_display.showStatus("Walking");
    g_display.showExpression(Expression::NEUTRAL);
    
    g_motion.walk(0.3f, 0.0f);  // 低速前进
    
    // 更新5秒
    for (int i = 0; i < 250; i++) {  // 5秒 / 20ms = 250次
        g_motion.update(0.02f);  // 20ms更新
        g_imu.update();
        usleep(20000);  // 20ms
    }
    
    g_motion.stop();
    printf("    ✓ 行走测试完成\n");
    sleep(1);
    
    // 6.2 转向测试
    printf("  [2/3] 右转测试3秒...\n");
    g_display.showStatus("Turning");
    
    g_motion.turn(0.5f);  // 右转
    
    for (int i = 0; i < 150; i++) {  // 3秒
        g_motion.update(0.02f);
        usleep(20000);
    }
    
    g_motion.stop();
    printf("    ✓ 转向测试完成\n");
    sleep(1);
    
    // 6.3 停止并站立
    printf("  [3/3] 停止运动...\n");
    g_motion.stop();
    g_display.showStatus("Stopped");
    
    printf("✓ 行走测试完成\n");
}

/**
 * @brief 测试7: 综合演示 (运动 + 显示 + 传感器)
 */
void test_integration() {
    printf("\n=== 测试7: 综合演示 ===\n");
    
    printf("  执行30秒综合演示...\n");
    
    for (int second = 0; second < 30; second++) {
        // 每3秒切换一个动作
        int phase = (second / 3) % 5;
        
        switch (phase) {
            case 0:
                g_display.showExpression(Expression::HAPPY);
                g_motion.stand(120.0f);
                printf("  [%02ds] 开心站立\n", second);
                break;
                
            case 1:
                g_display.showExpression(Expression::THINKING);
                g_motion.walk(0.2f, 0.0f);
                printf("  [%02ds] 思考行走\n", second);
                break;
                
            case 2:
                g_display.showExpression(Expression::NEUTRAL);
                g_motion.turn(0.3f);
                printf("  [%02ds] 平静转向\n", second);
                break;
                
            case 3:
                g_display.showExpression(Expression::SURPRISED);
                g_motion.stop();
                printf("  [%02ds] 惊讶停止\n", second);
                break;
                
            case 4:
                g_display.showExpression(Expression::SLEEPING);
                g_motion.sit();
                printf("  [%02ds] 困倦坐下\n", second);
                break;
        }
        
        // 更新运动和显示
        for (int i = 0; i < 50; i++) {  // 1秒 = 50 * 20ms
            g_motion.update(0.02f);
            
            // 每200ms读取一次IMU
            if (i % 10 == 0) {
                g_imu.update();
                
                IMUAttitude att;
                if (g_imu.readAttitude(att)) {
                    // 检查跌倒
                    if (g_imu.isFallen()) {
                        printf("  [%02ds] 警告: 跌倒检测!\n", second);
                        g_display.showError("Fallen!");
                        g_motion.emergencyStop();
                    }
                }
            }
            
            usleep(20000);
        }
    }
    
    // 结束
    g_motion.stop();
    g_display.showExpression(Expression::HAPPY);
    printf("✓ 综合演示完成\n");
}

/**
 * @brief 测试8: 系统状态显示
 */
void test_system_status() {
    printf("\n=== 测试8: 系统状态显示 ===\n");
    
    // 模拟不同的系统状态
    const char* statuses[] = {
        "Initializing",
        "Ready",
        "Running",
        "Thinking",
        "Executing",
        "Idle"
    };
    
    for (int i = 0; i < 6; i++) {
        printf("  显示状态: %s\n", statuses[i]);
        
        // 模拟电池逐渐下降
        int battery = 100 - i * 10;
        bool wifi = (i % 2 == 0);
        
        g_display.showSystemInfo(statuses[i], battery, wifi);
        sleep(2);
    }
    
    printf("✓ 状态显示测试完成\n");
}

// ===== 主函数 =====

int main() {
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║  机器狗ReAct智能体 - 硬件集成测试    ║\n");
    printf("║  Hardware Integration Test v1.0       ║\n");
    printf("╚════════════════════════════════════════╝\n");
    
    // 执行所有测试
    bool init_ok = test_hardware_init();
    
    if (!init_ok) {
        printf("\n❌ 硬件初始化失败,测试中止\n");
        return 1;
    }
    
    printf("\n按Enter键开始测试...");
    getchar();
    
    // 测试序列
    test_display_expressions();     // 测试2: 表情显示
    
    printf("\n按Enter键继续...");
    getchar();
    
    test_imu_attitude();           // 测试3: IMU姿态
    
    printf("\n按Enter键继续...");
    getchar();
    
    test_camera_capture();         // 测试4: 摄像头
    
    printf("\n按Enter键继续...");
    getchar();
    
    test_motion_basic();           // 测试5: 基础运动
    
    printf("\n按Enter键继续...");
    getchar();
    
    test_motion_walking();         // 测试6: 步态行走
    
    printf("\n按Enter键继续...");
    getchar();
    
    test_system_status();          // 测试8: 状态显示
    
    printf("\n按Enter键开始综合演示...");
    getchar();
    
    test_integration();            // 测试7: 综合演示
    
    // 测试完成
    printf("\n");
    printf("╔════════════════════════════════════════╗\n");
    printf("║         ✓ 所有测试完成!               ║\n");
    printf("╚════════════════════════════════════════╝\n");
    printf("\n");
    
    g_display.showStatus("Test Done!");
    g_display.showExpression(Expression::HAPPY);
    
    return 0;
}
