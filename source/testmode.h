int TEST_FILL = 0;
bool ipIsConnected = false;
bool linkIsConnected = false;

void updateConnectionStatus(bool link, bool ip) {
  linkIsConnected = link;
  ipIsConnected = ip;
}

// Color constants for status indicators
#define STATUS_BRIGHTNESS 50
#define STATUS_CONNECTED rgb24(STATUS_BRIGHTNESS, STATUS_BRIGHTNESS, STATUS_BRIGHTNESS)    // Green
#define STATUS_LINK_ONLY rgb24(0, 0, STATUS_BRIGHTNESS)    // Blue
#define STATUS_DISCONNECTED rgb24(STATUS_BRIGHTNESS, 0, 0) // Red
#define STATUS_OFF rgb24(0, 0, 0)                          // Black

rgb24 getStatusColor() {
  if (linkIsConnected && ipIsConnected) {
    return STATUS_CONNECTED;
  } else if (linkIsConnected) {
    return STATUS_LINK_ONLY;
  } else {
    return STATUS_DISCONNECTED;
  }
}

void TESTMODE() {
  rgb24 statusColor = getStatusColor();

  if (TEST_FILL == 0) {
    drawRect(0, 0, 0, HH, statusColor);
    drawRect(WW-1, 0, WW-1, HH, statusColor);
    TEST_FILL = 1;
  } else {
    drawRect(0, 0, 0, HH, STATUS_OFF);
    drawRect(WW-1, 0, WW-1, HH, STATUS_OFF);
    TEST_FILL = 0;
  }
  backgroundLayer.swapBuffers();
  delay(300);
}