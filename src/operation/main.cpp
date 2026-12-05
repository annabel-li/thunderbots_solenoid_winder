//from Thomas's repo: 

#include <math.h>
#include <Arduino.h>

// pin definitions
const byte LEFTPIN = 14;
const byte RIGHTPIN = 2;
const byte BACKPIN = 3;
const byte ENTERPIN = 4;
const byte LEADPIN = 7;
const byte LEADDIRPIN = 8;
const byte CHUCKPIN = 5;
const byte CHUCKDIRPIN = 6;
const byte MS1 = 9;
const byte MS2 = 10;
const byte MS3 = 11;


const int DELAY = 500;
const double WLX = 2.0;

byte move_state = 0;
byte move_state_last = 1;
byte ent_state = 0;
byte ent_state_last = 0;
byte back_state = 0;
byte back_state_last = 0;

byte program_state = 0;
byte program_state_last = 0;

int rawCount = 0;
int totalCount = 0;
//int cSpeed = 300; //ms of step pulse for chuck
//int lSpeed = 100; //ms of step pulse for lead
//int cOffset = 1200 - 2*cSpeed;
//int lOffset = 400 - 2*lSpeed;

int lSpeed = 300;
int lOffset = 1200 - 2*lSpeed;
int cSpeed = 100; 
int cOffset = 400 - 2*cSpeed; 

byte followerStepIndex = 0;
byte wireGaugeRatio = 5;


//added after flipping the motors: 
long jogChuckSteps = 0, jogLeadSteps = 0;
//--------------


double l, P0, d, n, wrwl, NT, lT, nl;

struct calcOut {
    double wrwl;
    double NT;
    double lT;
    double nl;
};

struct calcOut calcPreamble(double l, double P0, double d, int n)
{
  
  double wrwl, NT, lT, nl;
  double pi = 3.14159;
  struct calcOut result;
  
  result.nl = l/d;
  result.NT = n/nl;
  
  int NT_floor = floor(NT);
  
  double sum, partial;
  sum = double(NT_floor)*(P0 + pi*d*(1.0 + sqrt(3.0)/2.0)*((double(NT_floor)+1.0)/2.0 - 1));
  partial = (NT - NT_floor)*nl*(P0 + pi*d*(1 +  sqrt(3.0)/2.0*NT));        
  
  result.lT = sum + partial;
  
  result.wrwl = 1.0/(WLX*d);
  
  return result;
}
  
void step(byte pin, int ms, int offset){
  digitalWrite(pin,HIGH);
  delayMicroseconds(ms);
  digitalWrite(pin,LOW);
  delayMicroseconds(ms);
  delayMicroseconds(offset);
}

// ---------------------- Testing for automatic back and forth across the solenoid 

// ---------------------------------------------------------------------------
// Automatic layer winding with layer reversal, controlled from the Serial Monitor.
//
// Paste everything in this file ABOVE setup(), in the same file as your step()
// function and pin constants. Then add the 3 lines shown at the bottom to the
// top of loop().
//
// Serial Monitor settings: 9600 baud, line ending = "Newline".
//
// Commands (type the word and press Enter):
//   start       start winding from the current carriage position
//   stop        abort winding
//   pause       pause winding (motors stay powered)
//   resume      continue after a pause
//   layers N    set the number of layers, e.g.  layers 4
//   help        list the commands
// The BACK button also stops winding.
// ---------------------------------------------------------------------------

// ---- automatic winding settings ----
const double LEAD_MM_PER_REV   = 25.00;   // lead screw travel per screw revolution. 10mm seems to be ok? 
const long   STEPS_PER_REV     = 3200;   // 200 steps x 16 microsteps (same for both motors)
const double WINDING_LENGTH_MM = 32.0;   // width of the winding area on the bobbin
const byte   FIRST_LAYER_DIR   = HIGH;   // lead direction for layer 1 (flip to LOW if it goes the wrong way)
float lastShownTurns = -1;
int totalLayers = 10;                     // change with the "layers N" command

