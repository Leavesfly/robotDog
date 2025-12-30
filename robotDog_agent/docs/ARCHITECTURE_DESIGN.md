# 🤖 RobotDog ReAct具身智能体架构设计

## 📋 项目概述

本项目将机器狗重新设计为一个**纯粹的ReAct架构具身智能体**，完全摒弃传统状态机，采用**Observe-Think-Act**循环作为唯一控制范式。

### 核心理念

```
传统机器人: 预定义状态机 + 硬编码行为
           ↓
ReAct智能体: 感知-推理-行动 的自主闭环
```

### 设计原则

1. **单一控制范式**: 只有ReAct循环，没有状态机
2. **模块解耦**: 感知、推理、执行三层完全独立
3. **可解释性**: 每一步决策都有完整的思考链
4. **可扩展性**: 新能力通过添加动作和工具即可
5. **安全性**: 内置安全检查和故障恢复机制

---

## 🏗️ 系统架构

### 总体架构图

```
┌─────────────────────────────────────────────────────────────┐
│                      Agent Core                              │
│                   (智能体大脑)                                │
│                                                               │
│  ┌─────────────────────────────────────────────────────┐   │
│  │            ReAct Main Loop                          │   │
│  │                                                       │   │
│  │  while (task_not_complete) {                        │   │
│  │      obs = observe()    // 感知                     │   │
│  │      thought = think(obs)    // 推理                │   │
│  │      result = act(thought.action)    // 执行        │   │
│  │      update_memory(result)    // 更新记忆           │   │
│  │  }                                                   │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
         ↓                    ↓                    ↓
┌─────────────┐    ┌─────────────────┐    ┌─────────────┐
│ Perception  │    │  Reasoning      │    │  Execution  │
│   Layer     │    │    Engine       │    │   Layer     │
└─────────────┘    └─────────────────┘    └─────────────┘
      ↓                     ↓                      ↓
┌─────────────┐    ┌─────────────────┐    ┌─────────────┐
│ Sensors     │    │  LLM Client     │    │ Actuators   │
│ - Camera    │    │  - Qwen-VL      │    │ - Motion    │
│ - Mic       │    │  - Prompt Eng   │    │ - Arm       │
│ - IMU       │    │  - Parser       │    │ - Speaker   │
└─────────────┘    └─────────────────┘    └─────────────┘
```

---

## 🚀 启动态架构

系统启动采用**三阶段初始化**流程，确保依赖关系正确。

### 启动流程图

```
┌─────────────────────────────────────────────────────────────────┐
│                         app_main()                              │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  ┌───────────────────────────────────────────────────────────┐  │
│  │  阶段1: init_network()                                      │  │
│  │  ┌─────────────────────────────────────────────────────┐  │  │
│  │  │  WiFiManager.init() → WiFiManager.connect()       │  │  │
│  │  │  ✔ 网络连接 (AI推理依赖)                              │  │  │
│  │  └─────────────────────────────────────────────────────┘  │  │
│  └───────────────────────────────────────────────────────────┘  │
│                              ↓                                   │
│  ┌───────────────────────────────────────────────────────────┐  │
│  │  阶段2: init_wakeword() [可选]                             │  │
│  │  ┌─────────────────────────────────────────────────────┐  │  │
│  │  │  WakewordDetector.init()                            │  │  │
│  │  │  ✔ 唤醒词检测器 (失败不影响系统运行)                │  │  │
│  │  └─────────────────────────────────────────────────────┘  │  │
│  └───────────────────────────────────────────────────────────┘  │
│                              ↓                                   │
│  ┌───────────────────────────────────────────────────────────┐  │
│  │  阶段3: init_agent()                                       │  │
│  │  ┌─────────────────────────────────────────────────────┐  │  │
│  │  │  AgentCore.init()                                   │  │  │
│  │  │      └─→ PerceptionLayer.init()   [级联]          │  │  │
│  │  │          └─→ CameraDriver                         │  │  │
│  │  │          └─→ AudioDriver                          │  │  │
│  │  │          └─→ IMUDriver                            │  │  │
│  │  │      └─→ ReasoningEngine.init()   [级联]          │  │  │
│  │  │          └─→ LLMClient (Qwen-VL)                   │  │  │
│  │  │          └─→ PromptBuilder                        │  │  │
│  │  │          └─→ ResponseParser                       │  │  │
│  │  │      └─→ ExecutionLayer.init()    [级联]          │  │  │
│  │  │          └─→ MotionController                     │  │  │
│  │  │          └─→ ArmController                        │  │  │
│  │  └─────────────────────────────────────────────────────┘  │  │
│  └───────────────────────────────────────────────────────────┘  │
│                              ↓                                   │
│                    创建FreeRTOS任务                               │
│                              ↓                                   │
│                       进入运行态                                  │
└─────────────────────────────────────────────────────────────────┘
```

