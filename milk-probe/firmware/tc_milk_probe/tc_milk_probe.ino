// Tom & Claude's Coffee: Bluetooth milk jug thermometer
//
// Board:   Seeed Studio XIAO ESP32-C3 (Arduino core for ESP32 3.x)
// Sensor:  MAX31855 K-type thermocouple amplifier, ungrounded (insulated junction) probe
// Library: NimBLE-Arduino 2.x, Adafruit MAX31855
//
// Advertises as "TC Milk Probe" with the standard Environmental Sensing service.
// Temperature (0x2A6E) notifies 10 times a second as sint16 in 0.01 C.
// Battery Level (0x2A19) notifies once a minute as uint8 percent.
//
// Wiring (XIAO pin -> MAX31855 board):
//   3V3 -> VIN      GND -> GND
//   D8 (SCK) -> CLK   D9 (MISO) -> DO   D7 -> CS
// Battery sense: LiPo + -> 220k -> A0 -> 220k -> GND (halves the voltage for the ADC)
// LiPo on the XIAO's BAT+ / BAT- pads, through a slide switch on BAT+.

#include <NimBLEDevice.h>
#include <SPI.h>
#include <Adafruit_MAX31855.h>

static const char *DEVICE_NAME = "TC Milk Probe";
static const int PIN_CS = D7;
static const int PIN_BATT = A0;
static const uint32_t SAMPLE_MS = 100;
static const uint32_t BATTERY_MS = 60000;
static const uint32_t IDLE_SLEEP_MS = 15UL * 60UL * 1000UL;

Adafruit_MAX31855 thermocouple(PIN_CS);

NimBLECharacteristic *tempChar = nullptr;
NimBLECharacteristic *batteryChar = nullptr;
volatile bool connected = false;
uint32_t lastSample = 0;
uint32_t lastBattery = 0;
uint32_t lastConnectedAt = 0;
float filtered = NAN;

class ServerEvents : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *server, NimBLEConnInfo &info) override {
    connected = true;
    server->updateConnParams(info.getConnHandle(), 12, 24, 0, 200);
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
    connected = false;
    lastConnectedAt = millis();
    NimBLEDevice::startAdvertising();
  }
};

uint8_t batteryPercent() {
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BATT);
  float volts = (mv / 8.0f) * 2.0f / 1000.0f;
  float pct = (volts - 3.3f) / (4.15f - 3.3f) * 100.0f;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return (uint8_t)pct;
}

void publishTemperature() {
  double c = thermocouple.readCelsius();
  if (isnan(c)) return;
  filtered = isnan(filtered) ? (float)c : filtered * 0.6f + (float)c * 0.4f;
  int16_t raw = (int16_t)lroundf(filtered * 100.0f);
  uint8_t bytes[2] = {(uint8_t)(raw & 0xFF), (uint8_t)((raw >> 8) & 0xFF)};
  tempChar->setValue(bytes, 2);
  if (connected) tempChar->notify();
}

void publishBattery() {
  uint8_t pct = batteryPercent();
  batteryChar->setValue(&pct, 1);
  if (connected) batteryChar->notify();
}

void setup() {
  analogReadResolution(12);
  thermocouple.begin();
  delay(300);

  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setPower(3);
  NimBLEServer *server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerEvents());

  NimBLEService *env = server->createService("181A");
  tempChar = env->createCharacteristic("2A6E", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  env->start();

  NimBLEService *bat = server->createService("180F");
  batteryChar = bat->createCharacteristic("2A19", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  bat->start();

  publishTemperature();
  publishBattery();

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setName(DEVICE_NAME);
  adv->addServiceUUID("181A");
  adv->enableScanResponse(true);
  adv->start();
  lastConnectedAt = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - lastSample >= SAMPLE_MS) { lastSample = now; publishTemperature(); }
  if (now - lastBattery >= BATTERY_MS) { lastBattery = now; publishBattery(); }
  if (!connected && now - lastConnectedAt > IDLE_SLEEP_MS) {
    // Nobody has listened for 15 minutes: sleep until the switch is cycled.
    NimBLEDevice::deinit(true);
    esp_deep_sleep_start();
  }
  delay(5);
}
