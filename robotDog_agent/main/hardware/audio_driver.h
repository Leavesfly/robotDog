/**
 * @file audio_driver.h
 * @brief 音频驱动 - 麦克风(INMP441) + 扬声器(MAX98357)
 */

#ifndef AUDIO_DRIVER_H
#define AUDIO_DRIVER_H

#include <stdint.h>
#include <vector>
#include <string>

/**
 * @brief 音频格式
 */
struct AudioFormat {
    int sample_rate;     // 采样率 (8000, 16000, 44100, 48000)
    int bit_depth;       // 位深度 (16, 24, 32)
    int channels;        // 声道数 (1=单声道, 2=立体声)
    
    AudioFormat() : sample_rate(16000), bit_depth(16), channels(1) {}
};

/**
 * @brief 麦克风配置 (INMP441 I2S)
 */
struct MicrophoneConfig {
    int i2s_ws_pin;      // WS引脚 (LRCLK)
    int i2s_sck_pin;     // SCK引脚 (BCLK)
    int i2s_sd_pin;      // SD引脚 (DOUT)
    AudioFormat format;
    
    MicrophoneConfig() :
        i2s_ws_pin(25),
        i2s_sck_pin(27),
        i2s_sd_pin(26) {}
};

/**
 * @brief 扬声器配置 (MAX98357 I2S)
 */
struct SpeakerConfig {
    int i2s_ws_pin;      // LRC引脚
    int i2s_bclk_pin;    // BCLK引脚
    int i2s_dout_pin;    // DIN引脚
    int gain_pin;        // GAIN引脚 (可选)
    AudioFormat format;
    int volume;          // 音量 [0, 100]
    
    SpeakerConfig() :
        i2s_ws_pin(25),
        i2s_bclk_pin(27),
        i2s_dout_pin(26),
        gain_pin(-1),
        volume(50) {}
};

/**
 * @brief 音频数据缓冲区
 */
struct AudioBuffer {
    std::vector<int16_t> data;
    int sample_rate;
    int channels;
    uint32_t timestamp_ms;
    
    AudioBuffer() : sample_rate(16000), channels(1), timestamp_ms(0) {}
};

// ===== 麦克风驱动 =====

/**
 * @brief 麦克风驱动 (INMP441)
 */
class MicrophoneDriver {
public:
    MicrophoneDriver();
    ~MicrophoneDriver();
    
    /**
     * @brief 初始化麦克风
     */
    bool init(const MicrophoneConfig& config = MicrophoneConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 开始录音
     */
    bool startRecording();
    
    /**
     * @brief 停止录音
     */
    void stopRecording();
    
    /**
     * @brief 检查是否正在录音
     */
    bool isRecording() const { return is_recording_; }
    
    /**
     * @brief 读取音频数据
     * @param buffer 输出缓冲区
     * @param samples 读取样本数
     * @return 实际读取的样本数
     */
    int read(int16_t* buffer, int samples);
    
    /**
     * @brief 读取音频数据(封装版本)
     */
    bool readBuffer(AudioBuffer& buffer, int duration_ms = 1000);
    
    /**
     * @brief 获取音量等级 (dB)
     */
    float getVolumeLevel();
    
    /**
     * @brief 检测是否有声音
     */
    bool detectVoiceActivity(float threshold = -40.0f);
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
private:
    bool is_initialized_;
    bool is_recording_;
    MicrophoneConfig config_;
    void* i2s_handle_;  // I2S句柄
    
    /**
     * @brief 计算RMS音量
     */
    float calculateRMS(const int16_t* data, int samples);
};

// ===== 扬声器驱动 =====

/**
 * @brief 扬声器驱动 (MAX98357)
 */
class SpeakerDriver {
public:
    SpeakerDriver();
    ~SpeakerDriver();
    
    /**
     * @brief 初始化扬声器
     */
    bool init(const SpeakerConfig& config = SpeakerConfig());
    
    /**
     * @brief 检查是否已初始化
     */
    bool isInitialized() const { return is_initialized_; }
    
    /**
     * @brief 播放音频数据
     */
    bool play(const int16_t* data, int samples);
    
    /**
     * @brief 播放音频缓冲区
     */
    bool playBuffer(const AudioBuffer& buffer);
    
    /**
     * @brief 播放WAV文件
     */
    bool playWav(const char* filename);
    
    /**
     * @brief 播放提示音
     */
    bool playBeep(int frequency_hz, int duration_ms);
    
    /**
     * @brief 停止播放
     */
    void stop();
    
    /**
     * @brief 检查是否正在播放
     */
    bool isPlaying() const { return is_playing_; }
    
    /**
     * @brief 设置音量
     */
    void setVolume(int volume);
    
    /**
     * @brief 获取音量
     */
    int getVolume() const { return config_.volume; }
    
    /**
     * @brief 静音/取消静音
     */
    void mute();
    void unmute();
    bool isMuted() const { return is_muted_; }
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
private:
    bool is_initialized_;
    bool is_playing_;
    bool is_muted_;
    SpeakerConfig config_;
    void* i2s_handle_;  // I2S句柄
    
    /**
     * @brief 生成正弦波
     */
    void generateSineWave(int16_t* buffer, int samples, int frequency);
};

// ===== 音频管理器 =====

/**
 * @brief 音频管理器 (统一接口)
 */
class AudioManager {
public:
    AudioManager();
    ~AudioManager();
    
    /**
     * @brief 初始化(同时初始化麦克风和扬声器)
     */
    bool init();
    
    /**
     * @brief 获取麦克风驱动
     */
    MicrophoneDriver* getMicrophone() { return &microphone_; }
    
    /**
     * @brief 获取扬声器驱动
     */
    SpeakerDriver* getSpeaker() { return &speaker_; }
    
    /**
     * @brief 录音(录制指定时长的音频)
     */
    bool record(AudioBuffer& buffer, int duration_ms = 3000);
    
    /**
     * @brief 播放录音
     */
    bool playRecorded(const AudioBuffer& buffer);
    
    /**
     * @brief 回声测试
     */
    bool echoTest(int duration_ms = 2000);
    
    /**
     * @brief 自检
     */
    bool selfTest();
    
private:
    MicrophoneDriver microphone_;
    SpeakerDriver speaker_;
    bool is_initialized_;
};

#endif // AUDIO_DRIVER_H
