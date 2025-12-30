import 'dart:convert';
import 'package:flutter/foundation.dart';
import 'storage_service.dart';

/// 动作命令记录
class ActionRecord {
  final String action;
  final Map<String, dynamic>? params;
  final DateTime timestamp;
  final Duration delay; // 与上一个动作的时间间隔
  
  ActionRecord({
    required this.action,
    this.params,
    required this.timestamp,
    this.delay = Duration.zero,
  });
  
  Map<String, dynamic> toJson() => {
    'action': action,
    'params': params,
    'timestamp': timestamp.toIso8601String(),
    'delay': delay.inMilliseconds,
  };
  
  factory ActionRecord.fromJson(Map<String, dynamic> json) => ActionRecord(
    action: json['action'],
    params: json['params'],
    timestamp: DateTime.parse(json['timestamp']),
    delay: Duration(milliseconds: json['delay'] ?? 0),
  );
}

/// 动作序列
class ActionSequence {
  final String name;
  final List<ActionRecord> actions;
  final DateTime createdAt;
  
  ActionSequence({
    required this.name,
    required this.actions,
    DateTime? createdAt,
  }) : createdAt = createdAt ?? DateTime.now();
  
  Duration get totalDuration {
    if (actions.isEmpty) return Duration.zero;
    return actions.map((a) => a.delay).reduce((a, b) => a + b);
  }
  
  Map<String, dynamic> toJson() => {
    'name': name,
    'actions': actions.map((a) => a.toJson()).toList(),
    'createdAt': createdAt.toIso8601String(),
  };
  
  factory ActionSequence.fromJson(Map<String, dynamic> json) => ActionSequence(
    name: json['name'],
    actions: (json['actions'] as List)
        .map((a) => ActionRecord.fromJson(a))
        .toList(),
    createdAt: DateTime.parse(json['createdAt']),
  );
  
  String toJsonString() => jsonEncode(toJson());
  
  factory ActionSequence.fromJsonString(String jsonString) =>
      ActionSequence.fromJson(jsonDecode(jsonString));
}

/// 动作录制服务
class ActionRecorderService extends ChangeNotifier {
  StorageService? _storageService;
  
  // 设置持久化服务
  void setStorageService(StorageService storage) {
    _storageService = storage;
  }
  
  bool _isRecording = false;
  bool _isPlaying = false;
  
  List<ActionRecord> _currentRecording = [];
  DateTime? _lastActionTime;
  
  List<ActionSequence> _savedSequences = [];
  
  // Getters
  bool get isRecording => _isRecording;
  bool get isPlaying => _isPlaying;
  List<ActionRecord> get currentRecording => _currentRecording;
  List<ActionSequence> get savedSequences => _savedSequences;
  int get recordedActionsCount => _currentRecording.length;
  
  /// 开始录制
  void startRecording() {
    if (_isPlaying) {
      debugPrint('正在播放，无法开始录制');
      return;
    }
    
    _isRecording = true;
    _currentRecording.clear();
    _lastActionTime = null;
    notifyListeners();
    debugPrint('开始录制动作序列');
  }
  
  /// 停止录制
  void stopRecording() {
    _isRecording = false;
    notifyListeners();
    debugPrint('停止录制，共录制 ${_currentRecording.length} 个动作');
  }
  
  /// 录制动作
  void recordAction(String action, {Map<String, dynamic>? params}) {
    if (!_isRecording) return;
    
    final now = DateTime.now();
    final delay = _lastActionTime != null 
        ? now.difference(_lastActionTime!)
        : Duration.zero;
    
    final record = ActionRecord(
      action: action,
      params: params,
      timestamp: now,
      delay: delay,
    );
    
    _currentRecording.add(record);
    _lastActionTime = now;
    notifyListeners();
    
    debugPrint('录制动作: $action, 延迟: ${delay.inMilliseconds}ms');
  }
  
  /// 保存当前录制为序列
  bool saveSequence(String name) {
    if (_currentRecording.isEmpty) {
      debugPrint('没有可保存的动作');
      return false;
    }
    
    // 检查名称是否已存在
    if (_savedSequences.any((s) => s.name == name)) {
      debugPrint('序列名称已存在: $name');
      return false;
    }
    
    final sequence = ActionSequence(
      name: name,
      actions: List.from(_currentRecording),
    );
    
    _savedSequences.add(sequence);
    _saveToStorage();
    notifyListeners();
    
    debugPrint('保存序列: $name, 共 ${_currentRecording.length} 个动作');
    return true;
  }
  
  /// 删除序列
  bool deleteSequence(String name) {
    final index = _savedSequences.indexWhere((s) => s.name == name);
    if (index == -1) return false;
    
    _savedSequences.removeAt(index);
    _saveToStorage();
    notifyListeners();
    return true;
  }
  
  /// 清空当前录制
  void clearRecording() {
    _currentRecording.clear();
    _lastActionTime = null;
    notifyListeners();
  }
  
  /// 播放序列 (返回每个动作供外部执行)
  Stream<ActionRecord> playSequence(String name) async* {
    final sequence = _savedSequences.firstWhere(
      (s) => s.name == name,
      orElse: () => throw Exception('序列不存在: $name'),
    );
    
    if (_isPlaying) {
      debugPrint('已经在播放中');
      return;
    }
    
    _isPlaying = true;
    notifyListeners();
    
    debugPrint('开始播放序列: $name');
    
    for (var action in sequence.actions) {
      // 等待延迟
      if (action.delay.inMilliseconds > 0) {
        await Future.delayed(action.delay);
      }
      
      yield action;
    }
    
    _isPlaying = false;
    notifyListeners();
    debugPrint('播放完成: $name');
  }
  
  /// 导出序列为JSON字符串 (用于存储)
  String exportSequence(String name) {
    final sequence = _savedSequences.firstWhere((s) => s.name == name);
    return sequence.toJsonString();
  }
  
  /// 导入序列从JSON字符串
  bool importSequence(String jsonString) {
    try {
      final sequence = ActionSequence.fromJsonString(jsonString);
      
      // 检查名称冲突
      if (_savedSequences.any((s) => s.name == sequence.name)) {
        debugPrint('序列名称已存在: ${sequence.name}');
        return false;
      }
      
      _savedSequences.add(sequence);
      _saveToStorage();
      notifyListeners();
      return true;
    } catch (e) {
      debugPrint('导入序列失败: $e');
      return false;
    }
  }
  
  /// 保存到持久化存储
  void _saveToStorage() {
    _storageService?.saveActionSequences(_savedSequences);
  }
}