### 初始化阶段详解

| 阶段 | 功能 | 必要性 | 失败处理 |
|------|------|---------|----------|
| **阶段1: 网络初始化** | WiFi连接 | 必须 | 系统停止 |
| **阶段2: 唤醒词初始化** | 语音触发机制 | 可选 | 继续运行 |
| **阶段3: Agent初始化** | 级联初始化三层 | 必须 | 系统停止 |

### 三阶段初始化代码示例

```cpp
extern "C" void app_main(void) {
    // 阶段1: WiFi (必须先初始化,AI推理依赖网络)
    if (!init_network()) {
        LOG_ERROR("网络初始化失败,系统停止");
        return;
    }
    
    // 阶段2: 唤醒词检测器 (可选,失败不影响运行)
    init_wakeword();
    
    // 阶段3: AgentCore (级联初始化感知/推理/执行三层)
    if (!init_agent()) {
        LOG_ERROR("Agent初始化失败,系统停止");
        return;
    }
    
    // 创建FreeRTOS任务,进入运行态...
}
```

---

## ⚡ 运行态架构

系统运行时采用**FreeRTOS双核多任务架构**，实现AI推理与实时控制的并行执行。

### 运行态架构图

```
┌─────────────────────────────────────────────────────────────────┐
│                      ESP32-S3 双核处理器                         │
├───────────────────────────────┬─────────────────────────────────┤
│          Core 0                │           Core 1                │
│      (AI推理核心)               │       (实时控制核心)              │
├───────────────────────────────┼─────────────────────────────────┤
│                                │                                 │
│  ┌────────────────────────┐  │  ┌─────────────────────────┐  │
│  │    wakeword_task       │  │  │     motion_task        │  │
│  ├────────────────────────┤  │  ├─────────────────────────┤  │
│  │ 优先级: 3               │  │  │ 优先级: 10 (最高)     │  │
│  │ 周期: 30ms             │  │  │ 周期: 20ms (50Hz)      │  │
│  │ 栈: 8KB                │  │  │ 栈: 4KB               │  │
│  ├────────────────────────┤  │  ├─────────────────────────┤  │
│  │ 职责:                   │  │  │ 职责:                  │  │
│  │ • 音频采集              │  │  │ • 步态更新             │  │
│  │ • 唤醒词检测            │  │  │ • 运动控制             │  │
│  │ • ASR语音识别           │  │  │ • 平衡控制             │  │
│  │ • 触发任务执行          │  │  │ • 舆机驱动             │  │
│  └────────────────────────┘  │  └─────────────────────────┘  │
│                                │                                 │
└───────────────────────────────┴─────────────────────────────────┘
                              │
              ┌───────────────┴───────────────┐
              │       monitor_task        │
              ├───────────────────────────────┤
              │ 优先级: 2 | 周期: 10s       │
              │ 核心: 任意 | 栈: 4KB       │
              ├───────────────────────────────┤
              │ 职责:                       │
              │ • 网络状态监控             │
              │ • WiFi断线重连             │
              │ • 内存使用监控             │
              │ • 系统状态报告             │
              └───────────────────────────────┘
```

### 任务详解

#### 1. wakeword_task (唤醒词监听任务)

```cpp
void wakeword_task(void* param) {
    while (1) {
        // 1. 采集音频数据
        int16_t audio_buffer[480];  // 30ms @ 16kHz
        
        // 2. 检测唤醒词
        WakewordResult result = g_wakeword->detect(audio_buffer, 480);
        
        // 3. 检测到唤醒词后触发任务
        if (result.type != WAKEWORD_NONE && result.confidence > 0.7f) {
            // 调用ASR获取用户指令
            std::string command = asr_recognize();
            
            // 执行任务
            if (!g_agent_core->isRunning()) {
                g_agent_core->executeTask(command, config);
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
```

