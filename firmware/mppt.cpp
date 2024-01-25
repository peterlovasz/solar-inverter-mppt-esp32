// Including necessary libraries
#include <stdint.h>
#include <WiFi.h>
#include <Adafruit_ADS1X15.h>

Adafruit_ADS1115 ads;

// Defining the used pins
#define pHalfbridge1PWM 12   // Halfbridge PWM signal 1
#define pHalfbridge2PWM 14   // Halfbrigde PWM signal 2
#define pDCbias 27           // Signal to DC-bias the grid signal
#define pInteruptSend 32     // Interrupt signal for the H-bridge
#define pInterruptRecieve 26 // Interrupt reciever for the H-bridge
#define pModulusMeasure 34   // Measurement of the modulus
#define pModulusPWM 25       // PWM signal to change the modulus
#define pPhaseGrid 33        // Measure phase of the grid
#define pPhaseSignal 35      // Measure phase of the created signal

// Channels
#define cInterrupt 0    // PWM signal for the interrupt
#define cHbridge1 1     // PWM signal for halfbridge 1
#define cHbridge2 2     // PWM signal for halfbridge 2
#define cModulusPWM 4   // PWM signal to change the modulus

// Adapting modulus to the grid
int desiredvoltage = 3350, BoostedVoltage, ModulusPWM = 10, notstarted = 1;

// MPPT Algorithm
double volVal = 0;
double Val2 = 0;
double curVal = 0;
double newVolVal = 0;

double deltaVol = 0;
double deltaCur = 0;

double prevVolVal = 0;
double prevCurVal = 0;

// H-bridge driver
int OldModulatingFreq = 18000, ModulatingFreq = 18000, notsetupped = 1;
#define MaxSteps 360
#define SwitchStep 179

int32_t sinetable[] = {0,4,8,13,17,22,26,31,35,39,44,48,53,57,61,65,70,74,78,83,87,91,95,99,103,107,111,115,119,123,127,131,135,138,142,146,149,153,156,160,163,167,170,173,177,180,183,186,189,192,195,198,200,203,206,208,211,213,216,218,220,223,225,227,229,231,232,234,236,238,239,241,242,243,245,246,247,248,249,250,251,251,252,253,253,254,254,254,254,254,255,254,254,254,254,254,253,253,252,251,251,250,249,248,247,246,245,243,242,241,239,238,236,234,232,231,229,227,225,223,220,218,216,213,211,208,206,203,200,198,195,192,189,186,183,180,177,173,170,167,163,160,156,153,149,146,142,138,135,131,127,123,119,115,111,107,103,99,95,91,87,83,78,74,70,65,61,57,53,48,44,39,35,31,26,22,17,13,8,4,0,5,9,14,18,23,27,32,36,40,45,49,54,58,62,66,71,75,79,84,88,92,96,100,104,108,112,116,120,124,128,132,136,139,143,147,150,154,157,161,164,168,171,174,178,181,184,187,190,193,196,199,201,204,207,209,212,214,217,219,221,224,226,228,230,232,233,235,237,239,240,242,243,244,246,247,248,249,250,251,252,252,253,254,254,255,255,255,255,255,255,255,255,255,255,255,254,254,253,252,252,251,250,249,248,247,246,244,243,242,240,239,237,235,233,232,230,228,226,224,221,219,217,214,212,209,207,204,201,199,196,193,190,187,184,181,178,174,171,168,164,161,157,154,150,147,143,139,136,132,128,124,120,116,112,108,104,100,96,92,88,84,79,75,71,66,62,58,54,49,45,40,36,32,27,23,18,14,9,5,1};

int32_t ctr = 0, ctr2 = 0;

// Adapting Phase to the grid
const int frequency = 50;
const double period = 1.0 / frequency;
const double milperiod = period * 1000;

unsigned long endtime;
int count, channel1[200], channel2[200], tc1, tc2, difference, highest1, highest2;

void adaptphase() {
  // This function measures a zero-crossing of the grid-signal and it adapts the timing of the H-brdige
  count = 0;
  endtime = millis() + milperiod;
  while (endtime > millis()) channel1[count++] = analogRead(pPhaseGrid);

  int sum = 0;
  for (int i = 0; i < count; i++) {
    sum += channel1[i];
  }

  int average = (sum / count);
  int current, loop = 1, previous, down = 0;
  if (average < 1500 || average > 1850) loop = 0;

  while (loop) {
    // Measures a zero-crossing
    current = analogRead(pPhaseGrid);
    if (current < 1300) down = 1;
    else if (current > 1900) down = 0;
    if (current >= average && previous <= average && down) {
      ctr = 0;
      loop = 0;
    }
    previous = current;
  }
}

