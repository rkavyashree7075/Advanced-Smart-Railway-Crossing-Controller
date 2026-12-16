#include <Arduino.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>

// =================================================
// ADVANCED SMART RAILWAY CROSSING CONTROLLER
// Board: ESP32 DevKit V1
// Simulation: Wokwi
// =================================================

// ---------------- GPIO ASSIGNMENTS ----------------

#define WEST_SERVO 18
#define EAST_SERVO 19

#define WARNING_LED 25
#define ROAD_LED 26
#define HEARTBEAT_LED 23
#define BUZZER 27

#define TRIG_PIN 5
#define ECHO_PIN 34

#define EAST_ENTRY 13
#define WEST_EXIT 14
#define WEST_ENTRY 16
#define EAST_EXIT 17

#define EMERGENCY_BUTTON 32
#define RESET_BUTTON 33

// ---------------- CONFIGURATION ----------------

const int OPEN_ANGLE = 0;
const int CLOSED_ANGLE = 90;

const float OBSTACLE_DISTANCE = 15.0;
const float CLEAR_DISTANCE = 20.0;

const unsigned long WARNING_DURATION = 5000;
const unsigned long CLEARANCE_DURATION = 3000;
const unsigned long SERVO_INTERVAL = 15;
const unsigned long BLINK_INTERVAL = 400;
const unsigned long DEBOUNCE_INTERVAL = 35;

// ---------------- HARDWARE ----------------

Servo westGate;
Servo eastGate;

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------- SYSTEM STATES ----------------

enum State {
  ROAD_OPEN,
  WARNING,
  GATE_CLOSING,
  TRAIN_PASSING,
  CLEARANCE_CHECK,
  GATE_OPENING,
  SYSTEM_FAULT
};

State currentState = ROAD_OPEN;

// ---------------- TRAIN COUNTERS ----------------

// East to West
int eastToWest = 0;

// West to East
int westToEast = 0;

int totalTrains() {
  return eastToWest + westToEast;
}

// ---------------- BUTTON HANDLING ----------------

struct Button {
  int pin;
  bool stableState;
  bool lastReading;
  unsigned long lastChange;

  Button(int p) {
    pin = p;
    stableState = HIGH;
    lastReading = HIGH;
    lastChange = 0;
  }

  bool pressed() {
    bool reading = digitalRead(pin);

    if (reading != lastReading) {
      lastChange = millis();
      lastReading = reading;
    }

    if (millis() - lastChange >= DEBOUNCE_INTERVAL) {
      if (reading != stableState) {
        stableState = reading;

        if (stableState == LOW) {
          return true;
        }
      }
    }

    return false;
  }
};

Button eastEntry(EAST_ENTRY);
Button westExit(WEST_EXIT);
Button westEntry(WEST_ENTRY);
Button eastExit(EAST_EXIT);

Button emergency(EMERGENCY_BUTTON);
Button resetButton(RESET_BUTTON);

// ---------------- TIMERS ----------------

unsigned long stateTimer = 0;
unsigned long servoTimer = 0;
unsigned long blinkTimer = 0;
unsigned long heartbeatTimer = 0;
unsigned long sensorTimer = 0;
unsigned long lcdTimer = 0;

bool blinkState = false;
bool heartbeatState = false;

// ---------------- GATE POSITIONS ----------------

int westPosition = OPEN_ANGLE;
int eastPosition = OPEN_ANGLE;

// ---------------- SENSOR VARIABLES ----------------

float distance = 400.0;
bool obstacleDetected = false;

// ---------------- FAULT ----------------

String faultMessage = "";

// =================================================
// LCD FUNCTIONS
// =================================================

void printLCD(int row, String message) {
  lcd.setCursor(0, row);

  if (message.length() > 16) {
    message = message.substring(0, 16);
  }

  while (message.length() < 16) {
    message += " ";
  }

  lcd.print(message);
}

// =================================================
// ULTRASONIC SENSOR
// =================================================

void readUltrasonic() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration =
    pulseIn(ECHO_PIN, HIGH, 25000UL);

  // No echo within the measurement range:
  // treated as no detected obstacle.
  if (duration == 0) {
    distance = 400.0;
    obstacleDetected = false;
    return;
  }

  distance = duration * 0.0343 / 2.0;

  // Hysteresis prevents rapid sensor switching.
  if (distance <= OBSTACLE_DISTANCE) {
    obstacleDetected = true;
  }
  else if (distance >= CLEAR_DISTANCE) {
    obstacleDetected = false;
  }
}

bool crossingIsClear() {
  return !obstacleDetected;
}

// =================================================
// WARNING SYSTEM
// =================================================

void startWarning() {
  blinkTimer = millis();
  blinkState = false;
}

void updateWarning() {
  if (millis() - blinkTimer >= BLINK_INTERVAL) {
    blinkTimer = millis();

    blinkState = !blinkState;

    digitalWrite(WARNING_LED, blinkState);

    if (blinkState) {
      tone(BUZZER, 1800);
    } else {
      noTone(BUZZER);
    }
  }
}

