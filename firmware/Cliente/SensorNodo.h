// ============================================================================
// SensorNodo.h — Contrato de lectura y cálculo de métricas ambientales
// Enfoque 2.º DAM: Define un struct (similar a un DTO o record simple) para
// agrupar datos relacionados y la interfaz pública/privada de SensorNodo.
// Los include guards (#ifndef / #define / #endif) evitan incluir este archivo
// dos veces durante la compilación.
// ============================================================================

#ifndef SENSOR_NODO_H
#define SENSOR_NODO_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>

// Agrupa todas las mediciones de un mismo instante de muestreo
struct LecturaSensores {
  float temp;             // Temperatura en °C
  float pres;             // Presión atmosférica en hPa
  float hum;              // Humedad relativa en %
  float calidadAirePct;   // Calidad de aire estimada en % (sensor MQ-135)
  float coPct;            // Concentración estimada de CO en % (sensor MQ-135)
  float sensacionTermica; // Temperatura aparente calculada en °C
};

class SensorNodo {
public:
  // Constructor con valores por defecto para calibración y resolución del ADC
  SensorNodo(const char* location, int pinMq135, float r0Kohmios = 76.63f,
             float rlKohmios = 10.0f, float vRef = 5.0f, float adcMax = 1023.0f);

  bool begin();
  LecturaSensores leer();
  String formatearPayload(const LecturaSensores& datos) const;

private:
  // Atributos privados encapsulados (el prefijo '_' ayuda a distinguirlos de parámetros/variables locales)
  const char* _location;
  int _pinMq135;
  float _r0Kohmios;
  float _rlKohmios;
  float _vRef;
  float _adcMax;
  Adafruit_BME280 _bme;
  bool _bmeOk; // Indica si el sensor BME280 respondió correctamente al iniciar

  // Métodos auxiliares privados de cálculo y compensación
  float factorCompensacionTH(float tempC, float humPct) const;
  float calcularSensacionTermica(float tempC, float humPct) const;
};

#endif