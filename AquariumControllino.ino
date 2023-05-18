#include <Controllino.h>

//*** AquariumControllino ***
// - receive requests sent via serial (USB)
// - actuate relays as per request (set, unset, pulse)
// - execute ultra sonic wave travel time measurement 
// - monitor silence of requester and go to safe state when threshold is exceeded
// - respond relay state when requested

//*** Ultra-Sonic Wave travel time measurement ***
const int trigPinUltrSncTrvlTMsrmnt = CONTROLLINO_R0;
const int echoPinUltrSncTrvlTMsrmnt = CONTROLLINO_D10;
const unsigned long timeOutPulseStart  = 40000;
const unsigned long timeOutPulseFinish = 50000;
const unsigned int trigPrepLenUltrSncTrvlTMsrmnt = 65000; //= 5; // time before starting the trigger pulse in micro seconds
const unsigned int trigPulseLenUltrSncTrvlTMsrmnt = 65000; //10; // duration of trigger pulse in micro seconds
//************************************************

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
const char msgExecUltrSnc = 'M';          // execute travel time measurement of ultra sonic wave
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
const bool defStateR10 = LOW; 
const bool defStateR11 = LOW; 
const bool defStateR12 = LOW; 
const bool defStateR13 = LOW; 
const bool defStateR14 = LOW; 
const bool defStateR15 = LOW;

const int pauseTimeMillis = 10;
int silenceCounter = 0;
const int silenceCounterMax = 5 * 60 * (1000 / pauseTimeMillis); // 5 minutes
//******************

//*** Internal state ***
// Record state of relays in order to communicate status back when requested
bool relayState[16];
//**********************

void initPins()
{
  // prepare for ultra sonic wave travel time measurement
  pinMode(trigPinUltrSncTrvlTMsrmnt, OUTPUT);
  pinMode(echoPinUltrSncTrvlTMsrmnt, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);

  // set default (safe) state of relays. delay 100 milli seconds between to avoid peak currents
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
}

void setup() {
  initPins();
  Serial.begin(9600);
  while (!Serial) {
    ; // wait for serial port to connect. Needed for native USB
  }
}

unsigned long UltrSncTrvlTMsrmnt() {
  unsigned long pulseStartT = 0;
  unsigned long trvlT = 55;
  bool echoPinState = false;

  //*** ultra sonic wave travel time measurement ***
  // Step 0: Check if initial condition is OK
  echoPinState = digitalRead (echoPinUltrSncTrvlTMsrmnt);
  if (echoPinState) {
    return 33; // echo pin is high, but should be low
  }

  // Step 1: start the transmission
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW); // clear the trigger pin
  delayMicroseconds(trigPrepLenUltrSncTrvlTMsrmnt);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, HIGH); // set the trigger pin to high for 10 micro seconds
  delayMicroseconds(trigPulseLenUltrSncTrvlTMsrmnt);
  digitalWrite(trigPinUltrSncTrvlTMsrmnt, LOW);
  
  // Step 2: wait for the echo signal to go high
  echoPinState = digitalRead (echoPinUltrSncTrvlTMsrmnt);
  while ((!echoPinState) && (pulseStartT < timeOutPulseStart)) {
    delayMicroseconds(10);
    echoPinState = digitalRead (echoPinUltrSncTrvlTMsrmnt);
    pulseStartT += 10;
  }
  if ((pulseStartT >= timeOutPulseStart) && (!echoPinState)) {
    // echo signal stayed low - abort the measurement
    return timeOutPulseStart;
  }

  // Step 3: wait for the echo signal to go low
  echoPinState = digitalRead (echoPinUltrSncTrvlTMsrmnt);
  while (echoPinState && (trvlT < timeOutPulseFinish)) {
    delayMicroseconds(10);
    echoPinState = digitalRead (echoPinUltrSncTrvlTMsrmnt);
    trvlT += 10;
  }
  if (trvlT >= timeOutPulseFinish) {
    // echo signal stayed high - return dedicated value to allow identification of error case
    return timeOutPulseFinish;
  }

  return trvlT;
}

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
    case msgCodeSetDigitalIO:
      // set specific relay
      controllinoDigitalIONumber = getControllinoDigitalIONumber(buf[1]);
      pinMode(controllinoDigitalIONumber, OUTPUT);
      if (controllinoDigitalIONumber > 0)
      {
        digitalWrite (controllinoDigitalIONumber, HIGH);
      }
      break;
    case msgCodeUnsetDigitalIO:
      // unset specific relay
      controllinoDigitalIONumber = getControllinoDigitalIONumber(buf[1]);
      pinMode(controllinoDigitalIONumber, OUTPUT);
      if (controllinoDigitalIONumber > 0)
      {
        digitalWrite (controllinoDigitalIONumber, LOW);
      }
      break;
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
    case msgGetStatus:
      // relay states are requested
      buf[4] = getCharFromStateArray (relayState);
      buf[5] = getCharFromStateArray (relayState + 8);
      addChecksum (buf);
      break;
    case msgHeartbeat:
      // no action required when requester sends heartbeat
      break;
    case msgExecUltrSnc:
      // execute ultra sonic wave travel time measurement
      resMsrmnt = UltrSncTrvlTMsrmnt();
      buf[1] = *(resMsrmntPtr+3);
      buf[2] = *(resMsrmntPtr+2);
      buf[4] = *(resMsrmntPtr+1);
      buf[5] = *(resMsrmntPtr+0);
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
  // main loop
  char c;                           // character read from serial device
  unsigned char bufReceive[bufSize];         // buffer for receiving
  unsigned char bufSend[bufSize];            // buffer for writing
  int idxBuf = 0;                   // buffer index
  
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
    delay(pauseTimeMillis);  // allow pause for determining if requester is alive
    silenceCounter++;
    if (silenceCounter > silenceCounterMax)
    {
      // Caller may be dead - go to safe state
      initPins();
    }
  }
}
