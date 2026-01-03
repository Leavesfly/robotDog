import 'package:flutter/material.dart';
import '../services/task_service.dart';

/// 任务视图界面
/// 展示任务列表、创建任务、任务状态
class TaskScreen extends StatefulWidget {
  const TaskScreen({Key? key}) : super(key: key);

  @override
  State<TaskScreen> createState() => _TaskScreenState();
}

class _TaskScreenState extends State<TaskScreen> {
  final TaskService _taskService = TaskService();
  List<Task> _tasks = [];
  bool _isLoading = false;
  String? _selectedRobotId;

  @override
  void initState() {
    super.initState();
    _loadTasks();
  }

  Future<void> _loadTasks() async {
    setState(() => _isLoading = true);
    try {
      final tasks = await _taskService.getTasks(_selectedRobotId);
      setState(() {
        _tasks = tasks;
        _isLoading = false;
      });
    } catch (e) {
      debugPrint('加载任务失败: $e');
      setState(() => _isLoading = false);
    }
  }

  Future<void> _createTask() async {
    final description = await _showCreateTaskDialog();
    if (description == null || description.isEmpty) return;

    try {
      await _taskService.createTask(
        robotId: _selectedRobotId ?? 'dog_001',
        description: description,
        type: 'CUSTOM',
        createdBy: 'mobile_app',
      );
      _loadTasks();
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(content: Text('任务创建成功')),
        );
      }
    } catch (e) {
      debugPrint('创建任务失败: $e');
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text('创建失败: $e')),
        );
      }
    }
  }

  Future<String?> _showCreateTaskDialog() async {
    final controller = TextEditingController();
    return showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('创建新任务'),
        content: TextField(
          controller: controller,
          decoration: const InputDecoration(
            hintText: '请输入任务描述（如：去门口看有没有快递）',
          ),
          maxLines: 3,
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('取消'),
          ),
          ElevatedButton(
            onPressed: () => Navigator.pop(context, controller.text),
            child: const Text('创建'),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('任务管理'),
        actions: [
          IconButton(
            icon: const Icon(Icons.refresh),
            onPressed: _loadTasks,
          ),
        ],
      ),
      body: _isLoading
          ? const Center(child: CircularProgressIndicator())
          : _tasks.isEmpty
              ? const Center(
                  child: Text(
                    '暂无任务\n点击 + 创建任务',
                    textAlign: TextAlign.center,
                    style: TextStyle(color: Colors.grey),
                  ),
                )
              : ListView.builder(
                  itemCount: _tasks.length,
                  itemBuilder: (context, index) {
                    final task = _tasks[index];
                    return _TaskCard(task: task);
                  },
                ),
      floatingActionButton: FloatingActionButton(
        onPressed: _createTask,
        child: const Icon(Icons.add),
      ),
    );
  }
}

/// 任务卡片
class _TaskCard extends StatelessWidget {
  final Task task;

  const _TaskCard({required this.task});

  @override
  Widget build(BuildContext context) {
    return Card(
      margin: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
      child: ListTile(
        title: Text(
          task.description,
          maxLines: 2,
          overflow: TextOverflow.ellipsis,
        ),
        subtitle: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const SizedBox(height: 4),
            Text('ID: ${task.taskId.split('_').last}'),
            const SizedBox(height: 4),
            Row(
              children: [
                _StatusChip(status: task.status),
                const SizedBox(width: 8),
                Text(
                  '${task.steps.length} 步',
                  style: const TextStyle(fontSize: 12),
                ),
              ],
            ),
          ],
        ),
        trailing: task.status == 'RUNNING'
            ? const CircularProgressIndicator()
            : _getStatusIcon(task.status),
        onTap: () {
          // TODO: 跳转到任务详情页
        },
      ),
    );
  }

  Icon _getStatusIcon(String status) {
    switch (status) {
      case 'COMPLETED':
        return const Icon(Icons.check_circle, color: Colors.green);
      case 'FAILED':
        return const Icon(Icons.error, color: Colors.red);
      case 'CANCELLED':
        return const Icon(Icons.cancel, color: Colors.orange);
      default:
        return const Icon(Icons.pending, color: Colors.grey);
    }
  }
}

/// 状态标签
class _StatusChip extends StatelessWidget {
  final String status;

  const _StatusChip({required this.status});

  @override
  Widget build(BuildContext context) {
    Color color;
    String text;

    switch (status) {
      case 'PENDING':
        color = Colors.grey;
        text = '等待中';
        break;
      case 'RUNNING':
        color = Colors.blue;
        text = '执行中';
        break;
      case 'COMPLETED':
        color = Colors.green;
        text = '已完成';
        break;
      case 'FAILED':
        color = Colors.red;
        text = '失败';
        break;
      case 'CANCELLED':
        color = Colors.orange;
        text = '已取消';
        break;
      default:
        color = Colors.grey;
        text = status;
    }

    return Chip(
      label: Text(
        text,
        style: const TextStyle(color: Colors.white, fontSize: 12),
      ),
      backgroundColor: color,
      padding: const EdgeInsets.symmetric(horizontal: 4),
      visualDensity: VisualDensity.compact,
    );
  }
}
