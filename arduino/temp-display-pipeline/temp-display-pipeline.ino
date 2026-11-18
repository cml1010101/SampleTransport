#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>

// Raspberry Pi Pico with the Earle Philhower Arduino-Pico core.
// Use GPIO numbers, not physical header pin numbers.
constexpr uint8_t ONE_WIRE_BUS = 22;  // GP22, physical pin 29 on the Pico
constexpr uint8_t LCD_SDA_PIN = 4;    // GP4, physical pin 6
constexpr uint8_t LCD_SCL_PIN = 5;    // GP5, physical pin 7
constexpr uint8_t LED = 25;

constexpr unsigned long UPDATE_INTERVAL_MS = 1000UL;
constexpr uint8_t DISPLAY_LENGTH = 20;
constexpr uint8_t DISPLAY_HEIGHT = 4;
constexpr float LOWER_LIMIT_C = 2.0f;
constexpr float UPPER_LIMIT_C = 8.0f;
constexpr uint8_t DIVIDER_CHAR = 0;
constexpr uint8_t TIMER_COLUMN = DISPLAY_LENGTH - 8;

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
LiquidCrystal_I2C lcd(0x27, DISPLAY_LENGTH, DISPLAY_HEIGHT);

uint8_t dividerChar[8] = {
  0b11111, 0b11111, 0b11111, 0b11111,
  0b11111, 0b11111, 0b11111, 0b11111
};

unsigned long lastUpdateStartedMs = 0;
unsigned long lastSampleMs = 0;
uint64_t totalMs = 0;
uint64_t outsideRangeMs = 0;
uint64_t validSampleCount = 0;
float minimumTemperatureC = 0.0f;
float maximumTemperatureC = 0.0f;
double averageTemperatureC = 0.0;
float previousTemperatureC = 0.0;
bool previousSampleValid = false;
bool haveSample = false;

// Fixed-width durations keep all four rows aligned. Saturate after 99:59:59.
void printDuration(uint64_t durationMs) {
  uint64_t seconds = durationMs / 1000ULL;
  if (seconds > 359999UL) {
    seconds = 359999UL;
  }
  char text[9];
  snprintf(text, sizeof(text), "%02u:%02u:%02u",
           static_cast<unsigned int>(seconds / 3600UL),
           static_cast<unsigned int>((seconds % 3600UL) / 60UL),
           static_cast<unsigned int>(seconds % 60UL));
  lcd.print(text);
}

// Each temperature occupies four columns plus a degree symbol.
void printTemperature(double temperatureC, bool available) {
  char text[16];
  if (!available) {
    lcd.print(F("----"));
  } else if (snprintf(text, sizeof(text), "%4.1f", temperatureC) == 4) {
    lcd.print(text);
  } else {
    // Keep readings outside the four-column format from overwriting labels.
    lcd.print(F("####"));
  }
  lcd.write(static_cast<uint8_t>(0xDF));
}

void recordTemperature(float temperatureC) {
  if (validSampleCount == 0) {
    minimumTemperatureC = temperatureC;
    maximumTemperatureC = temperatureC;
  } else {
    if (temperatureC < minimumTemperatureC) minimumTemperatureC = temperatureC;
    if (temperatureC > maximumTemperatureC) maximumTemperatureC = temperatureC;
  }
  ++validSampleCount;
  // Running arithmetic mean avoids retaining samples or an ever-growing sum.
  averageTemperatureC += (temperatureC - averageTemperatureC) / validSampleCount;
}

void printDisplay(float temperatureC, bool valid) {
  const bool haveStatistics = validSampleCount > 0;

  // Columns: MIN/MAX at 0, temperature at 4, divider at 9,
  // CURR/AVG at 10, and temperature at 15. Rewrite every cell each refresh.
  lcd.setCursor(0, 0);
  lcd.print(F("MIN "));
  printTemperature(minimumTemperatureC, haveStatistics);
  lcd.write(DIVIDER_CHAR);
  lcd.print(F("CURR "));
  if (valid) {
    printTemperature(temperatureC, true);
  } else {
    lcd.print(F("ERR  "));
  }

  lcd.setCursor(0, 1);
  lcd.print(F("MAX "));
  printTemperature(maximumTemperatureC, haveStatistics);
  lcd.write(DIVIDER_CHAR);
  lcd.print(F("AVG  "));
  printTemperature(averageTemperatureC, haveStatistics);

  lcd.setCursor(0, 2);
  lcd.print(F("<2 OR >8    "));
  lcd.setCursor(TIMER_COLUMN, 2);
  printDuration(outsideRangeMs);

  lcd.setCursor(0, 3);
  lcd.print(F("TOTAL       "));
  lcd.setCursor(TIMER_COLUMN, 3);
  printDuration(totalMs);
}

void initializeTemperatureSensor() {
  sensors.begin();
  sensors.setResolution(12);
  sensors.setWaitForConversion(true);
  Serial.print(F("Temperature sensors found on GP22: "));
  Serial.println(sensors.getDeviceCount());
}

void updateTemperature() {
  // begin() caches the device count. Rescan after an error so a sensor that
  // was absent at startup can be found again without restarting the Pico.
  if (haveSample && !previousSampleValid) {
    initializeTemperatureSensor();
  }
  sensors.requestTemperatures();
  const float temperatureC = sensors.getTempCByIndex(0);
  const bool valid = temperatureC != DEVICE_DISCONNECTED_C &&
                     isfinite(temperatureC) &&
                     temperatureC >= -55.0f && temperatureC <= 125.0f;
  const unsigned long sampleMs = millis();

  if (haveSample) {
    // Unsigned subtraction also handles the millis() rollover.
    const unsigned long elapsedMs = sampleMs - lastSampleMs;
    totalMs += elapsedMs;
    // Discard intervals touching an invalid reading instead of guessing.
    if (previousSampleValid && valid) {
      if (previousTemperatureC < LOWER_LIMIT_C ||
          previousTemperatureC > UPPER_LIMIT_C) {
        outsideRangeMs += elapsedMs;
      }
    }
  }

  lastSampleMs = sampleMs;
  previousTemperatureC = temperatureC;
  previousSampleValid = valid;
  haveSample = true;
  if (valid) {
    recordTemperature(temperatureC);
  }
  printDisplay(temperatureC, valid);

  if (valid) {
    Serial.print(F("Temperature (C): "));
    Serial.println(temperatureC, 1);
  } else {
    Serial.print(F("Temperature read failed (C): "));
    Serial.println(temperatureC);
    Serial.print(F("OneWire presence on GP22: "));
    Serial.println(oneWire.reset() ? F("YES") : F("NO"));
    Serial.println(F("Check sensor power, GP22 data, ground, and 4.7k pull-up."));
    Serial.println(F("Rescanning at the next 1-second update."));
  }
}

void setup() {
  Serial.begin(9600);
  Wire.setSDA(LCD_SDA_PIN);
  Wire.setSCL(LCD_SCL_PIN);
  lcd.init();
  lcd.backlight();
  lcd.createChar(DIVIDER_CHAR, dividerChar);
  lcd.clear();
  initializeTemperatureSensor();
  pinMode(LED, OUTPUT);

  // Show the first reading immediately, then start one conversion every second.
  lastUpdateStartedMs = millis();
  updateTemperature();
}
int toggle = 1;
void loop() {
  const unsigned long now = millis();
  if (now - lastUpdateStartedMs >= UPDATE_INTERVAL_MS) {
    lastUpdateStartedMs = now;
    updateTemperature();
    digitalWrite(LED, toggle);
    toggle = !toggle;
  }
}
