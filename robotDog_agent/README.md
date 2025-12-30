# 🤖 RobotDog ReAct Agent

**基于ReAct架构的具身智能体机器狗**

## 📋 项目简介

这是一个完全基于 **ReAct (Reasoning-Acting)** 架构的四足机器狗智能体实现。与传统的有限状态机控制不同，本项目将机器狗视为一个**具身AI智能体 (Embodied AI Agent)**，通过持续的"观察-推理-行动"循环来完成任务。

### 核心特点

- 🧠 **纯ReAct架构**: 摒弃状态机，采用Observe-Think-Act循环
- 🗣️ **自然语言任务**: 直接用自然语言描述任务，无需编程
- 🆕 **唤醒词检测**: 支持“Hi Dog”语音唤醒，自然交互体验
- 🔍 **完整思考链**: 每一步决策都有详细的推理过程
- 🎯 **高度可扩展**: 新能力通过添加动作和工具即可
- 🛡️ **内置安全**: 动作前自动进行安全检查
- 📊 **完全可解释**: 可追溯完整的执行历史

## 🎯 快速开始

### 前置要求

- ESP-IDF 5.1 或更高版本
- ESP32-S3 开发板
- Python 3.8+ (用于工具脚本)

### 编译和烧录

```bash
# 1. 克隆项目
git clone <repository-url>
cd robotDog_agent

# 2. 设置ESP-IDF环境
source ~/esp/esp-idf/export.sh

# 3. 配置项目
idf.py menuconfig

# 4. 编译
idf.py build

# 5. 烧录
idf.py flash

# 6. 监控日志
idf.py monitor
```

### 基本使用

```cpp
#include "agent/agent_core.h"

void app_main() {
    // 初始化Agent
    AgentCore agent;
    agent.init();
    
    // 执行任务(自然语言)
    agent.executeTask("找到红色的球并拿给我");
    
    // Agent自动执行ReAct循环直到任务完成
}
```

## 🏗️ 系统架构

```
┌────────────────────────────────────────┐
│         Agent Core (智能体核心)         │
│   ReAct Main Loop: Observe→Think→Act   │
└────────────────────────────────────────┘
         ↓              ↓              ↓
┌─────────────┐  ┌─────────────┐  ┌─────────────┐
│ Perception  │  │  Reasoning  │  │  Execution  │
│   Layer     │  │   Engine    │  │    Layer    │
│  (感知层)    │  │  (推理引擎)  │  │   (执行层)   │
└─────────────┘  └─────────────┘  └─────────────┘
      ↓                 ↓                 ↓
┌─────────────┐  ┌─────────────┐  ┌─────────────┐
│  Sensors    │  │ LLM Client  │  │  Actuators  │
│ Camera/IMU  │  │  Qwen-VL    │  │ Motor/Arm   │
└─────────────┘  └─────────────┘  └─────────────┘
```

## 📦 核心模块

### 1. Perception Layer (感知层)
- 统一封装摄像头、麦克风、IMU等传感器
- 提供多模态观察数据 (视觉+听觉+本体感知)
- 管理短期记忆 (上次动作和结果)

### 2. Reasoning Engine (推理引擎)
- 基于观察构建ReAct提示词
- 调用大模型进行推理决策
- 解析LLM响应生成动作计划

### 3. Execution Layer (执行层)
- 将高层决策转换为底层控制命令
- 支持基础动作和复合动作
- 内置安全检查机制

### 4. Agent Core (智能体核心)
- 协调完整的ReAct循环
- 管理任务生命周期
- 记录执行历史和思考链

## 🎮 支持的动作

### 基础运动
- `MOVE_FORWARD` / `MOVE_BACKWARD` - 前进/后退
- `TURN_LEFT` / `TURN_RIGHT` - 左转/右转
- `ROTATE_TO` - 旋转到指定角度
- `STOP` - 停止

### 姿态控制
- `STAND` / `SIT` / `LIE` / `CROUCH` - 站/坐/趴/蹲

### 机械臂操作
- `ARM_REACH` - 伸向目标
- `ARM_GRASP` / `ARM_RELEASE` - 抓取/释放
- `ARM_LIFT` / `ARM_LOWER` - 举起/放下

### 感知动作
- `TAKE_PHOTO` - 拍照
- `LOOK_AROUND` - 环顾四周
- `FOCUS_ON` - 聚焦观察

### 复合动作
- `APPROACH_OBJECT` - 视觉伺服接近物体
- `PICKUP_OBJECT` - 拾取物体
- `DELIVER_TO_USER` - 递送给用户

## 💡 使用示例

### 示例1: 简单移动任务

```cpp
agent.executeTask("向前走3米然后停下");

// ReAct循环自动执行:
// [Observe] 获取IMU状态: 静止, 电量85%
// [Think] 推理: "任务要求前进3米, 当前静止, 可直接前进"
// [Act] 执行: MOVE_FORWARD(distance=3.0, speed=0.5)
// [Observe] 检查结果: 已移动2.9米
// [Think] 推理: "已接近目标, 停止运动"
// [Act] 执行: STOP
// ✅ 任务完成!
```

