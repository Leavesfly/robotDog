import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../services/robot_service.dart';
import '../services/voice_service.dart';
import '../services/action_recorder_service.dart';

class ControlScreen extends StatelessWidget {
  const ControlScreen({super.key});

  @override
  Widget build(BuildContext context) {
    final robotService = context.watch<RobotService>();
    
    return SingleChildScrollView(
      padding: const EdgeInsets.all(16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          // 状态显示
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                children: [
                  Text(
                    'Current State',
                    style: Theme.of(context).textTheme.titleLarge,
                  ),
                  const SizedBox(height: 8),
                  Text(
                    robotService.state.name.toUpperCase(),
                    style: Theme.of(context).textTheme.headlineMedium?.copyWith(
                      color: _getStateColor(robotService.state),
                      fontWeight: FontWeight.bold,
                    ),
                  ),
                ],
              ),
            ),
          ),
          
          const SizedBox(height: 24),
          
          // 方向控制
          Text(
            'Movement Control',
            style: Theme.of(context).textTheme.titleLarge,
          ),
          const SizedBox(height: 16),
          
          _buildDirectionPad(context, robotService),
          
          const SizedBox(height: 24),
          
          // 姿态控制
          Text(
            'Posture Control',
            style: Theme.of(context).textTheme.titleLarge,
          ),
          const SizedBox(height: 16),
          
          Row(
            mainAxisAlignment: MainAxisAlignment.spaceEvenly,
            children: [
              _buildControlButton(
                context,
                'Stand',
                Icons.accessibility_new,
                () => robotService.stand(),
              ),
              _buildControlButton(
                context,
                'Sit',
                Icons.event_seat,
                () => robotService.sit(),
              ),
              _buildControlButton(
                context,
                'Lie',
                Icons.airline_seat_flat,
                () => robotService.lie(),
              ),
            ],
          ),
          
          const SizedBox(height: 24),
          
          // 特殊动作
          Text(
            'Special Actions',
            style: Theme.of(context).textTheme.titleLarge,
          ),
          const SizedBox(height: 16),
          
          Row(
            mainAxisAlignment: MainAxisAlignment.spaceEvenly,
            children: [
              _buildControlButton(
                context,
                'Shake Hand',
                Icons.waving_hand,
                () => robotService.shakeHand(),
              ),
              _buildControlButton(
                context,
                'Spin',
                Icons.refresh,
                () => robotService.spin(),
              ),
              _buildControlButton(
                context,
                'Dance',
                Icons.music_note,
                () => robotService.dance(),
              ),
            ],
          ),
          
          const SizedBox(height: 24),
          
          // 动作录制
          _buildActionRecorder(context, robotService),
          
          const SizedBox(height: 24),
          
