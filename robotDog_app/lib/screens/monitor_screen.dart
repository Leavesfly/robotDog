import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import 'package:fl_chart/fl_chart.dart';
import 'package:flutter_webrtc/flutter_webrtc.dart';
import '../services/robot_service.dart';
import '../services/video_service.dart';
import '../services/sensor_data_service.dart';

class MonitorScreen extends StatefulWidget {
  const MonitorScreen({super.key});

  @override
  State<MonitorScreen> createState() => _MonitorScreenState();
}

class _MonitorScreenState extends State<MonitorScreen> {
  String _selectedChart = 'pitch'; // 默认显示pitch数据

  @override
  Widget build(BuildContext context) {
    final robotService = context.watch<RobotService>();
    final sensorData = robotService.sensorData;
    
    return SingleChildScrollView(
      padding: const EdgeInsets.all(16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          // 运行模式和告警
          _buildModeCard(context, robotService),
          
          const SizedBox(height: 16),
          
          // 电池电量
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                children: [
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      const Text('Battery Level'),
                      Text(
                        '${(sensorData['battery'] * 100).toStringAsFixed(1)}%',
                        style: Theme.of(context).textTheme.headlineSmall,
                      ),
                    ],
                  ),
                  const SizedBox(height: 8),
                  LinearProgressIndicator(
                    value: sensorData['battery'],
                    minHeight: 10,
                    backgroundColor: Colors.grey[300],
                    color: _getBatteryColor(sensorData['battery']),
                  ),
                ],
              ),
            ),
          ),
          
          const SizedBox(height: 16),
          
          // IMU数据
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'IMU Data',
                    style: Theme.of(context).textTheme.titleLarge,
                  ),
                  const SizedBox(height: 16),
                  _buildSensorRow('Pitch', sensorData['pitch'], '°'),
                  const SizedBox(height: 8),
                  _buildSensorRow('Roll', sensorData['roll'], '°'),
                  const SizedBox(height: 8),
                  _buildSensorRow('Yaw', sensorData['yaw'], '°'),
                ],
              ),
            ),
          ),
          
          const SizedBox(height: 16),
          
          // 实时图表
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      Text(
                        'Sensor Trends',
                        style: Theme.of(context).textTheme.titleLarge,
                      ),
                      _buildChartSelector(context),
                    ],
                  ),
                  const SizedBox(height: 16),
                  SizedBox(
                    height: 200,
                    child: _buildDynamicChart(context),
                  ),
                ],
              ),
            ),
          ),
          
          const SizedBox(height: 16),
          
          // 视频流
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      Text(
                        'Camera Feed',
                        style: Theme.of(context).textTheme.titleLarge,
                      ),
                      _buildVideoControls(context, robotService),
                    ],
                  ),
                  const SizedBox(height: 16),
                  _buildVideoDisplay(context),
                ],
              ),
            ),
          ),
        ],
      ),
    );
  }
  
  Widget _buildSensorRow(String label, dynamic value, String unit) {
    return Row(
      mainAxisAlignment: MainAxisAlignment.spaceBetween,
      children: [
        Text(label),
        Text(
          '${value.toStringAsFixed(2)}$unit',
          style: const TextStyle(fontWeight: FontWeight.bold),
        ),
      ],
    );
  }
  
  Color _getBatteryColor(double level) {
    if (level > 0.5) return Colors.green;
    if (level > 0.2) return Colors.orange;
    return Colors.red;
  }
  
  Widget _buildVideoDisplay(BuildContext context) {
    final videoService = context.watch<VideoService>();
    
    return AspectRatio(
      aspectRatio: 16 / 9,
      child: Container(
        decoration: BoxDecoration(
          color: Colors.black,
          borderRadius: BorderRadius.circular(8),
        ),
        child: videoService.isConnected && videoService.remoteRenderer != null
            ? ClipRRect(
                borderRadius: BorderRadius.circular(8),
                child: RTCVideoView(videoService.remoteRenderer!),
              )
            : Center(
                child: Column(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    Icon(
                      videoService.errorMessage.isNotEmpty
                          ? Icons.error_outline
                          : Icons.videocam_off,
                      color: Colors.white54,
                      size: 48,
                    ),
                    const SizedBox(height: 16),
                    Text(
                      videoService.errorMessage.isNotEmpty
                          ? videoService.errorMessage
                          : '视频流未连接',
                      style: const TextStyle(color: Colors.white54),
                      textAlign: TextAlign.center,
                    ),
                  ],
                ),
              ),
      ),
    );
  }
  
  Widget _buildVideoControls(BuildContext context, RobotService robotService) {
    final videoService = context.watch<VideoService>();
    
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        // 连接/断开按钮
        IconButton(
          icon: Icon(
            videoService.isConnected ? Icons.videocam : Icons.videocam_off,
            color: videoService.isConnected ? Colors.green : Colors.grey,
          ),
          onPressed: () async {
            if (videoService.isConnected) {
              await videoService.disconnect();
            } else {
              // 使用机器狗IP构建 WebRTC URL
              final videoUrl = 'ws://${robotService.robotIp}:${robotService.robotPort}/video';
              final success = await videoService.connect(videoUrl);
              
              if (context.mounted && !success) {
                ScaffoldMessenger.of(context).showSnackBar(
                  SnackBar(
                    content: Text(
                      videoService.errorMessage.isEmpty
                          ? '视频流连接失败'
                          : videoService.errorMessage,
                    ),
                    backgroundColor: Colors.red,
                  ),
                );
              }
            }
          },
          tooltip: videoService.isConnected ? '断开视频' : '连接视频',
        ),
      ],
    );
  }
  
  Widget _buildChartSelector(BuildContext context) {
    return DropdownButton<String>(
      value: _selectedChart,
      items: const [
        DropdownMenuItem(value: 'pitch', child: Text('Pitch')),
        DropdownMenuItem(value: 'roll', child: Text('Roll')),
        DropdownMenuItem(value: 'yaw', child: Text('Yaw')),
        DropdownMenuItem(value: 'battery', child: Text('Battery')),
      ],
      onChanged: (value) {
        if (value != null) {
          setState(() {
            _selectedChart = value;
          });
        }
      },
    );
  }
  
  Widget _buildDynamicChart(BuildContext context) {
    final sensorDataService = context.watch<SensorDataService>();
    
    List<SensorDataPoint> data;
    Color lineColor;
    double minY;
    double maxY;
    
    switch (_selectedChart) {
      case 'pitch':
        data = sensorDataService.pitchHistory;
        lineColor = Colors.blue;
        minY = -90;
        maxY = 90;
        break;
      case 'roll':
        data = sensorDataService.rollHistory;
        lineColor = Colors.green;
        minY = -90;
        maxY = 90;
        break;
      case 'yaw':
        data = sensorDataService.yawHistory;
        lineColor = Colors.orange;
        minY = -180;
        maxY = 180;
        break;
      case 'battery':
        data = sensorDataService.batteryHistory;
        lineColor = Colors.red;
        minY = 0;
        maxY = 1;
        break;
      default:
        data = [];
        lineColor = Colors.grey;
        minY = 0;
        maxY = 1;
    }
    
    if (data.isEmpty) {
      return Center(
        child: Text(
          '暂无数据',
          style: TextStyle(color: Colors.grey[400]),
        ),
      );
    }
    
    // 将数据转换为 FlSpot
    final spots = data.asMap().entries.map((entry) {
      return FlSpot(entry.key.toDouble(), entry.value.value);
    }).toList();
    
    return LineChart(
      LineChartData(
        minY: minY,
        maxY: maxY,
        lineBarsData: [
          LineChartBarData(
            spots: spots,
            isCurved: true,
            color: lineColor,
            barWidth: 2,
            dotData: const FlDotData(show: false),
            belowBarData: BarAreaData(
              show: true,
              color: lineColor.withOpacity(0.1),
            ),
          ),
        ],
        titlesData: FlTitlesData(
          leftTitles: AxisTitles(
            sideTitles: SideTitles(
              showTitles: true,
              reservedSize: 40,
              getTitlesWidget: (value, meta) {
                return Text(
                  value.toStringAsFixed(0),
                  style: const TextStyle(fontSize: 10),
                );
              },
            ),
          ),
          bottomTitles: const AxisTitles(
            sideTitles: SideTitles(showTitles: false),
          ),
          topTitles: const AxisTitles(
            sideTitles: SideTitles(showTitles: false),
          ),
          rightTitles: const AxisTitles(
            sideTitles: SideTitles(showTitles: false),
          ),
        ),
        gridData: FlGridData(
          show: true,
          drawVerticalLine: false,
          horizontalInterval: (maxY - minY) / 4,
        ),
        borderData: FlBorderData(
          show: true,
          border: Border.all(color: Colors.grey[300]!),
        ),
      ),
    );
  }
  
  Widget _buildModeCard(BuildContext context, RobotService robotService) {
    // TODO: 从 robotService 获取当前模式，目前先硬编码为 ONLINE_FULL
    final mode = 'ONLINE_FULL';
    final battery = robotService.sensorData['battery'];
    
    Color modeColor;
    IconData modeIcon;
    String modeText;
    
    switch (mode) {
      case 'ONLINE_FULL':
        modeColor = Colors.green;
        modeIcon = Icons.cloud_done;
        modeText = '在线完整模式';
        break;
      case 'ONLINE_DEGRADED':
        modeColor = Colors.orange;
        modeIcon = Icons.cloud_queue;
        modeText = '在线降级模式';
        break;
      case 'OFFLINE_SAFE':
        modeColor = Colors.red;
        modeIcon = Icons.cloud_off;
        modeText = '离线安全模式';
        break;
      default:
        modeColor = Colors.grey;
        modeIcon = Icons.help;
        modeText = '未知模式';
    }
    
    // 检查告警
    List<Map<String, dynamic>> alerts = [];
    if (battery < 0.15) {
      alerts.add({
        'level': 'ERROR',
        'message': '电量低于 15%，请尽快充电',
        'icon': Icons.battery_alert,
      });
    } else if (battery < 0.3) {
      alerts.add({
        'level': 'WARNING',
        'message': '电量较低，建议充电',
        'icon': Icons.battery_std,
      });
    }
    
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Icon(modeIcon, color: modeColor, size: 28),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        modeText,
                        style: TextStyle(
                          fontSize: 16,
                          fontWeight: FontWeight.bold,
                          color: modeColor,
                        ),
                      ),
                      const SizedBox(height: 4),
                      Text(
                        _getModeDescription(mode),
                        style: TextStyle(
                          fontSize: 12,
                          color: Colors.grey[600],
                        ),
                      ),
                    ],
                  ),
                ),
              ],
            ),
            if (alerts.isNotEmpty) ..[
              const SizedBox(height: 12),
              const Divider(),
              const SizedBox(height: 8),
              ...alerts.map((alert) => _buildAlertItem(alert)),
            ],
          ],
        ),
      ),
    );
  }
  
  Widget _buildAlertItem(Map<String, dynamic> alert) {
    Color color;
    switch (alert['level']) {
      case 'ERROR':
        color = Colors.red;
        break;
      case 'WARNING':
        color = Colors.orange;
        break;
      default:
        color = Colors.blue;
    }
    
    return Padding(
      padding: const EdgeInsets.only(bottom: 8),
      child: Row(
        children: [
          Icon(alert['icon'], color: color, size: 20),
          const SizedBox(width: 8),
          Expanded(
            child: Text(
              alert['message'],
              style: TextStyle(color: color, fontSize: 13),
            ),
          ),
        ],
      ),
    );
  }
  
  String _getModeDescription(String mode) {
    switch (mode) {
      case 'ONLINE_FULL':
        return '网络良好，云端 LLM 可用，支持复杂任务';
      case 'ONLINE_DEGRADED':
        return '网络不稳定，仅粗规划，限制任务复杂度';
      case 'OFFLINE_SAFE':
        return '几乎无网络，仅安全动作，不接新任务';
      default:
        return '';
    }
  }
}