#### 2. motion_task (运动控制任务)

```cpp
void motion_task(void* param) {
    const TickType_t period = pdMS_TO_TICKS(20);  // 50Hz
    TickType_t last_wake = xTaskGetTickCount();
    
    while (1) {
        // 步态更新由ExecutionLayer内部的MotionController处理
        // 保持周期性调度确保实时性
        
        vTaskDelayUntil(&last_wake, period);
    }
}
```

#### 3. monitor_task (系统监控任务)

```cpp
void monitor_task(void* param) {
    while (1) {
        // 1. 网络状态检查与重连
        if (!g_wifi->isConnected()) {
            g_wifi->connect(WIFI_SSID, WIFI_PASSWORD);
        }
        
        // 2. 系统状态报告
        LOG_INFO("Agent: %s | Memory: %d bytes",
                g_agent_core->getStateName(),
                esp_get_free_heap_size());
        
        vTaskDelay(pdMS_TO_TICKS(10000));  // 10秒
    }
}
```

### 任务间协作流程

```
┌─────────────────────────────────────────────────────────────────┐
│                         典型任务执行流程                          │
└─────────────────────────────────────────────────────────────────┘

    wakeword_task              AgentCore                motion_task
         │                        │                        │
         │  检测到"Hi Dog"         │                        │
         ├──────────────────────→│                        │
         │                        │                        │
         │  executeTask("找红球")   │                        │
         ├──────────────────────→│                        │
         │                        │                        │
         │                        │  ReAct: Observe        │
         │                        ├──────────────────────→│
         │                        │  (采集图像/传感器)      │
         │                        │                        │
         │                        │  ReAct: Think          │
         │                        ├──────────────────────→│
         │                        │  (LLM推理决策)          │
         │                        │                        │
         │                        │  ReAct: Act            │
         │                        ├──────────────────────→│
         │                        │  (MOVE_FORWARD)        │
         │                        │                        │
         │                        │                 ←──────┤
         │                        │       步态更新+舆机驱动     │
         │                        │                        │
         │                        │  循环ReAct...           │
         │                        │                        │
         │  任务完成               │                        │
         │←──────────────────────┤                        │
         │                        │                        │
         ▼                        ▼                        ▼
```

### 核心分配策略

| 核心 | 任务类型 | 特点 | 原因 |
|------|----------|------|------|
| **Core 0** | AI推理任务 | 高延迟容忍 | LLM请求耗时长,不影响实时性 |
| **Core 1** | 实时控制任务 | 严格实时 | 运动控制需要确定性周期 |
| 任意 | 监控任务 | 低优先级 | 不影响核心功能 |

---

## 📦 核心模块设计

### 1. Perception Layer (感知层)

**职责**: 统一封装所有传感器输入，提供结构化的多模态观察

**核心数据结构**:
```cpp
struct Observation {
    // 视觉
    Vision vision;              // 图像数据
    
    // 听觉
    Audio audio;                // 音频数据
    
    // 本体感知
    Proprioception proprio;     // IMU、电量、关节状态
    
    // 环境感知
    Environment env;            // 障碍物、WiFi等
    
    // 短期记忆
    Memory memory;              // 上次动作及结果
    
    // 任务上下文
    TaskContext context;        // 当前任务信息
};
```

**关键接口**:
- `Observation observe()` - 完整观察(含图像/音频)
- `Observation observeLite()` - 轻量观察(仅传感器)
- `void updateMemory()` - 更新短期记忆
- `bool checkSensorHealth()` - 传感器健康检查

---

### 2. Reasoning Engine (推理引擎)

**职责**: 基于观察进行推理决策，生成下一步行动计划

**核心数据结构**:
```cpp
struct Thought {
    // 核心推理
    string observation_summary;     // 观察总结
    string current_situation;       // 当前状态分析
    string reasoning;               // 推理过程
    string next_goal;               // 下一步目标
    
    // 决策结果
    Action planned_action;          // 计划的动作
    float confidence;               // 置信度
    
    // 元信息
    bool need_more_info;           // 是否需要更多信息
    bool task_complete;            // 任务是否完成
};
```

**关键组件**:
- **PromptBuilder**: 构建ReAct提示词
- **LLMClient**: 调用大模型API
- **ResponseParser**: 解析LLM响应
- **ActionPlanner**: 将推理映射为具体动作

