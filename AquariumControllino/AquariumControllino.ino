/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Uwe Martin
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <Controllino.h>

//*** AquariumControllino ***
// - receive requests sent via serial (USB)
// - actuate relays as per request (set, unset, pulse)
// - monitor silence of requester and go to safe state when threshold is exceeded
// - monitor switch on time for selected relays (refill pump, feeder)
// - respond relay state when requested
// - receive heartbeat

//*** Serial communication protocol ***
// 8 byte messages sent by request
// [0]: data
// [1]: command
// [2]: reserved
// [3]: checksum (XOR) of [0], [1], [2]
// [4], [5]: data from Controllino
// [6]: reserved
// [7]: checksum (XOR) of [4], [5], [6]
// Controllino responds with same message but adds data when requested

const char bufSize = 8;

const char answerChecksumsInvalid = 'C';  // Message content is faulty
const char answerError = 'E';             // Message could not be interpreted

const char msgCodeSetRelay = 'S';         // Requesting to set relay
const char msgCodeUnsetRelay = 'U';       // Requesting to unset relay
const char msgCodeSetDigitalIO = 'D';     // Requesting to set digital IO
const char msgCodeUnsetDigitalIO = 'J';   // Requesting to unset digital IO
const char msgCodePulseRelay = 'P';       // Requesting pulsing of relay for limited time
const char msgGetStatus = 'G';            // Requesting IO status
const char msgHeartbeat = 'H';            // no action required. Alive signal from Raspberry Pi
//**************************************

//*** Safe state ***
// Controllino is device-agnostic.
// However, after reset a default configuration is necessary
const bool defStateR0 = LOW;
const bool defStateR1 = LOW;
const bool defStateR2 = LOW;
const bool defStateR3 = LOW;
const bool defStateR4 = LOW;
const bool defStateR5 = LOW;
const bool defStateR6 = LOW;
const bool defStateR7 = LOW;
const bool defStateR8 = LOW;
const bool defStateR9 = LOW;
const bool defStateR10 = HIGH; 
const bool defStateR11 = HIGH; 
const bool defStateR12 = HIGH; 
const bool defStateR13 = HIGH; 
const bool defStateR14 = HIGH; 
const bool defStateR15 = LOW;

const int pauseTimeMillis = 10;

// Communication check: Controllino must received a valid message within 3 minute or go to safe state
int silenceCounter = 0;
const int silenceCounterMax = 3 * 60 * (1000 / pauseTimeMillis); // 3 minutes
//******************

// Unsafe state check: Two relays have only limited allowed time to be different than safe state (LOW)
const int unsafeStateCounterMax = 1 * 60 * (1000 / pauseTimeMillis); // 1 minute
const int unsafeStateRelayId1 = 4;  // refill pump
const int unsafeStateRelayId2 = 6; // feeder
//******************

//*** Internal state ***
// Record state of relays in order to communicate status back when requested
bool relayState[16];

// Record loop cycles in which the relay is in a not-safe state (HIGH)
int unsafeStateCounter[16];
//**********************

