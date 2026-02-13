#include <EEPROM.h>

// EEPROM addresses for settings
#define EEPROM_BRIGHTNESS_ADDR 0
#define EEPROM_GAMMA_ADDR 1

float BRIGHTNESS = 0.1;
float GAMMA = 1.9;

float gammaValues[256];

float getGamma(int value) {
  float normalizedInput = (float)value / 255.0;
  float correctedValue = pow(normalizedInput, GAMMA) * BRIGHTNESS;
	return correctedValue;
}

void saveSettings() {
  EEPROM.write(EEPROM_BRIGHTNESS_ADDR, BRIGHTNESS * 255);
  EEPROM.write(EEPROM_GAMMA_ADDR, (GAMMA - 1) * 255 / 2);
}

void loadSettings() {
  int brightness_read = EEPROM.read(EEPROM_BRIGHTNESS_ADDR);
  int gamma_read = EEPROM.read(EEPROM_GAMMA_ADDR);
  
  if (brightness_read >= 0 && brightness_read <= 255) {
    BRIGHTNESS = brightness_read / 255.0;
  }
  
  if (gamma_read >= 0 && gamma_read <= 255) {
    GAMMA = 1 + (gamma_read / 255.0) * 2;
  }
  
  // Update gamma lookup table
  for(int i=0; i<256; i++) gammaValues[i] = getGamma(i);
}