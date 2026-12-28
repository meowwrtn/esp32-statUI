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

  segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState); // for testing the displays (will add test stuff the the other kinds too)
  segDisplay.showNumberDec(8888, false);
  delay(1000);

}

void loop() {

  if(digitalRead(tbtn1) == HIGH) {
    
    if ( !tbtn1State ) { // btn was pressed down 
    
      tbtn1Start = millis();
      tbtn1State = true;
      tbtn1WasReleased = false;
    }
  }
  if(digitalRead(tbtn1) == LOW && tbtn1State && !tbtn1WasReleased){
    if(millis() - tbtn1Start >= longPressTime) { // long press
      
      if (segDisplayCurrentState) {segDisplayCurrentState = false;} // turn display on/off
      else if (!segDisplayCurrentState) {segDisplayCurrentState = true;}
    }
    
    else if(millis() - tbtn1Start >= shortPressTime) { // short press

      if(segDisplayCurrentBright < 7) { segDisplayCurrentBright++; } // cycle brightness
      else { segDisplayCurrentBright = 0; }
      segDisplayCurrentNum = segDisplayCurrentBright; //temp test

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
  if (segDisplayLastState != segDisplayCurrentState) { // check if there was a change of the display on/off state
    segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState);
    segDisplayLastState = segDisplayCurrentState;
    segDisplay.showNumberDec(segDisplayCurrentNum, false); // for refreshing the display
  }
  
}