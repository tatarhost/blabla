// Adapted from M5Stack M5Unified MP3_with_ESP8266Audio example.
// Feeds decoded stereo PCM to the StickS3 built-in speaker.
#pragma once
#include <AudioOutput.h>
#include <M5Unified.h>
#include <atomic>

class AudioOutputM5Speaker : public AudioOutput {
 public:
  explicit AudioOutputM5Speaker(m5::Speaker_Class* speaker, uint8_t channel = 0)
      : speaker_(speaker), channel_(channel) {}
  void setup() { speaker_->setBufferReleaseCallback(this, bufferReleased); }
  bool begin() override { return true; }
  bool ConsumeSample(int16_t sample[2]) override {
    if (bufferIndex_ < bufferSize) {
      buffers_[index_][bufferIndex_++] = sample[0];
      buffers_[index_][bufferIndex_++] = sample[1];
      return true;
    }
    flush();
    return false;
  }
  void flush() override {
    if (!bufferIndex_) return;
    busy_[index_] = true;
    bool queued = speaker_->playRaw(buffers_[index_], bufferIndex_, hertz, true, 1, channel_);
    if (!queued) busy_[index_] = false;
    if (++index_ >= bufferCount) index_ = 0;
    bufferIndex_ = 0;
    while (busy_[index_]) vTaskDelay(1);
  }
  bool stop() override {
    flush();
    for (size_t i = 0; i < bufferCount; ++i) while (busy_[i]) vTaskDelay(1);
    return true;
  }
 private:
  static constexpr size_t bufferCount = 3;
  static constexpr size_t bufferSize = 1024;
  m5::Speaker_Class* speaker_;
  uint8_t channel_;
  int16_t buffers_[bufferCount][bufferSize] = {};
  std::atomic<bool> busy_[bufferCount] = {false, false, false};
  size_t bufferIndex_ = 0;
  size_t index_ = 0;
  static void bufferReleased(void* args, const void* data, uint8_t) {
    auto* self = static_cast<AudioOutputM5Speaker*>(args);
    for (size_t i = 0; i < bufferCount; ++i)
      if (data == self->buffers_[i]) self->busy_[i] = false;
  }
};
