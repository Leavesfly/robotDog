import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../services/robot_service.dart';

class SettingsScreen extends StatefulWidget {
  const SettingsScreen({super.key});

  @override
  State<SettingsScreen> createState() => _SettingsScreenState();
}

class _SettingsScreenState extends State<SettingsScreen> {
  final _ipController = TextEditingController();

  @override
  void initState() {
    super.initState();
    final robotService = context.read<RobotService>();
    _ipController.text = robotService.robotIp;
  }

  @override
  void dispose() {
    _ipController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final robotService = context.watch<RobotService>();
    
    return ListView(
      padding: const EdgeInsets.all(16),
      children: [
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  'Connection Settings',
                  style: Theme.of(context).textTheme.titleLarge,
                ),
                const SizedBox(height: 16),
                
                // 连接类型选择
                Text(
                  'Connection Type',
                  style: Theme.of(context).textTheme.titleMedium,
                ),
                const SizedBox(height: 8),
                SegmentedButton<ConnectionType>(
                  segments: const [
                    ButtonSegment<ConnectionType>(
                      value: ConnectionType.wifi,
                      label: Text('WiFi'),
                      icon: Icon(Icons.wifi),
                    ),
                    ButtonSegment<ConnectionType>(
                      value: ConnectionType.bluetooth,
                      label: Text('Bluetooth'),
                      icon: Icon(Icons.bluetooth),
                    ),
                  ],
                  selected: {robotService.connectionType},
                  onSelectionChanged: (Set<ConnectionType> newSelection) {
                    robotService.setConnectionType(newSelection.first);
                  },
                ),
                
                const SizedBox(height: 16),
                const Divider(),
                const SizedBox(height: 16),
                
                // WiFi IP设置
                Text(
                  'WiFi Settings',
                  style: Theme.of(context).textTheme.titleMedium,
                ),
                const SizedBox(height: 8),
                TextField(
                  controller: _ipController,
                  decoration: const InputDecoration(
                    labelText: 'Robot IP Address',
                    hintText: '192.168.1.100',
                    border: OutlineInputBorder(),
                  ),
                  enabled: robotService.connectionType == ConnectionType.wifi,
                ),
                const SizedBox(height: 16),
                ElevatedButton(
                  onPressed: robotService.connectionType == ConnectionType.wifi
                      ? () {
                          robotService.setRobotIp(_ipController.text);
                          ScaffoldMessenger.of(context).showSnackBar(
                            const SnackBar(content: Text('IP address updated')),
                          );
                        }
                      : null,
                  child: const Text('Save'),
                ),
              ],
            ),
          ),
        ),
        
        const SizedBox(height: 16),
        
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  'About',
                  style: Theme.of(context).textTheme.titleLarge,
                ),
                const SizedBox(height: 16),
                const Text('Robot Dog Control App'),
                const Text('Version: 1.0.0'),
                const SizedBox(height: 8),
                const Text('Built with Flutter'),
              ],
            ),
          ),
        ),
      ],
    );
  }
}
