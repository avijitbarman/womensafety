#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <TinyGPS++.h>

// ================= PINS =================
#define SOUND_PIN 33
#define GSR_PIN   34
#define SOS_PIN   32

// ================= SERIAL =================
HardwareSerial sim800(2);
HardwareSerial gpsSerial(1);

TinyGPSPlus gps;
MAX30105 particleSensor;

// ================= SETTINGS =================
const char phone[] = "9064596797";

float bpm = 0;
unsigned long lastBeat = 0;
unsigned long lastSMS = 0;

int loudCounter = 0;
bool alertActive = false;

// SOS state
bool lastSOSState = HIGH;

// =================================================
// SOUND
// =================================================
int getSoundLevel() {
  int maxVal = 0, minVal = 4095;

  for(int i=0;i<60;i++){
    int v = analogRead(SOUND_PIN);
    if(v > maxVal) maxVal = v;
    if(v < minVal) minVal = v;
  }
  return maxVal - minVal;
}

// =================================================
// GSR
// =================================================
int readGSR() {
  long sum = 0;
  for(int i=0;i<20;i++){
    sum += analogRead(GSR_PIN);
  }
  return sum / 20;
}

// =================================================
// GPS
// =================================================
String getLocation() {

  unsigned long start = millis();

  while(millis()-start < 1500){
    while(gpsSerial.available()){
      gps.encode(gpsSerial.read());
    }
  }

  if(gps.location.isValid()){
    return "https://maps.google.com/?q=" +
           String(gps.location.lat(),6) + "," +
           String(gps.location.lng(),6);
  }

  return "Location not fixed";
}

// =================================================
// SMS
// =================================================
void sendSMS(String msg){

  Serial.println("Sending SMS...");

  sim800.println("AT+CMGF=1");
  delay(300);

  sim800.print("AT+CMGS=\"");
  sim800.print(phone);
  sim800.println("\"");
  delay(300);

  sim800.print(msg);
  delay(200);

  sim800.write(26);

  delay(1200); // shorter delay = stable
}

// =================================================
// SETUP
// =================================================
void setup(){

  Serial.begin(115200);

  pinMode(SOS_PIN, INPUT_PULLUP);

  analogSetPinAttenuation(SOUND_PIN, ADC_11db);
  analogSetPinAttenuation(GSR_PIN, ADC_11db);

  Wire.begin(21,22);

  sim800.begin(9600, SERIAL_8N1, 16, 17);
  gpsSerial.begin(9600, SERIAL_8N1, 5, 4);

  if(!particleSensor.begin(Wire)){
    Serial.println("MAX30102 not found!");
    while(1);
  }

  // better wrist settings
  particleSensor.setup(60, 4, 2, 100, 411, 4096);
  particleSensor.setPulseAmplitudeRed(0x2F);

  sendSMS("Device Ready");

  Serial.println("===== SYSTEM READY =====");
}

// =================================================
// LOOP
// =================================================
void loop(){

  // -------- GPS update --------
  while(gpsSerial.available()){
    gps.encode(gpsSerial.read());
  }

  // -------- Heart rate --------
  particleSensor.check();
  long irValue = particleSensor.getIR();

  if(irValue > 20000 && checkForBeat(irValue)) {

    long delta = millis() - lastBeat;
    lastBeat = millis();

    float newBpm = 60.0 / (delta / 1000.0);

    if(newBpm > 40 && newBpm < 180)
      bpm = newBpm;
  }

  // -------- Other sensors --------
  int sound = getSoundLevel();
  int gsr   = readGSR();

  bool loud=false, stress=false, fall=false;

  if(sound > 600) loudCounter++;
  else loudCounter=0;

  if(loudCounter > 8) loud = true;
  if(bpm > 110 && gsr > 2000) stress = true;
  if(bpm > 0 && bpm < 40) fall = true;

  // =================================================
  // SINGLE CLICK SOS (NEW LOGIC)
  // =================================================
  bool currentSOS = digitalRead(SOS_PIN);

  if(lastSOSState == HIGH && currentSOS == LOW) {
    Serial.println("SOS PRESSED!");

    String msg = "SOS EMERGENCY!\n";
    msg += "BPM:" + String(bpm) + "\n";
    msg += getLocation();

    sendSMS(msg);
  }

  lastSOSState = currentSOS;

  // =================================================
  // AUTO ALERTS
  // =================================================
  if((loud || stress || fall) && millis()-lastSMS > 30000){

    String msg = "AUTO ALERT!\n";
    msg += "BPM:" + String(bpm) + "\n";
    msg += getLocation();

    sendSMS(msg);
    lastSMS = millis();
  }

  // -------- Serial monitor --------
  Serial.print("IR: "); Serial.print(irValue);
  Serial.print("  BPM: "); Serial.print(bpm);
  Serial.print("  GSR: "); Serial.print(gsr);
  Serial.print("  Sound: "); Serial.print(sound);
  Serial.println();

  delay(80);
}
