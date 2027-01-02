#include <Arduino.h>
#include <TM1637Display.h>
#include <NimBLEDevice.h>

#define CLK 19
#define DIO 18
TM1637Display segDisplay(CLK, DIO);


NimBLEUUID bulkSvc("9eae1000-9d0d-48c5-aa55-33e27f9bc533");
NimBLEUUID bulkChr("9eae1001-9d0d-48c5-aa55-33e27f9bc533");
NimBLEUUID liveSvc("d85ef000-168e-4a71-aa55-33e27f9bc533");
NimBLEUUID liveTip("d85ef001-168e-4a71-aa55-33e27f9bc533");

// hardware pins
int tbtn1 = 4;

// settings 
int segBrightness = 2; // min 0 ; max 7
int oledBrightnes = 100;

int aminationScale;

int shortPressTime = 10;
int longPressTime = 500; 

// draw
// 7seg
int segDisplayCurrentNum;
int segDisplayLastNum; 

// oled
int pairAminDur;
int pairAminState;
unsigned long pairLastUpdate

// Collon
uint8_t segDisplayCollon;
uint8_t segDisplayLastCollon;

int segDisplayColAnimDur = 1000;
unsigned long segDisplayLastRefresh = 0;

int segDisplayCurrentBright = 2;
int segDisplayLastBright;

bool segDisplayCurrentState = true;
bool segDisplayLastState;

// BLE
const int tipIndex = 0;
int TempPollRate = 400;
bool pairing = false;
bool hasBLEAddr = false;
bool usingBulk = true;
bool haveCand = false;
int bestRssi = -127;
unsigned long pairStart = 0;
unsigned long lastPoll = 0;
volatile bool doConnect = false;
NimBLEAddress bestAddr;
NimBLEAddress finalAddr;
NimBLEClient* client = nullptr;
NimBLERemoteCharacteristic* tempChr = nullptr;

// iron
bool isHeating = true;
int minHeatingRange = 10;
int ironTipTemp = 6969;
bool isIronConnected = false;
unsigned long lastHeatCheck = 0;
int lastHeatTemp = 0;
int heatCheckInt = 1000;

// IO
// btns
unsigned long tbtn1Start = 0;
bool tbtn1State = false;
bool tbtn1WasReleased = true;

uint32_t readLe32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

class ScanCB : public NimBLEScanCallbacks { // check if pinecil and a good kandidate
  void onResult(const NimBLEAdvertisedDevice* d) override {
    std::string name = d->getName();
    bool isIron = name.find("Pinecil") != std::string::npos ||
                  name.find("IronOS") != std::string::npos ||
                  d->isAdvertisingService(bulkSvc) ||
                  d->isAdvertisingService(liveSvc);

    if (pairing) {
      if (!isIron) return;
      int rssi = d->getRSSI();
      if (!haveCand || rssi > bestRssi) {
        bestRssi = rssi;
        bestAddr = d->getAddress();
        haveCand = true;
      }
      return;
    }

    if (hasBLEAddr && d->getAddress() == finalAddr) {
      doConnect = true;
      NimBLEDevice::getScan()->stop();
    }
  }
};

class ClientCB : public NimBLEClientCallbacks { //if it disconnects
  void onDisconnect(NimBLEClient*, int) override {
    tempChr = nullptr;
  }
};

bool connectIron() {  // connects to iron
  NimBLEScan* scan = NimBLEDevice::getScan();
  if (scan->isScanning()) scan->stop();

  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(new ClientCB(), false);
  }
  if (!client->connect(finalAddr)) return false;

  tempChr = nullptr;
  if (auto* svc = client->getService(bulkSvc)) {
    tempChr = svc->getCharacteristic(bulkChr);
    usingBulk = (tempChr != nullptr);
  }
  if (!tempChr) {
    if (auto* svc = client->getService(liveSvc)) {
      tempChr = svc->getCharacteristic(liveTip);
      usingBulk = false;
    }
  }
  if (!tempChr || !tempChr->canRead()) {
    client->disconnect();
    return false;
  }
  return true;
}



void triggerBLEPairing() {
  if (!pairing) {
    pairing = true;
    haveCand = false;
    bestRssi = -127;
    pairStart = millis();
    if (client && client->isConnected()) client->disconnect();
    NimBLEDevice::getScan()->start(0, false);
  }
}


void tryConnect(){
   
   if (doConnect) { // connects
    doConnect = false;
    if (!connectIron()) NimBLEDevice::getScan()->start(0, false);
  }
}

