#include "net.h"
#include "config.h"
#include "secrets.h"
#include "settings.h"
#include "state.h"
#include "actuators.h"
#include "alarm.h"
#include <WiFi.h>
#include <PubSubClient.h>

// ===== 토픽 =====
#define T_STATE         TOPIC_BASE "/state"
#define T_EVENT         TOPIC_BASE "/event"
#define T_STATUS        TOPIC_BASE "/status"
#define T_CMD_ALL       TOPIC_BASE "/cmd/#"
#define T_CMD_LED       TOPIC_BASE "/cmd/led"
#define T_CMD_RELAY     TOPIC_BASE "/cmd/relay"
#define T_CMD_ALARM     TOPIC_BASE "/cmd/alarm"
#define T_CMD_AUTOLIGHT TOPIC_BASE "/cmd/autolight"
#define T_CMD_CONFIG    TOPIC_BASE "/cmd/config"

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);

// ===== 재연결 (지수 백오프) =====
static const unsigned long RECONNECT_MIN = 5000;
static const unsigned long RECONNECT_MAX = 60000;
static unsigned long reconnectDelay = RECONNECT_MIN;
static unsigned long lastReconnect = 0;
static bool firstAttempt = true;

static unsigned long lastPublish = 0;

// ===== 명령 해석 =====
static bool parseOnOff(const String& cmd, bool current, bool& result) {
  if (cmd == "ON")     { result = true;     return true; }
  if (cmd == "OFF")    { result = false;    return true; }
  if (cmd == "TOGGLE") { result = !current; return true; }
  return false;
}

// "KEY=VALUE" 형식 설정. 예: LIGHT_ON=20
static bool applyConfig(const String& cmd) {
  int eq = cmd.indexOf('=');
  if (eq <= 0) return false;

  String key = cmd.substring(0, eq);
  float  val = cmd.substring(eq + 1).toFloat();

  if (key == "LIGHT_ON") {
    if (val < 0 || val >= settings.lightOffPct) return false;   // 끄는 기준보다 작아야 함
    settings.lightOnPct = (int)val;
  } else if (key == "LIGHT_OFF") {
    if (val > 100 || val <= settings.lightOnPct) return false;  // 켜는 기준보다 커야 함
    settings.lightOffPct = (int)val;
  } else if (key == "TEMP_HIGH") {
    if (val < -10 || val > 60) return false;
    settings.tempHigh = val;
  } else if (key == "HUM_HIGH") {
    if (val < 0 || val > 100) return false;
    settings.humHigh = val;
  } else {
    return false;
  }

  Serial.printf("Config %s = %.1f\n", key.c_str(), val);
  return true;
}

static void onMessage(char* topic, byte* payload, unsigned int length) {
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  cmd.toUpperCase();
  Serial.printf("MQTT <- %s : %s\n", topic, cmd.c_str());

  bool on;
  if (strcmp(topic, T_CMD_LED) == 0) {
    if (!parseOnOff(cmd, state.ledOn, on)) { Serial.println("Unknown command"); return; }
    settings.autoLight = false;          // 직접 조작하면 자동 조명 해제
    setLed(on);

  } else if (strcmp(topic, T_CMD_RELAY) == 0) {
    if (!parseOnOff(cmd, state.relayOn, on)) { Serial.println("Unknown command"); return; }
    setRelay(on);

  } else if (strcmp(topic, T_CMD_ALARM) == 0) {
    if      (cmd == "ARM")    alarmArm();
    else if (cmd == "DISARM") alarmDisarm();
    else { Serial.println("Unknown command"); }
    return;                              // 경보 모듈이 상태를 직접 발행함

  } else if (strcmp(topic, T_CMD_AUTOLIGHT) == 0) {
    if (!parseOnOff(cmd, settings.autoLight, on)) { Serial.println("Unknown command"); return; }
    settings.autoLight = on;

  } else if (strcmp(topic, T_CMD_CONFIG) == 0) {
    if (!applyConfig(cmd)) { Serial.println("Invalid config"); return; }

  } else {
    return;
  }
  netPublishState();
}

static bool tryConnectMqtt() {
  String clientId = "srm-" + WiFi.macAddress();
  Serial.printf("MQTT connecting to %s ...\n", MQTT_HOST);

  unsigned long t0 = millis();
  bool ok = mqtt.connect(clientId.c_str(), T_STATUS, 0, true, "offline");
  Serial.printf("MQTT connect took %lu ms\n", millis() - t0);

  if (ok) {
    Serial.println("MQTT connected");
    mqtt.publish(T_STATUS, "online", true);
    mqtt.subscribe(T_CMD_ALL);
    netPublishState();
  } else {
    Serial.printf("MQTT connect failed, rc=%d\n", mqtt.state());
  }
  return ok;
}

void netBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS, WIFI_CHANNEL);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(768);   // 상태 JSON이 커져서 늘림
  Serial.println("WiFi connecting...");
}

void netLoop() {
  unsigned long now = millis();

  bool wifi = (WiFi.status() == WL_CONNECTED);
  if (wifi && !state.wifiOk) {
    Serial.print("WiFi connected, IP: ");
    Serial.println(WiFi.localIP());
  }
  if (!wifi && state.wifiOk) Serial.println("WiFi lost");
  state.wifiOk = wifi;

  if (!wifi) {
    state.mqttOk = false;
    return;
  }

  if (!mqtt.connected()) {
    state.mqttOk = false;
    if (firstAttempt || now - lastReconnect >= reconnectDelay) {
      firstAttempt = false;
      bool ok = tryConnectMqtt();
      lastReconnect = millis();
      if (ok) {
        reconnectDelay = RECONNECT_MIN;
      } else {
        reconnectDelay = min(reconnectDelay * 2, RECONNECT_MAX);
        Serial.printf("Next MQTT retry in %lu s\n", reconnectDelay / 1000);
      }
    }
    return;
  }

  state.mqttOk = true;
  mqtt.loop();

  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    netPublishState();
  }
}

void netPublishState() {
  if (!mqtt.connected()) return;

  char t[8], h[8];
  if (state.dhtOk) {
    snprintf(t, sizeof(t), "%.1f", state.temperature);
    snprintf(h, sizeof(h), "%.1f", state.humidity);
  } else {
    strcpy(t, "null");
    strcpy(h, "null");
  }

  char json[600];
  snprintf(json, sizeof(json),
    "{\"temp\":%s,\"hum\":%s,\"light\":%d,\"motion\":%s,\"obstacle\":%s,"
    "\"objects\":%d,\"led\":%s,\"relay\":%s,"
    "\"alarm\":\"%s\",\"warn\":%s,\"autoLight\":%s,"
    "\"cfg\":{\"lightOn\":%d,\"lightOff\":%d,\"tempHigh\":%.1f,\"humHigh\":%.1f},"
    "\"uptime\":%lu}",
    t, h, state.lightPct,
    state.motion ? "true" : "false",
    state.obstacle ? "true" : "false",
    state.objectCount,
    state.ledOn ? "true" : "false",
    state.relayOn ? "true" : "false",
    alarmStateName(state.alarm),
    state.climateWarn ? "true" : "false",
    settings.autoLight ? "true" : "false",
    settings.lightOnPct, settings.lightOffPct, settings.tempHigh, settings.humHigh,
    millis() / 1000);

  mqtt.publish(T_STATE, json, true);
}

void netPublishEvent(const char* msg) {
  if (mqtt.connected()) mqtt.publish(T_EVENT, msg);
}
