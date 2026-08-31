/*
  ESP32-C3 + Stepper Motor (STEP/DIR driver) + 0.96" SSD1306 OLED + Potentiometer
  --------------------------------------------------------------------------
  - Potentiometer center  -> motor stopped
  - Turn pot one way      -> motor spins CW, speed increases toward the edge
  - Turn pot other way    -> motor spins CCW, speed increases toward the edge
  - OLED shows pot raw value, direction, and speed (steps/sec)

  Wiring (edit pins below to match your board):
    Stepper driver (A4988 / DRV8825 / TMC2208 in STEP/DIR mode):
      STEP -> GPIO2
      DIR  -> GPIO3
      EN   -> GPIO4   (LOW = enabled on most drivers)
      Driver VMOT/GND -> motor power supply (NOT from ESP32 5V/3V3)
      Driver logic GND -> common GND with ESP32

    OLED (SSD1306, I2C, 128x64):
      SDA -> GPIO8
      SCL -> GPIO9
      VCC -> 3V3
      GND -> GND

    Potentiometer:
      Outer pins -> 3V3 and GND
      Wiper (middle pin) -> GPIO0 (ADC1_CH0)

  Libraries required (Library Manager):
    - AccelStepper (Mike McCauley)
    - Adafruit SSD1306
    - Adafruit GFX Library
*/

#include <AccelStepper.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- Pin definitions ----------
#define STEP_PIN   2
#define DIR_PIN    3
#define EN_PIN     4

#define OLED_SDA   8
#define OLED_SCL   9

#define POT_PIN    0   // ADC pin (GPIO0 = ADC1_CH0 on ESP32-C3)

// ---------- OLED settings ----------
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
#define OLED_ADDR      0x3C   // common address; some boards use 0x3D

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ---------- Stepper settings ----------
AccelStepper stepper(AccelStepper::DRIVER, STEP_PIN, DIR_PIN);

const int   POT_DEADZONE   = 150;    // ignore small jitter around center (ADC 0-4095)
const float MAX_SPEED      = 1500.0; // max steps/sec
const float MAX_ACCEL      = 2000.0; // steps/sec^2

// ---------- Timing ----------
unsigned long lastDisplayUpdate = 0;
const unsigned long DISPLAY_INTERVAL = 150; // ms, avoid slowing the stepper loop

void setup() {
  Serial.begin(115200);

  // Motor driver
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, LOW); // enable driver (active LOW on most boards)

  stepper.setMaxSpeed(MAX_SPEED);
  stepper.setAcceleration(MAX_ACCEL);

  // ADC
  analogReadResolution(12); // 0-4095 on ESP32-C3

  // OLED
  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("SSD1306 allocation failed");
    while (true) delay(1000);
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Stepper + Pot Ready");
  display.display();
  delay(800);
}

void loop() {
  int potValue = analogRead(POT_PIN);       // 0 - 4095
  int center   = 2048;
  int offset   = potValue - center;         // -2048 .. +2047

  float targetSpeed = 0;
  const char* dirLabel = "STOP";

  if (abs(offset) > POT_DEADZONE) {
    // Map offset to speed, scaling from deadzone edge to full range
    float scale = (float)(abs(offset) - POT_DEADZONE) / (float)(2048 - POT_DEADZONE);
    scale = constrain(scale, 0.0, 1.0);
    targetSpeed = scale * MAX_SPEED;

    if (offset > 0) {
      dirLabel = "CW";
    } else {
      dirLabel = "CCW";
      targetSpeed = -targetSpeed;
    }
  }

  stepper.setSpeed(targetSpeed);
  stepper.runSpeed();   // call as often as possible for smooth stepping

  // Update OLED periodically (not every loop, to keep stepping smooth)
  unsigned long now = millis();
  if (now - lastDisplayUpdate >= DISPLAY_INTERVAL) {
    lastDisplayUpdate = now;

    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.print("Pot: ");
    display.println(potValue);

    display.setCursor(0, 16);
    display.print("Dir: ");
    display.println(dirLabel);

    display.setCursor(0, 32);
    display.print("Speed: ");
    display.print((int)abs(targetSpeed));
    display.println(" sps");

    // simple bar graph of pot position
    int barWidth = map(potValue, 0, 4095, 0, SCREEN_WIDTH);
    display.drawRect(0, 50, SCREEN_WIDTH, 10, SSD1306_WHITE);
    display.fillRect(0, 50, barWidth, 10, SSD1306_WHITE);

    display.display();
  }
}
