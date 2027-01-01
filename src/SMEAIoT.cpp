#include "SMEAIoT.h"
#include <time.h>
#include "SMEPlatform.h"

#include "net/SMETimeHttp.h"   // clock bootstrap from the backend's HTTP Date header

SMEClass SME;

void SMEClass::setServerUrl(const char* url) {
  if (url && strlen(url) > 0) _baseUrl = url;
}

void SMEClass::_start(const char* dashboardId, const char* token, const char* firmwareVersion,
                      const char* ssid, const char* pass, Print* out) {
  _dashId = dashboardId;
  _token  = token;
  _fw     = firmwareVersion;
  _out    = out;

  if (_out && _banner) {
    // The logo, like Blynk's: SDK version, board and firmware. Never the token.
    _out->println();
    _out->println(F("  _____ __  __ ______            _____   _______"));
    _out->println(F(" / ____|  \\/  |  ____|     /\\   |_   _| |__   __|"));
    _out->println(F("| (___ | \\  / | |__       /  \\    | |  ___ | |"));
    _out->println(F(" \\___ \\| |\\/| |  __|     / /\\ \\   | | / _ \\| |"));
    _out->println(F(" ____) | |  | | |____   / ____ \\ _| || (_) | |"));
    _out->println(F("|_____/|_|  |_|______| /_/    \\_\\_____\\___/|_|"));
    _out->println();
    _out->print(F("v" SME_SDK_VERSION " on " SME_BOARD_NAME));
    _out->println();
    _out->print(F("Firmware: "));
    _out->println(_fw ? _fw : "");
    _out->println();
  }
  if (ssid && *ssid) _say(F("Connecting to WiFi \""), ssid, F("\"..."));

  SME_TAG(F("starting"));
  SME_LOGF("[SME] server: %s\n", _baseUrl);

  _engine.begin();
  _rate.begin();
#if SME_STATE_PERSIST
  if (_store.begin()) _store.load(_engine);   // restore last values from flash
#endif
  _http.begin(_baseUrl, _token, _dashId, _fw);
  _wifi.begin(ssid, pass);

  _started = true;
}

