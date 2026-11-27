#include "EnlaceLoRa.h"

EnlaceLoRa::EnlaceLoRa(int nss, int dio0, int rst, int dio1, float frecuencia, byte syncWord, int8_t potencia)
  : _mod(new Module(nss, dio0, rst, dio1)),
    _radio(_mod),
    _frecuencia(frecuencia),
    _syncWord(syncWord),
    _potencia(potencia) {}

EnlaceLoRa::~EnlaceLoRa() {
  delete _mod;
}

bool EnlaceLoRa::begin() {
  Serial.print(F("[LoRa] Configurando chip (RadioLib)... "));

  ConfigLoRa_t cfg;
  cfg.syncWord = _syncWord;
  cfg.preambleLength = 8;
  cfg.bandwidth = 125000;
  cfg.frequency = (uint32_t)(_frecuencia * 1000000.0f);
  cfg.spreadingFactor = 9;
  cfg.codingRate = 7;
  cfg.power = _potencia;

  int state = _radio.begin(cfg);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("OK!"));
    return true;
  }

  Serial.print(F("Fallo critico LoRa, codigo: "));
  Serial.println(state);
  return false;
}

bool EnlaceLoRa::enviar(const String& mensaje) {
  Serial.print(F("[LoRa] Transmitiendo: "));
  Serial.println(mensaje);

  String txPayload = mensaje;
  int state = _radio.transmit(txPayload);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("[EXITO] Paquete enviado correctamente."));
    return true;
  }

  if (state == RADIOLIB_ERR_TX_TIMEOUT) {
    Serial.println(F("[ERROR] Timeout (Error -5). Revisa el pin DIO0 (Pin 4)."));
  } else {
    Serial.print(F("[ERROR] Fallo codigo: "));
    Serial.println(state);
  }
  return false;
}