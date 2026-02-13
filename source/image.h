int packetCountInCurrentFrame = 0;

int processCompressed() {
  struct transmissionData {
    byte bufLength[2];
    byte lengthTest;
    byte padding;  // always 0, also used for alignment
    uint32_t crc;
  } tData;
  memcpy(&tData, qoiMemory, 8);

  word bufferIndex = 0;
  word bufferLength = tData.bufLength[1] << 8 | tData.bufLength[0];
  byte lengthTest = tData.bufLength[0] ^ tData.bufLength[1] ^ 0x55;
  if (lengthTest != tData.lengthTest || tData.padding != 0) return 15;
  byte* incomingMemory = qoiMemory + 8;
  uint32_t crc = CRC32.crc32((uint8_t*)incomingMemory, bufferLength);
  if (crc != tData.crc) return 35;

  mQOI::Descriptor desc;
  uint32_t imgW, imgH;
  while (!desc.done() && bufferIndex < bufferLength) {
    desc.push(incomingMemory[bufferIndex++]);
  }

  uint8_t errn = desc.verify(&imgW, &imgH);
  if (errn) {
    sendMessage("QOI_ERROR", errn);
    if (errn == 1) {
      sendMessage("Buffer length", bufferLength);
      sendMessage("asd", sizeof tData);
      // Serial.print("\r\nMagic:");
      // Serial.write(incomingMemory[0]);
      // Serial.write(incomingMemory[1]);
      // Serial.write(incomingMemory[2]);
      // Serial.write(incomingMemory[3]);
      // Serial.println("");
    }
    return 40;
  }
  if (imgW != WW) return 41;
  if (imgH != HH) return 42;

  mQOI::Decoder dec(imgW * imgH);
  volatile mQOI::RGBA* px;

  long unsigned int index = 0;
  while (!dec.done() && bufferIndex < bufferLength) {
    dec.push(incomingMemory[bufferIndex++]);
    while ((px = dec.pop()) != NULL) {
      if (index + 3 <= DISPLAY_MEMORY_SIZE) {
        if (!(px->r == 0 && px->g == 255 && px->b == 0)) {
          
          #ifdef HM
          int x = (index/3) / HH;
          int y = (index/3) % HH;
          // Mirror the bottom half vertically and horizontally
          if (y >= HH/2) {
            y = HH - 1 - (y - HH/2);
            x = WW - 1 - x;
          }
          #else
          int x = (index/3) / HH;
          int y = (index/3) % HH;
          #endif


          // int x = (index/3) / W;
          // int y = (index/3) % W;

          backgroundLayer.drawPixel(x, y, rgb24(px->g, px->r, px->b));
          // backgroundLayer.drawPixel(x+64, y, rgb24(px->g, px->r, px->b));
          // backgroundLayer.drawPixel(x+128, y, rgb24(px->g, px->r, px->b));
          // drawingMemory[index + 0] = px->r;
          // drawingMemory[index + 1] = px->g;
          // drawingMemory[index + 2] = px->b;
        }
      }
      index += 3;
    }
  }

  if (index != DISPLAY_MEMORY_SIZE) {
    sendMessage("INDEX_MISMATCH", index);
    sendMessage("DRAWING_MEMORY_SIZE", DISPLAY_MEMORY_SIZE);
    return 50;
  }

  return 0;
}


int processPacketUnicastQOI(int len, char* packetBuffer) {
  uint16_t from = *(uint16_t*)(packetBuffer + 1);
  uint16_t to = *(uint16_t*)(packetBuffer + 3);
  char* data = packetBuffer + 5;
  int dataLength = to - from;

  if (to < from) {
    sendMessage("RETURN", 2);
    return 2;
  }
  if (to > sizeof qoiMemory) {
    sendMessage("RETURN", 3);
    return 3;
  }
  if (dataLength != len - 5) {
    sendMessage("RETURN", 4);
    sendMessage("DATALENGTH", dataLength);
    sendMessage("LEN", len);
    return 4;
  }

  if (from == 0 && to == 0) {
    int ret = processCompressed();
    if (ret) {
      sendMessage("RETURN", ret);
      sendMessage("READY", packetCountInCurrentFrame);
      packetCountInCurrentFrame = 0;
      return ret;
    } else {

      backgroundLayer.swapBuffers();
      sendMessage("READY", packetCountInCurrentFrame);
      packetCountInCurrentFrame = 0;
      return -1;
    }
  } else {
    memcpy(qoiMemory + from, data, dataLength);
    packetCountInCurrentFrame++;
    return -2;
  }
}














// previously used packet processors

int processPacketUnicast(int len, char* packetBuffer) {
  uint16_t from = *(uint16_t*)(packetBuffer + 1);
  uint16_t to = *(uint16_t*)(packetBuffer + 3);
  char* data = packetBuffer + 5;
  int dataLength = to - from;

  if (to < from) {
    sendMessage("RETURN", 20);
    return 20;
  }
  if (to > DISPLAY_MEMORY_SIZE) {
    sendMessage("RETURN", 30);
    return 30;
  }
  if (dataLength != len - 5) {
    sendMessage("RETURN", 40);
    sendMessage("DATALENGTH", dataLength);
    sendMessage("LEN", len);
    return 40;
  }

  if (from == 0 && to == 0) {
    for (int x = 0; x < WW; x++) {
      for (int y = 0; y < HH; y++) {
        int index = (y + x * HH) * 3;
        int r = drawingMemory[index];
        int g = drawingMemory[index + 1];
        int b = drawingMemory[index + 2];
        backgroundLayer.drawPixel(x, y, rgb24(r, g, b));
        // backgroundLayer.drawPixel(x + 64, y, rgb24(r, g, b));
        // backgroundLayer.drawPixel(x + 128, y, rgb24(r, g, b));
      }
    }
    backgroundLayer.swapBuffers();
    sendMessage("READY", 1);
    return -1;
  } else {
    memcpy(drawingMemory + from, data, dataLength);
    return -2;
  }
}

int processPacketBroadcast(int len, char* packetBuffer) {
  uint16_t postfix = *(uint8_t*)(packetBuffer + 1);
  uint16_t from = *(uint16_t*)(packetBuffer + 2);
  uint16_t to = *(uint16_t*)(packetBuffer + 4);
  char* data = packetBuffer + 6;
  int dataLength = to - from;

  if (postfix != addressPostfix) {
    sendMessage("RETURN", 11);
    return 11;
  }
  if (to < from) {
    sendMessage("RETURN", 21);
    return 21;
  }
  if (to > DISPLAY_MEMORY_SIZE) {
    sendMessage("RETURN", 31);
    return 31;
  }
  if (dataLength != len - 6) {
    sendMessage("RETURN", 41);
    sendMessage("DATALENGTH", dataLength);
    sendMessage("LEN", len);
    return 41;
  }

  if (from == 0 && to == 0) {
    // Serial.println("Received a frame");

    backgroundLayer.swapBuffers();
    sendMessage("READY", 1);
    return -1;
  } else {
    memcpy(drawingMemory + from, data, dataLength);
    memcpy(drawingMemory + DISPLAY_MEMORY_SIZE / 2 + from, data, dataLength);
    return -2;
  }
}
