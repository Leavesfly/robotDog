import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import 'screens/home_screen.dart';
import 'services/robot_service.dart';
import 'services/voice_service.dart';
import 'services/video_service.dart';
import 'services/sensor_data_service.dart';
import 'services/action_recorder_service.dart';
import 'services/storage_service.dart';

void main() async {
  WidgetsFlutterBinding.ensureInitialized();
  
  // 初始化持久化服务
  final storageService = StorageService();
  await storageService.init();
  
  runApp(MyApp(storageService: storageService));
}

class MyApp extends StatelessWidget {
  final StorageService storageService;
  
  const MyApp({super.key, required this.storageService});

  @override
  Widget build(BuildContext context) {
    return MultiProvider(
      providers: [
        // 持久化服务
        Provider<StorageService>.value(value: storageService),
        
        // 传感器数据服务
        ChangeNotifierProvider(create: (_) => SensorDataService()),
        
        // 机器人服务 (加载保存的配置)
        ChangeNotifierProxyProvider<SensorDataService, RobotService>(
          create: (context) {
            final service = RobotService(
              Provider.of<SensorDataService>(context, listen: false),
            );
            // 设置持久化服务
            service.setStorageService(storageService);
            // 加载保存的IP
            final savedIp = storageService.getRobotIp();
            service.setRobotIp(savedIp);
            // 加载保存的连接类型
            final savedType = storageService.getConnectionType();
            service.setConnectionType(
              savedType == 'bluetooth' ? ConnectionType.bluetooth : ConnectionType.wifi,
            );
            return service;
          },
          update: (context, sensorData, robotService) =>
              robotService ?? RobotService(sensorData),
        ),
        
        // 语音服务
        ChangeNotifierProvider(create: (_) => VoiceService()),
        
        // 视频服务
        ChangeNotifierProvider(create: (_) => VideoService()),
        
        // 动作录制服务 (加载保存的序列)
        ChangeNotifierProvider(
          create: (_) {
            final service = ActionRecorderService();
            // 设置持久化服务
            service.setStorageService(storageService);
            // 加载保存的序列
            final sequences = storageService.getActionSequences();
            for (var sequence in sequences) {
              service.importSequence(sequence.toJsonString());
            }
            return service;
          },
        ),
      ],
      child: MaterialApp(
        title: 'Robot Dog Control',
        theme: ThemeData(
          colorScheme: ColorScheme.fromSeed(seedColor: Colors.blue),
          useMaterial3: true,
        ),
        home: const HomeScreen(),
      ),
    );
  }
}
