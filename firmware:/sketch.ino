
// Arduino-Based Precision Motion Controller, Non-Blocking Motion and Fault Handling
// Author: Michelle Cowling
// Platform: Arduino Uno and A4988
// Environment: Wokwi Simulation

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

// Pin Assignments

const int STEP_PIN = 3;
const int DIR_PIN = 4;
const int ENABLE_PIN = 5;
const int HOME_PIN = 2;

// Motor Parameters

const int STEPS_PER_REV = 200;
const int MIN_SPEED = 20;
const int MAX_SPEED = 400;
const int PULSE_WIDTH = 5;

const long MIN_POSITION = 0;
const long MAX_POSITION = 2000;

// Homing Parameters

const int SEEK_SPEED = 100;
const int BACKOFF_SPEED = 50;
const int SLOW_SPEED = 20;

const unsigned long DEBOUNCE_MS = 20;
const unsigned long HOMING_TIMEOUT_MS = 15000;

// Maximum allowed switch release distance
const long SWITCH_RELEASE_LIMIT = 100;

// Controller States 

enum ControllerState {
  UNHOMED,
  HOMING,
  READY,
  MOVING,
  FAULT
};

enum HomingStage {
  INITIAL_BACKOFF,
  FAST_SEEK,
  BACKOFF,
  SLOW_SEEK
};

ControllerState state = UNHOMED;
HomingStage homingStage = FAST_SEEK;

// Motion Variables 

long currentPosition = 0;
long targetPosition = 0;

bool isHomed = false;
bool clockwise = true;

int motorSpeed = 100;

unsigned long stepPeriod = 10000;
unsigned long lastStepTime = 0;

// Homing Variables 

unsigned long stageStartTime = 0;
unsigned long stableSince = 0;

bool checkingStability = false;

const char* faultReason = "NONE";

// Serial Buffer

const int BUFFER_SIZE = 48;

char commandBuffer[BUFFER_SIZE];
int bufferIndex = 0;
bool bufferOverflow = false;

// Switch Reading

bool homeSwitchPressed() {
  return digitalRead(HOME_PIN) == LOW;
}

// State Reporting

const char* stateName() {

  switch (state) {
    case UNHOMED: return "UNHOMED";
    case HOMING:  return "HOMING";
    case READY:   return "READY";
    case MOVING:  return "MOVING";
    case FAULT:   return "FAULT";
  }

  return "UNKNOWN";
}

void printPosition() {

  if (!isHomed) {
    Serial.println("Position: UNKNOWN");
    return;
  }

  Serial.print("Position: ");
  Serial.print(currentPosition);
  Serial.print(" steps | ");

  float angle =
    currentPosition * 360.0 / STEPS_PER_REV;

  Serial.print(angle);
  Serial.println(" degrees");
}

