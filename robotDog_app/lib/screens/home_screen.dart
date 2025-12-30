import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../services/robot_service.dart';
import 'control_screen.dart';
import 'monitor_screen.dart';
import 'settings_screen.dart';

class HomeScreen extends StatefulWidget {
  const HomeScreen({super.key});

  @override
  State<HomeScreen> createState() => _HomeScreenState();
}

class _HomeScreenState extends State<HomeScreen> {
  int _selectedIndex = 0;
  
  final List<Widget> _screens = [
    const ControlScreen(),
    const MonitorScreen(),
    const SettingsScreen(),
  ];

  @override
  Widget build(BuildContext context) {
    final robotService = context.watch<RobotService>();
    
    return Scaffold(
      appBar: AppBar(
        title: const Text('Robot Dog Control'),
        actions: [
          // 连接状态指示器
          Padding(
            padding: const EdgeInsets.only(right: 16),
            child: Row(
              children: [
                Icon(
                  robotService.isConnected 
                      ? Icons.wifi 
                      : Icons.wifi_off,
                  color: robotService.isConnected 
                      ? Colors.green 
                      : Colors.grey,
                ),
                const SizedBox(width: 8),
                Text(
                  robotService.isConnected ? 'Connected' : 'Disconnected',
                  style: TextStyle(
                    color: robotService.isConnected 
                        ? Colors.green 
                        : Colors.grey,
                  ),
                ),
              ],
            ),
          ),
          
          // 连接/断开按钮
          IconButton(
            icon: Icon(
              robotService.isConnected 
                  ? Icons.link_off 
                  : Icons.link,
            ),
            onPressed: () async {
              if (robotService.isConnected) {
                robotService.disconnect();
              } else {
                final success = await robotService.connect();
                if (context.mounted) {
                  ScaffoldMessenger.of(context).showSnackBar(
                    SnackBar(
                      content: Text(
                        success 
                            ? 'Connected successfully' 
                            : 'Connection failed',
                      ),
                      backgroundColor: success ? Colors.green : Colors.red,
                    ),
                  );
                }
              }
            },
          ),
        ],
      ),
      body: _screens[_selectedIndex],
      bottomNavigationBar: NavigationBar(
        selectedIndex: _selectedIndex,
        onDestinationSelected: (index) {
          setState(() {
            _selectedIndex = index;
          });
        },
        destinations: const [
          NavigationDestination(
            icon: Icon(Icons.gamepad),
            label: 'Control',
          ),
          NavigationDestination(
            icon: Icon(Icons.monitor),
            label: 'Monitor',
          ),
          NavigationDestination(
            icon: Icon(Icons.settings),
            label: 'Settings',
          ),
        ],
      ),
    );
  }
}