// [impl->SW_REQ__relayactuator__safe_default_init]
void initPins()
{
  pinMode(LED_BUILTIN, OUTPUT);

  // set default (safe) state of relays. delay 100 milli seconds between to avoid peak currents
  //*** RELAY R0 ***
  pinMode(CONTROLLINO_R0, OUTPUT);
  digitalWrite(CONTROLLINO_R0, defStateR0);
  relayState[0] = defStateR0;
  unsafeStateCounter[0] = 0;
  //****************
  delay(100);
  //*** RELAY R1 ***
  pinMode(CONTROLLINO_R1, OUTPUT);
  digitalWrite(CONTROLLINO_R1, defStateR1);
  relayState[1] = defStateR1;
  unsafeStateCounter[1] = 0;
  //****************
  delay(100);
  //*** RELAY R2 ***
  pinMode(CONTROLLINO_R2, OUTPUT);
  digitalWrite(CONTROLLINO_R2, defStateR2);
  relayState[2] = defStateR2;
  unsafeStateCounter[2] = 0;
  //****************
  delay(100);
  //*** RELAY R3 ***
  pinMode(CONTROLLINO_R3, OUTPUT);
  digitalWrite(CONTROLLINO_R3, defStateR3);
  relayState[3] = defStateR3;
  unsafeStateCounter[3] = 0;
  //****************
  delay(100);
  //*** RELAY R4 ***
  pinMode(CONTROLLINO_R4, OUTPUT);
  digitalWrite(CONTROLLINO_R4, defStateR4);
  relayState[4] = defStateR4;
  unsafeStateCounter[4] = 0;
  //****************
  delay(100);
  //*** RELAY R5 ***
  pinMode(CONTROLLINO_R5, OUTPUT);
  digitalWrite(CONTROLLINO_R5, defStateR5);
  relayState[5] = defStateR5;
  unsafeStateCounter[5] = 0;
  //****************
  delay(100);
  //*** RELAY R6 ***
  pinMode(CONTROLLINO_R6, OUTPUT);
  digitalWrite(CONTROLLINO_R6, defStateR6);
  relayState[6] = defStateR6;
  unsafeStateCounter[6] = 0;
  //****************
  delay(100);
  //*** RELAY R7 ***
  pinMode(CONTROLLINO_R7, OUTPUT);
  digitalWrite(CONTROLLINO_R7, defStateR7);
  relayState[7] = defStateR7;
  unsafeStateCounter[7] = 0;
  //****************
  delay(100);
  //*** RELAY R8 ***
  pinMode(CONTROLLINO_R8, OUTPUT);
  digitalWrite(CONTROLLINO_R8, defStateR8);
  relayState[8] = defStateR8;
  unsafeStateCounter[8] = 0;
  //****************
  delay(100);
  //*** RELAY R9 ***
  pinMode(CONTROLLINO_R9, OUTPUT);
  digitalWrite(CONTROLLINO_R9, defStateR9);
  relayState[9] = defStateR9;
  unsafeStateCounter[9] = 0;
  //****************
  delay(100);
  //*** RELAY R10 ***
  pinMode(CONTROLLINO_R10, OUTPUT);
  digitalWrite(CONTROLLINO_R10, defStateR10);
  relayState[10] = defStateR10;
  unsafeStateCounter[10] = 0;
  //*****************
  delay(100);
  //*** RELAY R11 ***
  pinMode(CONTROLLINO_R11, OUTPUT);
  digitalWrite(CONTROLLINO_R11, defStateR11);
  relayState[11] = defStateR11;
  unsafeStateCounter[11] = 0;
  //*****************
  delay(100);
  //*** RELAY R12 ***
  pinMode(CONTROLLINO_R12, OUTPUT);
  digitalWrite(CONTROLLINO_R12, defStateR12);
  relayState[12] = defStateR12;
  unsafeStateCounter[12] = 0;
  //*****************
  delay(100);
  //*** RELAY R13 ***
  pinMode(CONTROLLINO_R13, OUTPUT);
  digitalWrite(CONTROLLINO_R13, defStateR13);
  relayState[13] = defStateR13;
  unsafeStateCounter[13] = 0;
  //*****************
  delay(100);
  //*** RELAY R14 ***
  pinMode(CONTROLLINO_R14, OUTPUT);
  digitalWrite(CONTROLLINO_R14, defStateR14);
  relayState[14] = defStateR14;
  unsafeStateCounter[14] = 0;
  //*****************
  delay(100);
  //*** RELAY R15 ***
  pinMode(CONTROLLINO_R15, OUTPUT);
  digitalWrite(CONTROLLINO_R15, defStateR15);
  relayState[15] = defStateR15;
  unsafeStateCounter[15] = 0;
  //*****************
}

void setup() {
  initPins();
  Serial.begin(9600);
  while (!Serial) {
    ; // wait for serial port to connect. Needed for native USB
  }
}

// [impl->SW_REQ__relayactuator__serial_frame_validation]
bool checkMessage (unsigned char buf[])
{
  // checksum (XOR) check of first and second part of buffer
  return (((buf[0] ^ buf[1] ^ buf[2]) == buf[3]) && ((buf[4] ^ buf[5] ^ buf[6]) == buf[7]));
}

void addChecksum (unsigned char buf[])
{
  // calculation of checksum (required because data may be added)
  buf[3] = buf[0] ^ buf[1] ^ buf[2];
  buf[7] = buf[4] ^ buf[5] ^ buf[6];
}

