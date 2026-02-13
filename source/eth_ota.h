#define USING_DHCP            true
#define BROADCAST_PORT 8888
#define PRESENCE_INTERVAL 1000  // Send presence packet every second

#if !USING_DHCP
  IPAddress myIP(192, 168, 0, 113);
  IPAddress myNetmask(255, 255, 255, 0);
  IPAddress myGW(192, 168, 0, 1);
  IPAddress mydnsServer(8, 8, 8, 8);
#endif

#include "QNEthernet.h"       // https://github.com/ssilverman/QNEthernet
using namespace qindesign::network;
#include <AsyncWebServer_Teensy41.h>

AsyncWebServer    server(80);
EthernetUDP udp;
unsigned long lastPresenceTime = 0;

// Function to convert IPAddress to String
String ipToString(IPAddress ip) {
  char ipStr[16];
  snprintf(ipStr, sizeof(ipStr), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
  return String(ipStr);
}

// Function to get MAC address as string
String getMacAddress() {
  uint8_t mac[6];
  Ethernet.macAddress(mac);
  char macStr[18];
  snprintf(macStr, sizeof(macStr), "%02X%02X%02X", mac[3], mac[4], mac[5]);
  return String(macStr);
}

byte localMac[] = { 0x04, 0xE9, 0xE5,
                    (byte)((HW_OCOTP_MAC0 >> 16) & 0xff),
                    (byte)((HW_OCOTP_MAC0 >> 8) & 0xff),
                    (byte)((HW_OCOTP_MAC0 >> 0) & 0xff) };
uint8_t addressPostfix = (localMac[5] % 253) + 2;

IPAddress localIp(192, 168, 0, 128);
unsigned int localPort = 8888;
IPAddress remoteIp(192, 168, 0, 1);
unsigned int remotePort = 8880;

// Function to send presence packet
void sendPresencePacket() {
  if (millis() - lastPresenceTime >= PRESENCE_INTERVAL) {
    if (Ethernet.linkStatus() == LinkOFF) {
      updateConnectionStatus(false, ipIsConnected);
    } else {
      updateConnectionStatus(true, ipIsConnected);
    }

    // Create JSON-like string with device info
    String presenceData = "{\"type\":\"driver\",\"controllerType\":\"" CONTROLLER_TYPE "\","
                         "\"mac\":\"" + getMacAddress() + "\","
                         "\"ip\":\"" + ipToString(Ethernet.localIP()) + "\","
                         "\"mdns\":\"driver-" + getMacAddress() + ".local\","
                         "\"ww\":" + String(MASTER_WIDTH) + ","
                         "\"h\":" + String(MASTER_HEIGHT) + ","
                         "\"version\":\"" VERSION "\""
                         "}";
    
    // Debug output
    Serial.println("Sending presence packet:");
    Serial.println(presenceData);
    
    // Send to broadcast address
    if (udp.beginPacket(IPAddress(255, 255, 255, 255), BROADCAST_PORT)) {
      udp.write((uint8_t*)presenceData.c_str(), presenceData.length());
      if (udp.endPacket()) {
        Serial.println("Packet sent successfully");
        updateConnectionStatus(linkIsConnected, true);
      } else {
        Serial.println("Failed to send packet");
        updateConnectionStatus(linkIsConnected, false);
      }
    } else {
      Serial.println("Failed to begin packet");
      updateConnectionStatus(linkIsConnected, false);
    }
    
    lastPresenceTime = millis();
  }
}

#include "FXUtil.h"		// read_ascii_line(), hex file support
extern "C" {
  #include "FlashTxx.h"		// TLC/T3x/T4x/TMM flash primitives
}

//******************************************************************************
// hex_info_t	struct for hex record and hex file info
//******************************************************************************
typedef struct {	// 
  char *data;		// pointer to array allocated elsewhere
  unsigned int addr;	// address in intel hex record
  unsigned int code;	// intel hex record type (0=data, etc.)
  unsigned int num;	// number of data bytes in intel hex record
 
  uint32_t base;	// base address to be added to intel hex 16-bit addr
  uint32_t min;		// min address in hex file
  uint32_t max;		// max address in hex file
  
  int eof;		// set true on intel hex EOF (code = 1)
  int lines;		// number of hex records received  
} hex_info_t;

//******************************************************************************
// hex_info_t	struct for hex record and hex file info
//******************************************************************************
void read_ascii_line( Stream *serial, char *line, int maxbytes );
int  parse_hex_line( const char *theline, char *bytes, unsigned int *addr, unsigned int *num, unsigned int *code );
int  process_hex_record( hex_info_t *hex );
void update_firmware( Stream *in, Stream *out, uint32_t buffer_addr, uint32_t buffer_size );

static char line[96];					// buffer for hex lines
int line_index=0;
static char data[32] __attribute__ ((aligned (8)));	// buffer for hex data
hex_info_t hex = {					// intel hex info struct
  data, 0, 0, 0,					//   data,addr,num,code
  0, 0xFFFFFFFF, 0, 					//   base,min,max,
  0, 0						//   eof,lines
};
bool ota_status=0; // 1=running
bool ota_final=0;
uint32_t buffer_addr, buffer_size;

void OTAend(AsyncWebServerRequest *request){
  AsyncWebParameter* p = request->getParam(0);
  Serial.printf("FILE[%s]: %s, size: %u\n", p->name().c_str(), p->value().c_str(), p->size());
  if (ota_final){
    Serial.printf( "\nhex file: %1d lines %1lu bytes (%08lX - %08lX)\n",
		hex.lines, hex.max-hex.min, hex.min, hex.max );

    // check FSEC value in new code -- abort if incorrect
    #if defined(KINETISK) || defined(KINETISL)
    uint32_t value = *(uint32_t *)(0x40C + buffer_addr);
    if (value != 0xfffff9de) {
      out->printf( "new code contains correct FSEC value %08lX\n", value );
    }
    else {
      out->printf( "abort - FSEC value %08lX should be FFFFF9DE\n", value );
      ota_final=false;
    } 
    #endif
  }

  if (ota_final){
    // check FLASH_ID in new code - abort if not found
    if (check_flash_id( buffer_addr, hex.max - hex.min )) {
      Serial.printf( "new code contains correct target ID %s\n", FLASH_ID );
    }
    else {
      Serial.printf( "abort - new code missing string %s\n", FLASH_ID );
      ota_final=false;
    }
  }

  AsyncWebServerResponse *response = request->beginResponse((!ota_final)?500:200, "text/plain", (!ota_final)?"OTA Failed... Going for reboot":"OTA Success! Going for reboot");
  response->addHeader("Connection", "close");
  response->addHeader("Access-Control-Allow-Origin", "*");
  request->send(response);

  if (ota_final){ 
    Serial.printf( "calling flash_move() to load new firmware...\n" );
    flash_move( FLASH_BASE_ADDR, buffer_addr, hex.max-hex.min );
    Serial.flush();
    REBOOT;
  } else {
    Serial.printf( "erase FLASH buffer / free RAM buffer...\n" );
    firmware_buffer_free( buffer_addr, buffer_size );
    delay(15000);
    Serial.flush();
    REBOOT;
  }
}

void OTA(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final){
  if (!ota_status){
    Serial.println("Starting OTA...");
    if (firmware_buffer_init( &buffer_addr, &buffer_size ) == 0) {
        Serial.println( "unable to create buffer" );
    } else {
      Serial.printf( "created buffer = %1luK %s (%08lX - %08lX)\n",
      buffer_size/1024, IN_FLASH(buffer_addr) ? "FLASH" : "RAM",
      buffer_addr, buffer_addr + buffer_size );
      ota_status=true;
    }      
  }
  if (ota_status) {
    if(len){
      size_t i=0;
      while (i<len){
        if (data[i]==0x0A || (line_index==sizeof(line)-1)){ // '\n'
          line[line_index] = 0;	// null-terminate
          //Serial.printf( "%s\n", line );
          if (parse_hex_line( (const char*)line, hex.data, &hex.addr, &hex.num, &hex.code ) == 0) {
            Serial.printf( "abort - bad hex line %s\n", line );
            return request->send(400, "text/plain", "abort - bad hex line");
          }
          else if (process_hex_record( &hex ) != 0) { // error on bad hex code
            Serial.printf( "abort - invalid hex code %d\n", hex.code );
            return request->send(400, "text/plain", "invalid hex code");
          }
          else if (hex.code == 0) { // if data record
            uint32_t addr = buffer_addr + hex.base + hex.addr - FLASH_BASE_ADDR;
            if (hex.max > (FLASH_BASE_ADDR + buffer_size)) {
              Serial.printf( "abort - max address %08lX too large\n", hex.max );
              return request->send(400, "text/plain", "abort - max address too large");
            }
            else if (!IN_FLASH(buffer_addr)) {
              memcpy( (void*)addr, (void*)hex.data, hex.num );
            }
            else if (IN_FLASH(buffer_addr)) {
              int error = flash_write_block( addr, hex.data, hex.num );
              if (error) {
                Serial.printf( "abort - error %02X in flash_write_block()\n", error );
                return request->send(400, "text/plain", "abort - error in flash_write_block()");
              }
            }
          }
          hex.lines++;
          line_index=0;         
        } else if (data[i]!=0x0D){ // '\r'
          line[line_index++]=data[i];
        }
        i++;
      }
    }
    if (final) { // if the final flag is set then this is the last frame of data
        Serial.println("Transfer finished");
        ota_final=true;
    }else{
        return;
    }
  } else {
    return request->send(400, "text/plain", "OTA could not begin");
  }
}

void handleNotFound(AsyncWebServerRequest *request)
{
  request->send(404, "text/plain", "Not found");
}

void setupEthernet() {

  #if USING_DHCP
    // Start the Ethernet connection, using DHCP
    Serial.print("Initialize Ethernet using DHCP => ");
    Ethernet.begin();
  #else
    // Start the Ethernet connection, using static IP
    Serial.print("Initialize Ethernet using static IP => ");
    Ethernet.begin(myIP, myNetmask, myGW);
    Ethernet.setDNSServerIP(mydnsServer);
  #endif

  while (Ethernet.linkStatus() == LinkOFF) {
    bool linkIsConnected = false;
    TESTMODE();
  }
  bool linkIsConnected = true;

  // if (!Ethernet.waitForLocalIP(10000))
  // {
  //   Serial.println(F("Failed to configure Ethernet"));

  //   if (!Ethernet.linkStatus())
  //   {
  //     Serial.println(F("Ethernet cable is not connected."));
  //   }

  //   // Stay here forever
  //   while (true)
  //   {
  //     delay(1);
  //   }
  // }
  // else
  // {
    Serial.print(F("Connected! IP address:"));
    Serial.println(Ethernet.localIP());
  // }

  // Initialize UDP
  udp.setReceiveQueueCapacity(5);
  udp.begin(BROADCAST_PORT);

  #if USING_DHCP
    delay(1000);
  #else
    delay(2000);
  #endif

  server.onNotFound(handleNotFound);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest * request) {
    String html = "<body style='font-family: Arial, sans-serif; max-width: 800px; margin: 0 auto; padding: 20px;'>";
    html += "<h1>XVY_CONFIG V20</h1>";
    
    // Add device information
    html += "<div style='background: #f5f5f5; padding: 15px; border-radius: 5px; margin-bottom: 20px;'>";
    html += "<h2>Device Information</h2>";
    html += "<p><strong>mDNS Name:</strong> " + String("driver-") + getMacAddress() + ".local</p>";
    html += "<p><strong>IP Address:</strong> " + ipToString(Ethernet.localIP()) + "</p>";
    
    // Get and display MAC address
    uint8_t mac[6];
    Ethernet.macAddress(mac);
    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X", 
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    html += "<p><strong>MAC Address:</strong> " + String(macStr) + "</p>";
    html += "</div>";
    
    // Add the upload form
    html += "<div style='background: #fff; padding: 15px; border-radius: 5px; border: 1px solid #ddd;'>";
    html += "<h2>Firmware Update</h2>";
    html += "<form method='POST' enctype='multipart/form-data' action='/'>";
    html += "<input type='file' name='file' style='margin: 10px 0;'><br>";
    html += "<button type='submit' style='background: #4CAF50; color: white; padding: 10px 20px; border: none; border-radius: 4px; cursor: pointer;'>Send</button>";
    html += "</form></div></body>";
    
    request->send(200, "text/html", html);
  });

  server.on("/", HTTP_POST, OTAend, OTA);
  String mDNSName = "driver-" + getMacAddress();
  MDNS.begin(mDNSName.c_str()); // Use MAC address as part of the name
  MDNS.addService("_http", "_udp", 80);
  server.begin();

#ifdef DEBUG
  Serial.print(F("HTTP EthernetWebServer is @ IP : "));
  Serial.println(Ethernet.localIP());
  Serial.print(F("Visit http://"));
  Serial.print(Ethernet.localIP());
  Serial.println("/");
  Serial.print(F("mDNS name: "));
  Serial.println(mDNSName);
#endif
}