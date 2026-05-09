#include <Arduino.h>   // needed for PlatformIO
#include <Mesh.h>

#include "MyMesh.h"

#if defined(ESP32) && defined(WIFI_SSID)
  #include <WiFi.h>
  #include <helpers/esp32/SerialWifiInterface.h>

  #ifndef WIFI_PWD
    #define WIFI_PWD ""
  #endif
  #ifndef TCP_PORT
    #define TCP_PORT 5000
  #endif
  #ifndef LORA_TX_POWER
    #define LORA_TX_POWER 20
  #endif
  #ifndef MAX_LORA_TX_POWER
    #define MAX_LORA_TX_POWER LORA_TX_POWER
  #endif

  #define WIFI_REPEATER_API_ENABLED 1
#endif
#ifndef WIFI_REPEATER_API_ENABLED
  #define WIFI_REPEATER_API_ENABLED 0
#endif

#ifdef DISPLAY_CLASS
  #include "UITask.h"
  static UITask ui_task(display);
#endif

StdRNG fast_rng;
SimpleMeshTables tables;

MyMesh the_mesh(board, radio_driver, *new ArduinoMillis(), fast_rng, rtc_clock, tables);

void halt() {
  while (1) ;
}

static char command[160];

// For power saving
unsigned long lastActive = 0; // mark last active time
unsigned long nextSleepinSecs = 120; // next sleep in seconds. The first sleep (if enabled) is after 2 minutes from boot

#if defined(PIN_USER_BTN) && defined(_SEEED_SENSECAP_SOLAR_H_)
static unsigned long userBtnDownAt = 0;
#define USER_BTN_HOLD_OFF_MILLIS 1500
#endif

#if WIFI_REPEATER_API_ENABLED
#define CMD_APP_START                 1
#define CMD_GET_CONTACTS              4
#define CMD_GET_DEVICE_TIME           5
#define CMD_SET_DEVICE_TIME           6
#define CMD_SEND_SELF_ADVERT          7
#define CMD_SYNC_NEXT_MESSAGE         10
#define CMD_GET_BATT_AND_STORAGE      20
#define CMD_DEVICE_QEURY              22
#define CMD_HAS_CONNECTION            28
#define CMD_GET_CHANNEL               31
#define CMD_SET_OTHER_PARAMS          38
#define CMD_SEND_TELEMETRY_REQ        39
#define CMD_SEND_BINARY_REQ           50
#define CMD_GET_STATS                 56
#define CMD_SET_PATH_HASH_MODE        61

#define STATS_TYPE_CORE               0
#define STATS_TYPE_RADIO              1
#define STATS_TYPE_PACKETS            2

#define BINARY_REQ_STATUS             1
#define BINARY_REQ_TELEMETRY          3

#define RESP_CODE_OK                  0
#define RESP_CODE_ERR                 1
#define RESP_CODE_CONTACTS_START      2
#define RESP_CODE_END_OF_CONTACTS     4
#define RESP_CODE_SELF_INFO           5
#define RESP_CODE_SENT                6
#define RESP_CODE_CURR_TIME           9
#define RESP_CODE_NO_MORE_MESSAGES    10
#define RESP_CODE_BATT_AND_STORAGE    12
#define RESP_CODE_DEVICE_INFO         13
#define RESP_CODE_CHANNEL_INFO        18
#define RESP_CODE_STATS               24
#define PUSH_CODE_TELEMETRY_RESPONSE  0x8B
#define PUSH_CODE_BINARY_RESPONSE     0x8C

#define ERR_CODE_UNSUPPORTED_CMD      1
#define ERR_CODE_NOT_FOUND            2
#define ERR_CODE_ILLEGAL_ARG          6

#define REPEATER_API_FIRMWARE_VER_CODE 10
#define TELEM_MODE_ALLOW_ALL          2

static SerialWifiInterface wifi_interface;
static uint8_t wifi_cmd_frame[MAX_FRAME_SIZE + 1];
static uint8_t wifi_out_frame[MAX_FRAME_SIZE + 1];
static CayenneLPP wifi_telemetry(MAX_FRAME_SIZE);

static void wifiPutBytes(int& i, const void* src, size_t len) {
  if (i >= MAX_FRAME_SIZE) {
    return;
  }
  if (i + len > MAX_FRAME_SIZE) {
    len = MAX_FRAME_SIZE - i;
  }
  memcpy(&wifi_out_frame[i], src, len);
  i += len;
}

