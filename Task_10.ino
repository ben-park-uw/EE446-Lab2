#include <PDM.h>
#include <Arduino_BMI270_BMM150.h>
#include <Arduino_APDS9960.h>

// Microphone (PDM) buffer from Task 5 
short sampleBuffer[256];
volatile int samplesRead = 0;

void onPDMdata() {
  int bytesAvailable = PDM.available();
  PDM.read(sampleBuffer, bytesAvailable);
  samplesRead = bytesAvailable / 2;
}

const int   MIC_THRESHOLD    = 20;   // mic level: noisy threshold 
const int   LIGHT_THRESHOLD  = 100;   // ambient light threshold 
const float MOTION_THRESHOLD = 0.15;  // |accel| threshold - still value - 0 acceleration approximately
const int   PROX_THRESHOLD   = 100;    // proximity: far vs near 

void setup() {
  Serial.begin(115200);
  delay(1500);

  // Microphone
  PDM.onReceive(onPDMdata);
  if (!PDM.begin(1, 16000)) {
    Serial.println("Failed to start PDM microphone.");
    while (1);
  }

  // IMU
  if (!IMU.begin()) {
    Serial.println("Failed to initialize IMU.");
    while (1);
  }

  // APDS9960 (proximity + color/light)
  if (!APDS.begin()) {
    Serial.println("Failed to initialize APDS9960 sensor.");
    while (1);
  }

  Serial.println("Smart Workspace Situation Classifier started");
}

void loop() {
  // Microphone activity 
  int micLevel = 0;
  if (samplesRead) {
    long sum = 0;
    for (int i = 0; i < samplesRead; i++) {
      sum += abs(sampleBuffer[i]);
    }
    micLevel = sum / samplesRead;
    samplesRead = 0;
  }

  // Ambient light / color (clear channel) 
  int r, g, b, c = 0;
  if (APDS.colorAvailable()) {
    APDS.readColor(r, g, b, c);
  }

  // Motion from IMU (deviation from rest)
  float ax = 0, ay = 0, az = 0;
  float motion = 0;
  if (IMU.accelerationAvailable()) {
    IMU.readAcceleration(ax, ay, az);
    motion = abs(sqrt(ax * ax + ay * ay + az * az) - 1.0);
  }

  // Proximity 
  int prox = 0;
  if (APDS.proximityAvailable()) {
    prox = APDS.readProximity();
  }

  // Threshold into binary flags 
  int sound  = (micLevel > MIC_THRESHOLD) ? 1 : 0;
  int dark   = (c < LIGHT_THRESHOLD) ? 1 : 0;
  int moving = (motion > MOTION_THRESHOLD) ? 1 : 0;
  int near   = (prox < PROX_THRESHOLD) ? 1 : 0;

  //  Rule-based classification into one of the four required labels 
  String label;
  if (!sound && !dark && !moving && !near) {
    label = "QUIET_BRIGHT_STEADY_FAR";
  } else if (sound && !dark && !moving && !near) {
    label = "NOISY_BRIGHT_STEADY_FAR";
  } else if (!sound && dark && !moving && near) {
    label = "QUIET_DARK_STEADY_NEAR";
  } else if (sound && !dark && moving && near) {
    label = "NOISY_BRIGHT_MOVING_NEAR";
  } else {
    label = "UNDEFINED"; // sensor combo falls outside the 4 required states
  }

  // Print in the Serial Monitor format 
  Serial.print("raw,mic=");
  Serial.print(micLevel);
  Serial.print(",clear=");
  Serial.print(c);
  Serial.print(",motion=");
  Serial.print(motion, 3);
  Serial.print(",prox=");
  Serial.println(prox);

  Serial.print("flags,sound=");
  Serial.print(sound);
  Serial.print(",dark=");
  Serial.print(dark);
  Serial.print(",moving=");
  Serial.print(moving);
  Serial.print(",near=");
  Serial.println(near);

  Serial.print("state,");
  Serial.println(label);

  delay(300);
}
