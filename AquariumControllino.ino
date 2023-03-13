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

const int trigPinUltrSncTrvlTMsrmnt = CONTROLLINO_D9;
const int echoPinUltrSncTrvlTMsrmnt = CONTROLLINO_D10;
const int timeOutPulseIn = 500000;

// Serial communication protocol
const char bufSize = 8;

const char answerChecksumsInvalid = 'C';  // Message content is faulty
const char answerError = 'E';             // Message could not be interpreted

const char msgCodeSetRelay = 'S';         // Requesting to set relay
const char msgCodeUnsetRelay = 'U';       // Requesting to unset relay
const char msgCodePulseRelay = 'P';       // Requesting pulsing of relay for limited time
const char msgGetStatus = 'G';            // Requesting IO status
const char msgHeartbeat = 'H';            // no action required. Alive signal from Raspberry Pi
const char msgExecUltrSnc = 'M';          // execute travel time measurement of ultra sonic wave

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

int silenceCounter = 0;

bool relayState[16];

void setup() {
  pinMode(trigPinUltrSncTrvlTMsrmnt, OUTPUT);
  pinMode(echoPinUltrSncTrvlTMsrmnt, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);

  // set default state of relays. delay 100 milli seconds between to avoid peak currents
  //*** RELAY R0 ***
  pinMode(CONTROLLINO_R0, OUTPUT);
  digitalWrite(CONTROLLINO_R0, defStateR0);
  relayState[0] = defStateR0;
  //****************
  delay(100);
  //*** RELAY R1 ***
  pinMode(CONTROLLINO_R1, OUTPUT);
  digitalWrite(CONTROLLINO_R1, defStateR1);
  relayState[1] = defStateR1;
  //****************
  delay(100);
  //*** RELAY R2 ***
  pinMode(CONTROLLINO_R2, OUTPUT);
  digitalWrite(CONTROLLINO_R2, defStateR2);
  relayState[2] = defStateR2;
  //****************
  delay(100);
  //*** RELAY R3 ***
  pinMode(CONTROLLINO_R3, OUTPUT);
  digitalWrite(CONTROLLINO_R3, defStateR3);
  relayState[3] = defStateR3;
  //****************
  delay(100);
  //*** RELAY R4 ***
  pinMode(CONTROLLINO_R4, OUTPUT);
  digitalWrite(CONTROLLINO_R4, defStateR4);
  relayState[4] = defStateR4;
  //****************
  delay(100);
  //*** RELAY R5 ***
  pinMode(CONTROLLINO_R5, OUTPUT);
  digitalWrite(CONTROLLINO_R5, defStateR5);
  relayState[5] = defStateR5;
  //****************
  delay(100);
  //*** RELAY R6 ***
  pinMode(CONTROLLINO_R6, OUTPUT);
  digitalWrite(CONTROLLINO_R6, defStateR6);
  relayState[6] = defStateR6;
  //****************
  delay(100);
  //*** RELAY R7 ***
  pinMode(CONTROLLINO_R7, OUTPUT);
  digitalWrite(CONTROLLINO_R7, defStateR7);
  relayState[7] = defStateR7;
  //****************
  delay(100);
  //*** RELAY R8 ***
  pinMode(CONTROLLINO_R8, OUTPUT);
  digitalWrite(CONTROLLINO_R8, defStateR8);
  relayState[8] = defStateR8;
  //****************
  delay(100);
  //*** RELAY R9 ***
  pinMode(CONTROLLINO_R9, OUTPUT);
  digitalWrite(CONTROLLINO_R9, defStateR9);
  relayState[9] = defStateR9;
  //****************
  delay(100);
  //*** RELAY R10 ***
  pinMode(CONTROLLINO_R10, OUTPUT);
  digitalWrite(CONTROLLINO_R10, defStateR10);
  relayState[10] = defStateR10;
  //*****************
  delay(100);
  //*** RELAY R11 ***
  pinMode(CONTROLLINO_R11, OUTPUT);
  digitalWrite(CONTROLLINO_R11, defStateR11);
  relayState[11] = defStateR11;
  //*****************
  delay(100);
  //*** RELAY R12 ***
  pinMode(CONTROLLINO_R12, OUTPUT);
  digitalWrite(CONTROLLINO_R12, defStateR12);
  relayState[12] = defStateR12;
  //*****************
  delay(100);
  //*** RELAY R13 ***
  pinMode(CONTROLLINO_R13, OUTPUT);
  digitalWrite(CONTROLLINO_R13, defStateR13);
  relayState[13] = defStateR13;
  //*****************
  delay(100);
  //*** RELAY R14 ***
  pinMode(CONTROLLINO_R14, OUTPUT);
  digitalWrite(CONTROLLINO_R14, defStateR14);
  relayState[14] = defStateR14;
  //*****************
  delay(100);
  //*** RELAY R15 ***
  pinMode(CONTROLLINO_R15, OUTPUT);
  digitalWrite(CONTROLLINO_R15, defStateR15);
  relayState[15] = defStateR15;
  //*****************

  Serial.begin(9600);
  while (!Serial) {
    ; // wait for serial port to connect. Needed for native USB
  }
}

