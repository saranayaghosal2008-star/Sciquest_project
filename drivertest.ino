
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "HX711.h"

// ---------------- OLED ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ---------------- HX711 ----------------
#define HX711_DOUT 32
#define HX711_SCK  33

HX711 scale;
float calibrationFactor = 421.84;
float weight = 0;
bool scaleReady = false;

// ---------------- MOTOR DRIVER ----------------
#define IN1 27
#define IN2 14
#define IN3 26
#define IN4 18

// ---------------- BUZZER ----------------
#define BUZZER 25

// ---------------- SETTINGS ----------------
const float WEIGHT_LIMIT = 300.0;
const unsigned long MOTOR_TIMEOUT = 450;

bool eyeAlert = false;
bool overload = false;

char movement = 'S';
unsigned long lastMotionCommand = 0;
unsigned long lastWeightRead = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastBeep = 0;

bool buzzerState = false;

// ---------------- MOTOR FUNCTIONS ----------------
void stopMotors() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  movement = 'S';
}

void forward() {
  if (eyeAlert || overload) {
    stopMotors();
    return;
  }

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);

  movement = 'F';
  lastMotionCommand = millis();
}

void backward() {
  if (eyeAlert || overload) {
    stopMotors();
    return;
  }

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);

  movement = 'B';
  lastMotionCommand = millis();
}

// ---------------- SERIAL COMMANDS ----------------
void processCommand(char command) {

  switch (command) {

    case 'F':
      forward();
      break;

    case 'B':
      backward();
      break;

    case 'S':
      stopMotors();
      break;

    case 'A':
      eyeAlert = true;
      stopMotors();
      break;

    case 'C':
      eyeAlert = false;
      stopMotors();
      break;
  }
}

// ---------------- OLED ----------------
void updateDisplay() {

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("TRUCK CONTROL");

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  display.setCursor(0, 15);
  display.print("Weight: ");

  if (scaleReady) {
    display.print(weight, 1);
    display.println(" g");
  } else {
    display.println("HX711 ERROR");
  }

  display.setCursor(0, 28);
  display.print("USB: ");
  display.println("SERIAL");

  display.setCursor(0, 39);

  if (eyeAlert) {
    display.println("DRIVER ALERT!");
  }
  else if (overload) {
    display.println("OVERLOAD!");
  }
  else if (movement == 'F') {
    display.println("Moving: FORWARD");
  }
  else if (movement == 'B') {
    display.println("Moving: BACKWARD");
  }
  else {
    display.println("Motor: STOPPED");
  }

  display.setCursor(0, 54);
  display.println("USB CONTROL ACTIVE");

  display.display();
}

// ---------------- SETUP ----------------
void setup() {

  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  pinMode(BUZZER, OUTPUT);

  stopMotors();
  noTone(BUZZER);

  Wire.begin(21, 22);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    // Continue without OLED if initialization fails.
  } else {
    display.clearDisplay();
    display.display();
  }

  scale.begin(HX711_DOUT, HX711_SCK);
  scale.set_scale(calibrationFactor);

  // Make sure the load cell is empty at startup.
  if (scale.is_ready()) {
    scale.tare(20);
    scaleReady = true;
  }

  lastMotionCommand = millis();

  Serial.println("TRUCK USB SERIAL READY");
}

// ---------------- MAIN LOOP ----------------
void loop() {

  // Read USB serial commands.
  while (Serial.available() > 0) {
    char command = Serial.read();

    if (command == 'F' || command == 'B' ||
        command == 'S' || command == 'A' ||
        command == 'C') {
      processCommand(command);
    }
  }

  // Stop if movement heartbeat disappears.
  if (movement != 'S' &&
      millis() - lastMotionCommand > MOTOR_TIMEOUT) {
    stopMotors();
  }

  // Read weight periodically.
  if (scaleReady && millis() - lastWeightRead >= 250) {
    lastWeightRead = millis();

    if (scale.is_ready()) {
      weight = scale.get_units(3);
    }
  }

  overload = scaleReady && weight > WEIGHT_LIMIT;

  // Safety stop on overload.
  if (overload || eyeAlert) {
    stopMotors();
  }

  // Buzzer alert.
  if (overload || eyeAlert) {

    if (millis() - lastBeep >= 500) {
      lastBeep = millis();

      buzzerState = !buzzerState;

      if (buzzerState) {
        tone(BUZZER, 2000);
      } else {
        noTone(BUZZER);
      }
    }

  } else {
    noTone(BUZZER);
    buzzerState = false;
  }

  // Update OLED.
  if (millis() - lastDisplayUpdate >= 200) {
    lastDisplayUpdate = millis();
    updateDisplay();
  }
}
