# Robot Dog Mobile App

Flutter跨平台移动端控制APP，支持iOS和Android。

## 功能特性

### 1. 实时控制
- 方向盘控制：前进/后退/左转/右转（已统一为walk/turn方法）
- 姿态控制：站立/坐下/躺下
- 特殊动作：握手/旋转/跳舞
- 语音输入控制（已实现）
- 动作录制与回放（已实现）

### 2. 数据监控
- 电池电量显示
- IMU姿态数据（Pitch/Roll/Yaw）
- 传感器数据趋势图表（已实现动态图表）
- 摄像头视频流（已集成WebRTC）

### 3. 连接方式
- WiFi HTTP/WebSocket
- 蓝牙BLE（已实现）

### 4. 数据持久化
- 保存连接配置（IP、端口、连接类型）
- 保存动作序列
- 自动加载历史配置

## 技术栈

- **框架**：Flutter 3.x
- **状态管理**：Provider
- **网络通信**：http, web_socket_channel
- **蓝牙**：flutter_blue_plus
- **图表**：fl_chart
- **视频流**：flutter_webrtc（待实现）

## 快速开始

### 前置条件
- Flutter SDK >= 3.0.0
- Dart SDK >= 3.0.0
- Android Studio / Xcode（用于模拟器）

### 安装依赖
```bash
cd robotDog_app
flutter pub get
```

### 运行APP
```bash
# 在模拟器/真机上运行
flutter run

# 指定设备
flutter devices
flutter run -d <device_id>

# 构建APK
flutter build apk --release

# 构建iOS
flutter build ios --release
```

## 项目结构

```
lib/
├── main.dart                    # 入口文件
├── services/
│   └── robot_service.dart       # 机器狗通信服务
└── screens/
    ├── home_screen.dart         # 主界面
    ├── control_screen.dart      # 控制界面
    ├── monitor_screen.dart      # 监控界面
    └── settings_screen.dart     # 设置界面
```

## API接口

### HTTP端点
- `GET /health` - 健康检查
- `POST /command` - 发送控制指令

### WebSocket
- `ws://<ip>:8080/ws` - 实时数据推送

### 指令格式
```json
// 行走指令
{
  "action": "walk",
  "params": {
    "speed": 0.5,      // 速度 0.0-1.0
    "direction": 0.0   // 方向角 0-360° (0=前进, 180=后退)
  }
}

// 转向指令
{
  "action": "turn",
  "params": {
    "rate": -0.5  // 转向速率 -1.0到1.0 (负=左转, 正=右转)
  }
}

// 姿态指令
{
  "action": "standup"  // 或 sitdown, liedown
}
```

## 待完善功能

1. **SLAM地图与导航**：显示SLAM地图和路径规划
2. **WebRTC信令交换**：完善与后端的WebRTC信令协议对接

## 配置说明

在Settings界面修改机器狗IP地址，默认为`192.168.1.100:8080`。

确保手机与机器狗在同一局域网内。