void printStatus() {

  Serial.println("Controller Status:);

  Serial.print("State: ");
  Serial.println(stateName());

  Serial.print("Homed: ");
  Serial.println(isHomed ? "YES" : "NO");

  Serial.print("Speed: ");
  Serial.print(motorSpeed);
  Serial.println(" steps/s");

  Serial.print("Home switch: ");
  Serial.println(homeSwitchPressed()
                 ? "PRESSED" : "RELEASED");

  Serial.print("Fault: ");
  Serial.println(faultReason);

  if (state == MOVING) {
    Serial.print("Target: ");
    Serial.println(targetPosition);
  }

  printPosition();
}

// Fault Handling

void enterFault(const char* reason) {

  state = FAULT;
  isHomed = false;

  faultReason = reason;

  // Stop issuing STEP pulses
  digitalWrite(STEP_PIN, LOW);

  Serial.print("FAULT: ");
  Serial.println(reason);

  Serial.println("Motion stopped. Rehome required.");
}

// Step Scheduling

void configureMotion(bool direction, int speed) {

  clockwise = direction;

  digitalWrite(DIR_PIN, clockwise ? HIGH : LOW);

  stepPeriod = 1000000UL / speed;

  // Wait one full period before the first step
  // This also provides direction setup time
  lastStepTime = micros();
}

bool stepIfDue() {

  unsigned long now = micros();

  if (now - lastStepTime < stepPeriod) {
    return false;
  }

  lastStepTime = now;

  digitalWrite(STEP_PIN, HIGH);
  delayMicroseconds(PULSE_WIDTH);
  digitalWrite(STEP_PIN, LOW);

  return true;
}

// Stop Command 

void stopMotion() {

  digitalWrite(STEP_PIN, LOW);

  if (state == HOMING) {

    isHomed = false;
    state = UNHOMED;

    Serial.println("Homing interrupted");

  } else if (state == MOVING) {

    targetPosition = currentPosition;
    state = READY;

    Serial.println("Movement interrupted");
  }

  Serial.println("STOP acknowledged");
  printPosition();
}

// Homing Stage Setup 

void beginHomingStage(HomingStage nextStage) {

  homingStage = nextStage;

  stageStartTime = millis();
  checkingStability = false;

  switch (homingStage) {

    case INITIAL_BACKOFF:

      Serial.println("Initial backoff - RELEASE switch");

      configureMotion(true, BACKOFF_SPEED);
      break;

    case FAST_SEEK:

      Serial.println("Stage 1: Fast seek - PRESS switch");

      configureMotion(false, SEEK_SPEED);
      break;

    case BACKOFF:

      Serial.println("Stage 2: Backoff - RELEASE switch");

      configureMotion(true, BACKOFF_SPEED);
      break;

    case SLOW_SEEK:

      Serial.println("Stage 3: Slow seek - PRESS switch");

      configureMotion(false, SLOW_SPEED);
      break;
  }
}

// Start Homing

void startHoming() {

  if (state == MOVING || state == HOMING) {

    Serial.println("ERROR: Controller busy");
    return;
  }

  isHomed = false;
  faultReason = "NONE";

  state = HOMING;

  Serial.println("Starting homing sequence");

  if (homeSwitchPressed()) {
    beginHomingStage(INITIAL_BACKOFF);
  } else {
    beginHomingStage(FAST_SEEK);
  }
}

// Non-Blocking Homing 

void updateHoming() {

  if (millis() - stageStartTime >= HOMING_TIMEOUT_MS) {

    enterFault("Homing timeout");
    return;
  }

  bool desiredState =
    homingStage == FAST_SEEK ||
    homingStage == SLOW_SEEK;

  if (homeSwitchPressed() == desiredState) {

    // Pause stepping while debouncing the switch
    if (!checkingStability) {

      checkingStability = true;
      stableSince = millis();
    }

    if (millis() - stableSince < DEBOUNCE_MS) {
      return;
    }

    // Confirmed switch transition
    switch (homingStage) {

      case INITIAL_BACKOFF:
        beginHomingStage(FAST_SEEK);
        break;

      case FAST_SEEK:
        beginHomingStage(BACKOFF);
        break;

      case BACKOFF:
        beginHomingStage(SLOW_SEEK);
        break;

      case SLOW_SEEK:

        currentPosition = 0;
        targetPosition = 0;

        isHomed = true;
        state = READY;

        Serial.println("HOMING COMPLETE");
        printPosition();

        break;
    }

  } else {

    checkingStability = false;

    stepIfDue();
  }
}

// Start Absolute Motion

void startMove(long target) {

  if (state == MOVING || state == HOMING) {

    Serial.println("ERROR: Controller busy");
    return;
  }

  if (!isHomed || state != READY) {

    Serial.println("ERROR: Homing required");
    return;
  }

  if (target < MIN_POSITION ||
      target > MAX_POSITION) {

    Serial.println("ERROR: Target out of range");
    return;
  }

  if (target == currentPosition) {

    Serial.println("Already at target");
    printPosition();

    return;
  }

  targetPosition = target;

  configureMotion(targetPosition > currentPosition, motorSpeed);

  state = MOVING;

  Serial.print("Moving to ");
  Serial.print(targetPosition);
  Serial.println(" steps");
}

// Start Relative Motion

void startJog(long displacement) {

  if (state == MOVING || state == HOMING) {

    Serial.println("ERROR: Controller busy");
    return;
  }

  if (!isHomed || state != READY) {

    Serial.println("ERROR: Homing required");
    return;
  }

  // Validate before addition to prevent overflow
  if (displacement < MIN_POSITION - currentPosition ||
      displacement > MAX_POSITION - currentPosition) {

    Serial.println("ERROR: Position out of range");
    return;
  }

  startMove(currentPosition + displacement);
}

// Non-Blocking Motion 

void updateMotion() {

  // Do not continue toward an activated home switch
  if (!clockwise && homeSwitchPressed()) {

    enterFault("Unexpected home switch");
    return;
  }

  // Detect a switch that has not released
  // after moving sufficiently far from home
  if (clockwise &&
      currentPosition >= SWITCH_RELEASE_LIMIT &&
      homeSwitchPressed()) {

    enterFault("Home switch failed to release");
    return;
  }

  if (stepIfDue()) {

    currentPosition += clockwise ? 1 : -1;

    if (clockwise &&
        currentPosition >= SWITCH_RELEASE_LIMIT &&
        homeSwitchPressed()) {

      enterFault("Home switch failed to release");
      return;
    }

    if (currentPosition == targetPosition) {

      state = READY;

      Serial.println("Movement complete");
      printPosition();
    }
  }
}

// Numeric Validation

bool parseNumber(const char* text, long &value) {

  if (text == NULL || *text == '\0') {
    return false;
  }

  char* endPointer;

  errno = 0;

  value = strtol(text, &endPointer, 10);

  if (errno == ERANGE || endPointer == text) {
    return false;
  }

  return *endPointer == '\0';
}

// ---------------- Help Menu ----------------

void printHelp() {

  Serial.println("Available commands:");
  Serial.println("HOME       - Establish reference");
  Serial.println("MOVE n     - Absolute position");
  Serial.println("JOG n      - Relative movement");
  Serial.println("SPEED n    - Set steps per second");
  Serial.println("STATUS     - Report controller state");
  Serial.println("STOP       - Interrupt movement");
  Serial.println("HELP       - Display commands");
}

// Command Processing

void processCommand(char* input) {

  char* command = strtok(input, " \t");
  char* argument = strtok(NULL, " \t");
  char* extra = strtok(NULL, " \t");

  if (command == NULL) {
    return;
  }

  if (extra != NULL) {

    Serial.println("ERROR: Too many arguments");
    return;
  }

  for (int i = 0; command[i] != '\0'; i++) {

    command[i] = toupper((unsigned char)command[i]);
  }

  if (strcmp(command, "HOME") == 0 ||
      strcmp(command, "STOP") == 0 ||
      strcmp(command, "STATUS") == 0 ||
      strcmp(command, "HELP") == 0) {

    if (argument != NULL) {

      Serial.println("ERROR: Unexpected argument");
      return;
    }

    if (strcmp(command, "HOME") == 0) {
      startHoming();
    }

    else if (strcmp(command, "STOP") == 0) {
      stopMotion();
    }

    else if (strcmp(command, "STATUS") == 0) {
      printStatus();
    }

    else {
      printHelp();
    }

    return;
  }

  if (strcmp(command, "MOVE") == 0 ||
      strcmp(command, "JOG") == 0 ||
      strcmp(command, "SPEED") == 0) {

    long value;

    if (!parseNumber(argument, value)) {

      Serial.println("ERROR: Invalid numeric argument");
      return;
    }

    if (strcmp(command, "MOVE") == 0) {

      startMove(value);
    }

    else if (strcmp(command, "JOG") == 0) {

      startJog(value);
    }

    else {

      if (state == MOVING || state == HOMING) {

        Serial.println("ERROR: Controller busy");
        return;
      }

      if (value < MIN_SPEED || value > MAX_SPEED) {

        Serial.println("ERROR: Speed out of range");
        return;
      }

      motorSpeed = (int)value;

      Serial.print("Speed set to ");
      Serial.print(motorSpeed);
      Serial.println(" steps/s");
    }

    return;
  }

  Serial.println("ERROR: Unknown command");
}

// Non-Blocking Serial Input

void updateSerial() {

  // Limit serial processing per loop iteration so incoming data cannot monopolize the loop
  for (int i = 0; i < 16 && Serial.available() > 0; i++) {

    char received = Serial.read();

    if (received == '\n' || received == '\r') {

      if (bufferOverflow) {

        Serial.println("ERROR: Command too long");
      }

      else if (bufferIndex > 0) {

        commandBuffer[bufferIndex] = '\0';

        processCommand(commandBuffer);
      }

      bufferIndex = 0;
      bufferOverflow = false;
    }

    else if (!bufferOverflow) {

      if (received == '\0') {

        bufferOverflow = true;
      }

      else if (bufferIndex < BUFFER_SIZE - 1) {

        commandBuffer[bufferIndex++] = received;
      }

      else {

        bufferOverflow = true;
      }
    }
  }
}

// Initialization

void setup() {

  digitalWrite(ENABLE_PIN, HIGH);

  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(ENABLE_PIN, OUTPUT);
  pinMode(HOME_PIN, INPUT_PULLUP);

  Serial.begin(115200);

  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, LOW);
  digitalWrite(ENABLE_PIN, LOW);

  Serial.println("Precision Motion Controller");

  printHelp();
  printStatus();
}

// Main Control Loop 

void loop() {

  updateSerial();

  if (state == HOMING) {

    updateHoming();
  }

  else if (state == MOVING) {

    updateMotion();
  }
}
