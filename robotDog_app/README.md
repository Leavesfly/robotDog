# 📱 RobotDog App - 移动端控制应用

**Flutter跨平台机器狗控制APP (iOS & Android)**

[![Flutter](https://img.shields.io/badge/Flutter-3.x-02569B.svg)](https://flutter.dev/)
[![Dart](https://img.shields.io/badge/Dart-3.0+-0175C2.svg)](https://dart.dev/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

---

## 📋 项目简介

RobotDog App 是基于 Flutter 开发的跨平台移动端控制应用，为 RobotDog 机器狗提供实时控制、数据监控和任务管理功能。支持 **WiFi** 和 **蓝牙BLE** 两种连接方式，提供语音控制、视频流显示、传感器数据可视化等丰富功能。

### 🌟 核心特点

- 🎮 **实时控制** - 方向盘控制、姿态切换、特殊动作执行
- 🎤 **语音控制** - 集成语音识别,自然语言下达指令
- 📹 **视频流显示** - WebRTC 实时摄像头画面
- 📊 **数据可视化** - 电池、IMU姿态实时图表
- 🔗 **双连接模式** - WiFi (HTTP/WebSocket) + 蓝牙 BLE
- 🎬 **动作录制回放** - 录制、保存、回放控制序列
- 💾 **数据持久化** - 自动保存连接配置和动作序列
- 🔄 **状态同步** - 实时传感器数据推送

---

## ✨ 功能特性

### 已完成的7项核心功能

#### 1️⃣ 运动控制方法统一 ⭐️ 重要
将原有的 `forward/backward/turnLeft/turnRight` 更新为统一的 **`walk(speed, direction)`** 和 **`turn(rate)`** 方法,与后端 MotionController API 保持一致。

**接口说明**:
```dart
// 统一行走接口
await robot.walk(
  speed: 0.5,      // 速度 0.0-1.0
  direction: 0.0   // 方向角 0-360° (0°=前进, 180°=后退, 90°=右移)
);

// 统一转向接口
await robot.turn(
  rate: -0.5  // 转向速率 -1.0到1.0 (负值=左转, 正值=右转)
);
```

#### 2️⃣ 语音控制功能
集成 **speech_to_text** 插件，实现语音转文字控制。

**功能亮点**:
- ✅ 麦克风权限管理
- ✅ 实时显示语音识别结果
- ✅ 支持中文识别
- ✅ 识别结果直接发送给机器狗执行

**实现文件**: `lib/services/voice_service.dart`

#### 3️⃣ 视频流显示
集成 **WebRTC** 实现实时摄像头画面显示。

**功能亮点**:
- ✅ WebRTC 视频流接收
- ✅ 在监控界面全屏显示
- ✅ 连接/断开视频流控制
- ✅ 错误状态提示

**实现文件**: `lib/services/video_service.dart`

#### 4️⃣ 蓝牙BLE控制
使用 **flutter_blue_plus** 实现蓝牙低功耗控制。

**功能亮点**:
- ✅ BLE设备扫描和连接
- ✅ 通过BLE发送控制指令
- ✅ 接收传感器数据通知
- ✅ 在设置界面切换 WiFi/蓝牙连接方式

**UUID 定义**:
- Service UUID: `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
- Control Characteristic: `beb5483e-36e1-4688-b7f5-ea07361b26a8`
- Sensor Characteristic: `cba1d466-344c-4be3-ab3f-189f80dd7518`

**实现文件**: 集成在 `lib/services/robot_service.dart`

#### 5️⃣ 实时传感器数据图表
使用 **fl_chart** 实现动态数据图表显示。

**功能亮点**:
- ✅ 电池、Pitch、Roll、Yaw 四项数据趋势图
- ✅ 动态更新,保留最近100个数据点
- ✅ 支持折线图/柱状图切换
- ✅ 时间戳标注

**实现文件**: `lib/services/sensor_data_service.dart`

#### 6️⃣ 动作录制与回放
实现控制指令序列的录制、保存和回放功能。

**功能亮点**:
- ✅ 录制控制指令序列 (包含时间戳)
- ✅ 保存多个命名动作序列
- ✅ 回放时自动执行延时
- ✅ 完整的 UI 交互 (录制/停止/保存/播放/删除)
- ✅ 动作序列持久化存储

**实现文件**: `lib/services/action_recorder_service.dart`

#### 7️⃣ 数据持久化
使用 **shared_preferences** 实现本地数据存储。

**持久化数据**:
- ✅ 机器人连接配置 (IP地址、端口、连接类型)
- ✅ 动作序列数据
- ✅ 应用启动时自动加载
- ✅ 数据变更时自动保存

**实现文件**: `lib/services/storage_service.dart`

---

## 🏗️ 技术架构

### 技术栈

| 类别 | 技术方案 |
|------|---------|
| **框架** | Flutter 3.x |
| **语言** | Dart 3.0+ |
| **状态管理** | Provider |
| **网络通信** | http, web_socket_channel |
| **蓝牙** | flutter_blue_plus |
| **语音** | speech_to_text |
| **视频流** | flutter_webrtc |
| **图表** | fl_chart |
| **存储** | shared_preferences |

### 架构设计

```
┌─────────────────────────────────────────────────────────┐
│                     RobotDog App                         │
└─────────────────────────────────────────────────────────┘
                          │
        ┌─────────────────┼─────────────────┐
        │                 │                 │
   ┌────▼────┐      ┌─────▼─────┐    ┌─────▼──────┐
   │ Screens │      │ Services  │    │   Models   │
   │  (UI)   │◄─────┤(业务逻辑)  │    │  (数据)     │
   └─────────┘      └───────────┘    └────────────┘
                          │
        ┌─────────────────┼─────────────────────┐
        │                 │                     │
   ┌────▼────┐      ┌─────▼──────┐      ┌──────▼──────┐
   │ Robot   │      │   Voice    │      │   Video     │
   │ Service │      │  Service   │      │   Service   │
   └─────────┘      └────────────┘      └─────────────┘
        │
   ┌────▼────────────────────────┐
   │ WiFi (HTTP/WebSocket)  BLE  │
   └─────────────────────────────┘
```

### 服务层架构

#### RobotService (核心通信服务)
**职责**: 管理与机器狗的所有通信

```dart
class RobotService {
  // 连接管理
  Future<bool> connect(String ip, int port, ConnectionType type);
  Future<void> disconnect();
  
  // 运动控制 (统一接口)
  Future<void> walk(double speed, double direction);
  Future<void> turn(double rate);
  
  // 姿态控制
  Future<void> stand();
  Future<void> sit();
  Future<void> lie();
  
  // 传感器数据流
  Stream<SensorData> get sensorStream;
  
  // BLE 控制
  Future<void> scanBleDevices();
  Future<void> connectBle(BluetoothDevice device);
}
```

**实现文件**: `lib/services/robot_service.dart`

#### VoiceService (语音控制服务)
**职责**: 语音识别和转换

```dart
class VoiceService {
  // 初始化语音识别
  Future<void> init();
  
  // 开始/停止录音
  Future<void> startListening();
  Future<void> stopListening();
  
  // 识别结果流
  Stream<String> get recognitionStream;
  
  // 权限管理
  Future<bool> checkPermissions();
}
```

**实现文件**: `lib/services/voice_service.dart`

#### VideoService (视频流服务)
**职责**: WebRTC 视频流接收

```dart
class VideoService {
  // 连接视频流
  Future<void> connect(String signalServerUrl);
  Future<void> disconnect();
  
  // 视频渲染器
  RTCVideoRenderer get renderer;
  
  // 连接状态
  Stream<VideoConnectionState> get stateStream;
}
```

**实现文件**: `lib/services/video_service.dart`

#### ActionRecorderService (动作录制服务)
**职责**: 动作序列录制与回放

```dart
class ActionRecorderService {
  // 录制控制
  void startRecording();
  void stopRecording();
  void saveSequence(String name);
  
  // 回放
  Future<void> playSequence(String name, RobotService robot);
  
  // 序列管理
  List<ActionSequence> getSavedSequences();
  void deleteSequence(String name);
}
```

**实现文件**: `lib/services/action_recorder_service.dart`

#### SensorDataService (传感器数据服务)
**职责**: 传感器数据历史管理

```dart
class SensorDataService {
  // 数据管理
  void addDataPoint(SensorData data);
  List<SensorData> getHistory();
  
  // 数据流
  Stream<List<SensorData>> get historyStream;
  
  // 统计
  double getAverageValue(SensorType type);
  double getMinValue(SensorType type);
  double getMaxValue(SensorType type);
}
```

**实现文件**: `lib/services/sensor_data_service.dart`

#### StorageService (数据持久化服务)
**职责**: 本地数据存储

```dart
class StorageService {
  // 连接配置
  Future<void> saveConnectionConfig(ConnectionConfig config);
  Future<ConnectionConfig?> loadConnectionConfig();
  
  // 动作序列
  Future<void> saveActionSequences(List<ActionSequence> sequences);
  Future<List<ActionSequence>> loadActionSequences();
}
```

**实现文件**: `lib/services/storage_service.dart`

---

## 📱 界面功能

### 主界面 (HomeScreen)
- 显示机器狗连接状态
- 快速连接/断开按钮
- 导航到各功能界面
- 显示基本传感器数据 (电量、姿态)

**文件**: `lib/screens/home_screen.dart`

### 控制界面 (ControlScreen)
**运动控制区**:
- 🕹️ 虚拟摇杆: 方向控制 (使用 walk 方法)
- ↔️ 转向按钮: 左转/右转 (使用 turn 方法)
- ⏸️ 停止按钮: 紧急停止

**姿态控制区**:
- 🧍 站立 (Stand)
- 🪑 坐下 (Sit)
- 🛌 躺下 (Lie)

**特殊动作区**:
- 👋 握手 (Handshake)
- 🔄 旋转 (Spin)
- 💃 跳舞 (Dance)

**语音控制**:
- 🎤 点击麦克风图标开始录音
- 实时显示识别文本
- 自动发送指令到机器狗

**动作录制**:
- ⏺️ 录制按钮: 开始/停止录制
- 💾 保存按钮: 保存动作序列
- ▶️ 回放按钮: 选择并回放序列

**文件**: `lib/screens/control_screen.dart`

### 监控界面 (MonitorScreen)
**视频流区**:
- 📹 实时摄像头画面 (WebRTC)
- 🔌 连接/断开视频流按钮
- 全屏显示

**传感器数据区**:
- 🔋 电池电量 (百分比 + 图表)
- 📐 Pitch (俯仰角图表)
- 📐 Roll (横滚角图表)
- 📐 Yaw (偏航角图表)
- 📊 图表类型切换 (折线图/柱状图)

**数据统计**:
- 当前值、平均值、最大值、最小值

**文件**: `lib/screens/monitor_screen.dart`

### 任务界面 (TaskScreen)
**ReAct任务管理**:
- 📝 输入任务描述 (自然语言)
- 🚀 执行任务按钮
- 📋 任务历史记录
- 🔍 查看思考链 (Thought Chain)
- ⏸️ 暂停/继续任务

**示例任务**:
- "找到红色的球并拿给我"
- "巡逻房间一圈"
- "向前走3米然后停下"

**文件**: `lib/screens/task_screen.dart`

### 设置界面 (SettingsScreen)
**连接配置**:
- 📡 连接类型选择 (WiFi / 蓝牙BLE)
- 🌐 WiFi配置:
  - IP地址输入
  - 端口配置 (默认8080)
- 📲 蓝牙配置:
  - 设备扫描列表
  - 设备连接状态

**应用设置**:
- 🎨 主题切换 (亮色/暗色)
- 🌍 语言设置
- 📊 数据采集频率
- 🔊 音效开关

**关于**:
- ℹ️ 应用版本
- 📄 开源许可证
- 👨‍💻 开发团队

**文件**: `lib/screens/settings_screen.dart`

---

## 🚀 快速开始

### 前置条件

- **Flutter SDK**: 3.0.0 或更高版本
- **Dart SDK**: 3.0.0 或更高版本
- **开发工具**: 
  - Android Studio (Android开发)
  - Xcode (iOS开发, 需macOS)
- **设备**: Android 6.0+ 或 iOS 12.0+

### 安装步骤

#### 1. 安装 Flutter

```bash
# macOS/Linux
git clone https://github.com/flutter/flutter.git -b stable
export PATH="$PATH:`pwd`/flutter/bin"

# Windows
# 下载 Flutter SDK: https://flutter.dev/docs/get-started/install

# 验证安装
flutter doctor
```

#### 2. 克隆项目

```bash
git clone <repository-url>
cd robotDog/robotDog_app
```

#### 3. 安装依赖

```bash
flutter pub get
```

#### 4. 配置权限

**Android** (`android/app/src/main/AndroidManifest.xml`):
```xml
<!-- 网络权限 -->
<uses-permission android:name="android.permission.INTERNET"/>
<uses-permission android:name="android.permission.ACCESS_NETWORK_STATE"/>

<!-- 蓝牙权限 -->
<uses-permission android:name="android.permission.BLUETOOTH"/>
<uses-permission android:name="android.permission.BLUETOOTH_ADMIN"/>
<uses-permission android:name="android.permission.BLUETOOTH_SCAN"/>
<uses-permission android:name="android.permission.BLUETOOTH_CONNECT"/>

<!-- 麦克风权限 -->
<uses-permission android:name="android.permission.RECORD_AUDIO"/>

<!-- 位置权限 (蓝牙扫描需要) -->
<uses-permission android:name="android.permission.ACCESS_FINE_LOCATION"/>
```

**iOS** (`ios/Runner/Info.plist`):
```xml
<!-- 麦克风权限 -->
<key>NSMicrophoneUsageDescription</key>
<string>需要麦克风权限进行语音控制</string>

<!-- 蓝牙权限 -->
<key>NSBluetoothAlwaysUsageDescription</key>
<string>需要蓝牙权限连接机器狗</string>

<!-- 本地网络权限 -->
<key>NSLocalNetworkUsageDescription</key>
<string>需要本地网络权限连接机器狗</string>
```

#### 5. 运行应用

```bash
# 查看可用设备
flutter devices

# 在连接的设备上运行
flutter run

# 指定设备运行
flutter run -d <device_id>

# 热重载开发模式
flutter run --debug
```

#### 6. 构建发布版本

```bash
# Android APK
flutter build apk --release

# Android App Bundle (推荐Google Play)
flutter build appbundle --release

# iOS (需要macOS和Xcode)
flutter build ios --release
```

---

## 🎮 使用指南

### 首次连接

1. **启动应用**,进入设置界面
2. **选择连接方式**:
   - **WiFi**: 输入机器狗的IP地址 (例如: `192.168.1.100`)
   - **蓝牙**: 点击扫描,选择"RobotDog"设备
3. **点击连接**,等待连接成功提示
4. **返回主界面**,开始控制

### 运动控制

#### 方向控制 (使用摇杆)
1. 进入控制界面
2. 拖动虚拟摇杆:
   - 向上推: 前进 (direction=0°)
   - 向下拉: 后退 (direction=180°)
   - 向左/右: 侧移 (direction=90°/270°)
3. 摇杆距离控制速度 (0.0-1.0)

#### 转向控制
1. 点击左转/右转按钮
2. 按住持续转向
3. 松开停止转向

#### 姿态切换
直接点击站立/坐下/躺下按钮

### 语音控制

1. 点击麦克风图标
2. 说出指令 (例如: "向前走")
3. 等待识别结果显示
4. 自动发送给机器狗执行

**支持的语音指令示例**:
- "向前走" / "后退" / "左转" / "右转"
- "站起来" / "坐下" / "躺下"
- "握手" / "转圈" / "跳舞"
- "停止" / "回家"

### 动作录制与回放

#### 录制动作序列
1. 点击录制按钮 (⏺️)
2. 进行一系列控制操作
3. 点击停止录制
4. 输入动作名称并保存

#### 回放动作序列
1. 点击回放按钮 (▶️)
2. 从列表中选择已保存的动作序列
3. 机器狗自动执行整个序列 (包含时间延迟)

### 视频流查看

1. 进入监控界面
2. 点击"连接视频流"按钮
3. 等待视频画面显示
4. 点击"断开"停止视频流

### 传感器数据监控

1. 进入监控界面
2. 查看实时数据图表
3. 切换图表类型 (折线图/柱状图)
4. 查看数据统计信息

---

## 🔌 API 接口

### HTTP 端点 (WiFi模式)

#### 基础端点
```
GET  /health              # 健康检查
POST /command             # 发送控制指令
GET  /status              # 获取机器狗状态
```

#### 控制指令格式

**行走指令** (统一接口):
```json
{
  "action": "walk",
  "params": {
    "speed": 0.5,       // 速度 0.0-1.0
    "direction": 0.0    // 方向角 0-360° (0=前进, 180=后退)
  }
}
```

**转向指令** (统一接口):
```json
{
  "action": "turn",
  "params": {
    "rate": -0.5  // 转向速率 -1.0到1.0 (负=左转, 正=右转)
  }
}
```

**姿态指令**:
```json
{
  "action": "stand"  // 或 "sit", "lie", "crouch"
}
```

**任务指令** (ReAct):
```json
{
  "action": "execute_task",
  "params": {
    "description": "找到红色的球并拿给我"
  }
}
```

### WebSocket 端点

**实时数据推送**:
```
ws://<ip>:8080/ws
```

**消息格式**:
```json
{
  "type": "sensor_data",
  "timestamp": "2026-01-03T19:30:00Z",
  "data": {
    "battery": 0.85,
    "pitch": 2.5,
    "roll": -1.2,
    "yaw": 15.3,
    "temperature": 45.2
  }
}
```

### BLE 特征值

**Service UUID**:
```
4fafc201-1fb5-459e-8fcc-c5c9c331914b
```

**Control Characteristic** (写入):
```
UUID: beb5483e-36e1-4688-b7f5-ea07361b26a8
格式: JSON字符串 (与HTTP指令格式相同)
```

**Sensor Characteristic** (通知):
```
UUID: cba1d466-344c-4be3-ab3f-189f80dd7518
格式: JSON字符串 (传感器数据)
```

---

## 📂 项目结构

```
robotDog_app/
├── lib/
│   ├── main.dart                    # 应用入口
│   │
│   ├── screens/                     # 界面层
│   │   ├── home_screen.dart         # 主界面
│   │   ├── control_screen.dart      # 控制界面
│   │   ├── monitor_screen.dart      # 监控界面
│   │   ├── task_screen.dart         # 任务界面
│   │   └── settings_screen.dart     # 设置界面
│   │
│   ├── services/                    # 服务层
│   │   ├── robot_service.dart       # 机器狗通信服务
│   │   ├── voice_service.dart       # 语音控制服务
│   │   ├── video_service.dart       # 视频流服务
│   │   ├── sensor_data_service.dart # 传感器数据服务
│   │   ├── action_recorder_service.dart  # 动作录制服务
│   │   ├── storage_service.dart     # 数据持久化服务
│   │   └── task_service.dart        # 任务管理服务
│   │
│   ├── models/                      # 数据模型
│   │   ├── sensor_data.dart
│   │   ├── connection_config.dart
│   │   ├── action_sequence.dart
│   │   └── task_state.dart
│   │
│   ├── widgets/                     # 通用组件
│   │   ├── joystick.dart
│   │   ├── sensor_chart.dart
│   │   ├── video_player.dart
│   │   └── action_list.dart
│   │
│   └── utils/                       # 工具类
│       ├── constants.dart
│       └── helpers.dart
│
├── android/                         # Android配置
├── ios/                             # iOS配置
├── test/                            # 单元测试
├── pubspec.yaml                     # 依赖配置
└── README.md                        # 本文档
```

---

## 🔧 配置说明

### 依赖配置 (pubspec.yaml)

```yaml
dependencies:
  flutter:
    sdk: flutter
  
  # 状态管理
  provider: ^6.0.0
  
  # 网络通信
  http: ^1.1.0
  web_socket_channel: ^2.4.0
  
  # 蓝牙
  flutter_blue_plus: ^1.14.0
  
  # 语音识别
  speech_to_text: ^6.3.0
  
  # 视频流
  flutter_webrtc: ^0.9.0
  
  # 图表
  fl_chart: ^0.64.0
  
  # 本地存储
  shared_preferences: ^2.2.0
  
  # 权限管理
  permission_handler: ^11.0.0
```

### 默认配置

编辑 `lib/utils/constants.dart`:

```dart
class RobotConfig {
  static const String defaultIp = '192.168.1.100';
  static const int defaultPort = 8080;
  static const String bleServiceUuid = '4fafc201-1fb5-459e-8fcc-c5c9c331914b';
  
  // WebSocket配置
  static const String wsPath = '/ws';
  static const int wsReconnectDelay = 3000; // ms
  
  // 数据采集配置
  static const int sensorDataLimit = 100;  // 保留最近100个数据点
  static const int chartUpdateInterval = 100;  // ms
}
```

---

## 🐛 调试技巧

### 1. 查看日志

```bash
# Flutter日志
flutter logs

# 过滤特定标签
flutter logs | grep "RobotService"

# Android原生日志
adb logcat | grep Flutter
```

### 2. 调试模式运行

```bash
# 启用详细日志
flutter run --verbose

# 性能分析
flutter run --profile

# 调试构建
flutter run --debug
```

### 3. 网络调试

**抓包工具**: Charles Proxy / Fiddler

**测试HTTP连接**:
```bash
curl -X POST http://192.168.1.100:8080/command \
  -H "Content-Type: application/json" \
  -d '{"action":"stand"}'
```

**测试WebSocket**:
```bash
# 使用 websocat
websocat ws://192.168.1.100:8080/ws
```

### 4. BLE调试

**Android**:
- 安装 nRF Connect 应用扫描BLE设备
- 查看服务和特征值

**iOS**:
- 安装 LightBlue 应用扫描BLE设备

---

## 📊 性能指标

| 指标 | 数值 |
|------|------|
| **应用大小 (Android)** | ~15 MB |
| **应用大小 (iOS)** | ~20 MB |
| **启动时间** | < 2s |
| **内存占用** | ~100 MB |
| **网络延迟 (WiFi)** | 50-200 ms |
| **BLE延迟** | 100-300 ms |
| **视频帧率** | 15-30 FPS |
| **图表刷新率** | 10 Hz |

---

## 🔮 待完善功能

### 高优先级
- [ ] **WebRTC信令优化** - 完善信令交换协议
- [ ] **离线模式** - 缓存指令,网络恢复后同步
- [ ] **多语言支持** - 国际化 (i18n)

### 中优先级
- [ ] **SLAM地图显示** - 在监控界面显示SLAM地图和路径规划
- [ ] **手势控制** - 通过手势滑动控制机器狗
- [ ] **云端同步** - 动作序列云端存储和分享

### 低优先级
- [ ] **VR/AR模式** - 沉浸式控制体验
- [ ] **多机器狗管理** - 同时控制多台机器狗
- [ ] **社区功能** - 动作序列分享社区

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

- **代码风格**: 遵循 Dart官方风格指南
- **命名规范**: 使用驼峰命名法
- **注释**: 公开API需要文档注释
- **测试**: 新功能需要单元测试

---

## 📄 许可证

本项目采用 [MIT License](LICENSE) 开源许可证。

---

## 🙏 致谢

### 开源项目

- [Flutter](https://flutter.dev/) - 跨平台UI框架
- [flutter_blue_plus](https://pub.dev/packages/flutter_blue_plus) - 蓝牙BLE库
- [speech_to_text](https://pub.dev/packages/speech_to_text) - 语音识别库
- [flutter_webrtc](https://pub.dev/packages/flutter_webrtc) - WebRTC库
- [fl_chart](https://pub.dev/packages/fl_chart) - 图表库

---

<div align="center">

**用手机,让机器狗动起来!** 📱🤖

Made with ❤️ by RobotDog Team

</div>
