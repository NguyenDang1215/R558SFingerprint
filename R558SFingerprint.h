#ifndef R558S_FINGERPRINT_H
#define R558S_FINGERPRINT_H

#include <Arduino.h>
#include <Stream.h>

// Error codes (tương tự Adafruit, map từ ACK R558-S trang 10-11)
#define FINGERPRINT_OK 0x00                // Success
#define FINGERPRINT_PACKETRECIEVEERR 0x01  // Recv err
#define FINGERPRINT_NOFINGER 0x02          // No finger
#define FINGERPRINT_IMAGEFAIL 0x03         // Img capture fail
#define FINGERPRINT_IMAGEMESS 0x06         // Img disorderly
#define FINGERPRINT_FEATUREFAIL 0x07       // Few features
#define FINGERPRINT_NOMATCH 0x08           // No match
#define FINGERPRINT_NOTFOUND 0x09          // Not found
#define FINGERPRINT_MERGEFAIL 0x0A         // Merge fail
#define FINGERPRINT_BADLOCATION 0x0B       // PageID invalid
#define FINGERPRINT_DBRANGEFAIL 0x1F       // DB full
#define FINGERPRINT_UPLOADFEATUREFAIL 0x0D // Upload feature fail
#define FINGERPRINT_PACKETRECVERR 0x1E     // Comm err
#define FINGERPRINT_UPLOADERR 0x21         // Upload err
#define FINGERPRINT_TIMEOUT 0xFF           // Timeout
#define FINGERPRINT_BADPACKET 0xFE         // Bad packet

#define FINGERPRINT_CHARBUFFER1 0x01
#define FINGERPRINT_CHARBUFFER2 0x02

class R558SFingerprint {
public:
  R558SFingerprint(Stream &ss);
  int begin(uint16_t baud = 57600);  // Init, return 0=OK

  // Core functions (giống Adafruit)
  int getImage();                    // 0x01 GetImg
  int image2Tz(uint8_t slot = 1);    // 0x02 GenChar to slot (1 or 2)
  int createModel();                 // 0x05 RegModel (merge slot1+2)
  int storeModel(uint16_t id);       // 0x06 Store to ID (0-99)
  int loadModel(uint16_t id);        // 0x07 Load from ID to slot1
  int fingerFastSearch(uint16_t *id, uint16_t *score);  // 0x04 Search 1:N
  int getTemplateCount(uint16_t *count); // 0x1D Template count
  int deleteModel(uint16_t id);      // 0x0C Delete ID
  int emptyDatabase();               // 0x0D Empty all
  int readSysPara();                 // 0x0F Read params (baud, capacity)
  int getFreeId(uint16_t &freeId);  // Find first empty ID from bitmap (0x1F)
  int vfyPwd(const uint8_t pwd[4]);  // 0x13: Verify pwd (default {0xFF,0xFF,0xFF,0xFF}, p.6)
  int setPwd(const uint8_t pwd[4]);  // 0x12: Set pwd

  // Verify helper
  int fingerID(uint16_t *id, uint16_t *score);  // Get + search

  // Debug
  void setDebug(bool on) { _debug = on; }
  void setTimeout(uint32_t ms) { _timeout = ms; }
  int getError() { return _error; }

private:
  Stream &_ss;
  uint32_t _timeout = 5000;
  bool _debug = false;
  int _error = FINGERPRINT_OK;
  uint8_t _addr[4] = {0xFF, 0xFF, 0xFF, 0xFF};

  // Low-level (từ manual trang 8-10)
  int sendPacket(uint8_t *data, uint16_t len);
  int getPacket(uint8_t *response, uint16_t maxLen, uint16_t *respLen);
  uint16_t calcChecksum(uint8_t *buf, uint16_t len);
  int parseAck(uint8_t ack);
  void flush();
  int handshake();
};

#endif