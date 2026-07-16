/*
  BoneGuard - ESP32 + CD74HC4067 + 11x FSR402

  Wiring requested for this project:
    ESP32 GPIO15 (D15) -> CD74HC4067 S0
    ESP32 GPIO2  (D2)  -> CD74HC4067 S1
    ESP32 GPIO4  (D4)  -> CD74HC4067 S2
    ESP32 GPIO5  (D5)  -> CD74HC4067 S3
    ESP32 GPIO13 (D13) -> CD74HC4067 SIG
    FSR402 sensors      -> CD74HC4067 C0 ... C10

  The sketch sends one JSON object per line at 115200 baud. The BoneGuard
  webpage maps values[0] ... values[10] to the foot points C0 ... C10.

  Important: GPIO13 is an ADC2 pin on the classic ESP32. This sketch does not
  enable Wi-Fi because Wi-Fi and ADC2 cannot be used together reliably.
*/

#include <Arduino.h>

namespace BoneGuard {

constexpr uint8_t kSelectPins[4] = {15, 2, 4, 5};
constexpr uint8_t kSignalPin = 13;
constexpr uint8_t kSensorCount = 11;

constexpr uint32_t kBaudRate = 115200;
constexpr uint32_t kFrameIntervalMs = 50;  // 20 frames/second
constexpr uint16_t kMuxSettleUs = 80;
constexpr uint8_t kSamplesPerReading = 8;
constexpr uint8_t kCalibrationSamples = 40;

// Typical wiring: FSR to 3.3 V and a fixed resistor from SIG to GND.
// Change to false if pressing the FSR makes the ADC value go down.
constexpr bool kPressIncreasesAdc = true;

// Adjust this after observing the raw values in the webpage. It is the ADC
// change that should be treated as 100% pressure.
constexpr float kAdcDeltaAtFullPressure = 2600.0f;
constexpr int kNoiseFloor = 24;
constexpr float kSmoothingAlpha = 0.28f;

uint16_t baseline[kSensorCount] = {};
uint16_t rawValues[kSensorCount] = {};
float smoothedPercent[kSensorCount] = {};
uint32_t lastFrameMs = 0;
String serialCommand;

void selectChannel(uint8_t channel) {
  for (uint8_t bit = 0; bit < 4; ++bit) {
    digitalWrite(kSelectPins[bit], (channel >> bit) & 0x01);
  }
  delayMicroseconds(kMuxSettleUs);
}

uint16_t readChannel(uint8_t channel) {
  selectChannel(channel);

  // Discard the first conversion after switching channels so the ADC sample
  // capacitor has time to settle to the new multiplexer input.
  (void)analogRead(kSignalPin);

  uint32_t sum = 0;
  for (uint8_t sample = 0; sample < kSamplesPerReading; ++sample) {
    sum += analogRead(kSignalPin);
  }
  return static_cast<uint16_t>(sum / kSamplesPerReading);
}

void tareSensors() {
  uint32_t sums[kSensorCount] = {};

  for (uint8_t sample = 0; sample < kCalibrationSamples; ++sample) {
    for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
      sums[channel] += readChannel(channel);
    }
  }

  for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
    baseline[channel] = static_cast<uint16_t>(sums[channel] / kCalibrationSamples);
    smoothedPercent[channel] = 0.0f;
  }

  Serial.println(F("{\"type\":\"status\",\"message\":\"zeroed\"}"));
}

float pressurePercent(uint8_t channel, uint16_t raw) {
  int delta = kPressIncreasesAdc
      ? static_cast<int>(raw) - static_cast<int>(baseline[channel])
      : static_cast<int>(baseline[channel]) - static_cast<int>(raw);

  if (delta <= kNoiseFloor) {
    return 0.0f;
  }

  const float corrected = static_cast<float>(delta - kNoiseFloor);
  return constrain((corrected / kAdcDeltaAtFullPressure) * 100.0f, 0.0f, 100.0f);
}

void scanSensors() {
  for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
    rawValues[channel] = readChannel(channel);
    const float measured = pressurePercent(channel, rawValues[channel]);
    smoothedPercent[channel] +=
        kSmoothingAlpha * (measured - smoothedPercent[channel]);
  }
}

void sendFrame() {
  Serial.print(F("{\"type\":\"boneguard\",\"values\":["));
  for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
    if (channel > 0) Serial.write(',');
    Serial.print(static_cast<int>(smoothedPercent[channel] + 0.5f));
  }

  Serial.print(F("],\"raw\":["));
  for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
    if (channel > 0) Serial.write(',');
    Serial.print(rawValues[channel]);
  }

  Serial.print(F("],\"baseline\":["));
  for (uint8_t channel = 0; channel < kSensorCount; ++channel) {
    if (channel > 0) Serial.write(',');
    Serial.print(baseline[channel]);
  }
  Serial.println(F("]}"));
}

void handleCommand(const String &command) {
  String normalized = command;
  normalized.trim();
  normalized.toUpperCase();

  if (normalized == "ZERO" || normalized == "TARE") {
    tareSensors();
  } else if (normalized == "PING") {
    Serial.println(F("{\"type\":\"status\",\"message\":\"pong\"}"));
  }
}

void readCommands() {
  while (Serial.available() > 0) {
    const char incoming = static_cast<char>(Serial.read());
    if (incoming == '\n' || incoming == '\r') {
      if (serialCommand.length() > 0) {
        handleCommand(serialCommand);
        serialCommand = "";
      }
    } else if (serialCommand.length() < 32) {
      serialCommand += incoming;
    }
  }
}

}  // namespace BoneGuard

void setup() {
  using namespace BoneGuard;

  Serial.begin(kBaudRate);
  serialCommand.reserve(32);

  for (uint8_t pin : kSelectPins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }

  pinMode(kSignalPin, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(kSignalPin, ADC_11db);

  delay(350);
  Serial.println(F("{\"type\":\"status\",\"message\":\"starting\"}"));

  // Keep all pressure off the sensors during this short startup calibration.
  tareSensors();
  lastFrameMs = millis();
}

void loop() {
  using namespace BoneGuard;

  readCommands();

  const uint32_t now = millis();
  if (now - lastFrameMs >= kFrameIntervalMs) {
    lastFrameMs = now;
    scanSensors();
    sendFrame();
  }
}
