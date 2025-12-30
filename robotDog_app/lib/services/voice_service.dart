import 'package:flutter/foundation.dart';
import 'package:speech_to_text/speech_to_text.dart' as stt;
import 'package:permission_handler/permission_handler.dart';

/// 语音服务 - 语音识别功能
class VoiceService extends ChangeNotifier {
  final stt.SpeechToText _speech = stt.SpeechToText();
  
  bool _isInitialized = false;
  bool _isListening = false;
  String _lastWords = '';
  String _errorMessage = '';
  
  // Getters
  bool get isInitialized => _isInitialized;
  bool get isListening => _isListening;
  String get lastWords => _lastWords;
  String get errorMessage => _errorMessage;
  
  /// 初始化语音识别
  Future<bool> initialize() async {
    try {
      // 请求麦克风权限
      final status = await Permission.microphone.request();
      if (!status.isGranted) {
        _errorMessage = '麦克风权限未授予';
        notifyListeners();
        return false;
      }
      
      // 初始化语音识别引擎
      _isInitialized = await _speech.initialize(
        onError: (error) {
          _errorMessage = '语音识别错误: ${error.errorMsg}';
          _isListening = false;
          notifyListeners();
        },
        onStatus: (status) {
          debugPrint('语音识别状态: $status');
          if (status == 'done' || status == 'notListening') {
            _isListening = false;
            notifyListeners();
          }
        },
      );
      
      if (!_isInitialized) {
        _errorMessage = '语音识别引擎初始化失败';
      }
      
      notifyListeners();
      return _isInitialized;
    } catch (e) {
      _errorMessage = '初始化失败: $e';
      debugPrint('Voice service initialization error: $e');
      notifyListeners();
      return false;
    }
  }
  
  /// 开始监听
  Future<bool> startListening({
    Function(String)? onResult,
    String locale = 'zh_CN',
  }) async {
    if (!_isInitialized) {
      final initialized = await initialize();
      if (!initialized) return false;
    }
    
    if (_isListening) {
      debugPrint('已经在监听中');
      return false;
    }
    
    try {
      _lastWords = '';
      _errorMessage = '';
      
      await _speech.listen(
        onResult: (result) {
          _lastWords = result.recognizedWords;
          debugPrint('识别结果: $_lastWords');
          
          // 如果识别完成,调用回调
          if (result.finalResult && onResult != null) {
            onResult(_lastWords);
          }
          
          notifyListeners();
        },
        localeId: locale,
        listenFor: const Duration(seconds: 30),
        pauseFor: const Duration(seconds: 3),
        partialResults: true,
        cancelOnError: true,
      );
      
      _isListening = true;
      notifyListeners();
      return true;
    } catch (e) {
      _errorMessage = '开始监听失败: $e';
      debugPrint('Start listening error: $e');
      notifyListeners();
      return false;
    }
  }
  
  /// 停止监听
  Future<void> stopListening() async {
    if (_isListening) {
      await _speech.stop();
      _isListening = false;
      notifyListeners();
    }
  }
  
  /// 取消监听
  Future<void> cancelListening() async {
    if (_isListening) {
      await _speech.cancel();
      _isListening = false;
      _lastWords = '';
      notifyListeners();
    }
  }
  
  /// 检查可用的语言
  Future<List<stt.LocaleName>> getAvailableLocales() async {
    if (!_isInitialized) {
      await initialize();
    }
    return await _speech.locales();
  }
  
  @override
  void dispose() {
    _speech.stop();
    super.dispose();
  }
}
