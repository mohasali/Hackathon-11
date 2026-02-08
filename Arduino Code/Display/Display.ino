#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "images.h"

const char* ssid = "Consensus";
const char* password = "password123";
const char* server_ip = "192.168.137.1"; 
const int server_port = 8080;
#define WIFI_CHANNEL 11 

#define TFT_SCK 6
#define TFT_MOSI 7
#define TFT_MISO -1
#define TFT_CS 5   
#define TFT_DC 4   
#define TFT_RST 10

#define C_BLACK   0x0000
#define C_WHITE   0xFFFF
#define C_GOLD    0xFEA0
#define C_RED     0xF800
#define C_GREY    0x7BEF

bool isMachineBusy = false;
uint8_t wroomAddress[] = {0xA0, 0xDD, 0x6C, 0x03, 0xEB, 0xC0}; // 

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, TFT_MISO);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true);
WebSocketsClient webSocket;

typedef struct struct_message { int slot; } struct_message;
struct_message dispenseCmd;

void drawIdleState() {
  gfx->fillScreen(C_BLACK);
  gfx->draw16bitRGBBitmap(0, 0, (uint16_t*)epd_bitmap_octo_man, 240, 240);
  gfx->println("READY...");
}

void drawRequestState(String name, int current, int total) {
  gfx->fillScreen(C_BLACK);
  float progress = (float)current / total;
  gfx->drawArc(120, 120, 100, 110, 0, 360, C_GREY);
  gfx->drawArc(120, 120, 100, 110, 0, (int)(progress * 360), C_GOLD);
  
  gfx->setCursor(60, 80);
  gfx->setTextColor(C_WHITE);
  gfx->setTextSize(2);
  gfx->println(name);
  
  gfx->setCursor(90, 120);
  gfx->setTextColor(C_GOLD);
  gfx->setTextSize(3);
  gfx->printf("%d/%d", current, total);
}

void onDataRecvFromWroom(const esp_now_recv_info_t * info, const uint8_t *data, int len) {
  if (data[0] == 1) { 
    isMachineBusy = false;
    webSocket.sendTXT("IDLE");
    drawIdleState();
  }
}

void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String data = String((char*)payload);
    
    // PROTOCOL: ActionChar,Param1,Param2,Param3
    // Example: T,Salim,3,5 (Tally update)
    // Example: D,3 (Dispense slot 3)
    // Example: S (Shame/Reject)
    
    char action = data.charAt(0);
    
    if (action == 'T') {
      int firstComma = data.indexOf(',');
      int secondComma = data.indexOf(',', firstComma + 1);
      int thirdComma = data.indexOf(',', secondComma + 1);
      
      String name = data.substring(firstComma + 1, secondComma);
      int count = data.substring(secondComma + 1, thirdComma).toInt();
      int total = data.substring(thirdComma + 1).toInt();
      
      drawRequestState(name, count, total);
    } 
    else if (action == 'D' && !isMachineBusy) {
      int firstComma = data.indexOf(',');
      int slotNum = data.substring(firstComma + 1).toInt(); 
      
      isMachineBusy = true;
      dispenseCmd.slot = slotNum;
      esp_now_send(wroomAddress, (uint8_t *) &dispenseCmd, sizeof(dispenseCmd));
      
      gfx->fillScreen(C_BLACK);
      gfx->fillCircle(120, 120, 80, C_GOLD);
      gfx->setCursor(60, 110);
      gfx->setTextColor(C_BLACK);
      gfx->setTextSize(2);
      gfx->println("DISPENSING");
    }
    else if (action == 'S') {
      gfx->fillScreen(C_BLACK);
      gfx->drawLine(60, 60, 180, 180, C_RED);
      gfx->drawLine(180, 60, 60, 180, C_RED);
      delay(3000);
      drawIdleState();
    }
  }
}

void setup() {
  Serial.begin(115200);
  gfx->begin();
  drawIdleState();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(onDataRecvFromWroom);
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, wroomAddress, 6);
    peerInfo.channel = WIFI_CHANNEL;
    esp_now_add_peer(&peerInfo);
  }

  webSocket.begin(server_ip, server_port, "/");
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(5000);
}

void loop() {
  webSocket.loop();
}