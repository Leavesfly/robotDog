import 'dart:async';
import 'dart:convert';
import 'package:flutter/foundation.dart';
import 'package:http/http.dart' as http;
import 'package:web_socket_channel/web_socket_channel.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'sensor_data_service.dart';
import 'storage_service.dart';

enum RobotState {
  idle,
  standing,
  sitting,
  walking,
  error,
}

enum ConnectionType {
  wifi,
  bluetooth,
}

class RobotService extends ChangeNotifier {
  final SensorDataService _sensorDataService;
  StorageService? _storageService;
  
  RobotService(this._sensorDataService);
  
  // 设置持久化服务
  void setStorageService(StorageService storage) {
    _storageService = storage;
  }
  
  String _robotIp = '192.168.1.100';
  int _robotPort = 8080;
  ConnectionType _connectionType = ConnectionType.wifi;
  RobotState _state = RobotState.idle;
  bool _isConnected = false;
  
  WebSocketChannel? _wsChannel;
  StreamSubscription? _wsSubscription;
  
  // BLE 相关
  BluetoothDevice? _bleDevice;
  BluetoothCharacteristic? _bleCharacteristic;
  StreamSubscription? _bleScanSubscription;
  StreamSubscription? _bleStateSubscription;
  
  // BLE UUID (需与后端一致)
  static const String _bleServiceUuid = '4fafc201-1fb5-459e-8fcc-c5c9c331914b';
  static const String _bleCharacteristicUuid = 'beb5483e-36e1-4688-b7f5-ea07361b26a8';
  
  // 传感器数据
  Map<String, dynamic> _sensorData = {
    'battery': 0.0,
    'pitch': 0.0,
    'roll': 0.0,
    'yaw': 0.0,
  };
  
  // Getters
  String get robotIp => _robotIp;
  int get robotPort => _robotPort;
  RobotState get state => _state;
  bool get isConnected => _isConnected;
  Map<String, dynamic> get sensorData => _sensorData;
  
  // 动作录制回调
  Function(String action, Map<String, dynamic>? params)? onCommandSent;
  
  // 连接到机器狗
  Future<bool> connect() async {
    try {
      if (_connectionType == ConnectionType.wifi) {
        return await _connectWiFi();
      } else {
        return await _connectBluetooth();
      }
    } catch (e) {
      debugPrint('Connection error: $e');
      return false;
    }
  }
  
  // WiFi连接
  Future<bool> _connectWiFi() async {
    try {
      // HTTP健康检查
      final response = await http.get(
        Uri.parse('http://$_robotIp:$_robotPort/health'),
      ).timeout(const Duration(seconds: 5));
      
      if (response.statusCode == 200) {
        _isConnected = true;
        
        // 建立WebSocket连接（实时数据）
        _wsChannel = WebSocketChannel.connect(
          Uri.parse('ws://$_robotIp:$_robotPort/ws'),
        );
        
        _wsSubscription = _wsChannel!.stream.listen(
          _handleWebSocketMessage,
          onError: (error) {
            debugPrint('WebSocket error: $error');
            _isConnected = false;
            notifyListeners();
          },
          onDone: () {
            debugPrint('WebSocket closed');
            _isConnected = false;
            notifyListeners();
          },
        );
        
        notifyListeners();
        return true;
      }
    } catch (e) {
      debugPrint('WiFi connection failed: $e');
    }
    
    return false;
  }
  
