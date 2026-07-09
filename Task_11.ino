#include <Arduino_HS300x.h>
#include <Arduino_BMI270_BMM150.h>
#include <Arduino_APDS9960.h>

// Baseline values - captured once at startup 
float baseRh, baseTemp, baseMag, baseClear;

const float HUMID_THRESHOLD = 5.0;   // % relative humidity jump above baseline
const float TEMP_THRESHOLD  = 1.5;   // degrees C rise above baseline
const float MAG_THRESHOLD   = 15.0;  // magnetic deviation from baseline magnitude
const int   LIGHT_THRESHOLD = 100;    // ambient light channel deviation from baseline

// Debounce / cooldown state 
const unsigned long COOLDOWN_MS = 2000; // minimum time between re-triggering same event
unsigned long lastEventTime = 0;
String lastLabel = "BASELINE_NORMAL";

void setup() {
  Serial.begin(115200);
  delay(1500);

  if (!HS300x.begin()) {
    Serial.println("Failed to initialize humidity/temperature sensor.");
    while (1);
  }
  if (!IMU.begin()) {
    Serial.println("Failed to initialize IMU.");
    while (1);
  }
  if (!APDS.begin()) {
    Serial.println("Failed to initialize APDS9960 sensor.");
    while (1);
  }

  Serial.println("Calibrating baseline, keep board still and undisturbed...");
  delay(2000);

  // Average several readings to establish a stable baseline
  float rhSum = 0, tempSum = 0, magSum = 0, clearSum = 0;
  int samples = 10;
  for (int i = 0; i < samples; i++) {
    rhSum += HS300x.readHumidity();
    tempSum += HS300x.readTemperature();

    float mx, my, mz;
    if (IMU.magneticFieldAvailable()) {
      IMU.readMagneticField(mx, my, mz);
      magSum += sqrt(mx * mx + my * my + mz * mz);
    }

    int r, g, b, c;
    if (APDS.colorAvailable()) {
      APDS.readColor(r, g, b, c);
      clearSum += c;
    }
    delay(200);
  }

  baseRh = rhSum / samples;
  baseTemp = tempSum / samples;
  baseMag = magSum / samples;
  baseClear = clearSum / samples;

  Serial.println("Baseline established. Event monitoring started.");
}

void loop() {
  // Read humidity and temperature 
  float rh = HS300x.readHumidity();
  float temp = HS300x.readTemperature();

  // Read magnetic field magnitude 
  float mx = 0, my = 0, mz = 0, mag = baseMag;
  if (IMU.magneticFieldAvailable()) {
    IMU.readMagneticField(mx, my, mz);
    mag = sqrt(mx * mx + my * my + mz * mz);
  }

  // Read ambient light / color 
  int r = 0, g = 0, b = 0, c = 0;
  if (APDS.colorAvailable()) {
    APDS.readColor(r, g, b, c);
  }

  // Threshold into binary flags (deviation from baseline) 
  int humid_jump = ((rh - baseRh) > HUMID_THRESHOLD) ? 1 : 0;
  int temp_rise  = ((temp - baseTemp) > TEMP_THRESHOLD) ? 1 : 0;
  int mag_shift  = (abs(mag - baseMag) > MAG_THRESHOLD) ? 1 : 0;
  int light_or_color_change = (abs(c - baseClear) > LIGHT_THRESHOLD) ? 1 : 0;

  // Rule-based classification, priority ordered 
  String label;
  if (mag_shift) {
    label = "MAGNETIC_DISTURBANCE_EVENT";
  } else if (light_or_color_change) {
    label = "LIGHT_OR_COLOR_CHANGE_EVENT";
  } else if (humid_jump || temp_rise) {
    label = "BREATH_OR_WARM_AIR_EVENT";
  } else {
    label = "BASELINE_NORMAL";
  }

  // Debounce: only print when label changes AND cooldown has elapsed 
  unsigned long now = millis();
  bool labelChanged = (label != lastLabel);
  bool cooldownElapsed = (now - lastEventTime) > COOLDOWN_MS;

  if (labelChanged && cooldownElapsed) {
    Serial.print("raw,rh=");
    Serial.print(rh, 2);
    Serial.print(",temp=");
    Serial.print(temp, 2);
    Serial.print(",mag=");
    Serial.print(mag, 2);
    Serial.print(",r=");
    Serial.print(r);
    Serial.print(",g=");
    Serial.print(g);
    Serial.print(",b=");
    Serial.print(b);
    Serial.print(",clear=");
    Serial.println(c);

    Serial.print("flags,humid_jump=");
    Serial.print(humid_jump);
    Serial.print(",temp_rise=");
    Serial.print(temp_rise);
    Serial.print(",mag_shift=");
    Serial.print(mag_shift);
    Serial.print(",light_or_color_change=");
    Serial.println(light_or_color_change);

    Serial.print("event,");
    Serial.println(label);

    lastLabel = label;
    lastEventTime = now;
  }

  delay(200);
}
