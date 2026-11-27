#ifndef SENSOR_NODO_H
#define SENSOR_NODO_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>

struct LecturaSensores {
  float temp;
  float pres;
  float hum;
  float calidadAirePct;
  float coPct;
  float sensacionTermica;
};

class SensorNodo {
public:
  SensorNodo(const char* location, int pinMq135, float r0Kohmios = 76.63f,
             float rlKohmios = 10.0f, float vRef = 5.0f, float adcMax = 1023.0f);
  bool begin();
  LecturaSensores leer();
  String formatearPayload(const LecturaSensores& datos) const;

private:
  const char* _location;
  int _pinMq135;
  float _r0Kohmios;
  float _rlKohmios;
  float _vRef;
  float _adcMax;
  Adafruit_BME280 _bme;
  bool _bmeOk;

  float factorCompensacionTH(float tempC, float humPct) const;
  float calcularSensacionTermica(float tempC, float humPct) const;
};

#endif