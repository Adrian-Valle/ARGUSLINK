// ============================================================================
// EnlaceLoRa.h — Abstracción del envío por radio LoRa
// Enfoque 2.º DAM: Aísla la librería externa RadioLib 8.0.0 dentro de una clase
// propia y gestiona la vida útil del puntero Module* para mantener un bajo
// acoplamiento con el resto del proyecto.
// ============================================================================

#ifndef ENLACE_LORA_H
#define ENLACE_LORA_H

#include <Arduino.h>
#include <RadioLib.h>

class EnlaceLoRa {
public:
  EnlaceLoRa(int nss, int dio0, int rst, int dio1, float frecuencia, byte syncWord, int8_t potencia);
  ~EnlaceLoRa(); // Libera el objeto Module asignado dinámicamente al destruir la instancia
  bool begin();
  bool enviar(const String& mensaje); // Referencia constante: lee sin copiar el String original

private:
  Module* _mod;      // Puntero al módulo hardware requerido por SX1276 en RadioLib 8.0.0
  SX1276 _radio;
  float _frecuencia;
  byte _syncWord;
  int8_t _potencia;
};

#endif