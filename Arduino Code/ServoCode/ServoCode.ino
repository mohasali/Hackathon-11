#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h> 
#include <ESP32Servo.h>

#define WIFI_CHANNEL 11

const int T_MOVE  = 315;
const int T_BRAKE = 40;
const int STOP_PWM = 90; 
const int LOCKED_ANGLE = 10; 
const int OPEN_ANGLE = 100;

Servo indexer; 
Servo latch;   

uint8_t c3Address[] = {0x0C, 0x4E, 0xA0, 0x31, 0x20, 0xF0}; 

typedef struct struct_message {
    int slot;
} struct_message; 

struct_message incomingOrder;

void moveOneSlot(bool forward) {
  int moveDir = forward ? 0 : 180; 
  int brakeDir = forward ? 180 : 0; 

  indexer.write(moveDir); 
  delay(T_MOVE); 
  indexer.write(brakeDir); 
  delay(T_BRAKE); 
  indexer.write(STOP_PWM); 
  delay(200); 
}

void dispenseSequence(int targetSlot) {
  if (targetSlot <= 1) return; 

  Serial.print("Executing Dispense for Slot: "); 
  Serial.println(targetSlot); 

  for(int i = 0; i < (targetSlot - 1); i++) {
    moveOneSlot(true); 
  }

  latch.write(OPEN_ANGLE); 
  delay(2000); 
  latch.write(LOCKED_ANGLE); 
  delay(500); 

  for(int i = 0; i < (targetSlot - 1); i++) {
    moveOneSlot(false); 
  }
  Serial.println("Returned Home."); 

  uint8_t statusMsg = 1; 
  esp_now_send(c3Address, &statusMsg, sizeof(statusMsg));
}

void onDataRecv(const esp_now_recv_info_t * recv_info, const uint8_t *incomingData, int len) {
  memcpy(&incomingOrder, incomingData, sizeof(incomingOrder)); 
  Serial.print("Received Order for Slot: "); 
  Serial.println(incomingOrder.slot); 
  
  dispenseSequence(incomingOrder.slot); 
}

void setup() {
  Serial.begin(115200);
  
  indexer.attach(13, 500, 2400); 
  latch.attach(14, 500, 2400); 
  latch.write(LOCKED_ANGLE); 

  WiFi.mode(WIFI_STA); 
  
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  if (esp_now_init() != ESP_OK) { 
    Serial.println("Error initializing ESP-NOW"); 
    return; 
  }
  
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, c3Address, 6);
  peerInfo.channel = WIFI_CHANNEL;
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  esp_now_register_recv_cb(onDataRecv); 
  Serial.println("Brawn Node Sync'd. Waiting for Brain..."); 
}

void loop() {
}