void SMEClass::run() {
  clock.run();                                  // timers run with or without WiFi
  if (_messengerPin >= 0) readMessengerSerial();
  if (!_started) return;

  _wifi.loop();
  const bool wifiUp = _wifi.isConnected();
  if (wifiUp != _wifiWasUp) {
    if (wifiUp) {
      _say(F("WiFi connected, IP "), WiFi.localIP().toString().c_str());
      if (!_registered) _say(F("Connecting to SME AIoT cloud..."));
    } else {
      _say(F("WiFi lost, reconnecting..."));
    }
    _wifiWasUp = wifiUp;
  }
  if (!wifiUp) return;

  // No TLS of any kind until the clock is real; otherwise every certificate check
  // fails and we'd just burn handshakes (and RAM) retrying. timeReady() is
  // non-blocking and keeps re-kicking NTP until it lands.
  if (!timeReady()) return;

  if (!_registered) {
    handleRegistration();
    if (!_registered) return;
  }

  bool mqttActive = false;

  if (_mqttConfigured) {
    if (_mqtt.isConnected()) {
      _mqtt.loop();                 // commands arrive on the callback; PubSubClient also sends the
                                    // MQTT keepalive PINGREQ here — that protocol-level ping keeps the
                                    // broker's session alive.
      mqttActive   = true;
      _mqttBackoff = SME_MQTT_BACKOFF_MIN;
      // Presence beacon: re-publish the retained "online" every SME_PRESENCE_BEACON_INTERVAL so the
      // backend's last_seen stays fresh for an IDLE board too. The server derives online from "seen
      // within a window" (works on MQTT and on the HTTP fallback alike), so this keeps an idle
      // switch/bulb online without depending on a perfectly stable MQTTS session, and a genuinely
      // dead board (beacons stop) goes offline on its own. Tiny: one ~30-byte retained publish.
      if (millis() - _lastBeacon >= SME_PRESENCE_BEACON_INTERVAL) {
        _lastBeacon = millis();
        _mqtt.publishPresence();
      }
    } else {
      if (_mqttUpSaid) { _say(F("MQTT link lost - reconnecting...")); _mqttUpSaid = false; }
      unsigned long now = millis();
      if (now - _lastMqttTry >= _mqttBackoff) {
        _lastMqttTry = now;
        // ESP8266 RAM holds only one BearSSL context comfortably, so free the
        // HTTP secure socket before bringing the MQTT TLS link up.
        _http.closeTls();
        if (tlsHeapOk("mqtt") && _mqtt.connect()) {
          mqttActive   = true;
          _mqttBackoff = SME_MQTT_BACKOFF_MIN;
          _needResync  = true;      // fresh link: push the full state once
          _flushAsap   = true;      // and send it immediately (no 200 ms wait)
          // The backend answers "online" with the latest stored value of every pin.
          // Hold the device's own data for SME_ONLINE_HOLD ms so those values are
          // applied first (SME_LISTEN runs) and the first data sent is the real state.
          _holding     = true;
          _onlineAt    = millis();
          if (!_mqttUpSaid) {
            _say(F("MQTT connected - live updates on; unplugged board shows offline in ~15s"));
            _mqttUpSaid = true; _mqttDownSaid = false;
          }
        } else {
          if (!_mqttDownSaid) {
            char st[8]; snprintf(st, sizeof(st), "%d", _mqtt.state());
            _say(F("MQTT connect FAILED (state "), st, F(") - staying on HTTP, will retry"));
            _mqttDownSaid = true;   // say it once per failure streak (reset on success)
          }
          _mqttBackoff <<= 1;
          if (_mqttBackoff > SME_MQTT_BACKOFF_MAX) _mqttBackoff = SME_MQTT_BACKOFF_MAX;
        }
      }
    }
  }

  // Link just fell back from MQTT to HTTP: re-push state once over the new path, AND fire an HTTP
  // heartbeat IMMEDIATELY (_lastHeartbeat=0) instead of waiting out SME_HEARTBEAT_INTERVAL. This closes
  // the transport-switch gap: without it an IDLE board (no telemetry to flush) would send nothing for up
  // to one heartbeat interval after MQTT drops, and the backend's short MQTT window could wrongly flip it
  // offline before the first HTTP heartbeat arrives. Now the backend hears "alive on HTTP" within ~1s of
  // the switch, so presence never false-offlines while the device is merely changing transport.
  if (!mqttActive && _lastMqttActive) { _needResync = true; _flushAsap = true; _lastHeartbeat = 0; }
  _lastMqttActive = mqttActive;

  // On MQTT, HTTP is only for the odd ack, so keep it dormant. On the fallback,
  // keep it open so polling stays fast.
  _http.setKeepAlive(!mqttActive);

  // Right after MQTT comes up: commands (the stored values) are handled, but the
  // device's own data waits until SME_ONLINE_HOLD has passed.
  if (_holding && (!mqttActive || millis() - _onlineAt >= SME_ONLINE_HOLD)) _holding = false;

  if (!_holding) {
    flushMessage(mqttActive);
    flushTelemetry(mqttActive);
  }

  // While MQTT is the live link, presence and commands ride it. The HTTP path
  // only wakes up as the fallback.
  if (!mqttActive) {
    pollCommandsHttp();
#if SME_HTTP_HEARTBEAT
    // HTTP fallback only (MQTT down): an "I'm alive" ping so the server still knows
    // the device is online. While MQTT is up, presence rides its birth + Last-Will.
    unsigned long now = millis();
    if (now - _lastHeartbeat >= SME_HEARTBEAT_INTERVAL) {
      _lastHeartbeat = now;
      _http.sendHeartbeat();
    }
#endif
  }

  drainAcks();   // clear executed commands on both transports, a few per tick

#if SME_STATE_PERSIST
  _store.maybeSave(_engine);   // debounced flash write, only when something changed
#endif
}

