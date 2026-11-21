// Calibrating the load cell
#include <Arduino.h>
#include "soc/rtc.h"
#include "HX711.h"

// HX711 circuit wiring
const int LOADCELL_DOUT_PIN = 25; //data pin
const int LOADCELL_CLK_PIN = 26; //clk pin 
const unsigned long INPUT_TIMEOUT_MS  = 20*1000; //20 seconds 
const int MAX_SAMPLES = 10; 
const int SAMPLES_PER_POINT = 10; //n readings per weight
const int SETTLE_TIME = 2*1000; //2 seconds  

double CALIBRATION_FACTOR = 0.0; 

HX711 scale;

enum Mode { CALIBRATE, RUN };
const Mode MODE = CALIBRATE;

void setup() {
  Serial.begin(115200);
  rtc_cpu_freq_config_t config;

  //slow down the esp32 processor 
  setCpuFrequencyMhz(80);

  //initiate the load cell 
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_CLK_PIN);

  if (MODE == RUN) {
    if (CALIBRATION_FACTOR == 0.0) {
      Serial.println("Set CALIBRATION_FACTOR first.");
      while (true) delay(1000);
    }
    scale.set_scale(CALIBRATION_FACTOR); 
    scale.tare();
    Serial.println("time_ms,tension");  // CSV header
  }
}

bool readLine(String &out, unsigned long timeoutMs) {
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    if (Serial.available()) { //checks if the user has input anything 
      out = Serial.readStringUntil('\n');
      out.trim(); //directly modifies the input string, removing leading/trailing whitespaces 
      return true;
    }
    delay(10);
  }
  return false;   // timed out
}

/*
float parsedNum; 

bool numberDetected(double &userInput, unsigned long timeoutMs) {
  char** msgType; 
  if (readLine(&userInput, timeoutMs)) {
    parsedNum = strtof(&userInput, msgType); 
    if (msgType == "str" && parsedNum == 0.0) {
      Serial.println("No numerical input detected."); 
      return false; 
    }
    return true; 
  }
  return false; 
}
*/

// Returns true and fills 'value' if 'text' is a positive number like "250" or "12.5"
bool parseWeight(const String &text, double &value) {
  char *end;                                    // strtod points this at the first character it couldn't use
  double parsed = strtod(text.c_str(), &end);

  if (end == text.c_str() || *end != '\0') {    // nothing converted, or junk after the number ("12abc")
    return false;
  }
  if (parsed <= 0) {                            // reject 0 and negatives
    return false;
  }
  value = parsed;
  return true;
}

void tareScale() {
  scale.set_scale();   
  delay(1000);                    
  scale.tare();
}

double getCalibrationFactor(double knownWeights[], double readings[]) {

  double totReadings = 0.0; 
  double totKnownWeights = 0.0; 

  for (int n = 0; n < MAX_SAMPLES && knownWeights[n] != 0; n++) {
    totReadings += readings[n]; 
    totKnownWeights += knownWeights[n]; 
  }

  return totReadings/totKnownWeights; 

}

bool runCalibration() {

  double knownWeights[MAX_SAMPLES] = {0}; 
  double readings[MAX_SAMPLES] = {0}; 
  String userLine; 
  int nWeights = 0; 
  double knownWeight; 
  double reading; 

  if (!scale.wait_ready_timeout(2000)) {
    Serial.println("HX711 not found.");
    delay(1000);
    return false;                          // try again
  }

  Serial.println("Remove all weight from the sensor, then press Enter."); 
  if (!readLine(userLine, INPUT_TIMEOUT_MS)) {
    Serial.println("Timed out. Calibration cancelled.");
    return false;
  }
  tareScale(); 
  Serial.println("Hang a weight, then type its value (any unit, e.g. grams).");
  Serial.println("At any time, type 'cancel', 'undo', or 'done'."); 

  while(true) {

    if (nWeights > MAX_SAMPLES) {
      Serial.println("Max number of samples acquired. Calibration completed."); 
      CALIBRATION_FACTOR = getCalibrationFactor(knownWeights, readings); 
      return true; 
    }

    Serial.print("Weight #"); 
    Serial.print(nWeights); 

    //Make sure the user is still present 
    if (!readLine(userLine, INPUT_TIMEOUT_MS)) {
      Serial.println("Timed out. Calibration cancelled.");
      return false;
    }

    //check if the user has typed 'cancel'
    if (userLine.equalsIgnoreCase("cancel")) {
      Serial.println("Calibration cancelled.");
      return false;
    }

    //check if the user has typed 'undo' 
    if (userLine.equalsIgnoreCase("undo")) {
      if (nWeights > 0) {
        nWeights--;
        Serial.println("Removed the last data point.");
      } else {
        Serial.println("Nothing to undo.");
      }
      continue;
    }

    //check if the user typed 'done' 
    if (userLine.equalsIgnoreCase("done")) {
      if (nWeights == 0) {
        Serial.println("Program terminating with 0 data points."); 
        return false; 
      }
      CALIBRATION_FACTOR = getCalibrationFactor(knownWeights, readings); 
      Serial.print("Program finished. Calibration factor = "); 
      Serial.println(CALIBRATION_FACTOR); 
      return true; 

    }

    //if the user input a number 
    if (parseWeight(userLine, knownWeight)) {

      Serial.println("Hold still."); 
      delay(SETTLE_TIME); 
      reading = scale.get_units(SAMPLES_PER_POINT);
      Serial.print("Reading = ");  
      Serial.println(reading); 
      Serial.print("Reading/weight = "); 
      Serial.println(reading/knownWeight); 

      knownWeights[nWeights] = knownWeight; 
      readings[nWeights] = reading; 
      nWeights++; 

    }
    else {
      Serial.println("Enter a positive number, or 'cancel', 'undo', 'done'.");
    }

  }
                           
}

void runTest() {

  if (scale.is_ready()) {
    Serial.print(millis());
    Serial.print(',');
    Serial.println(scale.get_units(1), 3);
  }

}

void loop() {

  if (MODE == CALIBRATE) {
    runCalibration();   
  }

  else {
    runTest();
  }

}

