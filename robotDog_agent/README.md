# 🤖 RobotDog Agent - 嵌入式具身智能体

**基于ReAct架构的ESP32-S3四足机器狗智能控制系统**

[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.1+-blue.svg)](https://github.com/espressif/esp-idf)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

---

## 📋 项目简介

RobotDog Agent 是运行在 ESP32-S3 芯片上的嵌入式具身智能体，采用 **ReAct (Reasoning + Acting)** 架构实现。与传统的有限状态机控制不同，本项目将机器狗视为一个**具身AI智能体 (Embodied AI Agent)**，通过持续的"观察-推理-行动"循环来自主完成复杂任务。

### 🌟 核心特点

- 🧠 **纯ReAct架构** - 摒弃状态机，采用 Observe → Think → Act 循环
- 🗣️ **自然语言控制** - 直接用自然语言描述任务，无需编程
- 🎤 **语音唤醒交互** - 支持"Hi Dog"唤醒词，自然对话体验
- 👁️ **多模态感知** - 视觉(Camera) + 听觉(Mic) + 本体感知(IMU)
- 🔍 **完整思考链** - 每一步决策都有详细的推理过程记录
- 🎯 **高度可扩展** - 新能力通过添加动作和MCP工具即可
- 🛡️ **内置安全** - 电量、姿态、障碍物自动检查
- 📊 **完全可解释** - 可追溯完整的执行历史和思考过程
- 🔧 **三层解耦** - 感知层、推理引擎、执行层完全独立

---

## 🎯 快速开始

### 前置要求

#### 硬件需求
- **ESP32-S3** 开发板 (推荐 8MB PSRAM)
- **舵机系统**: 12× 数字舵机 + PCA9685 驱动板
- **摄像头**: OV2640 或 OV5640
- **麦克风**: INMP441 数字麦克风
- **功放**: MAX98357 I2S 音频功放
- **IMU**: MPU6050 六轴传感器
- **机械臂**: 3自由度机械臂 (可选)
- **显示屏**: SSD1306 OLED (可选)

#### 软件需求
- ESP-IDF 5.1 或更高版本
- Python 3.8+ (用于工具脚本)
- Git

### 编译和烧录

```bash
# 1. 安装 ESP-IDF 环境
git clone -b v5.1 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
source export.sh

# 2. 克隆项目
git clone <repository-url>
cd robotDog/robotDog_agent

# 3. 配置项目 (WiFi、API Key等)
# 编辑 main/config.h 文件:
#   - WIFI_SSID = "your-wifi-ssid"
#   - WIFI_PASSWORD = "your-wifi-password"
#   - LLM_API_KEY = "sk-your-api-key"

# 4. 可选: 使用 menuconfig 配置
idf.py menuconfig

# 5. 编译
idf.py build

# 6. 烧录到开发板
idf.py -p /dev/ttyUSB0 flash

# 7. 监控日志
idf.py -p /dev/ttyUSB0 monitor
```

### 基本使用

```cpp
#include "agent/agent_core.h"

void app_main() {
    // 初始化 Agent
    AgentCore agent;
    agent.init();
    
    // 方式1: 直接执行自然语言任务
    agent.executeTask("找到红色的球并拿给我");
    
    // 方式2: 语音唤醒交互
    agent.waitForWakeword();  // 等待"Hi Dog"
    std::string command = agent.recordAndRecognize();
    agent.executeTask(command);
    
    // Agent 自动执行 ReAct 循环直到任务完成
}
```

---

## 🏗️ 系统架构

### 整体架构

```
┌─────────────────────────────────────────────────────────┐
│              AgentCore (智能体核心)                       │
│         ReAct Main Loop: Observe → Think → Act          │
└─────────────────────────────────────────────────────────┘
         │              │              │              │
    ┌────▼────┐    ┌────▼────┐   ┌────▼────┐   ┌────▼────┐
    │Perception│   │Reasoning │   │Execution│   │ Network │
    │  Layer   │   │  Engine  │   │  Layer  │   │ Manager │
    │ (感知层) │   │(推理引擎)│   │ (执行层)│   │(网络通信)│
    └──────────┘   └──────────┘   └──────────┘   └─────────┘
         │              │              │               │
    ┌────▼────┐    ┌────▼────┐   ┌────▼────┐   ┌─────▼──────┐
    │Sensors  │    │LLM Client│   │Actuators│   │WiFi/BLE/OTA│
    │Camera   │    │Qwen-VL/  │   │Motor/Arm│   │HTTP/WS/MQTT│
    │Mic/IMU  │    │GPT-4     │   │Speaker  │   │            │
    └─────────┘    └──────────┘   └─────────┘   └────────────┘
```

### 三层架构详解

#### 1️⃣ 感知层 (Perception Layer)

**职责**: 统一封装传感器数据，提供标准化的观察接口

```cpp
// 主要模块
PerceptionLayer
├── Camera Driver      // 视觉感知 (OV2640/OV5640)
├── Audio Driver       // 听觉感知 (INMP441 麦克风)
├── IMU Driver         // 本体感知 (MPU6050: Pitch/Roll/Yaw)
├── Environment        // 环境感知 (温度、电池、距离传感器)
└── Short-term Memory  // 短期记忆 (上次动作和结果)

// 对外接口
Observation observe() {
    return {
        vision: {image_base64, objects_detected[]},
        audio: {text_transcript, sound_level},
        proprio: {pitch, roll, yaw, battery},
        memory: {last_action, last_result}
    };
}
```

**实现文件**:
- `main/perception/perception_layer.h/cpp`
- `main/hardware/camera_driver.h/cpp`
- `main/hardware/audio_driver.h/cpp`
- `main/hardware/imu_driver.h/cpp`

#### 2️⃣ 推理引擎 (Reasoning Engine)

**职责**: 基于观察进行推理，生成下一步动作决策

```cpp
// 主要模块
ReasoningEngine
├── LLM Client          // 大模型调用 (Qwen-VL/GPT-4 API)
├── Prompt Builder      // ReAct提示词构建
├── Response Parser     // LLM响应解析
├── Wakeword Detector   // 唤醒词检测 (深度学习模型)
├── Streaming ASR       // 流式语音识别
├── Speaker Recognition // 说话人识别
└── MCP Tool Registry   // MCP工具注册表

// 推理流程
Thought think(Observation obs) {
    1. 构建 ReAct Prompt (任务+观察+历史)
    2. 调用 LLM API
    3. 解析 JSON 响应
    4. 返回 Thought {reasoning, planned_action, confidence}
}
```

**实现文件**:
- `main/reasoning/reasoning_engine.h/cpp`
- `main/reasoning/llm_client.h/cpp`
- `main/reasoning/prompt_builder.h/cpp`
- `main/reasoning/response_parser.h/cpp`
- `main/reasoning/wakeword_detector.h/cpp`
- `main/reasoning/wakeword_detector_dl.h/cpp` (深度学习版)
- `main/reasoning/streaming_asr.h/cpp`

#### 3️⃣ 执行层 (Execution Layer)

**职责**: 将高层决策转换为底层硬件控制命令

```cpp
// 主要模块
ExecutionLayer
├── Motion Controller   // 运动控制 (walk/turn 统一接口)
├── Gait Controller     // 步态生成器 (Trot/Walk/Bound)
├── Kinematics          // 逆运动学解算
├── Arm Controller      // 机械臂控制 (3 DOF)
├── Safety Checker      // 安全检查 (电量/姿态/障碍物)
└── Action Executor     // 动作执行器

// 执行流程
void execute(Action action) {
    1. 安全检查 (电量 > 20%, 姿态稳定)
    2. 转换为底层指令
    3. 执行并监控
    4. 返回执行结果
}
```

**实现文件**:
- `main/execution/execution_layer.h/cpp`
- `main/motion/motion_controller.h/cpp`
- `main/motion/gait_controller.h/cpp`
- `main/motion/kinematics.h/cpp`
- `main/motion/arm_controller.h/cpp`

#### 4️⃣ 网络模块 (Network Manager)

**职责**: 提供多种通信方式和远程控制能力

```cpp
// 主要模块
Network Manager
├── WiFi Manager        // WiFi连接管理
├── BLE Server          // 蓝牙低功耗服务
├── HTTP Client         // RESTful API调用
├── WebSocket Client    // 实时双向通信
├── MQTT Client         // 消息队列通信
├── UDP Client          // 低延迟数据传输
├── Web Server          // HTTP服务器 (状态查询)
├── Web Config Manager  // Web配置界面
├── OTA Manager         // 空中固件升级
├── MCP Client          // Model Context Protocol客户端
└── Hybrid Comm Manager // 混合通信管理器

// 通信方式
- WiFi HTTP/WebSocket: 移动端APP控制
- BLE: 近距离蓝牙控制
- MQTT: 云端消息推送
- OTA: 固件远程升级
- MCP: 与LLM进行工具调用
```

**实现文件**:
- `main/network/wifi_manager.h/cpp`
- `main/network/ble_server.h/cpp`
- `main/network/http_client.h/cpp`
- `main/network/websocket_client.h/cpp`
- `main/network/mqtt_client.h/cpp`
- `main/network/mcp_client.h/cpp`
- `main/network/ota_manager.h/cpp`

---

## 🎮 支持的动作

### 基础运动 (6种)

| 动作 | 说明 | 参数 |
|------|------|------|
| `MOVE_FORWARD` | 前进 | `distance`, `speed` |
| `MOVE_BACKWARD` | 后退 | `distance`, `speed` |
| `TURN_LEFT` | 左转 | `angle`, `speed` |
| `TURN_RIGHT` | 右转 | `angle`, `speed` |
| `ROTATE_TO` | 旋转到指定角度 | `target_yaw` |
| `STOP` | 停止 | - |

> **注意**: 推荐使用统一接口 `walk(speed, direction)` 和 `turn(rate)` 代替上述方法

### 姿态控制 (4种)

| 动作 | 说明 |
|------|------|
| `STAND` | 站立姿态 |
| `SIT` | 坐下姿态 |
| `LIE` | 趴下姿态 |
| `CROUCH` | 蹲下姿态 |

### 机械臂操作 (7种)

| 动作 | 说明 | 参数 |
|------|------|------|
| `ARM_HOME` | 回到初始位置 | - |
| `ARM_REACH` | 伸向目标 | `x`, `y`, `z` |
| `ARM_GRASP` | 抓取 | - |
| `ARM_RELEASE` | 释放 | - |
| `ARM_LIFT` | 举起 | `height` |
| `ARM_LOWER` | 放下 | `height` |
| `ARM_WAVE` | 挥手 | - |

### 感知动作 (4种)

| 动作 | 说明 | 返回值 |
|------|------|--------|
| `TAKE_PHOTO` | 拍照 | 图像base64 |
| `LOOK_AROUND` | 环顾四周 (360°旋转拍照) | 图像数组 |
| `FOCUS_ON` | 聚焦观察目标 | 图像+检测结果 |
| `LISTEN` | 录音监听 | 音频文本 |

### 交互动作 (3种)

| 动作 | 说明 | 参数 |
|------|------|------|
| `SPEAK` | 语音播报 | `text` |
| `WAIT` | 等待 | `seconds` |
| `ASK_HELP` | 请求帮助 | `message` |

### 复合动作 (3种)

| 动作 | 说明 | 包含步骤 |
|------|------|----------|
| `APPROACH_OBJECT` | 视觉伺服接近物体 | TAKE_PHOTO → 检测 → MOVE_FORWARD → 循环 |
| `PICKUP_OBJECT` | 拾取物体 | APPROACH_OBJECT → ARM_REACH → ARM_GRASP |
| `DELIVER_TO_USER` | 递送给用户 | 人脸检测 → APPROACH → ARM_RELEASE |

---

## 💡 使用示例

### 示例1: 简单移动任务

```cpp
#include "agent/agent_core.h"

AgentCore agent;
agent.init();

agent.executeTask("向前走3米然后停下");

// ReAct循环自动执行:
// [Observe] 获取IMU状态: 静止, 电量85%, Yaw=0°
// [Think] "任务要求前进3米, 当前静止, 可直接前进"
// [Act] MOVE_FORWARD(distance=3.0, speed=0.5)
// [Observe] 检查结果: 已移动2.9米
// [Think] "已接近目标距离, 停止运动"
// [Act] STOP
// ✅ 任务完成!
```

### 示例2: 物体检索任务

```cpp
agent.executeTask("找到遥控器并拿给我");

// ReAct循环展开:
// Step 1:
//   [Observe] 当前视野: 桌子、椅子
//   [Think] "没看到遥控器, 需要环顾四周寻找"
//   [Act] LOOK_AROUND

// Step 2:
//   [Observe] 新视角: 发现疑似遥控器在桌子上
//   [Think] "看到遥控器在桌子右侧, 需要接近"
//   [Act] APPROACH_OBJECT(target="遥控器")

// Step 3:
//   [Observe] 已到达物体附近, 距离0.3米
//   [Think] "距离合适, 准备抓取"
//   [Act] ARM_REACH → ARM_GRASP

// Step 4:
//   [Observe] 抓取成功, 手臂举起
//   [Think] "需要找到用户并递送"
//   [Act] DELIVER_TO_USER

// ✅ 任务完成!
```

### 示例3: 语音唤醒交互

```cpp
#include "agent/agent_core.h"
#include "reasoning/wakeword_detector.h"

AgentCore agent;
WakewordDetector wakeword;

// 初始化
agent.init();
wakeword.init();

while (true) {
    // 等待语音唤醒
    printf("等待唤醒词...\n");
    wakeword.waitForWakeword();  // 用户说 "Hi Dog"
    
    printf("已唤醒! 请说出指令...\n");
    
    // 录音并识别
    std::string command = agent.recordAndRecognize();
    printf("识别结果: %s\n", command.c_str());
    
    // 执行任务
    agent.executeTask(command);
}
```

### 示例4: 获取完整思考链

```cpp
// 执行任务
agent.executeTask("巡逻房间");

// 获取完整思考链
auto thoughts = agent.getThoughtChain();

printf("\n===== 完整思考链 =====\n");
for (size_t i = 0; i < thoughts.size(); i++) {
    auto& thought = thoughts[i];
    printf("\n[步骤 %zu]\n", i+1);
    printf("推理: %s\n", thought.reasoning.c_str());
    printf("动作: %s\n", thought.planned_action.toString().c_str());
    printf("置信度: %.2f\n", thought.confidence);
    printf("执行结果: %s\n", thought.execution_result.c_str());
}
```

### 示例5: 单步执行与调试

```cpp
// 手动控制 ReAct 循环
TaskConfig config;
config.max_steps = 30;
config.timeout_seconds = 300;

agent.startTask("找到红色物体", config);

while (!agent.isTaskComplete()) {
    // 执行单步
    agent.reactStep();
    
    // 查看状态
    printf("═════════════════════════\n");
    printf("状态: %s\n", agent.getStateName());
    printf("进度: %d/%d\n", agent.getCurrentStep(), agent.getMaxSteps());
    printf("当前观察: %s\n", agent.getCurrentObservation().toString().c_str());
    printf("当前思考: %s\n", agent.getCurrentThought().reasoning.c_str());
    
    // 暂停观察
    vTaskDelay(pdMS_TO_TICKS(1000));
}

printf("\n任务结果: %s\n", agent.getTaskResult().c_str());
```

---

## ⚙️ 配置说明

### WiFi 配置

编辑 `main/config.h`:

```cpp
// WiFi连接配置
#define WIFI_SSID         "your-wifi-ssid"
#define WIFI_PASSWORD     "your-wifi-password"
#define WIFI_MAXIMUM_RETRY 5
```

### LLM API 配置

#### 选项A: 通义千问 (推荐国内用户)

```cpp
#define LLM_PROVIDER "qwen"
#define LLM_API_KEY "sk-your-dashscope-key"
#define LLM_BASE_URL "https://dashscope.aliyuncs.com/compatible-mode/v1"
#define LLM_MODEL "qwen-vl-max"
```

获取 API Key: https://dashscope.console.aliyun.com/

#### 选项B: OpenAI GPT-4

```cpp
#define LLM_PROVIDER "openai"
#define LLM_API_KEY "sk-your-openai-key"
#define LLM_BASE_URL "https://api.openai.com/v1"
#define LLM_MODEL "gpt-4o"
```

### 任务配置

```cpp
// 任务执行配置
TaskConfig config;
config.max_steps = 30;              // 最大步数限制
config.timeout_seconds = 300;       // 超时时间 (秒)
config.enable_vision = true;        // 启用视觉感知
config.enable_audio = true;         // 启用听觉感知
config.enable_safety_check = true;  // 启用安全检查
config.battery_threshold = 20.0f;   // 电量阈值 (%)
config.tilt_threshold = 30.0f;      // 倾斜角度阈值 (度)

agent.executeTask("任务描述", config);
```

### 硬件配置

```cpp
// 摄像头配置
#define CAMERA_MODEL CAMERA_MODEL_OV2640
#define CAMERA_PIN_PWDN  32
#define CAMERA_PIN_RESET -1
#define CAMERA_PIN_XCLK  0

// IMU配置
#define IMU_I2C_SDA 21
#define IMU_I2C_SCL 22
#define IMU_I2C_FREQ 400000

// 舵机配置
#define SERVO_I2C_SDA 25
#define SERVO_I2C_SCL 26
#define SERVO_COUNT 12

// 麦克风配置
#define MIC_I2S_NUM I2S_NUM_0
#define MIC_SCK_PIN 14
#define MIC_WS_PIN  15
#define MIC_SD_PIN  32
```

---

## 🔧 调试技巧

### 1. 启用详细日志

编辑 `main/config.h`:

```cpp
// 日志级别配置
#define LOG_LEVEL_AGENT       ESP_LOG_DEBUG
#define LOG_LEVEL_PERCEPTION  ESP_LOG_DEBUG
#define LOG_LEVEL_REASONING   ESP_LOG_DEBUG
#define LOG_LEVEL_EXECUTION   ESP_LOG_DEBUG
#define LOG_LEVEL_NETWORK     ESP_LOG_INFO
```

### 2. 模拟测试 (无硬件)

开发初期可启用模拟模式:

```cpp
// 在 config.h 中启用模拟
#define DEBUG_MOCK_LLM        1  // 模拟LLM响应
#define DEBUG_MOCK_HARDWARE   1  // 模拟硬件传感器
#define DEBUG_MOCK_CAMERA     1  // 模拟摄像头
#define DEBUG_MOCK_IMU        1  // 模拟IMU数据
```

使用模拟数据测试:

```cpp
#include "perception/perception_layer.h"

// 创建模拟观察
Observation mock_obs;
mock_obs.proprio.battery_percent = 85.0f;
mock_obs.proprio.pitch = 2.5f;
mock_obs.proprio.roll = -1.2f;
mock_obs.proprio.yaw = 15.0f;
mock_obs.memory.last_action = "MOVE_FORWARD";
mock_obs.memory.last_result = "成功前进1米";

// 测试推理
ReasoningEngine reasoning;
Thought thought = reasoning.think(mock_obs);
printf("推理结果: %s\n", thought.reasoning.c_str());
printf("计划动作: %s\n", thought.planned_action.toString().c_str());
```

### 3. 串口监控

```bash
# 实时监控日志
idf.py monitor

# 过滤特定标签
idf.py monitor | grep "AGENT"

# 保存日志到文件
idf.py monitor > robot.log 2>&1
```

### 4. 性能分析

```cpp
#include "utils/timer.h"
#include "utils/performance_optimizer.h"

// 计时测试
Timer timer;
timer.start();
agent.reactStep();
uint32_t elapsed = timer.getElapsedMs();
printf("单步耗时: %lu ms\n", elapsed);

// 性能优化
PerformanceOptimizer::enableCoreAffinity();  // CPU核心绑定
PerformanceOptimizer::enableWatchdog(false); // 调试时禁用看门狗
```

---

## 📊 性能指标

### 内存占用

| 模块 | 内存占用 |
|------|---------|
| Agent Core | ~2 KB |
| Perception Layer | ~1 KB |
| Reasoning Engine | ~3 KB |
| Execution Layer | ~2 KB |
| 单次观察 (含图像) | ~50 KB |
| 思考链历史 (20步) | ~100 KB |
| **总计 (20步任务)** | **~200 KB** |

### 时间开销

| 阶段 | 耗时 |
|------|------|
| 观察 (含图像采集) | 100-200 ms |
| 推理 (LLM API调用) | 2-3 s |
| 执行 (取决于动作) | 50-5000 ms |
| **单步总计** | **2.5-8 s** |

### 硬件要求

- **CPU**: ESP32-S3 双核 240MHz
- **RAM**: 512KB (推荐 8MB PSRAM)
- **Flash**: 4MB+ (建议 8MB)
- **电源**: 5V 3A

---

## 📂 项目结构

```
robotDog_agent/
├── main/
│   ├── agent/                      # Agent核心
│   │   ├── agent_core.h
│   │   └── agent_core.cpp
│   │
│   ├── perception/                 # 感知层
│   │   ├── perception_layer.h
│   │   └── perception_layer.cpp
│   │
│   ├── reasoning/                  # 推理引擎
│   │   ├── reasoning_engine.h/cpp
│   │   ├── llm_client.h/cpp
│   │   ├── prompt_builder.h/cpp
│   │   ├── response_parser.h/cpp
│   │   ├── wakeword_detector.h/cpp
│   │   ├── wakeword_detector_dl.h/cpp  # 深度学习唤醒词
│   │   ├── streaming_asr.h/cpp         # 流式语音识别
│   │   ├── speaker_recognition.h/cpp   # 说话人识别
│   │   └── mcp_tool_registry.h/cpp     # MCP工具注册
│   │
│   ├── execution/                  # 执行层
│   │   ├── execution_layer.h
│   │   └── execution_layer.cpp
│   │
│   ├── motion/                     # 运动控制
│   │   ├── motion_controller.h/cpp
│   │   ├── gait_controller.h/cpp
│   │   ├── kinematics.h/cpp
│   │   └── arm_controller.h/cpp
│   │
│   ├── hardware/                   # 硬件驱动
│   │   ├── camera_driver.h/cpp
│   │   ├── audio_driver.h/cpp
│   │   ├── imu_driver.h/cpp
│   │   ├── servo_driver.h/cpp
│   │   └── display_driver.h/cpp
│   │
│   ├── network/                    # 网络模块
│   │   ├── wifi_manager.h/cpp
│   │   ├── ble_server.h/cpp
│   │   ├── http_client.h/cpp
│   │   ├── websocket_client.h/cpp
│   │   ├── mqtt_client.h/cpp
│   │   ├── udp_client.h/cpp
│   │   ├── mcp_client.h/cpp
│   │   ├── web_server.h/cpp
│   │   ├── web_config_manager.h/cpp
│   │   ├── ota_manager.h/cpp
│   │   └── hybrid_comm_manager.h/cpp
│   │
│   ├── models/                     # 数据模型
│   │   ├── observation.h
│   │   ├── thought.h
│   │   ├── action.h
│   │   └── protocol.h
│   │
│   ├── utils/                      # 工具类
│   │   ├── timer.h/cpp
│   │   ├── power_manager.h/cpp
│   │   ├── opus_codec.h/cpp
│   │   └── performance_optimizer.h
│   │
│   ├── config.h                    # 全局配置
│   ├── main.cpp                    # 主程序
│   └── CMakeLists.txt
│
├── examples/                       # 示例程序
│   ├── complete_react_demo.cpp
│   ├── object_retrieval_demo.cpp
│   ├── motion_integration_example.cpp
│   ├── hardware_integration_test.cpp
│   ├── react_end_to_end_demo.cpp
│   └── wakeword_example.cpp
│
├── test/                           # 测试
│   └── test_llm_integration.cpp
│
├── docs/                           # 文档
│   ├── ARCHITECTURE_DESIGN.md      # 架构设计
│   ├── 01_快速开始.md              # 快速入门
│   ├── 唤醒词检测说明.md           # 语音唤醒
│   ├── 烧录指南.md                 # 固件烧录
│   ├── 功能补充总结.md             # 功能完成情况
│   ├── LLM集成完成总结.md         # LLM集成说明
│   ├── TODO完善总结.md            # 待完善项
│   ├── FEATURE_COMPARISON.md       # 功能对比
│   ├── PROJECT_STRUCTURE.md        # 项目结构
│   ├── DEVELOPMENT_STATUS.md       # 开发状态
│   └── 项目总结.md                 # 项目总结
│
├── CMakeLists.txt
├── sdkconfig.defaults
└── README.md
```

---

## 📚 文档

### 📖 核心文档

- **[架构设计](docs/ARCHITECTURE_DESIGN.md)** - 详细的系统架构说明
- **[快速开始](docs/01_快速开始.md)** - 新手入门指南
- **[唤醒词检测说明](docs/唤醒词检测说明.md)** - 🆕 语音唤醒功能 (重要)
- **[烧录指南](docs/烧录指南.md)** - 固件烧录详细步骤

### 📝 功能文档

- **[功能补充总结](docs/功能补充总结.md)** - ✅ 最新补充完成情况 (推荐阅读)
- **[LLM集成完成总结](docs/LLM集成完成总结.md)** - LLM集成说明
- **[TODO完善总结](docs/TODO完善总结.md)** - 待完善功能清单
- **[功能对比分析](docs/FEATURE_COMPARISON.md)** - 与传统方案对比

### 📋 其他文档

- **[项目结构](docs/PROJECT_STRUCTURE.md)** - 项目组织结构
- **[开发状态](docs/DEVELOPMENT_STATUS.md)** - 当前开发进度
- **[项目总结](docs/项目总结.md)** - 完整项目回顾

---

## 🌟 核心优势

### 相比传统机器人控制方案

| 维度 | 传统方案 | RobotDog Agent |
|------|---------|----------------|
| **控制方式** | 硬编码状态机 | LLM动态推理 |
| **任务描述** | 预定义指令集 | 自然语言 |
| **扩展性** | 需修改代码重新编译 | 改提示词即可 |
| **可解释性** | 黑盒决策 | 完整思考链 |
| **错误恢复** | 手动设计状态转移 | 自主重新规划 |
| **适应性** | 静态流程 | 动态适应环境 |
| **开发成本** | 高 (每个任务编程) | 低 (自然语言描述) |

### 技术亮点

1. ✅ **纯ReAct架构** - 理论统一，无状态机复杂性
2. ✅ **完全解耦设计** - 感知/推理/执行三层独立可替换
3. ✅ **多模态感知融合** - 视觉+听觉+本体感知完整方案
4. ✅ **语音自然交互** - 唤醒词+ASR+TTS完整流程
5. ✅ **内置安全机制** - 电量、姿态、障碍物自动检查
6. ✅ **完整思考链** - 每个决策可追溯可审计
7. ✅ **易于调试** - 模拟模式支持无硬件开发

---

## 🤝 贡献指南

欢迎贡献代码、文档或提出建议！

### 贡献流程

1. Fork 本项目
2. 创建特性分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'Add amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 提交 Pull Request

### 开发规范

- **代码风格**: 遵循 ESP-IDF 编码规范
- **注释**: 关键逻辑需详细注释 (中英文均可)
- **测试**: 提交前需通过编译测试
- **文档**: 新功能需更新相关文档

---

## 📄 许可证

本项目采用 [MIT License](LICENSE) 开源许可证。

---

## 🙏 致谢

### 灵感来源

- [ReAct: Synergizing Reasoning and Acting in Language Models](https://arxiv.org/abs/2210.03629)
- [Embodied AI](https://embodied-ai.org/)
- [Stanford Pupper](https://github.com/stanfordroboticsclub/StanfordQuadruped)

### 技术支持

- [ESP-IDF](https://github.com/espressif/esp-idf) - Espressif IoT开发框架
- [通义千问](https://dashscope.aliyuncs.com/) - 阿里云大模型服务

---

<div align="center">

**让机器狗真正成为智能体!** 🐕🤖

Made with ❤️ by RobotDog Team

</div>