bool SMEClass::timeReady() {
  if (_clockValid) return true;

  // Already set (NTP may have landed in the background between ticks).
  if ((long long)time(nullptr) >= (long long)SME_TIME_VALID_EPOCH) {
    _clockValid = true;
    SME_TAG(F("time synced"));
    if (_ntpWaitSaid) _say(F("Time synced"));
    return true;
  }

  // Boards whose Wi-Fi chip keeps network time itself (NINA): take it from there.
  if (sme_set_clock(sme_platform_epoch())) {
    _clockValid = true;
    SME_TAG(F("time synced"));
    if (_ntpWaitSaid) _say(F("Time synced"));
    return true;
  }

  unsigned long now = millis();

  // Kick NTP (non-blocking) and re-kick on a timer until it lands — never block the
  // loop, and never give up after one try.
  if (!_ntpStarted || now - _lastTimeKick >= SME_TIME_RETRY_INTERVAL) {
    sme_ntp_start();   // SMEPlatform.h: configTime / NTP.begin, per board
    if (!_ntpStarted) { _ntpSince = now; _lastHttpTime = 0; }  // try HTTP time at once
    _ntpStarted   = true;
    _lastTimeKick = now;
    SME_TAG(F("time: syncing (NTP)"));
  }

#if SME_HTTP_TIME_FALLBACK
  // Robust fallback: read the clock from the backend's HTTP Date header over plain
  // port 80. No NTP/UDP needed, so a firewalled or captive network cannot hang the
  // board here; it usually lands in well under a second. Safe because the real
  // server authentication is still the pinned-cert TLS handshake, not this clock.
  if (now - _lastHttpTime >= SME_HTTP_TIME_INTERVAL) {
    _lastHttpTime = now;
    uint32_t e = sme_fetch_http_time(_baseUrl);
    if (sme_set_clock(e)) {
      _clockValid = true;
      SME_TAG(F("time set from server"));
      _say(F("Time synced (from server)"));
      return true;
    }
  }
#endif

  if ((long long)time(nullptr) >= (long long)SME_TIME_VALID_EPOCH) {
    _clockValid = true;
    SME_TAG(F("time synced"));
    if (_ntpWaitSaid) _say(F("Time synced"));
    return true;
  }

  // Plain status for SME_PRINT: the secure link needs the real date first, so
  // say why nothing else is happening yet. Once, then once more if it drags on.
  if (!_ntpWaitSaid) {
    _say(F("Waiting for time..."));
    _ntpWaitSaid = true;
  } else if (!_ntpSlowSaid && now - _ntpSince >= SME_TIME_SLOW_WARN) {
    _say(F("Still no time. Is NTP (UDP 123) blocked? Falling back to server time over HTTP."));
    _ntpSlowSaid = true;
  }
  return false;
}

bool SMEClass::tlsHeapOk(const char* what) {
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_ESP32) || defined(SME_PLATFORM_RP2)
  if (!sme_tls_heap_ok()) {
    SME_LOGF("[SME] low heap %u (<%u), defer %s\n",
             (unsigned)sme_free_heap(), (unsigned)SME_MIN_TLS_HEAP, what);
    return false;
  }
#else
  (void)what;
#endif
  return true;
}

void SMEClass::handleRegistration() {
  unsigned long now = millis();
  if (now - _lastRegister < SME_REGISTER_INTERVAL) return;
  _lastRegister = now;

  if (!tlsHeapOk("register")) return;

  SME_TAG(F("registering device"));
  _say(F("Verifying device with the cloud..."));
  if (!_http.registerDevice(_deviceId, _mqttHost, _mqttPort, _mqttTls,
                            _mqttUser, _mqttPass)) {
    if (!_cloudFailSaid) _say(F("Could not connect to SME AIoT cloud, retrying..."));
    _cloudFailSaid = true;
    return;
  }
  _cloudFailSaid = false;
  _say(F("Device verified & registered with the cloud"));
  SME_LOGF("[SME] registered: %s\n", _deviceId);

  if (strlen(_mqttHost) > 0) {
    _mqtt.setCore(this);
    _mqtt.configure(_mqttHost, _mqttPort, _deviceId, _token, _mqttTls, _mqttUser, _mqttPass);
    _mqttConfigured = true;
    _say(F("Server offered a real-time channel (MQTT) - connecting..."));
    SME_TAG(F("mqtt available, using it"));
  } else {
    _say(F("Server offered NO MQTT - using HTTP (offline shows after ~40s)"));
    SME_TAG(F("no mqtt, using http"));
  }

  _registered    = true;
  _needResync    = true;   // push a full snapshot on the first live link
  _flushAsap     = true;   // and send it at once (no 200 ms wait)
  _lastResync    = now;
  _lastHeartbeat = 0;
  // MQTT is started in this same tick (no data over HTTPS first): the device
  // goes handshake -> MQTT -> latest values from the backend -> its own data.
}

