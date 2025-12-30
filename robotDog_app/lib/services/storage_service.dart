import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'action_recorder_service.dart';

/// 数据持久化服务
class StorageService {
  static const String _keyRobotIp = 'robot_ip';
  static const String _keyRobotPort = 'robot_port';
  static const String _keyConnectionType = 'connection_type';
  static const String _keyActionSequences = 'action_sequences';
  
  SharedPreferences? _prefs;
  
  /// 初始化
  Future<bool> init() async {
    try {
      _prefs = await SharedPreferences.getInstance();
      return true;
    } catch (e) {
      debugPrint('Storage service init error: $e');
      return false;
    }
  }
  
  // ===== 机器人连接配置 =====
  
  /// 保存机器人IP
  Future<bool> saveRobotIp(String ip) async {
    return await _prefs?.setString(_keyRobotIp, ip) ?? false;
  }
  
  /// 获取机器人IP
  String getRobotIp({String defaultValue = '192.168.1.100'}) {
    return _prefs?.getString(_keyRobotIp) ?? defaultValue;
  }
  
  /// 保存机器人端口
  Future<bool> saveRobotPort(int port) async {
    return await _prefs?.setInt(_keyRobotPort, port) ?? false;
  }
  
  /// 获取机器人端口
  int getRobotPort({int defaultValue = 8080}) {
    return _prefs?.getInt(_keyRobotPort) ?? defaultValue;
  }
  
  /// 保存连接类型
  Future<bool> saveConnectionType(String type) async {
    return await _prefs?.setString(_keyConnectionType, type) ?? false;
  }
  
  /// 获取连接类型
  String getConnectionType({String defaultValue = 'wifi'}) {
    return _prefs?.getString(_keyConnectionType) ?? defaultValue;
  }
  
  // ===== 动作序列 =====
  
  /// 保存所有动作序列
  Future<bool> saveActionSequences(List<ActionSequence> sequences) async {
    try {
      final jsonList = sequences.map((s) => s.toJsonString()).toList();
      return await _prefs?.setStringList(_keyActionSequences, jsonList) ?? false;
    } catch (e) {
      debugPrint('Save action sequences error: $e');
      return false;
    }
  }
  
  /// 获取所有动作序列
  List<ActionSequence> getActionSequences() {
    try {
      final jsonList = _prefs?.getStringList(_keyActionSequences);
      if (jsonList == null || jsonList.isEmpty) {
        return [];
      }
      
      return jsonList
          .map((json) => ActionSequence.fromJsonString(json))
          .toList();
    } catch (e) {
      debugPrint('Load action sequences error: $e');
      return [];
    }
  }
  
  // ===== 通用方法 =====
  
  /// 保存字符串
  Future<bool> saveString(String key, String value) async {
    return await _prefs?.setString(key, value) ?? false;
  }
  
  /// 获取字符串
  String? getString(String key) {
    return _prefs?.getString(key);
  }
  
  /// 保存整数
  Future<bool> saveInt(String key, int value) async {
    return await _prefs?.setInt(key, value) ?? false;
  }
  
  /// 获取整数
  int? getInt(String key) {
    return _prefs?.getInt(key);
  }
  
  /// 保存布尔值
  Future<bool> saveBool(String key, bool value) async {
    return await _prefs?.setBool(key, value) ?? false;
  }
  
  /// 获取布尔值
  bool? getBool(String key) {
    return _prefs?.getBool(key);
  }
  
  /// 删除键
  Future<bool> remove(String key) async {
    return await _prefs?.remove(key) ?? false;
  }
  
  /// 清空所有数据
  Future<bool> clear() async {
    return await _prefs?.clear() ?? false;
  }
  
  /// 检查键是否存在
  bool containsKey(String key) {
    return _prefs?.containsKey(key) ?? false;
  }
}