**Prompt模板设计**:
```
你是一个四足机器狗智能体,当前任务是: {task}

# 当前观察
- 视觉: {vision_description}
- 电量: {battery}%
- 姿态: {posture}
- 上次动作: {last_action}
- 上次结果: {last_result}

# 历史思考链
{thought_history}

# 可用动作
{available_actions}

# 请推理下一步
请以JSON格式输出你的思考:
{
  "observation_summary": "观察总结",
  "current_situation": "当前情况分析",
  "reasoning": "你的推理过程",
  "next_goal": "下一步目标",
  "action": "动作名称",
  "parameters": {...},
  "confidence": 0.9
}
```

---

### 3. Execution Layer (执行层)

**职责**: 将高层决策转换为底层硬件控制命令

**动作类型体系**:

```cpp
// 基础动作 (Primitive Actions)
enum class PrimitiveAction {
    // 运动 (6种)
    MOVE_FORWARD, MOVE_BACKWARD,
    TURN_LEFT, TURN_RIGHT,
    ROTATE_TO, STOP,
    
    // 姿态 (4种)
    STAND, SIT, LIE, CROUCH,
    
    // 机械臂 (7种)
    ARM_HOME, ARM_REACH, ARM_GRASP,
    ARM_RELEASE, ARM_LIFT, ARM_LOWER, ARM_WAVE,
    
    // 感知 (4种)
    TAKE_PHOTO, LOOK_AROUND, FOCUS_ON, LISTEN,
    
    // 交互 (3种)
    SPEAK, WAIT, ASK_HELP,
};

// 复合动作 (Composite Actions)
enum class CompositeAction {
    APPROACH_OBJECT,    // 视觉伺服接近物体
    PICKUP_OBJECT,      // 拾取物体(检测+接近+抓取)
    DELIVER_TO_USER,    // 递送给用户(寻人+接近+释放)
    SEARCH_AREA,        // 搜索区域(环顾+移动)
};
```

**执行流程**:
```
Action → PreCheck(安全检查) → Execute(执行) → Monitor(监控) → Result
```

---

### 4. Agent Core (智能体核心)

**职责**: 协调整个ReAct循环，管理任务生命周期

**状态枚举**:
```cpp
enum class AgentState {
    IDLE,           // 空闲,等待任务
    OBSERVING,      // 正在感知
    THINKING,       // 正在推理(等待LLM)
    ACTING,         // 正在执行动作
    COMPLETED,      // 任务完成
    FAILED,         // 任务失败
    ERROR           // 错误状态
};
```

**主循环伪代码**:
```cpp
bool AgentCore::executeTask(string task_desc) {
    initializeTask(task_desc);
    
    while (!isTaskComplete() && !isTimeout()) {
        // 1. Observe
        Observation obs = perception.observe();
        recordObservation(obs);
        
        // 2. Think
        Thought thought = reasoning.think(obs, task_context);
        recordThought(thought);
        
        // 3. Safety Check
        if (!safetyCheck(thought.action)) {
            handleUnsafeAction();
            continue;
        }
        
        // 4. Act
        ActionResult result = execution.execute(thought.action);
        recordResult(result);
        
        // 5. Update Memory
        perception.updateMemory(thought.action, result);
        
        // 6. Check Completion
        if (thought.task_complete || result.is_terminal) {
            break;
        }
    }
    
    return finalizeTask();
}
```

---

## 🔧 技术栈

### 硬件层
- **主控**: ESP32-S3 (双核240MHz, 8MB PSRAM)
- **视觉**: OV2640/OV5640 摄像头
- **听觉**: INMP441数字麦克风 + MAX98357功放
- **运动**: 12×舵机 + PCA9685驱动板
- **机械臂**: 3自由度(可选)
- **传感器**: MPU6050 IMU、VL53L0X测距

### 软件层
- **框架**: ESP-IDF 5.1+
- **RTOS**: FreeRTOS (双核任务调度)
- **AI服务**: 
  - Qwen-VL (多模态理解)
  - Whisper (语音识别)
  - TTS (语音合成)
- **通信**: WiFi + BLE
- **数据格式**: JSON (nlohmann/json)

---

## 📂 项目结构

