#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "SMEConfig.h"
#include "SMETypes.h"
#include "internal/SMELog.h"
#include "net/SMEWiFi.h"
#include "net/SMEHttp.h"
#include "net/SMEMqtt.h"
#include "sync/SMESyncEngine.h"
#include "sync/SMERateLimiter.h"
#include "SMEClock.h"
#include "SMEBoard.h"
#if SME_STATE_PERSIST
  #include "storage/SMEStore.h"
#endif

// Messenger (chat with the app's Messenger widget).
#ifndef SME_MSG_MAX
  #define SME_MSG_MAX 256     // characters per message (the backend's limit)
#endif
#ifndef SME_MSG_QUEUE
  #define SME_MSG_QUEUE 4     // messages waiting to be sent
#endif
#ifndef SME_MSG_TRIES
  #define SME_MSG_TRIES 3     // sends before a failing message is given up
#endif

#ifndef SME_FIRMWARE_VERSION
  #define SME_FIRMWARE_VERSION "0.0.1"   // sent when begin() is given no version
#endif

// #define SME_PRINT Serial before #include <SMEAIoT.h> shows the SME AIoT logo
// and plain status lines (like Blynk's BLYNK_PRINT). Without it: silent.
#ifdef SME_PRINT
  #define SME_PRINT_TO (&(SME_PRINT))
#else
  #define SME_PRINT_TO nullptr
#endif

class SMEClass {
public:
  SMEClass() {}

  // Optional: point at another server before begin(). Default: the SME AIoT cloud.
  void setServerUrl(const char* url);

  // Bind the device and bring the link up. Credentials stay in the sketch, so the
  // developer keeps full control of identity.
  // Start the SDK (call Serial.begin() first if you use SME_PRINT).
  void begin(const char* dashboardId, const char* token, const char* firmwareVersion,
             const char* ssid, const char* pass) {
    _start(dashboardId, token, firmwareVersion, ssid, pass, SME_PRINT_TO);
  }

  // The same without a firmware version: SME_FIRMWARE_VERSION is sent.
  void begin(const char* dashboardId, const char* token, const char* ssid, const char* pass) {
    _start(dashboardId, token, SME_FIRMWARE_VERSION, ssid, pass, SME_PRINT_TO);
  }

  // Drive the SDK. Keep this at the top of loop(); it never blocks.
  void run();

  // Queue a value for the next batched sync. Call it as often as you like; only
  // the latest value per pin goes out.
  void publish(uint8_t pin, bool  value);
  void publish(uint8_t pin, int   value);
  void publish(uint8_t pin, long  value);
  void publish(uint8_t pin, float value);
  void publish(uint8_t pin, double value);
  void publish(uint8_t pin, const String& value);
  void publish(uint8_t pin, const char*   value);

  void attach(uint8_t pin, SMECallback cb);

  // Optional developer policy. Off by default (faithful send). Global form sets
  // every pin; the per-pin form overrides the global for that pin.
  void setDeadband(float delta)                { _engine.setDeadband(delta); }
  void setDeadband(uint8_t pin, float delta)   { _engine.setDeadband(pin, delta); }
  void setMinInterval(uint32_t ms)             { _engine.setMinInterval(ms); }
  void setMinInterval(uint8_t pin, uint32_t ms){ _engine.setMinInterval(pin, ms); }

  // True once the device is on WiFi and registered with the cloud.
  bool connected() const { return _registered; }

  // ---- Board helpers: the same call on NuttyFi 2.0 and NuttyFi32 ----
  // Status LED (SME_LED), polarity handled: led(true) is ON on both boards.
  void led(bool on)    { smeLed(on); }
  bool ledState() const { return smeLedIsOn(); }

  // Analog input, same units on both boards. -1 if it can't be read.
  //   channel 0    : NuttyFi 2.0 A0  |  NuttyFi32 / ESP32 GPIO34 (ADC1)
  //   channel 1..3 : NuttyFi32 / ESP32 GPIO35, GPIO32, GPIO33 (ADC1 pins)
  // The names are in brackets so a core that turns analogRead(x) into a macro (Arduino
  // Nano ESP32, "By Arduino pin") cannot rewrite these declarations.
  int  (analogReadMilliVolts)(uint8_t channel = 0) { return smeAnalogMilliVolts(channel); }
  int  (analogRead)(uint8_t channel = 0)           { return smeAnalogRaw(channel); }   // 0..SME_ADC_MAX
  bool analogAvailable(uint8_t channel = 0)      { return smeAnalogPresent(channel); }

  // false: no SME AIoT logo at start-up. Call before begin().
  void banner(bool on) { _banner = on; }

  // Built-in timers, run by SME.run(): SME.clock.every(1000, sendData);
  SMEClock clock;

  // Messenger. messenger(TP15) joins the Serial Monitor and the Messenger
  // widget on TP15: a line typed + Enter goes to the app, and messages from
  // the app are printed as [APP -> DEVICE]. sendMessage() sends one message
  // from code. A message is sent once (never resent after a reconnect or a
  // reboot, never saved to flash), up to SME_MSG_MAX characters. Returns
  // false for empty text, a bad pin or a full queue.
  void messenger(uint8_t pin) { if (pin < SME_MAX_PINS) _messengerPin = pin; }
  bool sendMessage(uint8_t pin, const char* text);
  bool sendMessage(uint8_t pin, const String& text) { return sendMessage(pin, text.c_str()); }

