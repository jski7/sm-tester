#include <MatrixHardware_Teensy4_ShieldV5.h>
#include <SmartMatrix.h>

#define _RGB 3
#define DISPLAY_MEMORY_SIZE WW* HH* _RGB

char packetBuffer[DISPLAY_MEMORY_SIZE + 500];

#include <MiniQOI.h>
#include "FastCRC.h"
FastCRC32 CRC32;

#define COLOR_DEPTH 24

const uint16_t kMatrixWidth = WW;
const uint16_t kMatrixHeight = HH;
const uint8_t kRefreshDepth = 36;
const uint8_t kDmaBufferRows = 4;

#ifdef HM
  const uint8_t kPanelType = SM_PANELTYPE_HUB75_16ROW_32COL_MOD4SCAN;
  const uint8_t kBackgroundLayerOptions = (SM_HUB75_OPTIONS_C_SHAPE_STACKING);
#else
  #ifdef P5_64x128
    const uint8_t kPanelType = SM_PANELTYPE_HUB75_32ROW_MOD16SCAN;
    const uint8_t kBackgroundLayerOptions = (SM_HUB75_OPTIONS_C_SHAPE_STACKING);
  #else
    const uint8_t kPanelType = SM_PANELTYPE_HUB75_16ROW_32COL_MOD4SCAN_V4;
    const uint8_t kBackgroundLayerOptions = (SM_BACKGROUND_OPTIONS_NONE);
  #endif
#endif

const uint32_t kMatrixOptions = (SM_HUB75_OPTIONS_NONE);

SMARTMATRIX_ALLOCATE_BUFFERS(matrix, WW, HH, kRefreshDepth, kDmaBufferRows, kPanelType, kMatrixOptions);
SMARTMATRIX_ALLOCATE_BACKGROUND_LAYER(backgroundLayer, WW, HH, COLOR_DEPTH, kBackgroundLayerOptions);

// DMAMEM byte displayMemory[DISPLAY_MEMORY_SIZE];
byte qoiMemory[DISPLAY_MEMORY_SIZE * 2];
byte drawingMemory[DISPLAY_MEMORY_SIZE];  
// OctoWS2811 leds(H, displayMemory, drawingMemory, WS2811_800kHz, W, pinList);

void smartmatrix_Clear() {
  backgroundLayer.fillRectangle(0, 0, WW, HH, rgb24(0, 0, 0));
  backgroundLayer.swapBuffers();
}

void smartmatrix_Setup() {
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  matrix.setBrightness(BRIGHTNESS * 255);
}

void drawRect(int sx, int sy, int w, int h, rgb24 col) {
  backgroundLayer.fillRectangle(sx, sy, w, h, col);
}