// ---- serial commands ----
enum Cmd { CMD_NONE, CMD_START, CMD_STOP, CMD_PAUSE, CMD_RESUME };

String cmdBuf = "";

// Non-blocking: collects typed characters and returns a command once Enter is pressed.
Cmd readCommand()
{
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { cmdBuf += c; continue; }

    String line = cmdBuf;
    cmdBuf = "";
    line.trim();
    line.toLowerCase();

    if (line == "start")  return CMD_START;
    if (line == "stop")   return CMD_STOP;
    if (line == "pause")  return CMD_PAUSE;
    if (line == "resume") return CMD_RESUME;

    if (line.startsWith("layers ")) {
      int n = line.substring(7).toInt();
      if (n > 0) {
        totalLayers = n;
        Serial.print("Layers set to ");
        Serial.println(totalLayers);
      } else {
        Serial.println("Usage: layers 4");
      }
    }
    else if (line == "help") {
      Serial.println("Commands: start, stop, pause, resume, layers N, help");
    }
    else if (line.length() > 0) {
      Serial.println("Unknown command. Type help.");
    }
  }
  return CMD_NONE;
}

const unsigned long LAYER_TIME_MS = 20*1000;   // how long each layer runs before the lead reverses

void autoWind()
{
  const double leadPerChuckStep = d / LEAD_MM_PER_REV;

  byte leadDir = FIRST_LAYER_DIR;
  digitalWrite(CHUCKDIRPIN, HIGH);

  Serial.println("Auto winding started. Commands: pause, stop (or press BACK).");

  for (int layer = 1; layer <= totalLayers; layer++)
  {
    digitalWrite(LEADDIRPIN, leadDir);
    long chuckDone = 0;
    long leadDone  = 0;
    unsigned long layerStart = millis();

    while (millis() - layerStart < LAYER_TIME_MS)
    {
      Cmd c = readCommand();
      if (c == CMD_STOP || digitalRead(BACKPIN) == LOW) {
        Serial.println("Stopped.");
        return;
      }
      if (c == CMD_PAUSE) {
        unsigned long pausedAt = millis();
        Serial.println("Paused. Type resume or stop.");
        while (true) {
          Cmd p = readCommand();
          if (p == CMD_RESUME) { Serial.println("Resumed."); break; }
          if (p == CMD_STOP || digitalRead(BACKPIN) == LOW) {
            Serial.println("Stopped.");
            return;
          }
        }
        layerStart += millis() - pausedAt;   // don't count the time spent paused
      }

      step(CHUCKPIN, cSpeed, cOffset);
      chuckDone++;

      long leadWanted = (long)(chuckDone * leadPerChuckStep);
      while (leadDone < leadWanted) {
        step(LEADPIN, lSpeed, lOffset);
        leadDone++;
      }
    }

  Serial.print("Layer ");
  Serial.print(layer);
  Serial.print(" done after ");
  Serial.print(millis() - layerStart);
  Serial.print(" ms, chuck steps = ");
  Serial.println(chuckDone);

    leadDir = (leadDir == HIGH) ? LOW : HIGH;
  }

  Serial.println("Done.");
}

// -----------------------





void setup()
{
  pinMode(LEFTPIN, INPUT_PULLUP);
  pinMode(RIGHTPIN, INPUT_PULLUP);
  pinMode(BACKPIN, INPUT_PULLUP);
  pinMode(ENTERPIN, INPUT_PULLUP);
  pinMode(CHUCKPIN, OUTPUT);
  pinMode(CHUCKDIRPIN,OUTPUT);
  pinMode(LEADPIN, OUTPUT);
  pinMode(LEADDIRPIN, OUTPUT);
  pinMode(MS1,OUTPUT);
  pinMode(MS2,OUTPUT);
  pinMode(MS3,OUTPUT);
  

  l = 400; //millimeters
  P0 = 650;
  d = 0.914;
  n = 10;

  Serial.begin(9600);

  digitalWrite(MS1,HIGH);
  digitalWrite(MS2,HIGH);
  digitalWrite(MS3,HIGH);
}