  // 蓝牙连接
  Future<bool> _connectBluetooth() async {
    try {
      debugPrint('BLE: 开始扫描蓝牙设备...');
      
      // 检查蓝牙是否开启
      final isSupported = await FlutterBluePlus.isSupported;
      if (!isSupported) {
        debugPrint('BLE: 设备不支持蓝牙');
        return false;
      }
      
      // 开启蓝牙
      if (await FlutterBluePlus.adapterState.first != BluetoothAdapterState.on) {
        debugPrint('BLE: 蓝牙未开启');
        return false;
      }
      
      // 扫描设备
      await FlutterBluePlus.startScan(
        timeout: const Duration(seconds: 10),
        androidUsesFineLocation: true,
      );
      
      // 查找机器狗设备 (通过设备名称或服务UUID)
      BluetoothDevice? targetDevice;
      
      _bleScanSubscription = FlutterBluePlus.scanResults.listen((results) {
        for (var result in results) {
          // 查找名为 "RobotDog" 的设备
          if (result.device.name.contains('RobotDog') || 
              result.device.name.contains('ESP32')) {
            targetDevice = result.device;
            debugPrint('BLE: 找到设备: ${result.device.name}');
            FlutterBluePlus.stopScan();
          }
        }
      });
      
      // 等待扫描完成
      await Future.delayed(const Duration(seconds: 10));
      await FlutterBluePlus.stopScan();
      _bleScanSubscription?.cancel();
      
      if (targetDevice == null) {
        debugPrint('BLE: 未找到机器狗设备');
        return false;
      }
      
      // 连接设备
      _bleDevice = targetDevice;
      debugPrint('BLE: 连接设备...');
      await _bleDevice!.connect(timeout: const Duration(seconds: 15));
      
      // 发现服务
      debugPrint('BLE: 发现服务...');
      final services = await _bleDevice!.discoverServices();
      
      // 查找命令特征
      for (var service in services) {
        if (service.uuid.toString() == _bleServiceUuid) {
          for (var characteristic in service.characteristics) {
            if (characteristic.uuid.toString() == _bleCharacteristicUuid) {
              _bleCharacteristic = characteristic;
              debugPrint('BLE: 找到命令特征');
              break;
            }
          }
        }
      }
      
      if (_bleCharacteristic == null) {
        debugPrint('BLE: 未找到命令特征');
        await _bleDevice?.disconnect();
        return false;
      }
      
      // 订阅通知 (接收传感器数据)
      if (_bleCharacteristic!.properties.notify) {
        await _bleCharacteristic!.setNotifyValue(true);
        _bleStateSubscription = _bleCharacteristic!.lastValueStream.listen((value) {
          _handleBleData(value);
        });
      }
      
      _isConnected = true;
      notifyListeners();
      debugPrint('BLE: 连接成功');
      return true;
    } catch (e) {
      debugPrint('BLE connection failed: $e');
      await _bleDevice?.disconnect();
      return false;
    }
  }
  
  // 处理BLE数据
  void _handleBleData(List<int> data) {
    try {
      final message = String.fromCharCodes(data);
      final jsonData = jsonDecode(message);
      
      if (jsonData['type'] == 'sensor') {
        _sensorData = jsonData['data'];
        // 记录历史数据
        _sensorDataService.updateSensorData(_sensorData);
        notifyListeners();
      } else if (jsonData['type'] == 'state') {
        _state = _parseState(jsonData['state']);
        notifyListeners();
      }
    } catch (e) {
      debugPrint('BLE data parse error: $e');
    }
  }
  
  // 断开连接
  void disconnect() {
    if (_connectionType == ConnectionType.wifi) {
      _wsSubscription?.cancel();
      _wsChannel?.sink.close();
    } else if (_connectionType == ConnectionType.bluetooth) {
      _bleScanSubscription?.cancel();
      _bleStateSubscription?.cancel();
      _bleDevice?.disconnect();
      _bleDevice = null;
      _bleCharacteristic = null;
    }
    _isConnected = false;
    notifyListeners();
  }
  
  // 处理WebSocket消息
  void _handleWebSocketMessage(dynamic message) {
    try {
      final data = jsonDecode(message);
      
      if (data['type'] == 'sensor') {
        _sensorData = data['data'];
        // 记录历史数据
        _sensorDataService.updateSensorData(_sensorData);
        notifyListeners();
      } else if (data['type'] == 'state') {
        _state = _parseState(data['state']);
        notifyListeners();
      }
    } catch (e) {
      debugPrint('Message parse error: $e');
    }
  }
  
  RobotState _parseState(String stateStr) {
    switch (stateStr) {
      case 'standing':
        return RobotState.standing;
      case 'sitting':
        return RobotState.sitting;
      case 'walking':
        return RobotState.walking;
      case 'error':
        return RobotState.error;
      default:
        return RobotState.idle;
    }
  }
  
