#include <SPI.h>
// #include <Adafruit_GFX.h>

#define VERSION "V6.02 16-06-2025"

// MATRIX
#define BRIGHTNESS 1
#include "matrix.h"
#include "testmode.h"

// OTA
#define MASTER_WIDTH WW
#define MASTER_HEIGHT HH
#include <eth_ota.h>

#define sendMessage(prefix, value) \
  { \
    udp.beginPacket(remoteIp, remotePort); \
    udp.print(prefix); \
    udp.print(":"); \
    udp.print(value); \
    udp.endPacket(); \
  }

unsigned long packetCount = 0;
unsigned long frameCount = 0;
unsigned long lastPacket = 0;
unsigned long lastFrame = 0;
unsigned long packetNumber = 0;
unsigned long lastTime = 0;
unsigned long lastTimeFrame = 0;
bool test_request = false;
unsigned long test_request_time = 0;
#define TEST_REQUEST_TIMEOUT 5000  // 5 seconds timeout

#include "image.h"

void setup() {
  
  Serial.begin(115200);

  smartmatrix_Setup();
  setupEthernet();

  // Fps period counter
  lastTime = millis();

  // Wait for Ethernet to be connected - show test pattern
  while (Ethernet.linkStatus() == LinkOFF) {
    TESTMODE();
  }

  // Update localIp and remoteIp with the current DHCP-assigned IP
  localIp = Ethernet.localIP();
  remoteIp = Ethernet.gatewayIP();
  Serial.print("Using IP address: ");
  Serial.println(localIp);
  Serial.print("Using gateway IP address: ");
  Serial.println(remoteIp);
}

void loop() {
  sendPresencePacket();

  int packetSize = udp.parsePacket();
  int len = packetSize ? udp.read(packetBuffer, sizeof(packetBuffer)) : 0;

  unsigned long time = millis();

  if (len > 0) {
    char protocolVersion = packetBuffer[0];

    if (protocolVersion == 1) {  // from unicast
      packetNumber++;

      int result = processPacketUnicast(len, packetBuffer);
      if (result < 0) packetCount++;
      if (result == -1) frameCount++;
      lastTimeFrame = time;
    }

    if (protocolVersion == 2) {  // from broadcast
      packetNumber++;

      int result = processPacketBroadcast(len, packetBuffer);
      if (result < 0) packetCount++;
      if (result == -1) frameCount++;
      lastTimeFrame = time;
    }

    if (protocolVersion == 3) {  // from unicast, QOI
      packetNumber++;

      int result = processPacketUnicastQOI(len, packetBuffer);
      // if (result > 0) errorCount++;
      if (result < 0) packetCount++;
      if (result == -1) frameCount++;
      lastTimeFrame = time;
    }

    if (protocolVersion == '!') {
      packetBuffer[len] = 0;
      if (strcmp("SUMMON", packetBuffer + 1) == 0) {
        sendMessage("HELLO", localIp);
      }
    }

    // Handle test packet
    if (protocolVersion == 'T' && len >= 4 && strncmp(packetBuffer, "TEST", 4) == 0) {
      test_request = true;
      test_request_time = time;
      Serial.println("Test request received");
      drawRect(0, 0, 5, HH, rgb24(0, 0, 30));
      backgroundLayer.swapBuffers();
      delay(1000);
    }
    
    // Handle brightness packet
    if (len >= 11 && strncmp(packetBuffer, "BRIGHTNESS:", 11) == 0) {
      int value = atoi(packetBuffer + 11);
      if (value >= 0 && value <= 255) {
        matrix.setBrightness(value);
        Serial.print("Set brightness to: ");
        Serial.println(value);
      }
    }

  } else {
    if (time - lastTimeFrame > 100) {
      TESTMODE();
    }
  }

  // Check test request timeout
  if (test_request && (time - test_request_time > TEST_REQUEST_TIMEOUT)) {
    test_request = false;
    Serial.println("Test request timed out");
    drawRect(0, 0, 5, HH, rgb24(0, 0, 0));  // Clear the blue line
    backgroundLayer.swapBuffers();
  }

  if (time - lastTime > 1000) {
    int fps = (frameCount - lastFrame) * 1000 / (time - lastTime);
    sendMessage("FPS", fps);
    lastFrame = frameCount;

    int pps = (packetCount - lastPacket) * 1000 / (time - lastTime);
    // sendMessage("PPS", pps);
    lastPacket = packetCount;

    lastTime = time;
  }

  if (Ethernet.linkStatus() == LinkOFF) {
    smartmatrix_Clear();
    while (Ethernet.linkStatus() == LinkOFF) {
      updateConnectionStatus(false, ipIsConnected);
      TESTMODE();
    }
    updateConnectionStatus(true, ipIsConnected);
  }
}
