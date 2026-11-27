// ============================================================================
// ReceptorLoRa.h — Estructura del paquete recibido y clase de recepción/parseo
// Enfoque 2.º DAM: Define PaqueteSensor (con un booleano 'valido' para indicar
// si la deserialización y validación tuvieron éxito) y los métodos de la clase
// adaptados a RadioLib 8.0.0.
// ============================================================================

#ifndef RECEPTOR_LORA_H
#define RECEPTOR_LORA_H

#include <Arduino.h>
#include <RadioLib.h>

struct PaqueteSensor {
  bool valido; // true solo si el mensaje cumple el formato y los rangos esperados
  String location;
  float temp;
  float pres;
  float hum;
  float calidadAirePct;
  float coPct;
  float sensacionTermica;
};

class ReceptorLoRa {
public:
  ReceptorLoRa(int nss, int dio0, int rst, int dio1, float frecuencia, byte syncWord);
  ~ReceptorLoRa(); // Libera el objeto Module asignado en el constructor
  bool begin();
  bool recibir(String& mensajeOut);
  void dormir();
  void iniciarRecepcion();

  // Método static: puede llamarse como ReceptorLoRa::parsear(raw) sin instanciar
  static PaqueteSensor parsear(const String& raw);

private:
  Module* _mod;
  SX1276 _radio;
  float _frecuencia;
  byte _syncWord;

  // Convierte texto a float comprobando que no haya caracteres inválidos ni NaN/Inf
  static bool parseFloatEstricto(const String& str, float& out);
};

#endif