```
robotDog_agent/
├── README.md                   # 项目说明
├── ARCHITECTURE_DESIGN.md      # 本文档
├── CMakeLists.txt              # CMake配置
├── sdkconfig.defaults          # ESP-IDF默认配置
│
├── src/
│   ├── main.cpp                # 主程序入口
│   ├── config.h                # 全局配置
│   │
│   ├── agent/                  # 智能体核心
│   │   ├── agent_core.h/cpp    # Agent主循环
│   │   ├── task_manager.h/cpp  # 任务管理器
│   │   └── safety_monitor.h/cpp # 安全监控
│   │
│   ├── perception/             # 感知层
│   │   ├── perception_layer.h/cpp
│   │   ├── camera_driver.h/cpp
│   │   ├── audio_driver.h/cpp
│   │   ├── imu_driver.h/cpp
│   │   └── sensor_fusion.h/cpp
│   │
│   ├── reasoning/              # 推理引擎
│   │   ├── reasoning_engine.h/cpp
│   │   ├── llm_client.h/cpp    # LLM客户端
│   │   ├── prompt_builder.h/cpp # 提示词构建
│   │   ├── response_parser.h/cpp # 响应解析
│   │   └── action_planner.h/cpp  # 动作规划
│   │
│   ├── execution/              # 执行层
│   │   ├── execution_layer.h/cpp
│   │   ├── motion_controller.h/cpp
│   │   ├── arm_controller.h/cpp
│   │   ├── speech_controller.h/cpp
│   │   └── composite_actions.h/cpp
│   │
│   ├── hardware/               # 硬件驱动
│   │   ├── servo_driver.h/cpp  # 舵机驱动
│   │   ├── i2c_manager.h/cpp   # I2C管理
│   │   ├── camera.h/cpp        # 摄像头
│   │   ├── microphone.h/cpp    # 麦克风
│   │   └── speaker.h/cpp       # 扬声器
│   │
│   ├── utils/                  # 工具库
│   │   ├── logger.h/cpp        # 日志系统
│   │   ├── json_helper.h/cpp   # JSON工具
│   │   ├── timer.h/cpp         # 定时器
│   │   └── http_client.h/cpp   # HTTP客户端
│   │
│   └── models/                 # 数据模型
│       ├── observation.h       # 观察数据结构
│       ├── thought.h           # 思考数据结构
│       ├── action.h            # 动作数据结构
│       └── task.h              # 任务数据结构
│
├── examples/                   # 示例程序
│   ├── basic_react_demo.cpp    # 基础ReAct演示
│   ├── object_retrieval.cpp    # 物体检索任务
│   └── patrol_task.cpp         # 巡逻任务
│
├── test/                       # 单元测试
│   ├── test_perception.cpp
│   ├── test_reasoning.cpp
│   └── test_execution.cpp
│
└── docs/                       # 文档
    ├── 01_快速开始.md
    ├── 02_硬件连接.md
    ├── 03_API配置.md
    ├── 04_任务编写指南.md
    └── 05_调试技巧.md
```

---

## 🚀 核心优势

### 相比传统FSM

| 维度 | 传统FSM | ReAct智能体 |
|------|---------|------------|
| 控制方式 | 硬编码状态转换 | LLM动态决策 |
| 任务描述 | 预定义指令集 | 自然语言 |
| 扩展性 | 需修改代码 | 改提示词即可 |
| 可解释性 | 黑盒 | 完整思考链 |
| 错误恢复 | 手动设计 | 自主重新规划 |
| 适应性 | 静态流程 | 动态适应环境 |

### 相比原robotDog实现

1. **架构更清晰**: 
   - 原实现混合了FSM和ReAct
   - 新实现纯ReAct架构，概念统一

2. **模块解耦更好**:
   - 原实现感知/推理/执行耦合
   - 新实现三层完全独立，可单独测试

3. **可扩展性更强**:
   - 原实现硬编码动作映射
   - 新实现动作注册机制，易于扩展

4. **代码组织更好**:
   - 原实现文件混乱
   - 新实现按功能分层，结构清晰

---

## 🎯 实现路线图

### Phase 1: 核心框架 (Week 1-2)
- [ ] 搭建项目结构
- [ ] 实现基础数据模型 (Observation/Thought/Action)
- [ ] 实现Agent核心循环框架
- [ ] 实现简单的Prompt模板

