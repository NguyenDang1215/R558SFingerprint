#include "R558SFingerprint.h"

R558SFingerprint::R558SFingerprint(Stream &ss) : _ss(ss) {}

int R558SFingerprint::begin(uint16_t baud) {
  delay(50);  // Power-on delay trang 3
  flush();
  
  delay(50);  // Power-on delay (p.3)
  flush();
  
  // VfyPwd default trước
  uint8_t defaultPwd[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  int pwdR = vfyPwd(defaultPwd);
  if (pwdR != FINGERPRINT_OK) {
    if (_debug) Serial.println("Pwd wrong (0x21) - Resetting...");
    setPwd(defaultPwd);  // Reset nếu sai
    pwdR = vfyPwd(defaultPwd);
  }
  if (pwdR != FINGERPRINT_OK) return pwdR;  // FAIL nếu vẫn sai

  // Handshake sau pwd
  int hsResult = handshake();
  if (hsResult != FINGERPRINT_OK) {
    if (_debug) Serial.println("Handshake FAIL! Check wiring.");
    return hsResult;
  }
  uint16_t count;
  if( getTemplateCount(&count) != FINGERPRINT_OK) {
    if (_debug) Serial.println("Get template count failed");
    return FINGERPRINT_PACKETRECIEVEERR;
  }
  if (_debug) Serial.println("R558-S Ready (baud=" + String(baud) + ", 8N1)");
  return FINGERPRINT_OK;
}

int R558SFingerprint::handshake() {
  uint8_t cmd[] = {0x35};  // Handshake cmd
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);  // Expect 0x00
}

void R558SFingerprint::flush() {
  while (_ss.available()) _ss.read();
}

uint16_t R558SFingerprint::calcChecksum(uint8_t *buf, uint16_t len) {
  uint32_t sum = 0;
  for (uint16_t i = 0; i < len; i++) sum += buf[i];
  return (sum & 0xFFFF);
}

int R558SFingerprint::sendPacket(uint8_t *data, uint16_t len) {
  uint8_t packet[64];  // Max 256+header
  uint16_t pktLen = len + 9 + 2;  // Header2 + Addr4 + PID1 + Len2 + Data + Cks2

  // Build packet (manual trang 8)
  packet[0] = 0xEF; packet[1] = 0x01;  // Header
  memcpy(packet + 2, _addr, 4);         // Addr
  packet[6] = 0x01;                     // PID CMD
  uint16_t dataLen = len + 2;           // Len = data + cks
  packet[7] = (dataLen >> 8) & 0xFF; packet[8] = dataLen & 0xFF;  // Len
  memcpy(packet + 9, data, len);        // Data

  // Checksum over PID + Len + Data
  uint8_t cksBuf[3 + len];
  cksBuf[0] = 0x01; cksBuf[1] = packet[7]; cksBuf[2] = packet[8];
  memcpy(cksBuf + 3, data, len);
  uint16_t cks = calcChecksum(cksBuf, 3 + len);
  packet[9 + len] = (cks >> 8) & 0xFF;
  packet[10 + len] = cks & 0xFF;

  if (_debug) {
    Serial.print("TX: ");
    for (uint16_t i = 0; i < pktLen; i++) {
      if (packet[i] < 0x10) Serial.print('0');
      Serial.print(packet[i], HEX); Serial.print(' ');
    }
    Serial.println();
  }

  flush();
  _ss.write(packet, pktLen);
  _ss.flush();
  return FINGERPRINT_OK;
}

int R558SFingerprint::getPacket(uint8_t *response, uint16_t maxLen, uint16_t *respLen) {
  *respLen = 0;
  uint32_t start = millis();
  uint8_t header[9];
  uint8_t idx = 0;

  // Read header (trang 8)
  while (idx < 9) {
    while (_ss.available() && idx < 9) header[idx++] = _ss.read();
    if (millis() - start > _timeout) return FINGERPRINT_TIMEOUT;
    delay(1);
  }
  if (header[0] != 0xEF || header[1] != 0x01) return FINGERPRINT_BADPACKET;

  uint8_t pid = header[6];
  if (pid != 0x07) return FINGERPRINT_PACKETRECIEVEERR;  // ACK PID

  uint16_t pktLen = ((uint16_t)header[7] << 8) | header[8];
  uint16_t dataLen = pktLen - 2;
  if (dataLen > maxLen) return FINGERPRINT_PACKETRECIEVEERR;

  // Read data + cks
  uint8_t tail[258];  // Max
  idx = 0; start = millis();
  while (idx < dataLen + 2) {
    while (_ss.available() && idx < dataLen + 2) tail[idx++] = _ss.read();
    if (millis() - start > _timeout) return FINGERPRINT_TIMEOUT;
    delay(1);
  }

  // Checksum
  uint8_t cksBuf[3 + dataLen];
  cksBuf[0] = pid; cksBuf[1] = header[7]; cksBuf[2] = header[8];
  memcpy(cksBuf + 3, tail, dataLen);
  uint16_t calc = calcChecksum(cksBuf, 3 + dataLen);
  uint16_t rcv = ((uint16_t)tail[dataLen] << 8) | tail[dataLen + 1];
  if (calc != rcv) return FINGERPRINT_BADPACKET;

  memcpy(response, tail, dataLen);
  *respLen = dataLen;
  if (_debug) {
    Serial.print("RX: ");
    for (uint16_t i = 0; i < dataLen; i++) {
      if (response[i] < 0x10) Serial.print('0');
      Serial.print(response[i], HEX); Serial.print(' ');
    }
    Serial.println();
  }
  return FINGERPRINT_OK;
}