          // 语音输入
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                children: [
                  Text(
                    'Voice Control',
                    style: Theme.of(context).textTheme.titleMedium,
                  ),
                  const SizedBox(height: 16),
                  _buildVoiceControl(context, robotService),
                ],
              ),
            ),
          ),
        ],
      ),
    );
  }
  
  Widget _buildDirectionPad(BuildContext context, RobotService service) {
    return SizedBox(
      width: 250,
      height: 250,
      child: Stack(
        alignment: Alignment.center,
        children: [
          // 上
          Positioned(
            top: 0,
            child: IconButton(
              iconSize: 64,
              icon: const Icon(Icons.arrow_upward),
              onPressed: () => service.forward(),
            ),
          ),
          // 下
          Positioned(
            bottom: 0,
            child: IconButton(
              iconSize: 64,
              icon: const Icon(Icons.arrow_downward),
              onPressed: () => service.backward(),
            ),
          ),
          // 左
          Positioned(
            left: 0,
            child: IconButton(
              iconSize: 64,
              icon: const Icon(Icons.arrow_back),
              onPressed: () => service.turnLeft(),
            ),
          ),
          // 右
          Positioned(
            right: 0,
            child: IconButton(
              iconSize: 64,
              icon: const Icon(Icons.arrow_forward),
              onPressed: () => service.turnRight(),
            ),
          ),
          // 中心停止按钮
          ElevatedButton(
            onPressed: () => service.stop(),
            style: ElevatedButton.styleFrom(
              shape: const CircleBorder(),
              padding: const EdgeInsets.all(24),
              backgroundColor: Colors.red,
            ),
            child: const Icon(Icons.stop, color: Colors.white, size: 32),
          ),
        ],
      ),
    );
  }
  
  Widget _buildControlButton(
    BuildContext context,
    String label,
    IconData icon,
    VoidCallback onPressed,
  ) {
    return Expanded(
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 4),
        child: ElevatedButton(
          onPressed: onPressed,
          style: ElevatedButton.styleFrom(
            padding: const EdgeInsets.symmetric(vertical: 16),
          ),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(icon),
              const SizedBox(height: 4),
              Text(label, textAlign: TextAlign.center),
            ],
          ),
        ),
      ),
    );
  }
  
  Color _getStateColor(RobotState state) {
    switch (state) {
      case RobotState.idle:
        return Colors.grey;
      case RobotState.standing:
        return Colors.blue;
      case RobotState.sitting:
        return Colors.green;
      case RobotState.walking:
        return Colors.orange;
      case RobotState.error:
        return Colors.red;
    }
  }
  
  Widget _buildVoiceControl(BuildContext context, RobotService robotService) {
    final voiceService = context.watch<VoiceService>();
    
    return Column(
      children: [
        // 显示识别结果
        if (voiceService.lastWords.isNotEmpty)
          Container(
            padding: const EdgeInsets.all(12),
            margin: const EdgeInsets.only(bottom: 12),
            decoration: BoxDecoration(
              color: Colors.blue.shade50,
              borderRadius: BorderRadius.circular(8),
            ),
            child: Row(
              children: [
                const Icon(Icons.chat_bubble_outline, color: Colors.blue),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    voiceService.lastWords,
                    style: const TextStyle(fontSize: 16),
                  ),
                ),
              ],
            ),
          ),
        
        // 错误信息
        if (voiceService.errorMessage.isNotEmpty)
          Container(
            padding: const EdgeInsets.all(12),
            margin: const EdgeInsets.only(bottom: 12),
            decoration: BoxDecoration(
              color: Colors.red.shade50,
              borderRadius: BorderRadius.circular(8),
            ),
            child: Row(
              children: [
                const Icon(Icons.error_outline, color: Colors.red),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    voiceService.errorMessage,
                    style: const TextStyle(color: Colors.red),
                  ),
                ),
              ],
            ),
          ),
        
        // 语音控制按钮
        ElevatedButton.icon(
          onPressed: voiceService.isListening
              ? () async {
                  await voiceService.stopListening();
                }
              : () async {
                  final success = await voiceService.startListening(
                    onResult: (text) async {
                      // 识别完成，发送语音指令
                      final cmdSuccess = await robotService.sendVoiceCommand(text);
                      if (context.mounted) {
                        ScaffoldMessenger.of(context).showSnackBar(
                          SnackBar(
                            content: Text(
                              cmdSuccess 
                                  ? '语音指令已发送: $text'
                                  : '语音指令发送失败',
                            ),
                            backgroundColor: cmdSuccess ? Colors.green : Colors.red,
                          ),
                        );
                      }
                    },
                    locale: 'zh_CN',
                  );
                  
                  if (!success && context.mounted) {
                    ScaffoldMessenger.of(context).showSnackBar(
                      SnackBar(
                        content: Text(
                          voiceService.errorMessage.isEmpty
                              ? '语音识别启动失败'
                              : voiceService.errorMessage,
                        ),
                        backgroundColor: Colors.red,
                      ),
                    );
                  }
                },
          icon: Icon(
            voiceService.isListening ? Icons.mic : Icons.mic_none,
          ),
          label: Text(
            voiceService.isListening ? 'Listening...' : 'Tap to Speak',
          ),
          style: ElevatedButton.styleFrom(
            padding: const EdgeInsets.symmetric(
              horizontal: 32,
              vertical: 16,
            ),
            backgroundColor: voiceService.isListening 
                ? Colors.red 
                : null,
          ),
        ),
      ],
    );
  }
  
  Widget _buildActionRecorder(BuildContext context, RobotService robotService) {
    final recorderService = context.watch<ActionRecorderService>();
    
    // 设置录制回调
    if (recorderService.isRecording && robotService.onCommandSent == null) {
      robotService.onCommandSent = (action, params) {
        recorderService.recordAction(action, params: params);
      };
    } else if (!recorderService.isRecording && robotService.onCommandSent != null) {
      robotService.onCommandSent = null;
    }
    
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              'Action Recorder',
              style: Theme.of(context).textTheme.titleLarge,
            ),
            const SizedBox(height: 16),
            
            // 录制状态
            if (recorderService.isRecording)
              Container(
                padding: const EdgeInsets.all(12),
                margin: const EdgeInsets.only(bottom: 12),
                decoration: BoxDecoration(
                  color: Colors.red.shade50,
                  borderRadius: BorderRadius.circular(8),
                ),
                child: Row(
                  children: [
                    const Icon(Icons.fiber_manual_record, color: Colors.red, size: 16),
                    const SizedBox(width: 8),
                    Text(
                      '录制中... (已录制 ${recorderService.recordedActionsCount} 个动作)',
                      style: const TextStyle(color: Colors.red, fontWeight: FontWeight.bold),
                    ),
                  ],
                ),
              ),
            
            // 控制按钮
            Row(
              children: [
                Expanded(
                  child: ElevatedButton.icon(
                    onPressed: recorderService.isPlaying
                        ? null
                        : () {
                            if (recorderService.isRecording) {
                              recorderService.stopRecording();
                              
                              // 显示保存对话框
                              _showSaveSequenceDialog(context, recorderService);
                            } else {
                              recorderService.startRecording();
                            }
                          },
                    icon: Icon(
                      recorderService.isRecording ? Icons.stop : Icons.fiber_manual_record,
                    ),
                    label: Text(
                      recorderService.isRecording ? 'Stop Recording' : 'Start Recording',
                    ),
                    style: ElevatedButton.styleFrom(
                      backgroundColor: recorderService.isRecording 
                          ? Colors.red 
                          : null,
                    ),
                  ),
                ),
                const SizedBox(width: 8),
                IconButton(
                  icon: const Icon(Icons.list),
                  onPressed: () {
                    _showSequenceListDialog(context, recorderService, robotService);
                  },
                  tooltip: '查看序列列表',
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }
  
  void _showSaveSequenceDialog(BuildContext context, ActionRecorderService recorder) {
    if (recorder.recordedActionsCount == 0) {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text('没有可保存的动作')),
      );
      return;
    }
    
    final nameController = TextEditingController();
    
    showDialog(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('保存动作序列'),
        content: TextField(
          controller: nameController,
          decoration: const InputDecoration(
            labelText: '序列名称',
            hintText: '输入名称',
          ),
        ),
        actions: [
          TextButton(
            onPressed: () {
              recorder.clearRecording();
              Navigator.pop(context);
            },
            child: const Text('放弃'),
          ),
          ElevatedButton(
            onPressed: () {
              final name = nameController.text.trim();
              if (name.isEmpty) {
                ScaffoldMessenger.of(context).showSnackBar(
                  const SnackBar(content: Text('请输入名称')),
                );
                return;
              }
              
              final success = recorder.saveSequence(name);
              Navigator.pop(context);
              
              ScaffoldMessenger.of(context).showSnackBar(
                SnackBar(
                  content: Text(success ? '保存成功' : '名称已存在'),
                  backgroundColor: success ? Colors.green : Colors.red,
                ),
              );
            },
            child: const Text('保存'),
          ),
        ],
      ),
    );
  }
  
  void _showSequenceListDialog(BuildContext context, ActionRecorderService recorder, RobotService robotService) {
    showDialog(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('动作序列列表'),
        content: SizedBox(
          width: double.maxFinite,
          child: recorder.savedSequences.isEmpty
              ? const Center(child: Text('暂无保存的序列'))
              : ListView.builder(
                  shrinkWrap: true,
                  itemCount: recorder.savedSequences.length,
                  itemBuilder: (context, index) {
                    final sequence = recorder.savedSequences[index];
                    return ListTile(
                      leading: const Icon(Icons.play_circle_outline),
                      title: Text(sequence.name),
                      subtitle: Text('${sequence.actions.length} 个动作'),
                      trailing: Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          IconButton(
                            icon: const Icon(Icons.play_arrow, color: Colors.green),
                            onPressed: recorder.isPlaying
                                ? null
                                : () async {
                                    Navigator.pop(context);
                                    await _playSequence(context, recorder, robotService, sequence.name);
                                  },
                          ),
                          IconButton(
                            icon: const Icon(Icons.delete, color: Colors.red),
                            onPressed: () {
                              recorder.deleteSequence(sequence.name);
                            },
                          ),
                        ],
                      ),
                    );
                  },
                ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('关闭'),
          ),
        ],
      ),
    );
  }
  
  Future<void> _playSequence(BuildContext context, ActionRecorderService recorder, RobotService robotService, String name) async {
    try {
      await for (var action in recorder.playSequence(name)) {
        await robotService.sendCommand(action.action, params: action.params);
        debugPrint('执行动作: ${action.action}');
      }
      
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(
            content: Text('序列播放完成'),
            backgroundColor: Colors.green,
          ),
        );
      }
    } catch (e) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text('播放失败: $e'),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }
}