void tryPair(){
  if (pairing && millis() - pairStart >= 4000) {
    pairing = false;
    NimBLEDevice::getScan()->stop();
    if (haveCand) {
      finalAddr = bestAddr;
      hasBLEAddr = true;
      doConnect = true;
    }
  }
}

void fetchTemp(){
  if (client && client->isConnected() && tempChr && millis() - lastPoll >= TempPollRate) { // fetch the Temp
    lastPoll = millis();
    NimBLEAttValue val = tempChr->readValue();
    if (val.size() >= 4) {
      float tip = (float)readLe32(val.data() + (usingBulk ? tipIndex * 4 : 0));
      
      ironTipTemp = tip;
    }
  } else if (hasBLEAddr && !pairing && !doConnect && !(client && client->isConnected())) {
    if (!NimBLEDevice::getScan()->isScanning()) NimBLEDevice::getScan()->start(0, false);
  }
  if (client && client->isConnected()) {
    isIronConnected = true;
  }
  else {
    isIronConnected = false;
  }
}

void checkHeating(){
  if(client && client->isConnected() && tempChr) {
    if (millis() - lastHeatCheck >= heatCheckInt) {
      int delta = ironTipTemp - lastHeatTemp; 
      if (delta >= minHeatingRange ) {
        isHeating = true;
      }
      else if(delta <= minHeatingRange) {
        isHeating = false;
      }
      Serial.println(delta);
      lastHeatCheck = millis();
      lastHeatTemp = ironTipTemp;
    }
  }
  else {
    isHeating = false;
  }
}
void setup() {

  pinMode(tbtn1, INPUT);
  Serial.begin(115200);
  NimBLEDevice::init("ESP32-Pinecil"); // BLE
  auto* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(new ScanCB(), false);
  scan->setActiveScan(true);

  segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState); // for testing the displays (will add test stuff the the other kinds too)
  segDisplay.showNumberDec(8888, false);
  delay(1000);

}// Serial.printf("%.1f C\n", tip);

void loop() {

  // BLE and Temp(Iron)
  tryPair();
  tryConnect();
  fetchTemp();
  segDisplayCurrentNum = ironTipTemp;
  checkHeating();


  // Input (buttons)
  if(digitalRead(tbtn1) == HIGH) {
    
    if ( !tbtn1State ) { // btn was pressed down 
    
      tbtn1Start = millis();
      tbtn1State = true;
      tbtn1WasReleased = false;
    }
  }
  if(digitalRead(tbtn1) == LOW && tbtn1State && !tbtn1WasReleased){
    if(millis() - tbtn1Start >= longPressTime) { // long press
      
      triggerBLEPairing();
      //if (segDisplayCurrentState) {segDisplayCurrentState = false;} // turn display on/off
      //else if (!segDisplayCurrentState) {segDisplayCurrentState = true;}
    }
    
    else if(millis() - tbtn1Start >= shortPressTime) { // short press

      if(segDisplayCurrentBright < 7) { segDisplayCurrentBright++; } // cycle brightness
      else { segDisplayCurrentBright = 0; }
    }

    tbtn1State = false;
    tbtn1WasReleased = true;
  }

  // Display
  if (isHeating){
    if (millis() - segDisplayLastRefresh >= syegDisplayColAnimDur ) {
      if(segDisplayCollon == 0b01000000) {
        segDisplayCollon = 0b00000000;
      }
      else if(segDisplayCollon == 0b00000000) {
        segDisplayCollon = 0b01000000;
      }
      segDisplayLastRefresh = millis();
    }
  }
  else if (!isHeating){
    segDisplayCollon = 0b00000000;
  }

  if (segDisplayLastNum != segDisplayCurrentNum) { // check if there was a change of the display
    segDisplay.showNumberDecEx(segDisplayCurrentNum, segDisplayCollon, false);
    segDisplayLastNum = segDisplayCurrentNum;
    segDisplayLastCollon = segDisplayCollon;
  }
  if (segDisplayLastBright != segDisplayCurrentBright) { // check if there was a change of the display brightness 
    segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState);
    segDisplayLastBright = segDisplayCurrentBright;
  }
  if (segDisplayLastState != segDisplayCurrentState) { // check if there was a change of the display on/off state
    segDisplay.setBrightness(segDisplayCurrentBright, segDisplayCurrentState);
    segDisplayLastState = segDisplayCurrentState;
    segDisplay.showNumberDecEx(segDisplayCurrentNum, segDisplayCollon, false); // for refreshing the display
  }
  if (segDisplayCollon != segDisplayLastCollon) { // check Collon
    segDisplay.showNumberDecEx(segDisplayCurrentNum, segDisplayCollon, false);
    segDisplayLastCollon = segDisplayCollon;
  }


}