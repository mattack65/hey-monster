#pragma once
#include <Wire.h>
#include "voice_board.h"
#include "voice_prompts.h"

namespace waveshare {
// Fixed 16 kHz, 16-bit stereo, Philips I2S, MCLK = 256 x Fs.
// Settings derived from Waveshare's 10_esp_sr and 01_i2s_audio examples.
// The ES7210 drives DIN. Both slots of DOUT carry the same cue for the ES8311.
struct Register { uint8_t address, value; };
template<size_t N>
bool configure(uint8_t chip, const Register (&settings)[N]) {
  for (auto reg : settings) {
    Wire.beginTransmission(chip);
    Wire.write(reg.address);
    Wire.write(reg.value);
    if (Wire.endTransmission()!=0) return false;
  }
  return true;
}

bool codecs() {
  static const Register mic[] = {
    {0x00,0xff},{0x00,0x32},{0x09,0x30},{0x0a,0x30},
    {0x23,0x2a},{0x22,0x0a},{0x21,0x2a},{0x20,0x0a},
    {0x11,0x60},{0x12,0x00}, // stereo, no TDM
    {0x40,0xc3},{0x41,0x70},{0x42,0x70},
    {0x43,0x1a},{0x44,0x1a},{0x45,0x1a},{0x46,0x1a}, // 30 dB PGA
    {0x47,8},{0x48,8},{0x49,8},{0x4a,8},
    {0x07,0x20},{0x02,0xc1},{0x04,1},{0x05,0}, // 4.096 MHz
    {0x06,4},{0x4b,15},{0x4c,15},{0x00,0x71},{0x00,0x41},
    {0x1b,0xbf},{0x1c,0xbf} // unity digital gain before ESP-SR
  };
  static const Register reset[]={{0,0x1f}};
  static const Register speaker[] = {
    {0,0},{0,0x80},{1,0x3f},{2,0},{3,0x10},{4,0x10},
    {5,0},{6,3},{7,0},{8,0xff},{9,0x0c},{10,0x0c},
    {0x0d,1},{0x0e,2},{0x12,0},{0x13,0x10},{0x1c,0x6a},
    {0x37,8},{0x32,0xbf} // 0 dB, amplitude set by PCM below
  };
  if (!configure(0x40,mic) || !configure(0x18,reset)) return false;
  delay(20);
  return configure(0x18,speaker);
}

enum class Cue { Idle, Stop, Single, Double, Yes, Okay };
std::atomic<Cue> cue{Cue::Idle};
bool speech=true;
// 16 samples/ms. Allow for six 8 ms DMA buffers and the acoustic tail.
constexpr uint32_t yesGuardMs=(sizeof(prompts::yes)/2+15)/16+100;
constexpr uint32_t okayGuardMs=(sizeof(prompts::okay)/2+15)/16+100;
void setFeedback(bool useSpeech) {
  speech=useSpeech;
  gate.wakeGuardMs=speech?yesGuardMs:CommandGate::SETTLE_MS;
}
void speakerTask(void*) {
  // Keep the shared clocks running. Generate each 80 ms tone with a
  // 2 ms fade at both ends and precisely 100 ms silence between tones.
  constexpr int duration=1280, period=duration+1600;
  constexpr int16_t wave[]={0,8485,12000,8485,0,-8485,-12000,-8485};
  int16_t samples[128*2];
  int remaining=0;
  const int16_t* voice=nullptr;
  for (;;) {
    const Cue next=cue.exchange(Cue::Idle);
    if (next!=Cue::Idle) {
      voice=nullptr;
      remaining=0;
      if (next==Cue::Yes) { voice=prompts::yes; remaining=sizeof(prompts::yes)/2; }
      if (next==Cue::Okay) { voice=prompts::okay; remaining=sizeof(prompts::okay)/2; }
      if (next==Cue::Single) remaining=duration;
      if (next==Cue::Double) remaining=duration+period;
    }
    for (int i=0;i<128;++i) {
      int16_t value=0;
      if (remaining>0 && voice) {
        value=*voice++;
        --remaining;
      } else if (remaining>0) {
        int t=duration-1-(--remaining % period);
        if (t>=0) value=wave[t%8]*min(32,min(t,duration-1-t))/32;
      }
      samples[i*2]=samples[i*2+1]=value;
    }
    size_t written=0;
    if (i2s_write(I2S_NUM_0,samples,sizeof(samples),&written,pdMS_TO_TICKS(100))!=ESP_OK ||
        written!=sizeof(samples)) {
      digitalWrite(AMP_ENABLE,LOW);
      audioFault.store(true);
      vTaskDelete(nullptr);
      return;
    }
  }
}
bool startSound() {
  i2s_zero_dma_buffer(I2S_NUM_0);
  if (xTaskCreatePinnedToCore(speakerTask,"speaker",4096,nullptr,5,nullptr,0)!=pdPASS) return false;
  delay(20);
  digitalWrite(AMP_ENABLE,HIGH);
  return true;
}
} // namespace waveshare
