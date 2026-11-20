#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Static UX-test version of temp-display-pipeline.
// Board: Raspberry Pi Pico, Earle Philhower Arduino-Pico core
// (rp2040:rp2040:rpipico). Library: LiquidCrystal_I2C with lcd.init().
// LCD wiring: SDA = GP4, SCL = GP5, with a common ground.
// No temperature sensor or SD card is required.

// ---- Customize the test scenario here, then upload again. ----
constexpr double MINIMUM_C = 3.2;
constexpr double CURRENT_C = 15.6;
constexpr double MAXIMUM_C = 21.6;
constexpr double AVERAGE_C = 6.7;

// Use exactly eight characters in HH:MM:SS format; these never advance.
constexpr char OUTSIDE_RANGE_TIME[] = "00:25:36";
constexpr char TOTAL_TIME[] = "11:22:31";

// Labels may be shortened; remaining cells are padded with spaces.
constexpr char MINIMUM_LABEL[] = "MIN";       // Up to 4 characters
constexpr char CURRENT_LABEL[] = "CURR";      // Up to 5 characters
constexpr char MAXIMUM_LABEL[] = "MAX";       // Up to 4 characters
constexpr char AVERAGE_LABEL[] = "AVG";       // Up to 5 characters
constexpr char OUTSIDE_RANGE_LABEL[] = "<2 OR >8"; // Up to 12 characters
constexpr char TOTAL_LABEL[] = "TOTAL";       // Up to 12 characters

constexpr uint8_t LCD_ADDRESS = 0x27;
constexpr uint8_t LCD_SDA_PIN = 4;
constexpr uint8_t LCD_SCL_PIN = 5;
// ---- End of test configuration. ----

constexpr uint8_t DISPLAY_LENGTH = 20;
constexpr uint8_t DISPLAY_HEIGHT = 4;
constexpr uint8_t DIVIDER_CHAR = 0;

static_assert(sizeof(OUTSIDE_RANGE_TIME) == 9, "Use HH:MM:SS for outside-range time");
static_assert(sizeof(TOTAL_TIME) == 9, "Use HH:MM:SS for total time");

LiquidCrystal_I2C lcd(LCD_ADDRESS, DISPLAY_LENGTH, DISPLAY_HEIGHT);
uint8_t dividerChar[8] = {
  0b11111, 0b11111, 0b11111, 0b11111,
  0b11111, 0b11111, 0b11111, 0b11111
};

// Clip long labels and pad short labels so the original columns stay aligned.
void printField(const char *text, uint8_t width) {
  uint8_t index = 0;
  while (index < width && text[index] != '\0') {
    lcd.print(text[index++]);
  }
  while (index++ < width) {
    lcd.print(' ');
  }
}

// Match the live display: four characters, one decimal place, degree symbol.
// Values that cannot fit display #### without overwriting adjacent fields.
void printTemperature(double temperatureC) {
  char text[16];
  if (snprintf(text, sizeof(text), "%4.1f", temperatureC) == 4) {
    lcd.print(text);
  } else {
    lcd.print(F("####"));
  }
  lcd.write(static_cast<uint8_t>(0xDF));
}

void setup() {
  Wire.setSDA(LCD_SDA_PIN);
  Wire.setSCL(LCD_SCL_PIN);
  lcd.init();
  lcd.backlight();
  lcd.createChar(DIVIDER_CHAR, dividerChar);
  lcd.clear();

  lcd.setCursor(0, 0);
  printField(MINIMUM_LABEL, 4);
  printTemperature(MINIMUM_C);
  lcd.write(DIVIDER_CHAR);
  printField(CURRENT_LABEL, 5);
  printTemperature(CURRENT_C);

  lcd.setCursor(0, 1);
  printField(MAXIMUM_LABEL, 4);
  printTemperature(MAXIMUM_C);
  lcd.write(DIVIDER_CHAR);
  printField(AVERAGE_LABEL, 5);
  printTemperature(AVERAGE_C);

  lcd.setCursor(0, 2);
  printField(OUTSIDE_RANGE_LABEL, 12);
  printField(OUTSIDE_RANGE_TIME, 8);

  lcd.setCursor(0, 3);
  printField(TOTAL_LABEL, 12);
  printField(TOTAL_TIME, 8);
}

void loop() {
  // Render once at startup; all values remain fixed for the UX test.
}