  // ---- used by the transports, not by sketches ----
  void _handleIncoming(uint8_t pin, const String& value);
  void ackCommand(const String& cmdId);   // queued, sent later outside the callback

private:
  bool timeReady();                       // true once the clock is real (NTP landed)
  bool tlsHeapOk(const char* what);       // false + log when heap is too low for a handshake
  void handleRegistration();
  void flushTelemetry(bool mqttActive);
  void pollCommandsHttp();
  void drainAcks();
  void stateTouched();   // note a value change for the flash snapshot
  void readMessengerSerial();
  void _start(const char* dashboardId, const char* token, const char* firmwareVersion,
              const char* ssid, const char* pass, Print* out);
  void _say(const __FlashStringHelper* a, const char* b = nullptr,
            const __FlashStringHelper* c = nullptr);   // text kept in flash (F())
  void flushMessage(bool mqttActive);

  SMEWiFi       _wifi;
  SMEHttp       _http;
  SMEMqtt       _mqtt;
  SMESyncEngine _engine;
  SMERateLimiter _rate;
#if SME_STATE_PERSIST
  SMEStore      _store;
#endif

  const char* _dashId  = nullptr;
  const char* _token   = nullptr;
  const char* _fw      = nullptr;
  const char* _baseUrl = SME_BASE_URL;

  char _deviceId[40] = {0};
  char _mqttHost[64] = {0};
  int  _mqttPort     = 1883;
  bool _mqttTls      = false;
  char _mqttUser[64] = {0};
  char _mqttPass[64] = {0};

  bool _started        = false;
  bool _clockValid     = false;   // NTP has landed; TLS cert checks will pass
  bool _ntpStarted     = false;   // configTime() has been kicked at least once
  bool _ntpWaitSaid    = false;   // "Waiting for time (NTP)..." printed
  bool _ntpSlowSaid    = false;   // the "is NTP blocked?" hint printed
  bool _registered     = false;
  bool _mqttConfigured = false;
  bool _lastMqttActive = false;   // transport state last tick, to detect link changes

  unsigned long _lastRegister  = 0;
  unsigned long _lastTimeKick  = 0;
  unsigned long _lastHttpTime  = 0;   // last HTTP-Date clock attempt
  unsigned long _ntpSince      = 0;   // when the first NTP request went out
  unsigned long _lastFlush     = 0;
  unsigned long _lastResync    = 0;
  unsigned long _lastCmdPoll   = 0;
  unsigned long _lastHeartbeat = 0;
  unsigned long _lastBeacon    = 0;   // last MQTT presence beacon ("online" re-publish)
  unsigned long _lastMqttTry   = 0;
  unsigned long _mqttBackoff   = SME_MQTT_BACKOFF_MIN;

  bool   _needResync   = false;   // a (re)connect asked for a full-state push
  bool   _holding      = false;   // just after MQTT (re)connect: waiting for the
                                  // backend's stored values before sending data
  unsigned long _onlineAt = 0;    // when MQTT last came up
  bool   _flushAsap    = false;   // send the first snapshot after (re)connect NOW,
                                  // bypassing the 200 ms coalescing window ONCE, so
                                  // the first graph point lands within ~1 loop of
                                  // going online instead of waiting out the window
  bool   _resyncActive = false;   // a staggered full-resync is in progress
  size_t _resyncCursor = 0;       // next slot to resync

  // Ring of command ids waiting to be acked over HTTP.
  String  _ackq[SME_ACK_QUEUE];
  uint8_t _ackHead  = 0;
  uint8_t _ackTail  = 0;
  uint8_t _ackCount = 0;

  JsonDocument _doc;
  char _buf[SME_JSON_CAPACITY];

  // Messenger: messages waiting to be sent, and the line being typed.
  struct SMEMessage {
    uint8_t pin;
    uint8_t tries;
    char    text[SME_MSG_MAX + 1];
  };
  SMEMessage _msgq[SME_MSG_QUEUE];
  uint8_t _msgHead  = 0;
  uint8_t _msgCount = 0;
  unsigned long _lastMsgTry = 0;
  bool   _banner = SME_BANNER;
  Print* _out = nullptr;          // SME_PRINT stream, or none
  bool   _wifiWasUp = false;
  bool   _cloudFailSaid = false;
  bool   _mqttUpSaid    = false;   // "MQTT connected" already printed for this link
  bool   _mqttDownSaid  = false;   // "MQTT connect failed" already printed for this attempt
  bool   _firstDataSaid = false;   // "First data sent" already printed
  int    _messengerPin = -1;
  char   _line[SME_MSG_MAX + 1];
  size_t _lineLen = 0;

  // No initializer on purpose: as a member of the global SME, this array is
  // zero-filled at load time, before any SME_LISTEN registration runs, and the
  // constructor must not wipe it afterwards.
  SMECallback _callbacks[SME_MAX_PINS];
};

extern SMEClass SME;

// SME_LISTEN(TP5){ ... } registers a handler the dashboard can write to. The
// value is there as data, payload and param (three names, the same value).
#define SME_LISTEN(pin) \
  void sme_listen_##pin(const SMEData& data, const SMEData& payload, const SMEData& param); \
  static void sme_listen_cb_##pin(const SMEData& v) { sme_listen_##pin(v, v, v); } \
  struct SMEReg_##pin { SMEReg_##pin() { SME.attach((pin), sme_listen_cb_##pin); } }; \
  static SMEReg_##pin _sme_reg_##pin; \
  void sme_listen_##pin(const SMEData& data __attribute__((unused)), \
                        const SMEData& payload __attribute__((unused)), \
                        const SMEData& param __attribute__((unused)))

#include "SMEPins.h"
