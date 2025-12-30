/**
 * @file audio_driver.cpp
 * @brief 音频驱动实现 - 麦克风(INMP441) + 扬声器(MAX98357)
 */

#include "audio_driver.h"
#include <stdio.h>
#include <string.h>
#include <cmath>

#ifdef ESP_PLATFORM
#include "driver/i2s.h"
#include "esp_log.h"

static const char* TAG = "Audio";
#define I2S_NUM_MIC  I2S_NUM_0
#define I2S_NUM_SPK  I2S_NUM_1
#endif

// ===== MicrophoneDriver =====

MicrophoneDriver::MicrophoneDriver() :
    is_initialized_(false),
    is_recording_(false),
    i2s_handle_(nullptr)
{
}

MicrophoneDriver::~MicrophoneDriver() {
    if (is_recording_) {
        stopRecording();
    }
#ifdef ESP_PLATFORM
    if (is_initialized_) {
        i2s_driver_uninstall(I2S_NUM_MIC);
    }
#endif
}

bool MicrophoneDriver::init(const MicrophoneConfig& config) {
    if (is_initialized_) {
        printf("[Mic] 警告: 已经初始化\n");
        return true;
    }
    
    config_ = config;
    printf("[Mic] 正在初始化麦克风...\n");
    
#ifdef ESP_PLATFORM
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = config.format.sample_rate,
        .bits_per_sample = (i2s_bits_per_sample_t)config.format.bit_depth,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 1024,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };
    
    esp_err_t err = i2s_driver_install(I2S_NUM_MIC, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S驱动安装失败: %d", err);
        return false;
    }
    
    i2s_pin_config_t pin_config = {
        .bck_io_num = config.i2s_sck_pin,
        .ws_io_num = config.i2s_ws_pin,
        .data_out_num = -1,
        .data_in_num = config.i2s_sd_pin
    };
    
    err = i2s_set_pin(I2S_NUM_MIC, &pin_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S引脚配置失败: %d", err);
        return false;
    }
    
    ESP_LOGI(TAG, "麦克风初始化成功 (采样率: %d Hz)", config.format.sample_rate);
#else
    printf("[Mic] 模拟模式: 麦克风初始化\n");
#endif
    
    is_initialized_ = true;
    return true;
}

bool MicrophoneDriver::startRecording() {
    if (!is_initialized_) {
        printf("[Mic] 错误: 未初始化\n");
        return false;
    }
    
    if (is_recording_) {
        return true;
    }
    
    printf("[Mic] 开始录音\n");
    
#ifdef ESP_PLATFORM
    i2s_zero_dma_buffer(I2S_NUM_MIC);
    i2s_start(I2S_NUM_MIC);
#endif
    
    is_recording_ = true;
    return true;
}

void MicrophoneDriver::stopRecording() {
    if (!is_recording_) {
        return;
    }
    
    printf("[Mic] 停止录音\n");
    
#ifdef ESP_PLATFORM
    i2s_stop(I2S_NUM_MIC);
#endif
    
    is_recording_ = false;
}

int MicrophoneDriver::read(int16_t* buffer, int samples) {
    if (!is_recording_) {
        return 0;
    }
    
#ifdef ESP_PLATFORM
    size_t bytes_read = 0;
    esp_err_t err = i2s_read(I2S_NUM_MIC, buffer, samples * sizeof(int16_t), 
                              &bytes_read, portMAX_DELAY);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S读取失败: %d", err);
        return 0;
    }
    return bytes_read / sizeof(int16_t);
#else
    // 模拟模式: 生成静音
    memset(buffer, 0, samples * sizeof(int16_t));
    return samples;
#endif
}

bool MicrophoneDriver::readBuffer(AudioBuffer& buffer, int duration_ms) {
    int samples = (config_.format.sample_rate * duration_ms) / 1000;
    buffer.data.resize(samples);
    buffer.sample_rate = config_.format.sample_rate;
    buffer.channels = config_.format.channels;
    
    int read_samples = read(buffer.data.data(), samples);
    buffer.data.resize(read_samples);
    
    return read_samples > 0;
}

float MicrophoneDriver::getVolumeLevel() {
    const int SAMPLES = 1024;
    int16_t buffer[SAMPLES];
    
    int read_samples = read(buffer, SAMPLES);
    if (read_samples == 0) {
        return -100.0f;
    }
    
    float rms = calculateRMS(buffer, read_samples);
    
    // 转换为dB
    if (rms > 0) {
        return 20.0f * log10(rms / 32768.0f);
    }
    return -100.0f;
}