void loop()
{
  move_state = (1-digitalRead(LEFTPIN))+(1-digitalRead(RIGHTPIN))*2; // 1 = left button press, 2 = right button press
  ent_state = 1-digitalRead(ENTERPIN); 
  back_state = 1-digitalRead(BACKPIN);

  if (readCommand() == CMD_START) {
    autoWind();
  }


  switch (program_state)
  {
    ///==========================================STATE 0: JOG=======================================================================
    case 0:
    digitalWrite(CHUCKDIRPIN,HIGH);

    if(move_state){
      if(move_state == 1) digitalWrite(LEADDIRPIN,LOW);
      if(move_state == 2) digitalWrite(LEADDIRPIN,HIGH);

      if(ent_state){
        // ENTER held: move the director only
        for(int i = 0; i < 50; i++) step(LEADPIN, lSpeed, lOffset);
      }
      else{
        // bobbin turns; director advances one wire diameter per bobbin revolution
        for(int i = 0; i < 250; i++){
          step(CHUCKPIN, cSpeed, cOffset);
          jogChuckSteps++;
          long wanted = (long)(jogChuckSteps * (d / LEAD_MM_PER_REV));
          while(jogLeadSteps < wanted){
            step(LEADPIN, 5, 0);
            jogLeadSteps++;
          }
        }
        rawCount++;
      }
    }

    float turns = (float)rawCount / 4.0;
    if (turns != lastShownTurns) {
      Serial.print(turns);
      Serial.println(" turns");
      lastShownTurns = turns;
    }
    
    break;

    ///====================================STATE 1: Test buttons~~~=============================================
    case 1:


    if(move_state){
      if(move_state == 1) digitalWrite(LEADDIRPIN,LOW);
      if(move_state == 2) digitalWrite(LEADDIRPIN,HIGH);

      for(int i = 0; i < 40; i++){
        step(LEADPIN,lSpeed, lOffset);
      }
      
    }


    /*
    if(move_state != move_state_last && move_state == 0){
      move_state_last = move_state;
    }
    */

    /*
    byte left = digitalRead(LEFTPIN);
    byte right = digitalRead(RIGHTPIN);
    byte back = digitalRead(BACKPIN);
    byte enter = digitalRead(ENTERPIN);
    
    Serial.print("Left Button: ");
    Serial.println(left);
    Serial.print("Right Button: ");
    Serial.println(right);
    Serial.print("Back Button: ");
    Serial.println(back);
    Serial.print("Enter Button: ");
    Serial.println(enter);

    Serial.print("move_state: ");
    Serial.println(move_state);

    Serial.print("ent_state: ");
    Serial.println(ent_state);
    delay(1000);
    */
    break;

    ///===================================CASE 2: Jog Lead===============================
    case 2:

    if(move_state){
      if(move_state == 1) digitalWrite(CHUCKDIRPIN,LOW);
      if(move_state == 2) digitalWrite(CHUCKDIRPIN,HIGH);

      for(int i = 0; i < 40; i++){
        step(CHUCKPIN,cSpeed,cOffset);
      }
      
    }

    if(ent_state) {
      if(cSpeed > 300) cSpeed--;
      delay(10);
    }
    else if(back_state){
      cSpeed++;
      delay(10);
    }
    Serial.println(cSpeed);

    break;

  //============================= CASE 3: chuck step / rotation test ==============================
    case 3:
    if(move_state){
      if(move_state == 1){

      }
      for(int i = 0; i < 200; i++){
        step(LEADPIN,lSpeed,lOffset);
      }
      delay(1000);
    }


    break;
  }

  
}