void SMEClass::flushTelemetry(bool mqttActive) {
  uint32_t now = millis();
  // The 200 ms coalescing window keeps steady-state graph rows aligned, but the
  // VERY FIRST snapshot after going online skips it so the first point appears
  // within ~1 loop of "online" instead of up to 200 ms + a sample later.
  if (!_flushAsap && (now - _lastFlush < SME_FLUSH_INTERVAL)) return;

  // Normally only the pins that changed go out; every pin published inside the
  // 200 ms window travels in ONE message (one timestamp, aligned graph rows).
  // A (re)connect, or the optional periodic reconcile, sends a FULL snapshot of
  // every pin (SME_RESYNC_BATCH is sized so a normal device fits in one message).
  // An idle device whose pins never change sends nothing, so idle load is zero.
  if (!_resyncActive) {
    bool due = _needResync;
    if (!due && SME_FULL_RESYNC_INTERVAL > 0 &&
        (now - _lastResync >= SME_FULL_RESYNC_INTERVAL)) {
      due = true;
    }
    if (due) {
      _resyncActive = true;
      _resyncCursor = 0;
      _needResync   = false;
    }
  }

  if (!_engine.hasDirty() && !_resyncActive) return;   // nothing changed, no snapshot due
  if (!_rate.take()) return;   // over budget this second, try again next tick

  _lastFlush = now;

  _doc.clear();
  JsonObject tp = _doc["tpPins"].to<JsonObject>();

  size_t written;
  if (_resyncActive) {
    written = _engine.flushSlice(tp, _resyncCursor, SME_RESYNC_BATCH, now);
    if (_resyncCursor >= SMESyncEngine::slotCapacity()) {
      _resyncActive = false;    // snapshot complete
      _lastResync   = now;
    }
  } else {
    written = _engine.flushDirty(tp, now);   // changed pins only; deadband / min-interval apply
  }

  if (written == 0) return;

  size_t len = serializeJson(_doc, _buf, sizeof(_buf));
  if (len == 0) return;

  // QoS 0 upward: a dropped batch is corrected by the next change/snapshot.
  bool sent = mqttActive ? _mqtt.publishData(_buf) : _http.sendData(_buf);
  if (sent) {
    _flushAsap = false;            // first post-connect snapshot is out; resume coalescing
    if (!_firstDataSaid) {
      _firstDataSaid = true;
    }
  }
}

void SMEClass::pollCommandsHttp() {
  unsigned long now = millis();
  if (now - _lastCmdPoll < SME_COMMAND_POLL_INTERVAL) return;
  _lastCmdPoll = now;

  if (!_http.fetchCommands()) return;

  uint8_t pin;
  String  value, cmdId;
  int handled = 0;
  while (handled < SME_MAX_CMDS_PER_TICK && _http.nextCommand(pin, value, cmdId)) {
    _handleIncoming(pin, value);
    if (cmdId.length() > 0) ackCommand(cmdId);
    handled++;
  }
}

void SMEClass::ackCommand(const String& cmdId) {
  if (cmdId.length() == 0) return;
  if (_ackCount >= SME_ACK_QUEUE) return;   // full: the backend re-sends unacked commands later

  _ackq[_ackTail] = cmdId;
  _ackTail = (_ackTail + 1) % SME_ACK_QUEUE;
  _ackCount++;
}

void SMEClass::drainAcks() {
  if (_ackCount == 0) return;
  // An ack is an HTTP call. Defer SILENTLY when heap is low (no per-tick logging,
  // which would flood the console): the backend re-delivers any unacked command
  // (QoS 1 + reconcile-on-reconnect), and the ack goes out once memory frees up.
  if (!_http.tlsRoom()) return;

  int done = 0;
  while (_ackCount > 0 && done < SME_MAX_CMDS_PER_TICK) {
    _http.markExecuted(_ackq[_ackHead]);
    _ackq[_ackHead] = String();           // free the stored id
    _ackHead = (_ackHead + 1) % SME_ACK_QUEUE;
    _ackCount--;
    done++;
  }
}

void SMEClass::stateTouched() {
#if SME_STATE_PERSIST
  _store.markChanged();
#endif
}

void SMEClass::publish(uint8_t pin, bool   value) { _engine.set(pin, (long)(value ? 1 : 0)); stateTouched(); }
void SMEClass::publish(uint8_t pin, int    value) { _engine.set(pin, (long)value); stateTouched(); }
void SMEClass::publish(uint8_t pin, long   value) { _engine.set(pin, value); stateTouched(); }
void SMEClass::publish(uint8_t pin, float  value) { _engine.set(pin, value); stateTouched(); }
void SMEClass::publish(uint8_t pin, double value) { _engine.set(pin, (float)value); stateTouched(); }
void SMEClass::publish(uint8_t pin, const String& value) { _engine.set(pin, value); stateTouched(); }
void SMEClass::publish(uint8_t pin, const char*   value) { _engine.set(pin, String(value)); stateTouched(); }