  // 发送命令（扩展版）
  Future<bool> sendCommand(
    String action, {
    Map<String, dynamic>? params,
    String? taskId,      // 新增：任务ID（可选）
    String? actionId,    // 新增：动作ID（可选）
    String? robotId,     // 新增：机器人id（可选）
  }) async {
    if (!_isConnected) {
      debugPrint('Not connected');
      return false;
    }
    
    // 触发录制回调
    onCommandSent?.call(action, params);
    
    try {
      final body = {
        'action': action,
        if (params != null) 'params': params,
        if (taskId != null) 'task_id': taskId,
        if (actionId != null) 'action_id': actionId,
        if (robotId != null) 'robot_id': robotId,
        'timestamp': DateTime.now().toUtc().toIso8601String(),
      };
      
      if (_connectionType == ConnectionType.wifi) {
        // WiFi HTTP 命令
        final response = await http.post(
          Uri.parse('http://$_robotIp:$_robotPort/command'),
          headers: {'Content-Type': 'application/json'},
          body: jsonEncode(body),
        ).timeout(const Duration(seconds: 5));
        
        return response.statusCode == 200;
      } else if (_connectionType == ConnectionType.bluetooth) {
        // BLE 命令
        if (_bleCharacteristic == null) {
          debugPrint('BLE characteristic not available');
          return false;
        }
        
        final message = jsonEncode(body);
        final data = message.codeUnits;
        
        await _bleCharacteristic!.write(data, withoutResponse: false);
        return true;
      }
      
      return false;
    } catch (e) {
      debugPrint('Command failed: $e');
      return false;
    }
  }
  
  // 运动控制命令（统一使用 walk 和 turn 方法）
  
  /// 行走控制
  /// [speed] 速度 0.0-1.0
  /// [direction] 方向角度 0-360 (0=前进, 180=后退)
  Future<bool> walk({double speed = 0.5, double direction = 0.0}) => 
      sendCommand('walk', params: {
        'speed': speed,
        'direction': direction,
      });
  
  /// 前进 (使用 walk 方法，方向0度)
  Future<bool> forward({double speed = 0.5}) => 
      walk(speed: speed, direction: 0.0);
  
  /// 后退 (使用 walk 方法，方向180度)
  Future<bool> backward({double speed = 0.5}) => 
      walk(speed: speed, direction: 180.0);
  
  /// 转向控制
  /// [rate] 转向速率 -1.0到1.0 (负值=左转, 正值=右转)
  Future<bool> turn({double rate = 0.0}) => 
      sendCommand('turn', params: {'rate': rate});
  
  /// 左转 (使用 turn 方法，负值)
  Future<bool> turnLeft({double rate = -0.5}) => 
      turn(rate: rate);
  
  /// 右转 (使用 turn 方法，正值)
  Future<bool> turnRight({double rate = 0.5}) => 
      turn(rate: rate);
  
  Future<bool> stop() => sendCommand('stop');
  
  // 姿态控制
  Future<bool> stand() => sendCommand('standup');
  Future<bool> sit() => sendCommand('sitdown');
  Future<bool> lie() => sendCommand('liedown');
  
  // 特殊动作
  Future<bool> shakeHand() => sendCommand('shake_hand');
  Future<bool> spin() => sendCommand('spin');
  Future<bool> dance() => sendCommand('dance');
  
  // 语音输入
  Future<bool> sendVoiceCommand(String text) => 
      sendCommand('voice', params: {'text': text});
  
  // 设置机器人IP
  void setRobotIp(String ip) {
    _robotIp = ip;
    _storageService?.saveRobotIp(ip);
    notifyListeners();
  }
  
  // 设置连接类型
  void setConnectionType(ConnectionType type) {
    if (_isConnected) {
      disconnect();
    }
    _connectionType = type;
    _storageService?.saveConnectionType(
      type == ConnectionType.bluetooth ? 'bluetooth' : 'wifi',
    );
    notifyListeners();
  }
  
  // 获取当前连接类型
  ConnectionType get connectionType => _connectionType;
  
  @override
  void dispose() {
    disconnect();
    super.dispose();
  }
}
