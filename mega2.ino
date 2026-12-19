// =========================
//     MEGA 2 FINAL CODE
// =========================

#include <Wire.h>
#include <LiquidCrystal.h>
#include <DHT11.h>

// ---------------- LCD PINS ----------------
LiquidCrystal lcd(22, 23, 45, 44, 42, 43);

// ---------------- DHT11 -------------------
#define DHTPIN 6
DHT11 dht11(DHTPIN);
int temperature = 0;
int humidity = 0;

// ---------------- PIR ----------------------
#define PIR_PIN 2

// ---------------- LDR ----------------------
#define LDR_PIN A0

// ---------------- MOTOR (L293D) ------------
#define ENABLE 5
#define DIRA   3
#define DIRB   4

// ---------------- ULTRASONIC ---------------
#define TRIG 53
#define ECHO 51

// ---------------- BUZZER -------------------
#define PASSIVE_BUZZER 8

// ---------------- LEDs ---------------------
#define RED1   9
#define RED2   10
#define YEL1   11
#define YEL2   12

// ---------------- 7-SEGMENT ----------------
#define SEG_A 34
#define SEG_B 35
#define SEG_C 36
#define SEG_D 37
#define SEG_E 38
#define SEG_F 39
#define SEG_G 25
#define SEG_DP 27

#define DIG1 30
#define DIG2 31
#define DIG3 32
#define DIG4 33

int segPins[]  = {SEG_A, SEG_B, SEG_C, SEG_D, SEG_E, SEG_F, SEG_G, SEG_DP};
int digitPins[] = {DIG1, DIG2, DIG3, DIG4};

// CC digit patterns
byte numPattern[] = {
  0b00111111, // 0
  0b00000110, // 1
  0b01011011, // 2
  0b01001111, // 3
  0b01100110, // 4
  0b01101101, // 5
  0b01111101, // 6
  0b00000111, // 7
  0b01111111, // 8
  0b01101111  // 9
};

float preferredTemp = 22.0;
float effectiveTemp = 22.0;
bool nightMode = false;

unsigned long motorSeconds = 0;
unsigned long lastMotorTime = 0;
bool motorRunning = false;

// ===================================
//      I2C RECEIVE FUNCTION
// ===================================
void receiveEvent(int count) {
  if (count >= 2) {
    byte hi = Wire.read();
    byte lo = Wire.read();
    int raw = (hi << 8) | lo;
    preferredTemp = raw / 10.0;
  }
  while (Wire.available()) Wire.read();
}

// ===================================
//   7-SEGMENT REFRESH (NO FLICKER)
// ===================================
void clearAllDigits() {
  digitalWrite(DIG1, HIGH);
  digitalWrite(DIG2, HIGH);
  digitalWrite(DIG3, HIGH);
  digitalWrite(DIG4, HIGH);
}

void setSegments(int value) {
  byte pat = numPattern[value];
  for (int s = 0; s < 8; s++)
    digitalWrite(segPins[s], bitRead(pat, s));
}

void showMotorTime(unsigned long sec) {
  if (sec > 9999) sec = 9999;

  int d[4];
  d[0] = (sec / 1000) % 10;
  d[1] = (sec / 100) % 10;
  d[2] = (sec / 10) % 10;
  d[3] = sec % 10;

  // SLOW refresh = stable output
  for (int r = 0; r < 60; r++) {

    clearAllDigits();
    digitalWrite(DIG1, LOW);
    setSegments(d[0]);
    delayMicroseconds(900);

    clearAllDigits();
    digitalWrite(DIG2, LOW);
    setSegments(d[1]);
    delayMicroseconds(900);

    clearAllDigits();
    digitalWrite(DIG3, LOW);
    setSegments(d[2]);
    delayMicroseconds(900);

    clearAllDigits();
    digitalWrite(DIG4, LOW);
    setSegments(d[3]);
    delayMicroseconds(900);
  }
}

// ===================================
//        ULTRASONIC
// ===================================
long getDistance() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(5);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  long duration = pulseIn(ECHO, HIGH, 30000);
  return duration * 0.034 / 2;
}

// ===================================
//            SETUP
// ===================================
void setup() {

  Serial.begin(9600);

  Wire.begin(8);
  Wire.onReceive(receiveEvent);

  lcd.begin(16, 2);
  lcd.clear();
  lcd.print("MEGA-2 READY");
  delay(800);

  pinMode(PIR_PIN, INPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  pinMode(ENABLE, OUTPUT);
  pinMode(DIRA, OUTPUT);
  pinMode(DIRB, OUTPUT);

  pinMode(PASSIVE_BUZZER, OUTPUT);

  pinMode(RED1, OUTPUT);
  pinMode(RED2, OUTPUT);
  pinMode(YEL1, OUTPUT);
  pinMode(YEL2, OUTPUT);

  for (int s = 0; s < 8; s++) pinMode(segPins[s], OUTPUT);
  for (int d = 0; d < 4; d++) pinMode(digitPins[d], OUTPUT);
}

// ===================================
//            LOOP
// ===================================
void loop() {

  int pir = digitalRead(PIR_PIN);
  long dist = getDistance();
  dht11.readTemperatureHumidity(temperature, humidity);
  int ldr = analogRead(LDR_PIN);

  // ----- NIGHT MODE -----
  nightMode = (ldr < 120);
  effectiveTemp = nightMode ? 22.0 : preferredTemp;

  digitalWrite(RED1, nightMode);
  digitalWrite(RED2, nightMode);

  // ----- PIR -----
  digitalWrite(YEL1, pir);
  digitalWrite(YEL2, pir);

  // ----- MOTOR CONTROL -----
  if (temperature > effectiveTemp) {
    digitalWrite(DIRA, HIGH);
    digitalWrite(DIRB, LOW);
    analogWrite(ENABLE, 200);
    motorRunning = true;
  } else {
    analogWrite(ENABLE, 0);
    motorRunning = false;
  }

  // ----- ULTRASONIC SAFETY -----
  if (dist < 16) {
    analogWrite(ENABLE, 0);
    motorRunning = false;

    tone(PASSIVE_BUZZER, 500);
    delay(150);
    noTone(PASSIVE_BUZZER);
  }

  // ----- COUNT MOTOR TIME -----
  if (motorRunning && millis() - lastMotorTime >= 1000) {
    motorSeconds++;
    lastMotorTime = millis();
  }

  // ----- LCD -----
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("T:");
  lcd.print(temperature);
  lcd.print(" H:");
  lcd.print(humidity);

  lcd.setCursor(0,1);
  lcd.print("Tar:");
  lcd.print(effectiveTemp);
  lcd.print("C");

  // ----- SERIAL JSON (NODE-RED) -----
  Serial.print("{\"temp\":");
  Serial.print(temperature);
  Serial.print(",\"hum\":");
  Serial.print(humidity);
  Serial.print(",\"motor\":");
  Serial.print(motorRunning ? 1 : 0);
  Serial.print(",\"night\":");
  Serial.print(nightMode ? 1 : 0);
  Serial.println("}");

  // ----- 7-SEG DISPLAY -----
  showMotorTime(motorSeconds);
}
