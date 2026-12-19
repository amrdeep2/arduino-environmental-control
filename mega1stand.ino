#include <Keypad.h>
#include <LiquidCrystal.h>
#include <Wire.h>

// -------------------- FIXED PASSWORD --------------------
const char CORRECT_PASS[5] = "1234";   // <<< change if you want

// -------------------- LCD PINS --------------------------
const int LCD_RS = 11;
const int LCD_E  = 12;
const int LCD_D4 = 5;
const int LCD_D5 = 4;
const int LCD_D6 = 3;
const int LCD_D7 = 2;

LiquidCrystal lcd(LCD_RS, LCD_E, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

// -------------------- KEYPAD ----------------------------
const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

byte rowPins[ROWS] = {22, 23, 24, 25};
byte colPins[COLS] = {26, 27, 28, 29};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// -------------------- BUZZER & BUTTON --------------------
const int BUZZER_PIN = 10;
const int BUTTON_PIN = 8;   // PB1 -> GND, INPUT_PULLUP

// -------------------- 7-SEGMENT (COMMON CATHODE) --------
#define SEG_A 30
#define SEG_B 31
#define SEG_C 32
#define SEG_D 33
#define SEG_E 50
#define SEG_F 35
#define SEG_G 36
#define SEG_DP 37

#define DIG1 38
#define DIG2 39
#define DIG3 40
#define DIG4 41

int segPins[]   = {SEG_A, SEG_B, SEG_C, SEG_D, SEG_E, SEG_F, SEG_G, SEG_DP};
int digitPins[] = {DIG1, DIG2, DIG3, DIG4};

// COMMON CATHODE: 1 = ON, 0 = OFF
byte numberPatterns[] = {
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

// -------------------- 7-SEGMENT HELPERS -----------------
void displayDigit(int digitIndex, int value) {
  // Turn OFF all digits (HIGH = OFF)
  for (int i = 0; i < 4; i++)
    digitalWrite(digitPins[i], HIGH);

  // Apply segments
  byte pattern = numberPatterns[value];
  for (int s = 0; s < 8; s++)
    digitalWrite(segPins[s], bitRead(pattern, s));

  // Enable current digit (LOW = ON)
  digitalWrite(digitPins[digitIndex], LOW);

  delay(2);
}

void showNumber(int num) {
  if (num < 0)   num = 0;
  if (num > 9999) num = 9999;

  int d[4];
  d[0] = (num / 1000) % 10;
  d[1] = (num / 100)  % 10;
  d[2] = (num / 10)   % 10;
  d[3] =  num % 10;

  for (int i = 0; i < 4; i++)
    displayDigit(i, d[i]);
}

void clearDisplay() {
  for (int i = 0; i < 4; i++)
    digitalWrite(digitPins[i], HIGH);   // digits OFF
  for (int s = 0; s < 8; s++)
    digitalWrite(segPins[s], LOW);      // segments OFF
}

int passToInt(const char* code) {
  int v = 0;
  for (int i = 0; i < 4; i++) {
    if (code[i] < '0' || code[i] > '9') return 0;
    v = v * 10 + (code[i] - '0');
  }
  return v;
}

// Flash passcode for ~5s with buzzer 1s
void flashPasscode(int passValue) {
  for (int i = 0; i < 5; i++) {  // 5 cycles → ~5 seconds
    // 1 second ON
    unsigned long startOn = millis();
    while (millis() - startOn < 1000) {
      showNumber(passValue);
    }

    // Buzzer only in first ON second
    if (i == 0) {
      digitalWrite(BUZZER_PIN, HIGH);
      delay(1000);
      digitalWrite(BUZZER_PIN, LOW);
    }

    // 1 second OFF
    unsigned long startOff = millis();
    while (millis() - startOff < 1000) {
      clearDisplay();
    }
  }

  clearDisplay();
}

// -------------------- PASSWORD HANDLING ------------------
void readPasscode(const char* prompt, char code[5]) {
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print(prompt);
  lcd.setCursor(0,1);
  lcd.print("Code: ");

  int idx = 0;
  while (idx < 4) {
    char k = keypad.getKey();
    if (k >= '0' && k <= '9') {
      code[idx] = k;
      lcd.print('*');    // hide actual value
      idx++;
    }
  }
  code[4] = '\0';
  delay(300);
}

bool checkAgainstStored(const char* input) {
  for (int i = 0; i < 4; i++) {
    if (input[i] != CORRECT_PASS[i]) return false;
  }
  return true;
}

// -------------------- TEMP ENTRY ------------------------
float readPreferredTemp() {
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Set temp (3 dig)");
  lcd.setCursor(0,1);
  lcd.print("XXX then #");

  char t[4];
  int idx = 0;

  while (idx < 3) {
    char k = keypad.getKey();
    if (k >= '0' && k <= '9') {
      t[idx] = k;
      lcd.setCursor(idx, 1);
      lcd.print(k);
      idx++;
    }
  }
  t[3] = '\0';

  // Wait for # to confirm
  while (keypad.getKey() != '#');

  int raw = (t[0]-'0')*100 + (t[1]-'0')*10 + (t[2]-'0');
  float tempC = raw / 10.0;
  float tempF = tempC * 1.8 + 32.0;

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Pref: ");
  lcd.print(tempC,1);
  lcd.write(byte(223));
  lcd.print("C");

  lcd.setCursor(0,1);
  lcd.print(" = ");
  lcd.print(tempF,1);
  lcd.write(byte(223));
  lcd.print("F");

  delay(2500);

  return tempC;
}

// -------------------- SETUP -----------------------------
void setup() {
  Wire.begin(); // MEGA-1 as I2C master

  // 7-seg
  for (int s = 0; s < 8; s++) {
    pinMode(segPins[s], OUTPUT);
    digitalWrite(segPins[s], LOW);
  }
  for (int d = 0; d < 4; d++) {
    pinMode(digitPins[d], OUTPUT);
    digitalWrite(digitPins[d], HIGH);
  }

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  lcd.begin(16, 2);
  lcd.clear();
  lcd.print("System Booting");
  delay(1000);
}

// -------------------- MAIN LOOP -------------------------
void loop() {

  // ----- 1. ENTER PASSCODE TWICE -----
  char pass1[5];
  char pass2[5];

  while (true) {
    // First entry
    readPasscode("Enter Passcode", pass1);

    // Second entry (confirm)
    readPasscode("Confirm Passcode", pass2);

    if (strcmp(pass1, pass2) != 0) {
      // mismatch
      lcd.clear();
      lcd.print("Pass mismatch!");
      delay(1500);
      continue;   // restart loop: ask again
    }

    // now they match each other; also check vs stored one
    if (!checkAgainstStored(pass1)) {
      lcd.clear();
      lcd.print("Wrong password");
      delay(1500);
      continue;   // restart
    }

    // both conditions OK
    lcd.clear();
    lcd.print("Access Granted");
    delay(1000);
    break;
  }

  // ----- 2. FLASH PASSCODE ON 7-SEG + BUZZER -----
  int passValue = passToInt(pass1);
  flashPasscode(passValue);

  // ----- 3. READ PREFERRED TEMPERATURE -----
  float prefTemp = readPreferredTemp();

  // ----- 4. WAIT FOR PB1 TO START SYSTEM -----
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Press PB1 to");
  lcd.setCursor(0,1);
  lcd.print("start system");

  while (digitalRead(BUTTON_PIN) == HIGH) {
    // wait (button active LOW)
  }

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("System is ON");

  // ----- 5. SEND PREF TEMP TO MEGA-2 VIA I2C -----
  int sendValue = (int)(prefTemp * 10);   // e.g., 23.5 -> 235

  Wire.beginTransmission(8);   // MEGA-2 at address 8
  Wire.write(highByte(sendValue));
  Wire.write(lowByte(sendValue));
  Wire.endTransmission();

  // MEGA-1 stays ON, done with its job
  while (true) {
    // idle - MEGA-2 does the rest
  }
}