### 示例2: 物体检索任务

```cpp
agent.executeTask("找到遥控器并拿给我");

// ReAct循环展开:
// [Observe] 拍照 → 画面分析
// [Think] "没看到遥控器, 需要环顾四周"
// [Act] LOOK_AROUND
// [Observe] 新视角拍照
// [Think] "看到疑似遥控器在桌子上, 接近它"
// [Act] APPROACH_OBJECT(target="遥控器")
// [Observe] 已到达物体附近
// [Think] "准备抓取"
// [Act] ARM_GRASP
// [Observe] 抓取成功
// [Think] "返回主人位置"
// [Act] DELIVER_TO_USER
// ✅ 任务完成!
```

### 示例3: 获取思考链

```cpp
// 执行任务
agent.executeTask("巡逻房间");

// 获取完整思考链
auto thoughts = agent.getThoughtChain();
for (auto& thought : thoughts) {
    printf("推理: %s\n", thought.reasoning.c_str());
    printf("动作: %s\n", thought.planned_action.toString().c_str());
    printf("置信度: %.2f\n", thought.confidence);
}
```

## ⚙️ 配置说明

### API配置

编辑 `src/config.h`:

```cpp
// LLM配置
#define LLM_PROVIDER "qwen"  // 或 "openai"
#define LLM_API_KEY "sk-your-api-key"
#define LLM_BASE_URL "https://dashscope.aliyuncs.com/compatible-mode/v1"
#define LLM_MODEL "qwen-vl-max"

// WiFi配置
#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"
```

### 任务配置

```cpp
TaskConfig config;
config.max_steps = 30;              // 最大步数
config.timeout_seconds = 300;       // 超时时间
config.enable_vision = true;        // 启用视觉
config.enable_safety_check = true;  // 启用安全检查

agent.executeTask("任务描述", config);
```

## 🔧 调试技巧

### 1. 启用详细日志

```cpp
// 在 config.h 中
#define LOG_LEVEL_AGENT    ESP_LOG_DEBUG
#define LOG_LEVEL_PERCEPTION ESP_LOG_DEBUG
#define LOG_LEVEL_REASONING  ESP_LOG_DEBUG
```

### 2. 单步执行

```cpp
// 手动执行单步ReAct循环
while (!agent.isTaskComplete()) {
    agent.reactStep();
    
    // 查看当前状态
    printf("State: %s\n", agent.getStateName());
    printf("Progress: %d/%d\n", agent.getCurrentStep(), agent.getMaxSteps());
    
    delay(1000);  // 观察每一步
}
```

### 3. 模拟测试(无硬件)

```cpp
// 使用模拟的观察数据测试
Observation mock_obs;
mock_obs.proprio.battery_percent = 85.0f;
mock_obs.memory.last_action = "MOVE_FORWARD";
mock_obs.memory.last_result = "成功前进1米";

// 测试推理
Thought thought = reasoning_engine.think(mock_obs);
printf("推理结果: %s\n", thought.reasoning.c_str());
```

## 📊 性能指标

### 内存占用
- Agent Core: ~2KB
- Perception Layer: ~1KB
- 单次观察(含图像): ~50KB
- 思考链历史(20步): ~100KB
- **总计**: ~200KB (20步任务)

### 时间开销
- 观察(含图像): 100-200ms
- 推理(LLM调用): 2-3s
- 执行(取决于动作): 50-5000ms
- **单步总计**: 2.5-8s

## 📚 文档

- [架构设计](docs/ARCHITECTURE_DESIGN.md) - 详细的系统架构说明
- [快速开始](docs/01_快速开始.md) - 新手入门指南
- [唤醒词检测说明](docs/唤醒词检测说明.md) - 🆕 **语音唤醒功能** (重要)
- [功能补充总结](docs/功能补充总结.md) - ✅ **最新补充完成情况** (推荐阅读)
- [功能对比分析](docs/FEATURE_COMPARISON.md) - robotDog vs robotDog_agent详细对比
- [补充完成报告](docs/COMPLETED_ENHANCEMENTS.md) - 补充模块详细说明
- [项目总结](docs/项目总结.md) - 完整项目回顾

## 🤝 贡献指南

欢迎贡献! 请遵循以下步骤:

1. Fork 本项目
2. 创建特性分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'Add amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 提交 Pull Request

## 📄 许可证

MIT License

## 🙏 致谢

本项目受以下工作启发:
- [ReAct: Synergizing Reasoning and Acting in Language Models](https://arxiv.org/abs/2210.03629)
- [Embodied AI](https://embodied-ai.org/)
- [Stanford Pupper](https://github.com/stanfordroboticsclub/StanfordQuadruped)

---

**让机器狗真正成为智能体!** 🐕🤖