void SMEClass::attach(uint8_t pin, SMECallback cb) {
  if (pin < SME_MAX_PINS) _callbacks[pin] = cb;
}

void SMEClass::_handleIncoming(uint8_t pin, const String& value) {
  if (pin >= SME_MAX_PINS) return;
  if ((int)pin == _messengerPin) {
    Serial.print(F("[APP -> DEVICE] "));
    Serial.println(value);
  }
  if (_callbacks[pin]) {
    SMEData data(value);
    _callbacks[pin](data);
  }
}

// ---- Messenger ---------------------------------------------------------------------

bool SMEClass::sendMessage(uint8_t pin, const char* text) {
  if (pin >= SME_MAX_PINS || !text || !*text) return false;
  if (_msgCount >= SME_MSG_QUEUE) {
    _say(F("Message queue full, message dropped"));
    return false;
  }

  SMEMessage& m = _msgq[(_msgHead + _msgCount) % SME_MSG_QUEUE];
  size_t n = strlen(text);
  if (n > SME_MSG_MAX) {
    n = SME_MSG_MAX;
    while (n > 0 && (((uint8_t)text[n]) & 0xC0) == 0x80) n--;   // keep UTF-8 characters whole
  }
  memcpy(m.text, text, n);
  m.text[n] = '\0';
  m.pin = pin;
  m.tries = 0;
  _msgCount++;

  // The backend shows a text as chat only if it is not a plain number.
  if (SMEData(String(m.text)).isFloat()) {
    _say(F("Message \""), m.text, F("\" is a plain number: the app shows it as a value, not chat"));
  }
  return true;
}

// Reads the Serial Monitor; each line typed + Enter becomes a message.
void SMEClass::readMessengerSerial() {
  while (Serial.available() > 0) {
    int c = Serial.read();
    if (c < 0) break;
    if (c == '\n' || c == '\r') {
      _line[_lineLen] = '\0';
      char* s = _line;
      while (*s == ' ' || *s == '\t') s++;
      size_t n = strlen(s);
      while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = '\0';
      if (n > 0) sendMessage((uint8_t)_messengerPin, s);
      _lineLen = 0;
    } else if (_lineLen < SME_MSG_MAX) {
      _line[_lineLen++] = (char)c;
    }
  }
}

// Sends the oldest waiting message at once (within the rate limit; a failed
// one waits SME_MSG_RETRY_GAP before it is tried again). Messages never go through the sync engine, so a reconnect resync or
// the flash snapshot never repeats them.
void SMEClass::flushMessage(bool mqttActive) {
  if (_msgCount == 0) return;
  unsigned long now = millis();
  SMEMessage& head = _msgq[_msgHead];
  if (head.tries > 0 && now - _lastMsgTry < SME_MSG_RETRY_GAP) return;   // after a failure only
  if (!_rate.take()) return;
  _lastMsgTry = now;

  SMEMessage& m = _msgq[_msgHead];
  char key[4];
  snprintf(key, sizeof(key), "%u", (unsigned)m.pin);
  _doc.clear();
  _doc["tpPins"][key] = (const char*)m.text;
  if (serializeJson(_doc, _buf, sizeof(_buf)) == 0) return;

  bool ok = mqttActive ? _mqtt.publishData(_buf) : _http.sendData(_buf);
  if (ok) {
    if ((int)m.pin == _messengerPin) {
      Serial.print(F("[DEVICE -> APP] "));
      Serial.println(m.text);
    }
  } else if (++m.tries < SME_MSG_TRIES) {
    return;   // try again next interval
  } else {
    _say(F("Message not sent: "), m.text);
  }
  _msgHead = (_msgHead + 1) % SME_MSG_QUEUE;
  _msgCount--;
}

// A plain status line for the sketch's SME_PRINT stream (none: silent).
void SMEClass::_say(const __FlashStringHelper* a, const char* b, const __FlashStringHelper* c) {
  if (!_out) return;
  _out->print(F("[SME] "));
  _out->print(a);
  if (b) _out->print(b);
  if (c) _out->print(c);
  _out->println();
}
