import 'dart:collection';
import 'package:flutter/foundation.dart';

/// 传感器数据点
class SensorDataPoint {
  final DateTime timestamp;
  final double value;
  
  SensorDataPoint(this.timestamp, this.value);
}

/// 传感器数据服务 - 存储和管理历史数据
class SensorDataService extends ChangeNotifier {
  // 最大存储数据点数量
  static const int _maxDataPoints = 100;
  
  // 各类传感器数据历史记录
  final Queue<SensorDataPoint> _batteryHistory = Queue();
  final Queue<SensorDataPoint> _pitchHistory = Queue();
  final Queue<SensorDataPoint> _rollHistory = Queue();
  final Queue<SensorDataPoint> _yawHistory = Queue();
  
  // Getters
  List<SensorDataPoint> get batteryHistory => _batteryHistory.toList();
  List<SensorDataPoint> get pitchHistory => _pitchHistory.toList();
  List<SensorDataPoint> get rollHistory => _rollHistory.toList();
  List<SensorDataPoint> get yawHistory => _yawHistory.toList();
  
  /// 添加电池数据
  void addBatteryData(double value) {
    _addDataPoint(_batteryHistory, value);
    notifyListeners();
  }
  
  /// 添加IMU数据
  void addIMUData({
    required double pitch,
    required double roll,
    required double yaw,
  }) {
    _addDataPoint(_pitchHistory, pitch);
    _addDataPoint(_rollHistory, roll);
    _addDataPoint(_yawHistory, yaw);
    notifyListeners();
  }
  
  /// 批量更新传感器数据
  void updateSensorData(Map<String, dynamic> sensorData) {
    if (sensorData.containsKey('battery')) {
      addBatteryData(sensorData['battery']);
    }
    
    if (sensorData.containsKey('pitch') && 
        sensorData.containsKey('roll') && 
        sensorData.containsKey('yaw')) {
      addIMUData(
        pitch: sensorData['pitch'],
        roll: sensorData['roll'],
        yaw: sensorData['yaw'],
      );
    }
  }
  
  /// 添加数据点到队列
  void _addDataPoint(Queue<SensorDataPoint> queue, double value) {
    queue.add(SensorDataPoint(DateTime.now(), value));
    
    // 限制队列大小
    while (queue.length > _maxDataPoints) {
      queue.removeFirst();
    }
  }
  
  /// 清空所有历史数据
  void clearAll() {
    _batteryHistory.clear();
    _pitchHistory.clear();
    _rollHistory.clear();
    _yawHistory.clear();
    notifyListeners();
  }
  
  /// 清空指定传感器的历史数据
  void clearSensorHistory(String sensorType) {
    switch (sensorType) {
      case 'battery':
        _batteryHistory.clear();
        break;
      case 'pitch':
        _pitchHistory.clear();
        break;
      case 'roll':
        _rollHistory.clear();
        break;
      case 'yaw':
        _yawHistory.clear();
        break;
    }
    notifyListeners();
  }
  
  /// 获取最新数据值
  double? getLatestValue(String sensorType) {
    Queue<SensorDataPoint>? queue;
    switch (sensorType) {
      case 'battery':
        queue = _batteryHistory;
        break;
      case 'pitch':
        queue = _pitchHistory;
        break;
      case 'roll':
        queue = _rollHistory;
        break;
      case 'yaw':
        queue = _yawHistory;
        break;
    }
    
    return queue?.isNotEmpty == true ? queue!.last.value : null;
  }
  
  /// 获取数据统计信息
  Map<String, double> getStatistics(String sensorType) {
    List<SensorDataPoint> data;
    switch (sensorType) {
      case 'battery':
        data = _batteryHistory.toList();
        break;
      case 'pitch':
        data = _pitchHistory.toList();
        break;
      case 'roll':
        data = _rollHistory.toList();
        break;
      case 'yaw':
        data = _yawHistory.toList();
        break;
      default:
        return {};
    }
    
    if (data.isEmpty) {
      return {};
    }
    
    final values = data.map((d) => d.value).toList();
    final min = values.reduce((a, b) => a < b ? a : b);
    final max = values.reduce((a, b) => a > b ? a : b);
    final avg = values.reduce((a, b) => a + b) / values.length;
    
    return {
      'min': min,
      'max': max,
      'avg': avg,
      'current': values.last,
    };
  }
}