static void wifiPutU16(int& i, uint16_t value) {
  wifiPutBytes(i, &value, sizeof(value));
}

static void wifiPutU32(int& i, uint32_t value) {
  wifiPutBytes(i, &value, sizeof(value));
}

static void wifiPutFixedString(int& i, const char* value, size_t width) {
  size_t n = 0;
  memset(&wifi_out_frame[i], 0, width);
  if (value) {
    n = strlen(value);
    if (n >= width) {
      n = width - 1;
    }
    memcpy(&wifi_out_frame[i], value, n);
  }
  i += width;
}

static void wifiWriteOK() {
  wifi_out_frame[0] = RESP_CODE_OK;
  wifi_interface.writeFrame(wifi_out_frame, 1);
}

static void wifiWriteErr(uint8_t code) {
  wifi_out_frame[0] = RESP_CODE_ERR;
  wifi_out_frame[1] = code;
  wifi_interface.writeFrame(wifi_out_frame, 2);
}

static bool wifiFrameTargetsSelf(const uint8_t* pub_key) {
  return memcmp(pub_key, the_mesh.getSelfId().pub_key, PUB_KEY_SIZE) == 0;
}

static void wifiWriteDeviceInfo() {
  NodePrefs* prefs = the_mesh.getNodePrefs();
  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_DEVICE_INFO;
  wifi_out_frame[i++] = REPEATER_API_FIRMWARE_VER_CODE;
  wifi_out_frame[i++] = 0;  // max_contacts / 2
  wifi_out_frame[i++] = 0;  // max_channels
  wifiPutU32(i, 0);         // BLE PIN is not used by this TCP endpoint
  wifiPutFixedString(i, FIRMWARE_BUILD_DATE, 12);
  wifiPutFixedString(i, board.getManufacturerName(), 40);
  wifiPutFixedString(i, FIRMWARE_VERSION, 20);
  wifi_out_frame[i++] = 1;  // repeating is always enabled in this firmware
  wifi_out_frame[i++] = prefs->path_hash_mode;
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteSelfInfo() {
  NodePrefs* prefs = the_mesh.getNodePrefs();
  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_SELF_INFO;
  wifi_out_frame[i++] = ADV_TYPE_REPEATER;
  wifi_out_frame[i++] = prefs->tx_power_dbm;
  wifi_out_frame[i++] = MAX_LORA_TX_POWER;
  wifiPutBytes(i, the_mesh.getSelfId().pub_key, PUB_KEY_SIZE);

  int32_t lat = (int32_t)(prefs->node_lat * 1000000.0);
  int32_t lon = (int32_t)(prefs->node_lon * 1000000.0);
  wifiPutBytes(i, &lat, sizeof(lat));
  wifiPutBytes(i, &lon, sizeof(lon));
  wifi_out_frame[i++] = prefs->multi_acks;
  wifi_out_frame[i++] = prefs->advert_loc_policy;
  wifi_out_frame[i++] = (TELEM_MODE_ALLOW_ALL << 4) | TELEM_MODE_ALLOW_ALL;
  wifi_out_frame[i++] = 1;  // keep host-side manual contact management enabled

  uint32_t freq = (uint32_t)(prefs->freq * 1000.0f);
  uint32_t bw = (uint32_t)(prefs->bw * 1000.0f);
  wifiPutU32(i, freq);
  wifiPutU32(i, bw);
  wifi_out_frame[i++] = prefs->sf;
  wifi_out_frame[i++] = prefs->cr;

  const char* name = prefs->node_name;
  int name_len = strlen(name);
  if (i + name_len > MAX_FRAME_SIZE) {
    name_len = MAX_FRAME_SIZE - i;
  }
  wifiPutBytes(i, name, name_len);
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteContacts() {
  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_CONTACTS_START;
  wifiPutU32(i, 0);
  wifi_interface.writeFrame(wifi_out_frame, i);

  i = 0;
  wifi_out_frame[i++] = RESP_CODE_END_OF_CONTACTS;
  wifiPutU32(i, rtc_clock.getCurrentTime());
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteBatteryAndStorage() {
  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_BATT_AND_STORAGE;
  wifiPutU16(i, board.getBattMilliVolts());
  wifiPutU32(i, SPIFFS.usedBytes() / 1024);
  wifiPutU32(i, SPIFFS.totalBytes() / 1024);
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteSelfTelemetry() {
  wifi_telemetry.reset();
  wifi_telemetry.addVoltage(TELEM_CHANNEL_SELF, (float)board.getBattMilliVolts() / 1000.0f);
  sensors.querySensors(0xFF, wifi_telemetry);
  float temperature = board.getMCUTemperature();
  if (!isnan(temperature)) {
    wifi_telemetry.addTemperature(TELEM_CHANNEL_SELF, temperature);
  }

  int i = 0;
  wifi_out_frame[i++] = PUSH_CODE_TELEMETRY_RESPONSE;
  wifi_out_frame[i++] = 0;
  wifiPutBytes(i, the_mesh.getSelfId().pub_key, 6);
  uint8_t tlen = wifi_telemetry.getSize();
  if (i + tlen > MAX_FRAME_SIZE) {
    tlen = MAX_FRAME_SIZE - i;
  }
  wifiPutBytes(i, wifi_telemetry.getBuffer(), tlen);
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteStats(uint8_t stats_type) {
  RepeaterStats stats;
  the_mesh.getStats(stats);

  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_STATS;
  wifi_out_frame[i++] = stats_type;

  if (stats_type == STATS_TYPE_CORE) {
    wifiPutU16(i, stats.batt_milli_volts);
    wifiPutU32(i, stats.total_up_time_secs);
    wifiPutU16(i, stats.err_events);
    wifi_out_frame[i++] = (uint8_t)min(stats.curr_tx_queue_len, (uint16_t)255);
  } else if (stats_type == STATS_TYPE_RADIO) {
    wifiPutBytes(i, &stats.noise_floor, sizeof(stats.noise_floor));
    wifi_out_frame[i++] = (int8_t)constrain(stats.last_rssi, -128, 127);
    wifi_out_frame[i++] = (int8_t)constrain(stats.last_snr, -128, 127);
    wifiPutU32(i, stats.total_air_time_secs);
    wifiPutU32(i, stats.total_rx_air_time_secs);
  } else if (stats_type == STATS_TYPE_PACKETS) {
    wifiPutU32(i, stats.n_packets_recv);
    wifiPutU32(i, stats.n_packets_sent);
    wifiPutU32(i, stats.n_sent_flood);
    wifiPutU32(i, stats.n_sent_direct);
    wifiPutU32(i, stats.n_recv_flood);
    wifiPutU32(i, stats.n_recv_direct);
    wifiPutU32(i, stats.n_recv_errors);
  } else {
    wifiWriteErr(ERR_CODE_ILLEGAL_ARG);
    return;
  }

  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteBinarySent(uint8_t req_type, uint32_t tag) {
  int i = 0;
  wifi_out_frame[i++] = RESP_CODE_SENT;
  wifi_out_frame[i++] = req_type;
  wifiPutU32(i, tag);
  wifiPutU32(i, 800);
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiWriteBinaryResponse(uint32_t tag, const uint8_t* data, size_t len) {
  int i = 0;
  wifi_out_frame[i++] = PUSH_CODE_BINARY_RESPONSE;
  wifi_out_frame[i++] = 0;
  wifiPutU32(i, tag);
  wifiPutBytes(i, data, len);
  wifi_interface.writeFrame(wifi_out_frame, i);
}

static void wifiHandleBinaryRequest(const uint8_t* frame, size_t len) {
  if (len < 34 || !wifiFrameTargetsSelf(&frame[1])) {
    wifiWriteErr(ERR_CODE_NOT_FOUND);
    return;
  }

  uint8_t req_type = frame[33];
  if (req_type != BINARY_REQ_STATUS && req_type != BINARY_REQ_TELEMETRY) {
    wifiWriteErr(ERR_CODE_UNSUPPORTED_CMD);
    return;
  }

  uint32_t tag = rtc_clock.getCurrentTimeUnique();
  wifiWriteBinarySent(req_type, tag);

  if (req_type == BINARY_REQ_STATUS) {
    RepeaterStats stats;
    the_mesh.getStats(stats);
    wifiWriteBinaryResponse(tag, (uint8_t*)&stats, sizeof(stats));
  } else if (req_type == BINARY_REQ_TELEMETRY) {
    wifi_telemetry.reset();
    wifi_telemetry.addVoltage(TELEM_CHANNEL_SELF, (float)board.getBattMilliVolts() / 1000.0f);
    sensors.querySensors(0xFF, wifi_telemetry);
    uint8_t tlen = wifi_telemetry.getSize();
    if (tlen > MAX_FRAME_SIZE - 6) {
      tlen = MAX_FRAME_SIZE - 6;
    }
    wifiWriteBinaryResponse(tag, wifi_telemetry.getBuffer(), tlen);
  }
}

static void wifiHandleFrame(uint8_t* frame, size_t len) {
  if (len == 0) {
    return;
  }

  switch (frame[0]) {
    case CMD_DEVICE_QEURY:
      wifiWriteDeviceInfo();
      break;
    case CMD_APP_START:
      wifiWriteSelfInfo();
      break;
    case CMD_GET_CONTACTS:
      wifiWriteContacts();
      break;
    case CMD_GET_DEVICE_TIME: {
      int i = 0;
      wifi_out_frame[i++] = RESP_CODE_CURR_TIME;
      wifiPutU32(i, rtc_clock.getCurrentTime());
      wifi_interface.writeFrame(wifi_out_frame, i);
      break;
    }
    case CMD_SET_DEVICE_TIME:
      if (len >= 5) {
        uint32_t secs;
        memcpy(&secs, &frame[1], 4);
        rtc_clock.setCurrentTime(secs);
        wifiWriteOK();
      } else {
        wifiWriteErr(ERR_CODE_ILLEGAL_ARG);
      }
      break;
    case CMD_SEND_SELF_ADVERT:
      the_mesh.sendSelfAdvertisement(0, false);
      wifiWriteOK();
      break;
    case CMD_SYNC_NEXT_MESSAGE:
      wifi_out_frame[0] = RESP_CODE_NO_MORE_MESSAGES;
      wifi_interface.writeFrame(wifi_out_frame, 1);
      break;
    case CMD_GET_BATT_AND_STORAGE:
      wifiWriteBatteryAndStorage();
      break;
    case CMD_HAS_CONNECTION:
    case CMD_SET_OTHER_PARAMS:
      if (frame[0] == CMD_SET_OTHER_PARAMS) {
        NodePrefs* prefs = the_mesh.getNodePrefs();
        bool changed = false;
        if (len >= 4) {
          changed = changed || prefs->advert_loc_policy != frame[3];
          prefs->advert_loc_policy = frame[3];
        }
        if (len >= 5) {
          changed = changed || prefs->multi_acks != frame[4];
          prefs->multi_acks = frame[4];
        }
        if (changed) {
          the_mesh.savePrefs();
        }
      }
      wifiWriteOK();
      break;
    case CMD_GET_CHANNEL:
      wifiWriteErr(ERR_CODE_NOT_FOUND);
      break;
    case CMD_SEND_TELEMETRY_REQ:
      if (len == 4) {
        wifiWriteSelfTelemetry();
      } else {
        wifiWriteErr(ERR_CODE_NOT_FOUND);
      }
      break;
    case CMD_SEND_BINARY_REQ:
      wifiHandleBinaryRequest(frame, len);
      break;
    case CMD_GET_STATS:
      if (len >= 2) {
        wifiWriteStats(frame[1]);
      } else {
        wifiWriteErr(ERR_CODE_ILLEGAL_ARG);
      }
      break;
    case CMD_SET_PATH_HASH_MODE:
      if (len >= 3 && frame[1] == 0 && frame[2] <= 2) {
        the_mesh.getNodePrefs()->path_hash_mode = frame[2];
        the_mesh.savePrefs();
        wifiWriteOK();
      } else {
        wifiWriteErr(ERR_CODE_ILLEGAL_ARG);
      }
      break;
    default:
      wifiWriteErr(ERR_CODE_UNSUPPORTED_CMD);
      break;
  }
}

static void wifiLoop() {
  size_t len = wifi_interface.checkRecvFrame(wifi_cmd_frame);
  if (len > 0) {
    wifi_cmd_frame[len] = 0;
    wifiHandleFrame(wifi_cmd_frame, len);
  }
}
#endif

void setup() {
  Serial.begin(115200);
  delay(1000);

  board.begin();

#if defined(MESH_DEBUG) && defined(NRF52_PLATFORM)
  // give some extra time for serial to settle so
  // boot debug messages can be seen on terminal
  delay(5000);
#endif

  // For power saving
  lastActive = millis(); // mark last active time since boot

#ifdef DISPLAY_CLASS
  if (display.begin()) {
    display.startFrame();
    display.setCursor(0, 0);
    display.print("Please wait...");
    display.endFrame();
  }
#endif

  if (!radio_init()) {
    MESH_DEBUG_PRINTLN("Radio init failed!");
    halt();
  }

  fast_rng.begin(radio_get_rng_seed());

  FILESYSTEM* fs;
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  InternalFS.begin();
  fs = &InternalFS;
  IdentityStore store(InternalFS, "");
#elif defined(ESP32)
  SPIFFS.begin(true);
  fs = &SPIFFS;
  IdentityStore store(SPIFFS, "/identity");
#elif defined(RP2040_PLATFORM)
  LittleFS.begin();
  fs = &LittleFS;
  IdentityStore store(LittleFS, "/identity");
  store.begin();
#else
  #error "need to define filesystem"
#endif
  if (!store.load("_main", the_mesh.self_id)) {
    MESH_DEBUG_PRINTLN("Generating new keypair");
    the_mesh.self_id = radio_new_identity();   // create new random identity
    int count = 0;
    while (count < 10 && (the_mesh.self_id.pub_key[0] == 0x00 || the_mesh.self_id.pub_key[0] == 0xFF)) {  // reserved id hashes
      the_mesh.self_id = radio_new_identity(); count++;
    }
    store.save("_main", the_mesh.self_id);
  }

  Serial.print("Repeater ID: ");
  mesh::Utils::printHex(Serial, the_mesh.self_id.pub_key, PUB_KEY_SIZE); Serial.println();

  command[0] = 0;

  sensors.begin();

  the_mesh.begin(fs);

#if WIFI_REPEATER_API_ENABLED
  board.setInhibitSleep(true);
  WiFi.begin(WIFI_SSID, WIFI_PWD);
  wifi_interface.begin(TCP_PORT);
  Serial.print("Repeater WiFi TCP port: ");
  Serial.println(TCP_PORT);
#endif

#ifdef DISPLAY_CLASS
  ui_task.begin(the_mesh.getNodePrefs(), FIRMWARE_BUILD_DATE, FIRMWARE_VERSION);
#endif

  // send out initial zero hop Advertisement to the mesh
#if ENABLE_ADVERT_ON_BOOT == 1
  the_mesh.sendSelfAdvertisement(16000, false);
#endif
}

void loop() {
  int len = strlen(command);
  while (Serial.available() && len < sizeof(command)-1) {
    char c = Serial.read();
    if (c != '\n') {
      command[len++] = c;
      command[len] = 0;
      Serial.print(c);
    }
    if (c == '\r') break;
  }
  if (len == sizeof(command)-1) {  // command buffer full
    command[sizeof(command)-1] = '\r';
  }

  if (len > 0 && command[len - 1] == '\r') {  // received complete line
    Serial.print('\n');
    command[len - 1] = 0;  // replace newline with C string null terminator
    char reply[160];
    the_mesh.handleCommand(0, command, reply);  // NOTE: there is no sender_timestamp via serial!
    if (reply[0]) {
      Serial.print("  -> "); Serial.println(reply);
    }

    command[0] = 0;  // reset command buffer
  }

#if defined(PIN_USER_BTN) && defined(_SEEED_SENSECAP_SOLAR_H_)
  // Hold the user button to power off the SenseCAP Solar repeater.
  int btnState = digitalRead(PIN_USER_BTN);
  if (btnState == LOW) {
    if (userBtnDownAt == 0) {
      userBtnDownAt = millis();
    } else if ((unsigned long)(millis() - userBtnDownAt) >= USER_BTN_HOLD_OFF_MILLIS) {
      Serial.println("Powering off...");
      board.powerOff();  // does not return
    }
  } else {
    userBtnDownAt = 0;
  }
#endif

  the_mesh.loop();
#if WIFI_REPEATER_API_ENABLED
  wifiLoop();
#endif
  sensors.loop();
#ifdef DISPLAY_CLASS
  ui_task.loop();
#endif
  rtc_clock.tick();

  if (the_mesh.getNodePrefs()->powersaving_enabled && !the_mesh.hasPendingWork()) {
    #if defined(NRF52_PLATFORM)
    board.sleep(1800); // nrf ignores seconds param, sleeps whenever possible
    #else
    if (the_mesh.millisHasNowPassed(lastActive + nextSleepinSecs * 1000)) { // To check if it is time to sleep
      board.sleep(1800);             // To sleep. Wake up after 30 minutes or when receiving a LoRa packet
      lastActive = millis();
      nextSleepinSecs = 5;  // Default: To work for 5s and sleep again
    } else {
      nextSleepinSecs += 5; // When there is pending work, to work another 5s
    }
    #endif
  }
}