int R558SFingerprint::parseAck(uint8_t ack) {
  switch (ack) {
    case 0x00: return FINGERPRINT_OK;
    case 0x01: return FINGERPRINT_PACKETRECIEVEERR;
    case 0x02: return FINGERPRINT_NOFINGER;
    case 0x03: return FINGERPRINT_IMAGEFAIL;
    case 0x06: return FINGERPRINT_IMAGEMESS;
    case 0x07: return FINGERPRINT_FEATUREFAIL;
    case 0x08: return FINGERPRINT_NOMATCH;
    case 0x09: return FINGERPRINT_NOTFOUND;
    case 0x0A: return FINGERPRINT_MERGEFAIL;
    case 0x0B: return FINGERPRINT_BADLOCATION;
    case 0x1F: return FINGERPRINT_DBRANGEFAIL;
    default: return FINGERPRINT_PACKETRECIEVEERR;
  }
}

int R558SFingerprint::getImage() {
  uint8_t cmd[] = {0x01};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::image2Tz(uint8_t slot) {
  uint8_t cmd[] = {0x02, slot};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 2);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::createModel() {
  uint8_t cmd[] = {0x05};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::vfyPwd(const uint8_t pwd[4]) {
  uint8_t cmd[] = {0x13, pwd[0], pwd[1], pwd[2], pwd[3]};  // 0x13 + 4 bytes pwd
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 5);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);  // 0x00 OK, 0x21 Wrong pwd (p.10)
}

int R558SFingerprint::setPwd(const uint8_t pwd[4]) {
  uint8_t cmd[] = {0x12, pwd[0], pwd[1], pwd[2], pwd[3]};  // 0x12 + 4 bytes
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 5);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);  // 0x00 OK
}

int R558SFingerprint::storeModel(uint16_t id) {
  // Some modules place the merged template into CharBuffer2; use slot 2
  uint8_t cmd[] = {0x06, 0x01, (uint8_t)(id >> 8), (uint8_t)(id & 0xFF)};  // Slot 2
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 4);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::loadModel(uint16_t id) {
  uint8_t cmd[] = {0x07, 0x01, (uint8_t)(id >> 8), (uint8_t)(id & 0xFF)};  // To slot 1
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 4);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::fingerFastSearch(uint16_t *id, uint16_t *score) {
  *id = 0xFFFF; *score = 0xFFFF;
  uint8_t cmd[] = {0x04, 0x01, 0x00, 0x00, 0x00, 0x64};  // Slot1, start0, count100
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 6);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  int ack = parseAck(resp[0]);
  if (ack == FINGERPRINT_OK && len >= 5) {
    *id = ((uint16_t)resp[1] << 8) | resp[2];
    *score = ((uint16_t)resp[3] << 8) | resp[4];
  }
  return ack;
}

int R558SFingerprint::getTemplateCount(uint16_t *count) {
  *count = 0;
  uint8_t cmd[] = {0x1D};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  int ack = parseAck(resp[0]);
  if (ack == FINGERPRINT_OK && len >= 3) {
    *count = ((uint16_t)resp[1] << 8) | resp[2];
  }
  return ack;
}

int R558SFingerprint::deleteModel(uint16_t id) {
  uint8_t cmd[] = {0x0C, (uint8_t)(id >> 8), (uint8_t)(id & 0xFF), 0x00, 0x01};  // 1 template
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 5);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::emptyDatabase() {
  uint8_t cmd[] = {0x0D};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::readSysPara() {
  uint8_t cmd[] = {0x0F};
  uint8_t resp[32];
  uint16_t len;
  int r = sendPacket(cmd, 1);
  if (r != FINGERPRINT_OK) return r;
  r = getPacket(resp, sizeof(resp), &len);
  if (r != FINGERPRINT_OK) return r;
  return parseAck(resp[0]);
}

int R558SFingerprint::getFreeId(uint16_t &freeId) {
  freeId = 0xFFFF;  // Invalid if full
  uint16_t capacity = 100;  // Default p.5; get from readSysPara if needed
  uint16_t perPage = 256;  // 32 bytes * 8 bits
  uint16_t pageCount = (capacity + perPage - 1) / perPage;  // ~1 page for 100

  for (uint16_t page = 0; page < pageCount; page++) {
    uint8_t cmd[] = {0x1F, (uint8_t)page};  // Cmd 0x1F + page
    uint8_t resp[64];  // 32 bytes bitmap + ACK
    uint16_t len;
    int r = sendPacket(cmd, 2);
    if (r != FINGERPRINT_OK) return r;
    r = getPacket(resp, sizeof(resp), &len);
    if (r != FINGERPRINT_OK) return r;
    int ack = parseAck(resp[0]);
    if (ack != FINGERPRINT_OK) return ack;

    // Parse bitmap (resp[1..32] = 32 bytes, bit 0=ID0)
    uint8_t *bitmap = resp + 1;
    for (uint16_t i = 0; i < 256; i++) {  // Per page slots
      uint16_t globalId = page * perPage + i;
      if (globalId >= capacity) break;
      uint16_t byteIdx = i / 8;
      uint8_t bitIdx = i % 8;
      if ((bitmap[byteIdx] & (1 << bitIdx)) == 0) {  // Bit 0 = empty
        freeId = globalId;
        return FINGERPRINT_OK;
      }
    }
  }
  return FINGERPRINT_DBRANGEFAIL;  // All full
}

int R558SFingerprint::fingerID(uint16_t *id, uint16_t *score) {
  while (getImage() != FINGERPRINT_OK) delay(100);
  image2Tz(1);
  return fingerFastSearch(id, score);
}