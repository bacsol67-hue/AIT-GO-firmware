#pragma once
#include <AudioOutput.h>

enum A2DPStatus {
  A2DP_MEDIA_STOPPED = 0,
  A2DP_MEDIA_STARTED = 1,
  A2DP_CONNECTED     = 2,
  A2DP_DISCONNECTED  = 3,
  A2DP_BATTERY       = 4,
};

typedef void (*A2DPStatusCallback)(A2DPStatus status, const void *param);
typedef void (*A2DPBatteryCallback)(int percent);

// No-op A2DP kimenet: csak API-kompatibilis, tényleges BT nélkül.
class AudioOutputA2DP : public AudioOutput {
public:
  AudioOutputA2DP() {}
  ~AudioOutputA2DP() {}

  void SetStatusCallback(A2DPStatusCallback cb) { status_cb_ = cb; }
  void SetBatteryCallback(A2DPBatteryCallback cb) { batt_cb_ = cb; }
  void SetDeviceName(const char* /*local_name*/) {}

  // egyszerű "csatlakozott" jelzés a felső rétegnek
  bool begin(const char* /*target_device_name*/) {
    if (status_cb_) status_cb_(A2DP_CONNECTED, (const void*)"A2DP-disabled");
    if (status_cb_) status_cb_(A2DP_MEDIA_STARTED, nullptr);
    started_ = true;
    return true;
  }

  // AudioOutput alapfüggvények – a mintákat elnyeljük
  bool begin() override { started_ = true; return true; }
  bool stop() override {
    if (started_) {
      started_ = false;
      if (status_cb_) status_cb_(A2DP_MEDIA_STOPPED, nullptr);
      if (status_cb_) status_cb_(A2DP_DISCONNECTED, nullptr);
    }
    return true;
  }
  void flush() override {}                // <<< fontos: void
  bool SetRate(int) override { return true; }
  bool SetChannels(int) override { return true; }

  // A lib különböző variánsokat használhat – adjuk mindkettőt
  bool SetBitsPerSample(int) { return true; }                  // nem jelöljük override-ként
  bool ConsumeSample(int16_t, int16_t) { return true; }        // nem jelöljük override-ként
  bool ConsumeSample(int16_t s[2]) { (void)s; return true; }   // nem jelöljük override-ként

private:
  bool started_ = false;
  A2DPStatusCallback status_cb_ = nullptr;
  A2DPBatteryCallback batt_cb_ = nullptr;
};