long UltrSncTrvlTMsrmnt() {
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW); // clear the trigger pin
  delayMicroseconds(2);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, HIGH); // set the trigger pin to high for 10 micro seconds
  delayMicroseconds(10);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW);
  return pulseIn(echoPinUltrSncTrvlTMsrmnt, HIGH, timeOutPulseIn);
}

bool checkMessage (char buf[])
{
  // XOR-check of first and second part of buffer
  return (((buf[0] ^ buf[1] ^ buf[2]) == buf[3]) && ((buf[4] ^ buf[5] ^ buf[6]) == buf[7]));
}

void addChecksum (char buf[])
{
  buf[3] = buf[0] ^ buf[1] ^ buf[2];
  buf[7] = buf[4] ^ buf[5] ^ buf[6];
}

int getControllinoRelayNumber (char msgByte)
{
  switch (msgByte)
  {
    case 0: return CONTROLLINO_R0; break;
    case 1: return CONTROLLINO_R1; break;
    case 2: return CONTROLLINO_R2; break;
    case 3: return CONTROLLINO_R3; break;
    case 4: return CONTROLLINO_R4; break;
    case 5: return CONTROLLINO_R5; break;
    case 6: return CONTROLLINO_R6; break;
    case 7: return CONTROLLINO_R7; break;
    case 8: return CONTROLLINO_R8; break;
    case 9: return CONTROLLINO_R9; break;
    case 10: return CONTROLLINO_R10; break;
    case 11: return CONTROLLINO_R11; break;
    case 12: return CONTROLLINO_R12; break;
    case 13: return CONTROLLINO_R13; break;
    case 14: return CONTROLLINO_R14; break;
    case 15: return CONTROLLINO_R15; break;
    default: return -1;
  }
}

void fillMessage (char buf[], char byte0, char byte1, char byte2, char byte4, char byte5, char byte6)
{
  buf[0] = byte0;
  buf[1] = byte1;
  buf[2] = byte2;
  buf[4] = byte4;
  buf[5] = byte5;
  buf[6] = byte6;
  addChecksum (buf);
}

char getCharFromStateArray ()
{
  int idx;
  char ret = 0;
  for (idx = 0; idx < 8; idx++)
  {
    ret <<= 1; // shift value to the left
    if (relayState[idx])
    {
      ret |= 1; // set least significant bit
    }
  }
  return ret;
}

void evalMessage (char buf[])
{
  long resMsrmnt;
  int controllinoRelayNumber;

  // evaluate the message and initiate action
  switch (buf[0]) {
    case msgCodeSetRelay:
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, HIGH);
        relayState[buf[1] % 16] = true;
      }
      break;
    case msgCodeUnsetRelay:
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, LOW);
        relayState[buf[1] % 16] = false;
      }
      break;
    case msgCodePulseRelay: 
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, HIGH);
        delay (buf[4] | buf[5] << 8); // assemble delay time from byte
        digitalWrite (controllinoRelayNumber, LOW);
        relayState[buf[1] % 16] = false;
      }
      break;
    case msgGetStatus:
      buf[4] = getCharFromStateArray ();
      addChecksum (buf);
      break;
    case msgHeartbeat:
      break;
    case msgExecUltrSnc:
      resMsrmnt = UltrSncTrvlTMsrmnt();
      buf[1] = (resMsrmnt & 0xff000000UL) >> 24;
      buf[2] = (resMsrmnt & 0x00ff0000UL) >> 16;
      buf[4] = (resMsrmnt & 0x0000ff00UL) >>  8;
      buf[5] = (resMsrmnt & 0x000000ffUL)      ; 
      addChecksum (buf);
      break;
    default:
      // respond with error code
      buf[0] = answerError;
      addChecksum (buf);
      break;    
  }
  Serial.write (buf, 8);
}

void loop()
{
  char c;                       // character read from serial device
  int byteAvailable = 0;
  bool swWatchDog = false;      // switch for communication monitoring
  long resMsrmnt;
  char bufReceive[bufSize];         // buffer for receiving
  char bufSend[bufSize];            // buffer for writing
  int idxBuf = 0;                   // buffer index
  
  while (true)
  {
    // read complete message byte by byte
    while (Serial.available() > 0)
    {
      // data is available for reading - read data into buffer
      c = Serial.read();
      bufReceive[idxBuf] = c;
      idxBuf++;

      if (idxBuf >= bufSize)
      {
        // check message
        if (checkMessage(bufReceive))
        {
          silenceCounter = 0;   // watchdog for monitoring Raspberry Pi
          // message is ok - continue with evaluation
          evalMessage (bufReceive);
        }
        else
        {
          // message is NOK - send error code
          fillMessage (bufSend, answerChecksumsInvalid, 0, 0, 0, 0, 0);
          Serial.write(bufSend, bufSize);
        }
        idxBuf = 0;
      }
    }
    delay(10);
  }
}
