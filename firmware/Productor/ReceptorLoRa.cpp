#include "ReceptorLoRa.h"
#include <math.h>
#include <stdlib.h>

ReceptorLoRa::ReceptorLoRa(int nss, int dio0, int rst, int dio1, float frecuencia, byte syncWord)
  : _mod(new Module(nss, dio0, rst, dio1)),
    _radio(_mod),
    _frecuencia(frecuencia),
    _syncWord(syncWord) {}

ReceptorLoRa::~ReceptorLoRa() {
  delete _mod;
}

bool ReceptorLoRa::begin() {
  ConfigLoRa_t cfg;
  cfg.syncWord = _syncWord;
  cfg.preambleLength = 8;
  cfg.bandwidth = 125000;
  cfg.frequency = (uint32_t)(_frecuencia * 1000000.0f);
  cfg.spreadingFactor = 9;
  cfg.codingRate = 7;
  cfg.power = 14;

  int state = _radio.begin(cfg);
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("LoRa: LISTO"));
    return true;
  }
  Serial.print(F("Error LoRa: "));
  Serial.println(state);
  return false;
}

bool ReceptorLoRa::recibir(String& mensajeOut) {
  int state = _radio.receive(mensajeOut);
  if (state == RADIOLIB_ERR_NONE) {
    return true;
  }
  if (state != RADIOLIB_ERR_RX_TIMEOUT) {
    Serial.print(F("[LoRa] Error receive(), codigo: "));
    Serial.println(state);
  }
  return false;
}

void ReceptorLoRa::dormir() {
  _radio.sleep();
}

void ReceptorLoRa::iniciarRecepcion() {
  _radio.startReceive();
}

bool ReceptorLoRa::parseFloatEstricto(const String& str, float& out) {
  String trimmed = str;
  trimmed.trim();
  if (trimmed.length() == 0) return false;

  char* endPtr = nullptr;
  float val = strtof(trimmed.c_str(), &endPtr);
  if (endPtr == trimmed.c_str() || *endPtr != '\0' || isnan(val) || isinf(val)) {
    return false;
  }
  out = val;
  return true;
}

PaqueteSensor ReceptorLoRa::parsear(const String& raw) {
  PaqueteSensor pkt = {false, "", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

  int idx[6];
  int pos = -1;
  for (int i = 0; i < 6; i++) {
    pos = raw.indexOf('|', pos + 1);
    if (pos == -1) {
      Serial.println(F("[LoRa] Datos corruptos: faltan separadores"));
      return pkt;
    }
    idx[i] = pos;
  }

  if (raw.indexOf('|', idx[5] + 1) != -1) {
    Serial.println(F("[LoRa] Datos corruptos: demasiados campos"));
    return pkt;
  }

  String loc = raw.substring(0, idx[0]);
  loc.trim();
  if (loc.length() == 0) {
    Serial.println(F("[LoRa] Datos corruptos: ubicacion vacia"));
    return pkt;
  }

  if (!parseFloatEstricto(raw.substring(idx[0] + 1, idx[1]), pkt.temp) ||
      !parseFloatEstricto(raw.substring(idx[1] + 1, idx[2]), pkt.pres) ||
      !parseFloatEstricto(raw.substring(idx[2] + 1, idx[3]), pkt.hum) ||
      !parseFloatEstricto(raw.substring(idx[3] + 1, idx[4]), pkt.calidadAirePct) ||
      !parseFloatEstricto(raw.substring(idx[4] + 1, idx[5]), pkt.coPct) ||
      !parseFloatEstricto(raw.substring(idx[5] + 1), pkt.sensacionTermica)) {
    Serial.println(F("[LoRa] Datos corruptos: valor numerico invalido"));
    return pkt;
  }

  if (pkt.temp < -40.0f || pkt.temp > 85.0f ||
      pkt.hum < 0.0f || pkt.hum > 100.0f ||
      pkt.pres < 300.0f || pkt.pres > 1200.0f) {
    Serial.println(F("[LoRa] Datos fuera de rango plausible"));
    return pkt;
  }

  pkt.location = loc;
  pkt.valido = true;
  return pkt;
}