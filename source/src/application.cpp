#include <Arduino.h>
#include <Preferences.h>
#include <USB.h>
#include <USBHID.h>
#include <driver/i2s.h>
#include <esp_partition.h>
#include <mbedtls/sha256.h>
#include <atomic>
#include "esp_afe_sr_models.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "model_path.h"
#include "model_info.h"
#include "command_gate.h"
#include "gate_tests.h"
#include "listen_button.h"
#include "voice_board.h"

#include <USBCDC.h>
USBCDC voiceConsole;
const esp_afe_sr_iface_t* afe=&ESP_AFE_SR_HANDLE;
esp_afe_sr_data_t* afeData=nullptr;
esp_mn_iface_t* mn=nullptr;
model_iface_data_t* mnData=nullptr;
QueueHandle_t recognitionQueue=nullptr, i2sQueue=nullptr;
std::atomic<bool> audioFault{false}, recognitionEnabled{false}, usbLost{false};
std::atomic<uint32_t> epoch{1}, suppressUntil{0}, audioHeartbeat{0}, recognitionHeartbeat{0};
bool ready=false, fatal=false, releasePending=true;
CommandGate gate;
ListenButton listenButton;
Preferences preferences;
struct Recognition { int id; float probability; uint32_t time, epoch; };

class KeyboardDevice: public USBHIDDevice {
 public:
  USBHID hid;
  KeyboardDevice() { hid.addDevice(this, sizeof(descriptor)); }
  uint16_t _onGetDescriptor(uint8_t* dst) override {
    memcpy(dst, descriptor, sizeof(descriptor)); return sizeof(descriptor);
  }
  bool release() {
    const hid_keyboard_report_t empty={};
    return hid.SendReport(HID_REPORT_ID_KEYBOARD, &empty, sizeof(empty), 100);
  }
  bool left() {
    hid_keyboard_report_t report={}; report.keycode[0]=HID_KEY_ARROW_LEFT;
    return hid.SendReport(HID_REPORT_ID_KEYBOARD, &report, sizeof(report), 100);
  }
 private:
  static constexpr uint8_t descriptor[]={TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(HID_REPORT_ID_KEYBOARD))};
} keyboard;
constexpr uint8_t KeyboardDevice::descriptor[];
void usbEvent(void*, esp_event_base_t, int32_t event, void*) {
  if (event==ARDUINO_USB_STOPPED_EVENT || event==ARDUINO_USB_SUSPEND_EVENT) usbLost.store(true);
}

void suppress(uint32_t duration) { suppressUntil.store(millis()+duration); epoch.fetch_add(1); }
#include "waveshare_audio.h"
#include "waveshare_screen.h"
void beep(uint8_t count) {
  if (!ready || fatal || audioFault.load()) return;
  suppress(count==1 ? CommandGate::SETTLE_MS : 700);
  waveshare::cue.store(count==1?waveshare::Cue::Single:waveshare::Cue::Double);
}
void stopCue() { waveshare::cue.store(waveshare::Cue::Stop); }
void changeFeedback() {
  if (!preferences.putBool("speech",!waveshare::speech)) {
    voiceConsole.println("Feedback save failed");
    return;
  }
  waveshare::setFeedback(!waveshare::speech);
  voiceConsole.printf("FEEDBACK %s\n",waveshare::speech?"speech":"beeps");
}
void feedback(bool success) {
  if (waveshare::speech) {
    if (!ready || fatal || audioFault.load()) return;
    suppress(success?waveshare::okayGuardMs:waveshare::yesGuardMs);
    waveshare::cue.store(success?waveshare::Cue::Okay:waveshare::Cue::Yes);
    return;
  }
  beep(success?2:1);
}
void mute(const char* reason) {
  stopCue();
  gate.mute(); recognitionEnabled.store(false); suppress(500);
  if (recognitionQueue) xQueueReset(recognitionQueue);
  voiceConsole.printf("MUTED %s\n",reason);
}
void fail(const char* reason) { fatal=true; mute(reason); voiceConsole.printf("FAULT %s; reset required\n",reason); }
void arm() {
  if (!ready || fatal || audioFault.load() || usbLost.load() || !keyboard.hid.ready() || releasePending) return;
  suppress(CommandGate::ARM_SETTLE_MS); xQueueReset(recognitionQueue); gate.arm(millis()); recognitionEnabled.store(true);
}
bool verifyModel() {
  const esp_partition_t* part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"model");
  if (!part || part->size<MODEL_BYTES) return false;
  uint8_t buffer[4096],digest[32];
  mbedtls_sha256_context sha; mbedtls_sha256_init(&sha); mbedtls_sha256_starts_ret(&sha,0);
  for (uint32_t offset=0; offset<MODEL_BYTES; offset+=sizeof(buffer)) {
    const size_t length=min(static_cast<uint32_t>(sizeof(buffer)),MODEL_BYTES-offset);
    if (esp_partition_read(part,offset,buffer,length)!=ESP_OK) { mbedtls_sha256_free(&sha); return false; }
    mbedtls_sha256_update_ret(&sha,buffer,length); delay(1);
  }
  mbedtls_sha256_finish_ret(&sha,digest); mbedtls_sha256_free(&sha);
  return memcmp(digest,MODEL_SHA256,32)==0;
}

