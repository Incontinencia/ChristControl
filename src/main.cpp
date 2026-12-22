#include <Arduino.h>
#include <HADeviceFramework.h>

const uint8_t PIN_ON = 4, PIN_OFF = 5;   // buttons to GND

static const ha_device::DeviceInfo kDeviceInfo{
    "ChristControl",        // device name prefix
    "Haustuer",             // manufacturer
    "ChristControl",        // model
    "1.0.0",                // software version
    "ChristControl-Setup",  // setup Wi-Fi name
    "homeassistant.local"   // default MQTT broker
};

// The framework must be declared BEFORE the entities
ha_device::Framework framework(kDeviceInfo);
HADeviceTrigger triggerOn(HADeviceTrigger::ButtonShortPressType, "on");
HADeviceTrigger triggerOff(HADeviceTrigger::ButtonShortPressType, "off");

struct Button {
  uint8_t pin;
  HADeviceTrigger* trigger;
  bool raw, stable;
  uint32_t changedAt;
};
Button buttons[] = {
  {PIN_ON,  &triggerOn,  HIGH, HIGH, 0},
  {PIN_OFF, &triggerOff, HIGH, HIGH, 0},
};

HADeviceTrigger* pending = nullptr;   // press waiting for MQTT
uint32_t pendingSince = 0;

void readButton(Button& b) {
  bool now = digitalRead(b.pin);
  if (now != b.raw) { b.raw = now; b.changedAt = millis(); }
  if (millis() - b.changedAt > 20 && now != b.stable) {
    b.stable = now;
    if (now == LOW) { pending = b.trigger; pendingSince = millis(); }
  }
}

void setup() {
  Serial.begin(115200);
  for (Button& b : buttons) pinMode(b.pin, INPUT_PULLUP);
  delay(50);
  bool reset = digitalRead(PIN_ON) == LOW && digitalRead(PIN_OFF) == LOW;

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // helps many SuperMini boards
  framework.begin();

  // Hold both buttons while switching on to reset all settings
  if (reset) {
    framework.resetConfiguration();
    ESP.restart();
  }
}

void loop() {
  framework.loop();
  for (Button& b : buttons) readButton(b);

  if (pending) {
    if (millis() - pendingSince > 20000) pending = nullptr;   // too old
    else if (framework.mqtt().isConnected() && pending->trigger())
      pending = nullptr;
  }
}