void IRAM_ATTR isr()
{
  // This function drives the H-bridge to make a sine-wave
  int32_t val = sinetable[ctr]; // scale the sine table

  if (ctr > SwitchStep)
  {
    ledcWrite(cHbridge1, val); // signal to mosfet gate
    ledcWrite(cHbridge2, 0);   // signal to mosfet gate
  }
  else
  {
    ledcWrite(cHbridge1, 0);   // signal to mosfet gate
    ledcWrite(cHbridge2, val); // signal to mosfet gate
  }

  if (++ctr == MaxSteps) ctr = 0, ctr2++;

  if (ctr2 == 10) {
    ctr2 = 0;
    ledcWrite(cHbridge1, 0);
    ledcWrite(cHbridge2, 0);
    ledcWrite(cInterrupt, 0);
    adaptphase();
    ledcWrite(cInterrupt, 1);
  }

  ledcWrite(cInterrupt, 1); // set the brightness of the LED
}

void setup() {
  // Sets up the arduino
  Serial.begin(115200);
  Serial.println("SolarInverter");

  // disconnects the wifi for increased speed
  WiFi.disconnect();
  WiFi.mode(WIFI_OFF);

  // Adapting modulus to the grid
  ledcSetup(cModulusPWM, 100000, 8);
  ledcAttachPin(pModulusPWM, cModulusPWM);
  ledcWrite(cModulusPWM, ModulusPWM);

  pinMode(pModulusMeasure, INPUT);

  delay(2000);

  // Half-bridge driver
  ledcSetup(cInterrupt, ModulatingFreq, 8);
  ledcSetup(cHbridge1, ModulatingFreq, 8);
  ledcSetup(cHbridge2, ModulatingFreq, 8);

  ledcAttachPin(pInteruptSend, cInterrupt);
  ledcAttachPin(pHalfbridge1PWM, cHbridge1);
  ledcAttachPin(pHalfbridge2PWM, cHbridge2);

  pinMode(pInterruptRecieve, INPUT_PULLDOWN);
  attachInterrupt(pInterruptRecieve, isr, RISING);

  // Adapting phase to the grid
  pinMode(pDCbias, OUTPUT);
  digitalWrite(pDCbias, HIGH);
  pinMode(pPhaseGrid, INPUT);
  pinMode(pPhaseSignal, INPUT);
}

// MPPT algorithm
void increaseVol() {
  if (ModulusPWM >= 0 && ModulusPWM <= 255) {
    ModulusPWM += 3;
    ledcWrite(cModulusPWM, ModulusPWM);
    return;
  }
}

void decreaseVol() {
  if (ModulusPWM >= 0 && ModulusPWM <= 255) {
    ModulusPWM -= 3;
    ledcWrite(cModulusPWM, ModulusPWM);
    return;
  }
}

void computeVoltage(double currentVoltage, double currentCurrent, double* previousVoltage, double* previousCurrent) {
  double deltaVol = currentVoltage - *previousVoltage;
  double deltaCur = currentCurrent - *previousCurrent;

  if (deltaVol == 0) {
    if (deltaCur == 0) {
      return;
    } else {
      if (deltaCur > 0) {
        increaseVol();
      } else {
        decreaseVol();
      }
    }
  } else {
    if (deltaCur / deltaVol == -currentCurrent / currentVoltage) {
      return;
    } else {
      if (deltaCur / deltaVol > -currentCurrent / currentVoltage) {
        decreaseVol();
      } else {
        increaseVol();
      }
    }
  }

  *previousVoltage = currentVoltage;
  *previousCurrent = currentCurrent;

  return;
}

void loop() {
  // Adapting modulus to the grid
  BoostedVoltage = analogRead(pModulusMeasure);

  if (notstarted && BoostedVoltage > 3200) {
    ledcWrite(cInterrupt, 1);
    ledcWrite(cHbridge1, 127);
    ledcWrite(cHbridge2, 127);
  }

  if (BoostedVoltage < desiredvoltage && ModulusPWM < 236) ModulusPWM++, ledcWrite(cModulusPWM, ModulusPWM);
  else if (BoostedVoltage < desiredvoltage && ModulusPWM >= 20) {
    int16_t adc0, adc1, adc2, adc3;
    float volts0, volts1, volts2, volts3;

    adc0 = ads.readADCSingleEnded(0);
    adc1 = ads.readADCSingleEnded(1);

    volts0 = ads.computeVolts(adc0);
    volts1 = ads.computeVolts(adc1);
    volVal = (volts1 * (27491 / 2491));

    curVal = (volts0 / 10.0) * 3;
    computeVoltage(volVal, curVal, &prevVolVal, &prevCurVal);
  }

  delay(500);
}