bool MicrophoneDriver::detectVoiceActivity(float threshold) {
    float volume = getVolumeLevel();
    return volume > threshold;
}

bool MicrophoneDriver::selfTest() {
    printf("[Mic] 自检中...\n");
    
    if (!is_initialized_) {
        printf("[Mic] ✗ 未初始化\n");
        return false;
    }
    
    // 测试录音
    if (!startRecording()) {
        printf("[Mic] ✗ 无法开始录音\n");
        return false;
    }
    
    int16_t buffer[1024];
    int samples = read(buffer, 1024);
    stopRecording();
    
    if (samples == 0) {
        printf("[Mic] ✗ 无法读取数据\n");
        return false;
    }
    
    printf("[Mic] ✓ 自检通过 (读取 %d 样本)\n", samples);
    return true;
}

float MicrophoneDriver::calculateRMS(const int16_t* data, int samples) {
    if (samples == 0) return 0.0f;
    
    float sum = 0.0f;
    for (int i = 0; i < samples; i++) {
        float val = (float)data[i];
        sum += val * val;
    }
    
    return sqrtf(sum / samples);
}

// ===== SpeakerDriver =====

SpeakerDriver::SpeakerDriver() :
    is_initialized_(false),
    is_playing_(false),
    is_muted_(false),
    i2s_handle_(nullptr)
{
}

SpeakerDriver::~SpeakerDriver() {
    if (is_playing_) {
        stop();
    }
#ifdef ESP_PLATFORM
    if (is_initialized_) {
        i2s_driver_uninstall(I2S_NUM_SPK);
    }
#endif
}

bool SpeakerDriver::init(const SpeakerConfig& config) {
    if (is_initialized_) {
        printf("[Speaker] 警告: 已经初始化\n");
        return true;
    }
    
    config_ = config;
    printf("[Speaker] 正在初始化扬声器...\n");
    
#ifdef ESP_PLATFORM
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = config.format.sample_rate,
        .bits_per_sample = (i2s_bits_per_sample_t)config.format.bit_depth,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 1024,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };
    
    esp_err_t err = i2s_driver_install(I2S_NUM_SPK, &i2s_config, 0, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S驱动安装失败: %d", err);
        return false;
    }
    
    i2s_pin_config_t pin_config = {
        .bck_io_num = config.i2s_bclk_pin,
        .ws_io_num = config.i2s_ws_pin,
        .data_out_num = config.i2s_dout_pin,
        .data_in_num = -1
    };
    
    err = i2s_set_pin(I2S_NUM_SPK, &pin_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S引脚配置失败: %d", err);
        return false;
    }
    
    ESP_LOGI(TAG, "扬声器初始化成功 (采样率: %d Hz)", config.format.sample_rate);
#else
    printf("[Speaker] 模拟模式: 扬声器初始化\n");
#endif
    
    is_initialized_ = true;
    return true;
}

bool SpeakerDriver::play(const int16_t* data, int samples) {
    if (!is_initialized_) {
        printf("[Speaker] 错误: 未初始化\n");
        return false;
    }
    
    if (is_muted_) {
        return true;
    }
    
    is_playing_ = true;
    
#ifdef ESP_PLATFORM
    size_t bytes_written = 0;
    esp_err_t err = i2s_write(I2S_NUM_SPK, data, samples * sizeof(int16_t),
                               &bytes_written, portMAX_DELAY);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S写入失败: %d", err);
        is_playing_ = false;
        return false;
    }
#else
    printf("[Speaker] 模拟模式: 播放 %d 样本\n", samples);
#endif
    
    is_playing_ = false;
    return true;
}

bool SpeakerDriver::playBuffer(const AudioBuffer& buffer) {
    return play(buffer.data.data(), buffer.data.size());
}

bool SpeakerDriver::playWav(const char* filename) {
    printf("[Speaker] 播放WAV: %s (未实现)\n", filename);
    // TODO: 实现WAV文件解析和播放
    return false;
}

bool SpeakerDriver::playBeep(int frequency_hz, int duration_ms) {
    int samples = (config_.format.sample_rate * duration_ms) / 1000;
    std::vector<int16_t> buffer(samples);
    
    generateSineWave(buffer.data(), samples, frequency_hz);
    
    return play(buffer.data(), samples);
}