int getControllinoRelayNumber (unsigned char msgByte)
{
  // translate communicated relay number to CONTROLLINO definition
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

bool getDefaultState (unsigned char msgByte)
{
  // provide default state for communicated relay number
  switch (msgByte)
  {
    case 0: return defStateR0; break;
    case 1: return defStateR1; break;
    case 2: return defStateR2; break;
    case 3: return defStateR3; break;
    case 4: return defStateR4; break;
    case 5: return defStateR5; break;
    case 6: return defStateR6; break;
    case 7: return defStateR7; break;
    case 8: return defStateR8; break;
    case 9: return defStateR9; break;
    case 10: return defStateR10; break;
    case 11: return defStateR11; break;
    case 12: return defStateR12; break;
    case 13: return defStateR13; break;
    case 14: return defStateR14; break;
    case 15: return defStateR15; break;
    default: return LOW;
  }
}

int getControllinoDigitalIONumber (unsigned char msgByte)
{
  // translate communicated digital IO number to CONTROLLINO definition
  switch (msgByte)
  {
    case 0: return CONTROLLINO_D0; break;
    case 1: return CONTROLLINO_D1; break;
    case 2: return CONTROLLINO_D2; break;
    case 3: return CONTROLLINO_D3; break;
    case 4: return CONTROLLINO_D4; break;
    case 5: return CONTROLLINO_D5; break;
    case 6: return CONTROLLINO_D6; break;
    case 7: return CONTROLLINO_D7; break;
    case 8: return CONTROLLINO_D8; break;
    case 9: return CONTROLLINO_D9; break;
    case 10: return CONTROLLINO_D10; break;
    case 11: return CONTROLLINO_D11; break;
    case 12: return CONTROLLINO_D12; break;
    case 13: return CONTROLLINO_D13; break;
    case 14: return CONTROLLINO_D14; break;
    case 15: return CONTROLLINO_D15; break;
    case 16: return CONTROLLINO_D16; break;
    case 17: return CONTROLLINO_D17; break;
    case 18: return CONTROLLINO_D18; break;
    case 19: return CONTROLLINO_D19; break;
    case 20: return CONTROLLINO_D20; break;
    case 21: return CONTROLLINO_D21; break;
    case 22: return CONTROLLINO_D22; break;
    case 23: return CONTROLLINO_D23; break;
    default: return -1;
  }
}

void fillMessage (unsigned char buf[], unsigned char byte0, unsigned char byte1, unsigned char byte2, unsigned char byte4, unsigned char byte5, unsigned char byte6)
{
  // fill buffer for error-case message
  buf[0] = byte0;
  buf[1] = byte1;
  buf[2] = byte2;
  buf[4] = byte4;
  buf[5] = byte5;
  buf[6] = byte6;
  addChecksum (buf);
}

// [impl->SW_REQ__relayactuator__relay_status_query]
char getCharFromStateArray (bool stateArray[])
{
  // convert boolean array into bitmap for sending back to requester
  int idx;
  char ret = 0;
  for (idx = 0; idx < 8; idx++)
  {
    ret <<= 1; // shift value to the left
    if (stateArray[idx])
    {
      ret |= 1; // set least significant bit
    }
  }
  return ret;
}

void evalMessage (unsigned char buf[])
{
  // evaluation of message content and execution of commands
  long resMsrmnt;
  unsigned char* resMsrmntPtr = (unsigned char *) &resMsrmnt;
  int controllinoRelayNumber;
  int controllinoDigitalIONumber;

  // evaluate the message and initiate action
  switch (buf[0]) {             // evaluate command
    // [impl->SW_REQ__relayactuator__relay_set_unset]
    case msgCodeSetRelay:
      // set specific relay
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, HIGH);
        relayState[buf[1] % 16] = true;
      }
      break;
    case msgCodeUnsetRelay:
      // unset specific relay
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, LOW);
        relayState[buf[1] % 16] = false;
      }
      break;
    // [impl->SW_REQ__relayactuator__digital_io_control]
    case msgCodeSetDigitalIO:
      // set specific digital IO
      controllinoDigitalIONumber = getControllinoDigitalIONumber(buf[1]);
      if (controllinoDigitalIONumber >= 0)
      {
        pinMode(controllinoDigitalIONumber, OUTPUT);
        digitalWrite (controllinoDigitalIONumber, HIGH);
      }
      break;
    case msgCodeUnsetDigitalIO:
      // unset specific digital IO
      controllinoDigitalIONumber = getControllinoDigitalIONumber(buf[1]);
      if (controllinoDigitalIONumber >= 0)
      {
        pinMode(controllinoDigitalIONumber, OUTPUT);
        digitalWrite (controllinoDigitalIONumber, LOW);
      }
      break;
    // [impl->SW_REQ__relayactuator__relay_pulse]
    case msgCodePulseRelay:
      // pulsing (ON - pause - OFF) of relays is requested  
      controllinoRelayNumber = getControllinoRelayNumber(buf[1]);
      if (controllinoRelayNumber > 0)
      {
        digitalWrite (controllinoRelayNumber, HIGH);
        delay ((buf[4] << 8) | buf[5]); // assemble delay time from byte
        digitalWrite (controllinoRelayNumber, LOW);
        relayState[buf[1] % 16] = false;
      }
      break;
    // [impl->SW_REQ__relayactuator__relay_status_query]
    case msgGetStatus:
      // relay states are requested
      buf[4] = getCharFromStateArray (relayState);
      buf[5] = getCharFromStateArray (relayState + 8);
      addChecksum (buf);
      break;
    case msgHeartbeat:
      // no action nor response required when requester sends heartbeat
      return;
    // [impl->SW_REQ__relayactuator__unknown_command_error]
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
  // main loop
  char c;                                     // character read from serial device
  unsigned char bufReceive[bufSize];          // buffer for receiving
  unsigned char bufSend[bufSize];             // buffer for writing
  int idxBuf = 0;                             // buffer index
  int idxUnsafeStateCheck = 0;                // index to iterate through unsafeState array

  while (true)
  {
    // read message byte by byte
    while (Serial.available() > 0)
    {
      // data is available for reading - read data into buffer
      c = Serial.read();
      bufReceive[idxBuf] = c;
      idxBuf++;

      if (idxBuf >= bufSize)        // message is received completely
      {
        // check message (checksums)
        if (checkMessage(bufReceive))
        {
          // message is ok - continue with evaluation
          // [impl->SW_REQ__relayactuator__silence_watchdog]
          silenceCounter = 0;       // watchdog for monitoring requester (Raspberry Pi)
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

    // [impl->SW_REQ__relayactuator__unsafe_state_timeout]
    // unsafe state check for two relays
    if (relayState[unsafeStateRelayId1] != getDefaultState(unsafeStateRelayId1))
    {
      unsafeStateCounter[unsafeStateRelayId1]++;
    }
    else {
      unsafeStateCounter[unsafeStateRelayId1] = 0;
    }
    if (relayState[unsafeStateRelayId2] != getDefaultState(unsafeStateRelayId2))
    {
      unsafeStateCounter[unsafeStateRelayId2]++;
    }
    else
    {
      unsafeStateCounter[unsafeStateRelayId2] = 0;
    }
    if (unsafeStateCounter[unsafeStateRelayId1] > unsafeStateCounterMax)
    {
      digitalWrite(getControllinoRelayNumber(unsafeStateRelayId1), getDefaultState(unsafeStateRelayId1));
      relayState[unsafeStateRelayId1] = getDefaultState(unsafeStateRelayId1);
      // counter will be reset during next cycle
    }
    if (unsafeStateCounter[unsafeStateRelayId2] > unsafeStateCounterMax)
    {
      digitalWrite(getControllinoRelayNumber(unsafeStateRelayId2), getDefaultState(unsafeStateRelayId2));
      relayState[unsafeStateRelayId2] = getDefaultState(unsafeStateRelayId2);
      // counter will be reset during next cycle
    }
    delay(pauseTimeMillis);  // allow pause for determining if requester is alive
    silenceCounter++;
    if (silenceCounter > silenceCounterMax)
    {
      // Caller may be dead - go to safe state
      initPins();
      silenceCounter = 0;
    }
  }
}