void audioTask(void*) {
  const int chunk=afe->get_feed_chunksize(afeData);
  using Slot=int16_t;
  const size_t blockBytes=chunk*2*sizeof(Slot);
  Slot* raw=static_cast<Slot*>(malloc(blockBytes));
  int16_t* pcm=static_cast<int16_t*>(malloc(chunk*2));
  if (!raw || !pcm) { audioFault.store(true); vTaskDelete(nullptr); return; }
  float previousInput=0,previousOutput=0;
  for (;;) {
    size_t bytes=0;
    const esp_err_t result=i2s_read(I2S_NUM_0,raw,blockBytes,&bytes,pdMS_TO_TICKS(150));
    if (result!=ESP_OK || bytes!=blockBytes) {
      audioFault.store(true); vTaskDelay(pdMS_TO_TICKS(20)); continue;
    }
    i2s_event_t event;
    while (xQueueReceive(i2sQueue,&event,0)==pdTRUE)
      if (event.type==I2S_EVENT_RX_Q_OVF || event.type==I2S_EVENT_DMA_ERROR) audioFault.store(true);
    for (int i=0;i<chunk;++i) {
      float input=(int(raw[i*2])+int(raw[i*2+1]))*0.5f;
      const float filtered=input-previousInput+0.995f*previousOutput;
      previousInput=input; previousOutput=filtered;
      pcm[i]=static_cast<int16_t>(constrain(filtered,-32768.0f,32767.0f));
    }
    audioHeartbeat.store(millis()); afe->feed(afeData,pcm);
  }
}
void recognitionTask(void*) {
  uint32_t previousEpoch=0,resetAt=0;
  for (;;) {
    afe_fetch_result_t* result=afe->fetch(afeData);
    recognitionHeartbeat.store(millis());
    if (!result || result->ret_value!=ESP_OK || result->data_size!=mn->get_samp_chunksize(mnData)*2) {
      audioFault.store(true); vTaskDelay(pdMS_TO_TICKS(10)); continue;
    }
    const uint32_t currentEpoch=epoch.load(),now=millis();
    int16_t* samples=result->data;
    if (previousEpoch!=currentEpoch || !recognitionEnabled.load() ||
        static_cast<int32_t>(now-suppressUntil.load())<0 || audioFault.load()) {
      mn->clean(mnData); previousEpoch=currentEpoch; resetAt=now; continue;
    }
    // Continuous MultiNet phrase spotting. This is not a trained custom WakeNet model.
    const esp_mn_state_t state=mn->detect(mnData,samples);
    if (state==ESP_MN_STATE_DETECTED) {
      esp_mn_results_t* found=mn->get_results(mnData);
      if (found && found->num>0) {
        Recognition message{found->command_id[0],found->prob[0],millis(),currentEpoch};
        if (xQueueSend(recognitionQueue,&message,0)!=pdTRUE) audioFault.store(true);
      }
      mn->clean(mnData); resetAt=now;
    } else if (state==ESP_MN_STATE_TIMEOUT || now-resetAt>10000) {
      mn->clean(mnData); resetAt=now;
    }
  }
}
bool initializeAudio() {
  if (!verifyModel()) { voiceConsole.println("MODEL checksum mismatch: reinstall hey-monster.bin"); return false; }
  srmodel_list_t* models=esp_srmodel_init("model");
  char* name=esp_srmodel_filter(models,ESP_MN_PREFIX,ESP_MN_ENGLISH);
  if (!name) return false;
  mn=esp_mn_handle_from_name(name); if (!mn) return false;
  mnData=mn->create(name,6000); if (!mnData) return false;
  // create() loads our exact grammar from the checksum-verified model partition.
  // Keep the model's built-in acoustic acceptance threshold. Do not interpret
  // set_det_threshold() or result scores as percentage confidence in this release.
  mn->print_active_speech_commands(mnData);
  afe_config_t config={};
  config.aec_init=false; config.se_init=true; config.vad_init=true; config.wakenet_init=false;
  config.vad_mode=VAD_MODE_3; config.afe_mode=SR_MODE_HIGH_PERF;
  config.afe_perferred_core=0; config.afe_perferred_priority=5; config.afe_ringbuf_size=10;
  config.memory_alloc_mode=AFE_MEMORY_ALLOC_MORE_PSRAM; config.afe_linear_gain=4.0f;
  config.agc_mode=AFE_MN_PEAK_AGC_MODE_2; config.pcm_config={1,1,0,16000}; config.afe_ns_mode=NS_MODE_SSP;
  afeData=afe->create_from_config(&config);
  if (!afeData || afe->get_fetch_chunksize(afeData)!=mn->get_samp_chunksize(mnData)) return false;
  voiceConsole.printf("MODEL %s feed=%d fetch=%d 16kHz\n",name,afe->get_feed_chunksize(afeData),afe->get_fetch_chunksize(afeData));
  i2s_config_t i2s={};
  i2s.sample_rate=16000;
  i2s.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
  i2s.communication_format=I2S_COMM_FORMAT_STAND_I2S; i2s.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
  i2s_pin_config_t pins={};
  pins.bck_io_num=MIC_SCK; pins.ws_io_num=MIC_WS; pins.data_in_num=MIC_SD;
  i2s.mode=static_cast<i2s_mode_t>(I2S_MODE_MASTER|I2S_MODE_RX|I2S_MODE_TX);
  i2s.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
  i2s.mclk_multiple=I2S_MCLK_MULTIPLE_256;
  i2s.dma_buf_count=6; i2s.dma_buf_len=128; i2s.tx_desc_auto_clear=true;
  pins.mck_io_num=AUDIO_MCLK; pins.data_out_num=SPEAKER_SD;
  // Start the codecs before installing RX so startup delays cannot overflow it.
  if (!waveshare::codecs()) { voiceConsole.println("CODEC I2C failure"); return false; }
  if (i2s_driver_install(I2S_NUM_0,&i2s,32,&i2sQueue)!=ESP_OK || i2s_set_pin(I2S_NUM_0,&pins)!=ESP_OK) return false;
  recognitionQueue=xQueueCreate(4,sizeof(Recognition)); if (!recognitionQueue) return false;
  audioHeartbeat.store(millis()); recognitionHeartbeat.store(millis());
  if (xTaskCreatePinnedToCore(audioTask,"mic",16384,nullptr,5,nullptr,0)!=pdPASS) return false;
  if (xTaskCreatePinnedToCore(recognitionTask,"speech",16384,nullptr,4,nullptr,1)!=pdPASS) return false;
  if (!waveshare::startSound()) return false;
  return true;
}
void setup() {
  voiceConsole.begin(115200);
  // Opening/closing the diagnostic port must not reset the voice accessory.
  voiceConsole.enableReboot(false);
  pinMode(LISTEN_BUTTON,INPUT_PULLUP);
  listenButton.begin(digitalRead(LISTEN_BUTTON)==LOW,millis());
  preferences.begin("gm-voice",false);
  // Default to USB at the top, with the physical buttons along the bottom.
  waveshare::quarterTurns=preferences.getUChar("rotation",2)%4;
  waveshare::setFeedback(preferences.getBool("speech",true));
  bool panelOk=waveshare::beginPanel();
  waveshare::show(waveshare::View::Starting);
  USB.productName("Gym Monster Voice Control"); USB.manufacturerName("Local Voice Accessory"); USB.onEvent(usbEvent);
  keyboard.hid.begin(); if (!USB.begin()) { fail("USB initialization"); return; }
  voiceConsole.printf("HEY MONSTER 1.0.0-rc.1 - %s; %s listening toggle\n",BOARD_NAME,BUTTON_NAME);
  const int failedTests=runGateTests(); voiceConsole.printf("GATE_TEST failures=%d\n",failedTests);
  const int buttonFailures=runListenButtonTests(); voiceConsole.printf("BUTTON_TEST failures=%d\n",buttonFailures);
  if (failedTests || buttonFailures || ESP.getPsramSize()<7*1024*1024) { fail("self-test or PSRAM"); return; }
  if (!panelOk) { fail("display/I2C initialization"); return; }
  ready=initializeAudio(); if (!ready) { fail("audio/model initialization"); return; }
  voiceConsole.printf("READY - paused; press %s to enable, then wait for green\n",BUTTON_NAME);
}
void loop() {
  const uint32_t now=millis();
  static bool previousUsb=false;
  const bool usb=keyboard.hid.ready();
  const bool lostUsb=usbLost.exchange(false) || (previousUsb && !usb);
  if (lostUsb) { releasePending=true; mute("USB disconnected/suspended"); }
  if (usb && releasePending && keyboard.release()) releasePending=false;
  previousUsb=usb;
  if (ready && !fatal && (audioFault.load() || static_cast<int32_t>(now-audioHeartbeat.load())>2000 ||
                          static_cast<int32_t>(now-recognitionHeartbeat.load())>2000)) fail("audio pipeline stalled/overflow");
  // Handle a pause before draining voice events, discarding any pending command.
  bool toggle=listenButton.update(digitalRead(LISTEN_BUTTON)==LOW,now);
  if (ready && !fatal) {
    toggle |= waveshare::tapped(now,true);
    const bool rotate=waveshare::rotateButton.update(digitalRead(ROTATE_BUTTON)==LOW,now);
    const bool sound=waveshare::feedbackButton.update(digitalRead(FEEDBACK_BUTTON)==LOW,now);
    if (!gate.armed() && !toggle) {
      if (rotate) waveshare::rotateDisplay(preferences);
      if (sound) changeFeedback();
    }
  }
  if (toggle && !lostUsb) {
    if (gate.armed()) mute("paused");
    else arm();
  }
  gate.tick(now);
  Recognition event;
  while (recognitionQueue && xQueueReceive(recognitionQueue,&event,0)==pdTRUE) {
    if (event.epoch!=epoch.load() || fatal || audioFault.load()) continue;
    voiceConsole.printf("HEARD id=%d model_score=%.3f\n",event.id,event.probability);
    const auto action=gate.accept(event.id,event.probability,millis(),event.time);
    if (action==CommandGate::Action::Cancel) waveshare::result=waveshare::View::Cancelled;
    if (action==CommandGate::Action::Toggle) waveshare::result=waveshare::View::Sent;
    if (action==CommandGate::Action::Wake) { feedback(false); voiceConsole.println("WAKE accepted; cue started"); }
    else if (action==CommandGate::Action::Cancel) { voiceConsole.println("CANCELLED"); suppress(500); }
    else if (action==CommandGate::Action::Toggle) {
      suppress(700);
      if (usbLost.load() || !keyboard.hid.ready() || releasePending || audioFault.load()) mute("USB unavailable; toggle discarded");
      else {
        releasePending=true;
        const bool down=keyboard.left(); if (down) delay(50);
        const bool up=keyboard.release(); releasePending=!up;
        if (down && up) { voiceConsole.println("HID LEFT sent and released"); feedback(true); }
        else mute("USB write failed; no toggle retry");
      }
    }
  }
  using waveshare::View;
  View view=View::Paused;
  if (fatal) view=View::Fault;
  else if (gate.state==CommandGate::State::Command)
    view=waveshare::speech && !gate.awaitingReply(millis())?View::Prompt:View::Command;
  else if (gate.state==CommandGate::State::Cooldown) view=waveshare::result;
  else if (gate.state==CommandGate::State::Listening) view=View::Listening;
  else if (!usb || releasePending) view=View::Waiting;
  waveshare::show(view);
  delay(2);
}
