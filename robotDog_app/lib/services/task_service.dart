import 'dart:convert';
import 'package:http/http.dart' as http;

/// 任务数据模型
class Task {
  final String taskId;
  final String robotId;
  final String type;
  final String description;
  final String status;
  final String createdBy;
  final DateTime createdAt;
  final DateTime? updatedAt;
  final List<dynamic> steps;

  Task({
    required this.taskId,
    required this.robotId,
    required this.type,
    required this.description,
    required this.status,
    required this.createdBy,
    required this.createdAt,
    this.updatedAt,
    required this.steps,
  });

  factory Task.fromJson(Map<String, dynamic> json) {
    return Task(
      taskId: json['task_id'] ?? '',
      robotId: json['robot_id'] ?? '',
      type: json['type'] ?? 'CUSTOM',
      description: json['description'] ?? '',
      status: json['status'] ?? 'PENDING',
      createdBy: json['created_by'] ?? 'unknown',
      createdAt: DateTime.parse(json['created_at']),
      updatedAt:
          json['updated_at'] != null ? DateTime.parse(json['updated_at']) : null,
      steps: json['steps'] ?? [],
    );
  }
}

/// 任务服务
class TaskService {
  final String baseUrl;

  TaskService({this.baseUrl = 'http://192.168.1.100:8000'});

  /// 创建任务
  Future<String> createTask({
    required String robotId,
    required String description,
    String type = 'CUSTOM',
    String createdBy = 'mobile_app',
    Map<String, dynamic>? metadata,
  }) async {
    final response = await http.post(
      Uri.parse('$baseUrl/api/tasks/create'),
      headers: {'Content-Type': 'application/json'},
      body: jsonEncode({
        'robot_id': robotId,
        'description': description,
        'type': type,
        'created_by': createdBy,
        if (metadata != null) 'metadata': metadata,
      }),
    );

    if (response.statusCode == 200) {
      final data = jsonDecode(response.body);
      return data['task_id'];
    } else {
      throw Exception('创建任务失败: ${response.statusCode}');
    }
  }

  /// 获取任务列表
  Future<List<Task>> getTasks(String? robotId, {int limit = 50}) async {
    if (robotId == null || robotId.isEmpty) {
      return [];
    }

    final response = await http.get(
      Uri.parse('$baseUrl/api/tasks/$robotId/history?limit=$limit'),
    );

    if (response.statusCode == 200) {
      final data = jsonDecode(response.body);
      final tasks = (data['tasks'] as List)
          .map((json) => Task.fromJson(json))
          .toList();
      return tasks;
    } else {
      throw Exception('获取任务失败: ${response.statusCode}');
    }
  }

  /// 获取单个任务详情
  Future<Task> getTask(String taskId) async {
    final response = await http.get(
      Uri.parse('$baseUrl/api/tasks/$taskId'),
    );

    if (response.statusCode == 200) {
      final data = jsonDecode(response.body);
      return Task.fromJson(data);
    } else {
      throw Exception('获取任务详情失败: ${response.statusCode}');
    }
  }

  /// 更新任务状态
  Future<void> updateTask(
    String taskId, {
    String? status,
    String? errorMessage,
  }) async {
    final response = await http.put(
      Uri.parse('$baseUrl/api/tasks/$taskId'),
      headers: {'Content-Type': 'application/json'},
      body: jsonEncode({
        if (status != null) 'status': status,
        if (errorMessage != null) 'error_message': errorMessage,
      }),
    );

    if (response.statusCode != 200) {
      throw Exception('更新任务失败: ${response.statusCode}');
    }
  }
}
