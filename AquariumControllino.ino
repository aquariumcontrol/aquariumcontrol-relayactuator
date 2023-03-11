#include <Controllino.h>

// code inspired by 
// https://rimstar.org/science_electronics_projects/raspberry_pi_to_arduino_serial_usb_communication.htm

/*
 * serial_usb_simple_arduino - For communicating over USB serial. Send it a '1' (character one) 
 * and it will make the builtin LED start blinking every one second. Send it a '0' 
 * (character zero) and it will make it stop blinking.
 * 
 * Each time it receives one of the commands, it sends back an 'A' for acknowledge.
 * But send it a commmand it doesn't recognize and it sends back an 'E' for error.
 */

const int trigPinUltrSncTrvlTMsrmnt = 9;
const int echoPinUltrSncTrvlTMsrmnt = 10;
const int timeOutPulseIn = 500000;

const char answerAcknowledge = 'A';
const char answerDefault = 'E';
const char answerConfirmed = 'X';

// Controllino is device-agnostic.
// However, after reset a default configuration is necessary
const bool defStateR0 = HIGH; // Ventilation
const bool defStateR1 = LOW;
const bool defStateR2 = LOW;
const bool defStateR3 = LOW;
const bool defStateR4 = LOW;
const bool defStateR5 = LOW;
const bool defStateR6 = LOW;
const bool defStateR7 = LOW;
const bool defStateR8 = LOW;
const bool defStateR9 = LOW;
const bool defStateR10 = HIGH;  // Skimmer
const bool defStateR11 = HIGH;  // Main Pump 1
const bool defStateR12 = HIGH;  // Main Pump 2
const bool defStateR13 = HIGH;  // Aux. Pump 1
const bool defStateR14 = HIGH;  // Aux. Pump 2
const bool defStateR15 = LOW;   // Heating

void initBlinkSequence(int loops, int milliSeconds) {
  int targetTimeLEDOff;
  int targetTimeLEDOn;
  int cntLoops = 0;

  digitalWrite(LED_BUILTIN, HIGH);
  while (cntLoops < loops) {
    targetTimeLEDOff = millis() + milliSeconds;
    while (millis() <= targetTimeLEDOff) {}
    digitalWrite(LED_BUILTIN, LOW);
    targetTimeLEDOn = millis() + milliSeconds;
    while (millis() <= targetTimeLEDOn) {}
    digitalWrite(LED_BUILTIN, HIGH);
    cntLoops++;
  }
  digitalWrite(LED_BUILTIN, LOW);
}

void setup() {
  pinMode(trigPinUltrSncTrvlTMsrmnt, OUTPUT);
  pinMode(echoPinUltrSncTrvlTMsrmnt, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(9600);
  while (!Serial) {
    ; // wait for serial port to connect. Needed for native USB
  }
  initBlinkSequence(3, 200);
}

long UltrSncTrvlTMsrmnt() {
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW); // clear the trigger pin
  delayMicroseconds(2);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, HIGH); // set the trigger pin to high for 10 micro seconds
  delayMicroseconds(10);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW);
  return pulseIn(echoPinUltrSncTrvlTMsrmnt, HIGH, timeOutPulseIn);
}

void initSequence() {
  // set default state of relays. delay 100 milli seconds between to avoid peak currents
  pinMode(CONTROLLINO_R0, OUTPUT);
  pinMode(CONTROLLINO_R1, OUTPUT);
  pinMode(CONTROLLINO_R2, OUTPUT);
  pinMode(CONTROLLINO_R3, OUTPUT);
  pinMode(CONTROLLINO_R4, OUTPUT);
  pinMode(CONTROLLINO_R5, OUTPUT);
  pinMode(CONTROLLINO_R6, OUTPUT);
  pinMode(CONTROLLINO_R7, OUTPUT);
  pinMode(CONTROLLINO_R8, OUTPUT);
  pinMode(CONTROLLINO_R9, OUTPUT);
  pinMode(CONTROLLINO_R10, OUTPUT);
  pinMode(CONTROLLINO_R11, OUTPUT);
  pinMode(CONTROLLINO_R12, OUTPUT);
  pinMode(CONTROLLINO_R13, OUTPUT);
  pinMode(CONTROLLINO_R14, OUTPUT);
  pinMode(CONTROLLINO_R15, OUTPUT);
  digitalWrite(CONTROLLINO_R0, defStateR0);
  delay(100);
  digitalWrite(CONTROLLINO_R1, defStateR1);
  delay(100);
  digitalWrite(CONTROLLINO_R2, defStateR2);
  delay(100);
  digitalWrite(CONTROLLINO_R3, defStateR3);
  delay(100);
  digitalWrite(CONTROLLINO_R4, defStateR4);
  delay(100);
  digitalWrite(CONTROLLINO_R5, defStateR5);
  delay(100);
  digitalWrite(CONTROLLINO_R6, defStateR6);
  delay(100);
  digitalWrite(CONTROLLINO_R7, defStateR7);
  delay(100);
  digitalWrite(CONTROLLINO_R8, defStateR8);
  delay(100);
  digitalWrite(CONTROLLINO_R9, defStateR9);
  delay(100);
  digitalWrite(CONTROLLINO_R10, defStateR10);
  delay(100);
  digitalWrite(CONTROLLINO_R11, defStateR11);
  delay(100);
  digitalWrite(CONTROLLINO_R12, defStateR12);
  delay(100);
  digitalWrite(CONTROLLINO_R13, defStateR13);
  delay(100);
  digitalWrite(CONTROLLINO_R14, defStateR14);
  delay(100);
  digitalWrite(CONTROLLINO_R15, defStateR15);
 }

void loop() {
  char c;                       // character read from serial device
  int byteAvailable = 0;
  bool swWatchDog = false;      // switch for communication monitoring
  long resMsrmnt;
  char buf[4];
  int idxBuf;                   // rotating buffer index
  
  initSequence();

  while (true)
  {
    byteAvailable = Serial.available();
    while (byteAvailable > 0)
    {
      // data is available for reading
      c = Serial.read();
      byteAvailable--;
      digitalWrite(LED_BUILTIN, LOW);
      switch (c) {
        case '0':
          // stop Watchdog functionality
          swWatchDog = false;
          Serial.write(answerAcknowledge);
          break;
        case '1':
          // start watchdog functionality
          Serial.write(answerConfirmed);
          initBlinkSequence(10, 100);
          swWatchDog = true;
          break;
        case '2': // initiate Ultra-Sonic Distance Measurement
          resMsrmnt = UltrSncTrvlTMsrmnt();
          //initBlinkSequence(5, 100);
          Serial.write('U');
          Serial.write((const char *)&resMsrmnt, 4);
          break;
        default:
          // respond with error code
          Serial.write(answerDefault);
          break;    
      }
    }
    // data is not available for reading - operate other tasks
    delayMicroseconds(10);
    //initBlinkSequence(2, 100);
  }
}
