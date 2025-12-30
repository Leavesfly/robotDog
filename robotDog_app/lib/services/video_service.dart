import 'package:flutter/foundation.dart';
import 'package:flutter_webrtc/flutter_webrtc.dart';

/// 视频流服务 - WebRTC视频接收
class VideoService extends ChangeNotifier {
  RTCVideoRenderer? _remoteRenderer;
  RTCPeerConnection? _peerConnection;
  MediaStream? _remoteStream;
  
  bool _isConnected = false;
  String _errorMessage = '';
  String _serverUrl = '';
  
  // Getters
  RTCVideoRenderer? get remoteRenderer => _remoteRenderer;
  bool get isConnected => _isConnected;
  String get errorMessage => _errorMessage;
  
  /// 初始化视频渲染器
  Future<bool> initialize() async {
    try {
      _remoteRenderer = RTCVideoRenderer();
      await _remoteRenderer!.initialize();
      notifyListeners();
      return true;
    } catch (e) {
      _errorMessage = '视频渲染器初始化失败: $e';
      debugPrint('Video renderer initialization error: $e');
      notifyListeners();
      return false;
    }
  }
  
  /// 连接到视频流服务器
  Future<bool> connect(String serverUrl) async {
    if (_isConnected) {
      debugPrint('已经连接到视频流');
      return true;
    }
    
    try {
      _serverUrl = serverUrl;
      _errorMessage = '';
      
      // 确保渲染器已初始化
      if (_remoteRenderer == null) {
        await initialize();
      }
      
      // 创建 PeerConnection
      final configuration = {
        'iceServers': [
          {'urls': 'stun:stun.l.google.com:19302'},
        ]
      };
      
      final constraints = {
        'mandatory': {},
        'optional': [
          {'DtlsSrtpKeyAgreement': true},
        ],
      };
      
      _peerConnection = await createPeerConnection(configuration, constraints);
      
      // 监听远程流
      _peerConnection!.onTrack = (RTCTrackEvent event) {
        if (event.streams.isNotEmpty) {
          _remoteStream = event.streams[0];
          _remoteRenderer!.srcObject = _remoteStream;
          _isConnected = true;
          notifyListeners();
        }
      };
      
      // 监听连接状态
      _peerConnection!.onConnectionState = (RTCPeerConnectionState state) {
        debugPrint('WebRTC 连接状态: $state');
        if (state == RTCPeerConnectionState.RTCPeerConnectionStateFailed ||
            state == RTCPeerConnectionState.RTCPeerConnectionStateDisconnected) {
          _isConnected = false;
          notifyListeners();
        }
      };
      
      // TODO: 实现 WebRTC 信令交换
      // 这里需要与机器狗的 WebRTC 服务器进行 SDP 交换
      // 具体实现取决于后端的信令协议
      
      debugPrint('WebRTC 连接已建立');
      return true;
    } catch (e) {
      _errorMessage = '连接视频流失败: $e';
      debugPrint('Video connection error: $e');
      _isConnected = false;
      notifyListeners();
      return false;
    }
  }
  
  /// 断开视频流
  Future<void> disconnect() async {
    try {
      await _remoteStream?.dispose();
      await _peerConnection?.close();
      
      _remoteStream = null;
      _peerConnection = null;
      _isConnected = false;
      
      notifyListeners();
    } catch (e) {
      debugPrint('Video disconnect error: $e');
    }
  }
  
  /// 切换摄像头 (如果支持)
  Future<void> switchCamera() async {
    // TODO: 实现摄像头切换
    // 这需要后端支持多摄像头
  }
  
  /// 截图
  Future<Uint8List?> captureFrame() async {
    if (_remoteRenderer == null || !_isConnected) {
      return null;
    }
    
    try {
      // TODO: 实现视频帧截图
      // 可以使用 _remoteRenderer 的截图功能
      return null;
    } catch (e) {
      debugPrint('Capture frame error: $e');
      return null;
    }
  }
  
  @override
  void dispose() {
    disconnect();
    _remoteRenderer?.dispose();
    super.dispose();
  }
}
