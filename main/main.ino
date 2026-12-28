#include <Arduino.h>
#include <TM1637Display.h>

#define CLK 19
#define DIO 18
TM1637Display segDisplay(CLK, DIO);

// hardware pins
int tbtn1 = 4;

// settings 
int segBrightness = 2; // min 0 ; max 7

int shortPressTime = 10;
int longPressTime = 500; 

// draw
// 7seg
int segDisplayCurrentNum;
int segDisplayLastNum;

int segDisplayCurrentBright = 2;
int segDisplayLastBright;

bool segDisplayCurrentState = true;
bool segDisplayLastState;

// IO
// btns
unsigned long tbtn1Start = 0;
bool tbtn1State = false;
bool tbtn1WasReleased = true;


void setup() {

  pinMode(tbtn1, INPUT);
  Serial.begin(115200);

}

void loop() {

  if(digitalRead(tbtn1) == HIGH) {
    
    if ( !tbtn1State ) {
    
      tbtn1Start = millis();
      tbtn1State = true;
      tbtn1WasReleased = false;
    }
  }
  if(digitalRead(tbtn1) == LOW && tbtn1State && !tbtn1WasReleased){
    if(millis() - tbtn1Start >= longPressTime) { //long press
      
      if (segDispON) {segDispON = false;}
      else if (!segDispON) {segDispON = true;}
    }
    
    else if(millis() - tbtn1Start >= shortPressTime) { // short press

      if(segBrightness < 7) { segBrightness++; }
      else { segBrightness = 0; }
    }

    tbtn1State = false;
    tbtn1WasReleased = true;
  }

  if (segDisplayLastNum != segDisplayCurrentNum) { // check if there was a change of the display
    segDisplay.showNumberDec(segDisplayCurrentNum, false);
    segDisplayLastNum = segDisplayCurrentNum;
  }
  if (segDisplayLastBright != segDisplayCurrentBright) { // check if there was a change of the display brightness 
    segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState);
    segDisplayLastBright = segDisplayCurrentBright;
  }
  else if (segDisplayLastState != segDisplayCurrentState) { // check if there was a change of the display on/off state
    segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState);
    segDisplayLastState = segDisplayCurrentState;
  }
  
}