void SpeakerDriver::stop() {
    is_playing_ = false;
    
#ifdef ESP_PLATFORM
    i2s_zero_dma_buffer(I2S_NUM_SPK);
#endif
}

void SpeakerDriver::setVolume(int volume) {
    config_.volume = volume < 0 ? 0 : (volume > 100 ? 100 : volume);
    printf("[Speaker] 音量设置为: %d%%\n", config_.volume);
}

void SpeakerDriver::mute() {
    is_muted_ = true;
    printf("[Speaker] 静音\n");
}

void SpeakerDriver::unmute() {
    is_muted_ = false;
    printf("[Speaker] 取消静音\n");
}

bool SpeakerDriver::selfTest() {
    printf("[Speaker] 自检中...\n");
    
    if (!is_initialized_) {
        printf("[Speaker] ✗ 未初始化\n");
        return false;
    }
    
    // 测试播放提示音
    printf("[Speaker] 播放测试音 (1000Hz, 100ms)\n");
    if (!playBeep(1000, 100)) {
        printf("[Speaker] ✗ 播放失败\n");
        return false;
    }
    
    printf("[Speaker] ✓ 自检通过\n");
    return true;
}

void SpeakerDriver::generateSineWave(int16_t* buffer, int samples, int frequency) {
    const float amplitude = 16384.0f * (config_.volume / 100.0f);  // 50%最大幅度
    const float sample_rate = config_.format.sample_rate;
    
    for (int i = 0; i < samples; i++) {
        float t = (float)i / sample_rate;
        float value = amplitude * sinf(2.0f * M_PI * frequency * t);
        buffer[i] = (int16_t)value;
    }
}

// ===== AudioManager =====

AudioManager::AudioManager() :
    is_initialized_(false)
{
}

AudioManager::~AudioManager() {
}

bool AudioManager::init() {
    if (is_initialized_) {
        printf("[Audio] 警告: 已经初始化\n");
        return true;
    }
    
    printf("[Audio] 正在初始化音频管理器...\n");
    
    // 初始化麦克风
    if (!microphone_.init()) {
        printf("[Audio] 错误: 麦克风初始化失败\n");
        return false;
    }
    
    // 初始化扬声器
    if (!speaker_.init()) {
        printf("[Audio] 错误: 扬声器初始化失败\n");
        return false;
    }
    
    is_initialized_ = true;
    printf("[Audio] 音频管理器初始化完成\n");
    return true;
}

bool AudioManager::record(AudioBuffer& buffer, int duration_ms) {
    if (!is_initialized_) {
        printf("[Audio] 错误: 未初始化\n");
        return false;
    }
    
    printf("[Audio] 录音 %d ms...\n", duration_ms);
    
    if (!microphone_.startRecording()) {
        return false;
    }
    
    bool success = microphone_.readBuffer(buffer, duration_ms);
    
    microphone_.stopRecording();
    
    printf("[Audio] 录音完成 (%zu 样本)\n", buffer.data.size());
    return success;
}

bool AudioManager::playRecorded(const AudioBuffer& buffer) {
    if (!is_initialized_) {
        printf("[Audio] 错误: 未初始化\n");
        return false;
    }
    
    printf("[Audio] 播放录音 (%zu 样本)...\n", buffer.data.size());
    return speaker_.playBuffer(buffer);
}

bool AudioManager::echoTest(int duration_ms) {
    printf("[Audio] 回声测试 (%d ms)...\n", duration_ms);
    
    AudioBuffer buffer;
    
    // 录音
    if (!record(buffer, duration_ms)) {
        printf("[Audio] 录音失败\n");
        return false;
    }
    
    // 延迟500ms
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(500));
#else
    printf("[Audio] 延迟 500ms\n");
#endif
    
    // 播放
    if (!playRecorded(buffer)) {
        printf("[Audio] 播放失败\n");
        return false;
    }
    
    printf("[Audio] 回声测试完成\n");
    return true;
}

bool AudioManager::selfTest() {
    printf("[Audio] ========== 音频管理器自检 ==========\n");
    
    bool mic_ok = microphone_.selfTest();
    bool spk_ok = speaker_.selfTest();
    
    if (mic_ok && spk_ok) {
        printf("[Audio] ✓ 音频管理器自检通过\n");
        return true;
    } else {
        printf("[Audio] ✗ 音频管理器自检失败\n");
        return false;
    }
}