void stopWarning() {
  digitalWrite(WARNING_LED, LOW);
  noTone(BUZZER);
  blinkState = false;
}

// =================================================
// SERVO CONTROL
// =================================================

void moveGates(int target) {
  if (millis() - servoTimer < SERVO_INTERVAL) {
    return;
  }

  servoTimer = millis();

  if (westPosition < target) {
    westPosition++;
  } else if (westPosition > target) {
    westPosition--;
  }

  if (eastPosition < target) {
    eastPosition++;
  } else if (eastPosition > target) {
    eastPosition--;
  }

  westGate.write(westPosition);
  eastGate.write(eastPosition);
}

bool gatesAt(int target) {
  return westPosition == target &&
         eastPosition == target;
}

// =================================================
// FAULT MANAGEMENT
// =================================================

void triggerFault(String reason) {
  if (currentState == SYSTEM_FAULT) {
    return;
  }

  faultMessage = reason;
  currentState = SYSTEM_FAULT;

  startWarning();

  Serial.println("FAULT: " + reason);
}

// =================================================
// TRAIN DETECTION AND COUNTING
// =================================================

void processTrainInputs() {

  // Eastbound? No: train travelling EAST to WEST.
  if (eastEntry.pressed()) {
    eastToWest++;

    Serial.println("Train entered: EAST to WEST");

    if (currentState == ROAD_OPEN) {
      currentState = WARNING;
      stateTimer = millis();
      startWarning();
    }
    else if (currentState == GATE_OPENING) {
      // Stop opening and close immediately
      // if a new train is detected.
      currentState = GATE_CLOSING;
      startWarning();
    }
    else if (currentState == CLEARANCE_CHECK) {
      currentState = TRAIN_PASSING;
    }
  }

  // Train exits WEST.
  if (westExit.pressed()) {
    if (eastToWest > 0) {
      eastToWest--;
      Serial.println("Train exited: WEST");
    } else {
      triggerFault("UNMATCHED EXIT");
    }
  }

  // Train travelling WEST to EAST.
  if (westEntry.pressed()) {
    westToEast++;

    Serial.println("Train entered: WEST to EAST");

    if (currentState == ROAD_OPEN) {
      currentState = WARNING;
      stateTimer = millis();
      startWarning();
    }
    else if (currentState == GATE_OPENING) {
      currentState = GATE_CLOSING;
      startWarning();
    }
    else if (currentState == CLEARANCE_CHECK) {
      currentState = TRAIN_PASSING;
    }
  }

  // Train exits EAST.
  if (eastExit.pressed()) {
    if (westToEast > 0) {
      westToEast--;
      Serial.println("Train exited: EAST");
    } else {
      triggerFault("UNMATCHED EXIT");
    }
  }
}

// =================================================
// EMERGENCY AND RESET
// =================================================

void processEmergency() {
  if (digitalRead(EMERGENCY_BUTTON) == LOW) {
    triggerFault("EMERGENCY");
  }
}

void processReset() {
  if (currentState != SYSTEM_FAULT) {
    return;
  }

  if (resetButton.pressed()) {
    if (digitalRead(EMERGENCY_BUTTON) == HIGH &&
        totalTrains() == 0 &&
        crossingIsClear()) {

      faultMessage = "";
      stopWarning();

      currentState = GATE_CLOSING;

      Serial.println("Reset accepted");

    } else {
      Serial.println("Reset denied: check conditions");
    }
  }
}

// =================================================
// HEARTBEAT LED
// =================================================

void updateHeartbeat() {
  if (millis() - heartbeatTimer >= 500) {
    heartbeatTimer = millis();

    heartbeatState = !heartbeatState;

    digitalWrite(HEARTBEAT_LED, heartbeatState);
  }
}

// =================================================
// LCD STATUS
// =================================================

void updateLCD() {
  if (millis() - lcdTimer < 250) {
    return;
  }

  lcdTimer = millis();

  switch (currentState) {

    case ROAD_OPEN:
      printLCD(0, "ROAD OPEN");
      break;

    case WARNING:
      printLCD(0, "TRAIN WARNING");
      break;

    case GATE_CLOSING:
      printLCD(0, "GATES CLOSING");
      break;

    case TRAIN_PASSING:
      printLCD(0, "TRAIN PASSING");
      break;

    case CLEARANCE_CHECK:
      printLCD(0, "CHECK CROSSING");
      break;

    case GATE_OPENING:
      printLCD(0, "GATES OPENING");
      break;

    case SYSTEM_FAULT:
      printLCD(0, "SYSTEM FAULT");
      break;
  }

  if (currentState == SYSTEM_FAULT) {
    printLCD(1, faultMessage);
  }
  else if (obstacleDetected) {
    printLCD(1, "OBSTACLE!");
  }
  else {
    printLCD(1, "TRAINS: " + String(totalTrains()));
  }
}