### Phase 2: 感知层 (Week 2-3)
- [ ] 摄像头驱动和图像采集
- [ ] IMU驱动和姿态估计
- [ ] 传感器融合
- [ ] 观察数据结构化

### Phase 3: 推理引擎 (Week 3-4)
- [ ] LLM客户端实现 (Qwen-VL)
- [ ] Prompt构建器
- [ ] 响应解析器
- [ ] 动作规划器

### Phase 4: 执行层 (Week 4-5)
- [ ] 基础运动控制
- [ ] 机械臂控制
- [ ] 复合动作实现
- [ ] 安全检查机制

### Phase 5: 集成测试 (Week 5-6)
- [ ] 端到端ReAct循环测试
- [ ] 物体检索任务演示
- [ ] 性能优化
- [ ] 文档完善

---

## 📝 使用示例

### 简单任务
```cpp
AgentCore agent;
agent.init();

// 自然语言任务描述
agent.executeTask("向前走3米然后停下");

// 自动执行ReAct循环:
// Step 1: Observe → 获取IMU状态
// Step 2: Think → "需要前进3米,当前静止"
// Step 3: Act → MOVE_FORWARD(speed=0.5, distance=3.0)
// Step 4: Observe → 检查移动结果
// Step 5: Think → "已到达目标,停止"
// Step 6: Act → STOP
// Task Complete!
```

### 复杂任务
```cpp
agent.executeTask("找到红色的球并拿给我");

// ReAct循环自动展开:
// Step 1: Observe → 拍照
// Step 2: Think → "画面中没看到红球,需要环顾"
// Step 3: Act → LOOK_AROUND
// Step 4: Observe → 新视角拍照
// Step 5: Think → "看到疑似红球在左侧,接近它"
// Step 6: Act → APPROACH_OBJECT(target="red_ball")
// ... (自动规划后续步骤)
```

---

## 🔍 关键技术点

### 1. Prompt Engineering

**系统提示词**:
```
你是一个四足机器狗embodied agent,你的身体由:
- 4条腿,每条3关节(髋/大腿/小腿)
- 1个3自由度机械臂(可选)
- 1个摄像头(前向视野120°)
- 1个IMU(感知姿态)
你的目标是理解任务并通过ReAct循环完成它。
```

**Few-shot示例**:
```json
// 示例1: 简单移动
{
  "task": "向前走2米",
  "observation": "当前静止,电量85%",
  "thought": {
    "reasoning": "任务要求前进2米,当前静止可以直接前进",
    "action": "MOVE_FORWARD",
    "parameters": {"distance": 2.0, "speed": 0.5}
  }
}
```

### 2. 安全机制

```cpp
bool AgentCore::safetyCheck(const Action& action) {
    // 1. 电量检查
    if (battery < 15% && action.is_power_intensive) {
        return false;
    }
    
    // 2. 姿态检查
    if (abs(pitch) > 30° && action.requires_stable_posture) {
        return false;
    }
    
    // 3. 障碍物检查
    if (obstacle_too_close && action == MOVE_FORWARD) {
        return false;
    }
    
    return true;
}
```

### 3. 记忆管理

```cpp
// 短期记忆: 最近N步的观察/思考/动作
deque<Observation> observation_window(max_size=5);
deque<Thought> thought_window(max_size=5);
deque<ActionResult> action_window(max_size=5);

// 构建Prompt时包含历史
string buildPrompt(Observation obs) {
    string prompt = base_prompt;
    prompt += "\n# 最近3步历史:\n";
    for (int i = -3; i < 0; i++) {
        prompt += thought_window[i].toSummary();
        prompt += action_window[i].toSummary();
    }
    prompt += "\n# 当前观察:\n" + obs.toString();
    return prompt;
}
```

---

## 🎉 总结

这个新架构将机器狗打造为**纯粹的具身智能体**,特点包括:

1. ✅ **概念统一**: 只有ReAct循环,没有状态机
2. ✅ **模块解耦**: 感知/推理/执行完全独立
3. ✅ **高扩展性**: 新能力通过动作注册即可
4. ✅ **强可解释**: 完整思考链可追溯
5. ✅ **易于开发**: 调提示词而非改代码

**这是具身AI的最佳实践,代表了机器人智能的未来方向!** 🚀