// =================================================
// MAIN STATE MACHINE
// =================================================

void updateSystem() {

  switch (currentState) {

    // ---------------------------------------------
    case ROAD_OPEN:

      digitalWrite(ROAD_LED, HIGH);
      stopWarning();

      if (totalTrains() > 0) {
        currentState = WARNING;
        stateTimer = millis();
        startWarning();
      }

      break;

    // ---------------------------------------------
    case WARNING:

      digitalWrite(ROAD_LED, HIGH);

      updateWarning();

      if (millis() - stateTimer >= WARNING_DURATION) {

        digitalWrite(ROAD_LED, LOW);

        currentState = GATE_CLOSING;

        Serial.println("Warning complete");
      }

      break;

    // ---------------------------------------------
    case GATE_CLOSING:

      digitalWrite(ROAD_LED, LOW);

      updateWarning();
      moveGates(CLOSED_ANGLE);

      if (gatesAt(CLOSED_ANGLE)) {

        if (totalTrains() > 0) {
          currentState = TRAIN_PASSING;
        } else {
          currentState = CLEARANCE_CHECK;
          stateTimer = millis();
        }

        Serial.println("Both gates closed");
      }

      break;

    // ---------------------------------------------
    case TRAIN_PASSING:

      moveGates(CLOSED_ANGLE);

      if (totalTrains() == 0) {
        currentState = CLEARANCE_CHECK;
        stateTimer = millis();

        Serial.println("All trains have exited");
      }

      break;

    // ---------------------------------------------
    case CLEARANCE_CHECK:

      moveGates(CLOSED_ANGLE);

      if (totalTrains() > 0) {
        currentState = TRAIN_PASSING;
        break;
      }

      if (!crossingIsClear()) {
        // Restart clearance timer while obstacle remains.
        stateTimer = millis();
        break;
      }

      if (millis() - stateTimer >= CLEARANCE_DURATION) {

        currentState = GATE_OPENING;

        Serial.println("Crossing clear");
      }

      break;

    // ---------------------------------------------
    case GATE_OPENING:

      if (totalTrains() > 0) {
        currentState = GATE_CLOSING;
        startWarning();
        break;
      }

      if (!crossingIsClear()) {
        // Stop the opening movement.
        currentState = CLEARANCE_CHECK;
        stateTimer = millis();
        break;
      }

      moveGates(OPEN_ANGLE);

      if (gatesAt(OPEN_ANGLE)) {

        stopWarning();

        currentState = ROAD_OPEN;

        digitalWrite(ROAD_LED, HIGH);

        Serial.println("ROAD OPEN");
      }

      break;

    // ---------------------------------------------
    case SYSTEM_FAULT:

      digitalWrite(ROAD_LED, LOW);

      updateWarning();

      // Command barriers toward the closed position.
      moveGates(CLOSED_ANGLE);

      break;
  }
}

// =================================================
// SETUP
// =================================================

void setup() {

  Serial.begin(115200);

  // Outputs
  pinMode(WARNING_LED, OUTPUT);
  pinMode(ROAD_LED, OUTPUT);
  pinMode(HEARTBEAT_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Buttons
  pinMode(EAST_ENTRY, INPUT_PULLUP);
  pinMode(WEST_EXIT, INPUT_PULLUP);
  pinMode(WEST_ENTRY, INPUT_PULLUP);
  pinMode(EAST_EXIT, INPUT_PULLUP);

  pinMode(EMERGENCY_BUTTON, INPUT_PULLUP);
  pinMode(RESET_BUTTON, INPUT_PULLUP);

  // I2C LCD
  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  printLCD(0, "SMART RAILWAY");
  printLCD(1, "ESP32 STARTING");

  // Servos
  westGate.setPeriodHertz(50);
  eastGate.setPeriodHertz(50);

  westGate.attach(WEST_SERVO, 500, 2400);
  eastGate.attach(EAST_SERVO, 500, 2400);

  westGate.write(OPEN_ANGLE);
  eastGate.write(OPEN_ANGLE);

  delay(1000);

  digitalWrite(ROAD_LED, HIGH);

  currentState = ROAD_OPEN;

  stateTimer = millis();

  Serial.println("==============================");
  Serial.println("SMART RAILWAY CONTROLLER");
  Serial.println("ESP32 INITIALIZED");
  Serial.println("==============================");
}

// =================================================
// LOOP
// =================================================

void loop() {

  updateHeartbeat();

  // Emergency has highest priority.
  processEmergency();

  // Read train buttons unless faulted.
  if (currentState != SYSTEM_FAULT) {
    processTrainInputs();
  }

  // Read ultrasonic sensor every 100 ms.
  if (millis() - sensorTimer >= 100) {
    sensorTimer = millis();
    readUltrasonic();
  }

  processReset();

  updateSystem();

  updateLCD();
}
