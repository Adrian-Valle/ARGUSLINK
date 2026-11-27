#include "SensorNodo.h"
#include <math.h>

SensorNodo::SensorNodo(const char* location, int pinMq135, float r0Kohmios,
                       float rlKohmios, float vRef, float adcMax)
  : _location(location),
    _pinMq135(pinMq135),
    _r0Kohmios(r0Kohmios),
    _rlKohmios(rlKohmios),
    _vRef(vRef),
    _adcMax(adcMax),
    _bmeOk(false) {}

bool SensorNodo::begin() {
  Wire.begin();
  pinMode(_pinMq135, INPUT);

  if (_bme.begin(0x76) || _bme.begin(0x77)) {
    Serial.println(F("[Sensor] BME280 detectado."));
    _bmeOk = true;
  } else {
    Serial.println(F("[Sensor] ERROR: No se encuentra BME280."));
    _bmeOk = false;
  }
  return _bmeOk;
}

float SensorNodo::factorCompensacionTH(float tempC, float humPct) const {
  if (!_bmeOk) return 1.0f;

  float tClamped = constrain(tempC, -10.0f, 50.0f);
  float hClamped = constrain(humPct, 10.0f, 95.0f);

  float factorT = 1.0f - 0.008f * (tClamped - 20.0f);
  float factorH = 1.0f - 0.003f * (hClamped - 50.0f);
  return constrain(factorT * factorH, 0.65f, 1.35f);
}

float SensorNodo::calcularSensacionTermica(float tempC, float humPct) const {
  if (!_bmeOk) return 0.0f;

  float hClamped = constrain(humPct, 0.0f, 100.0f);

  // Presión de vapor de agua e (hPa) a partir de temperatura (°C) y humedad relativa (%)
  float e = (hClamped / 100.0f) * 6.105f * expf((17.27f * tempC) / (237.7f + tempC));

  // Temperatura aparente de Steadman para interiores / sin viento (v = 0 m/s)
  return tempC + (0.33f * e) - 4.00f;
}

LecturaSensores SensorNodo::leer() {
  LecturaSensores datos = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

  if (_bmeOk) {
    datos.temp = _bme.readTemperature();
    datos.pres = _bme.readPressure() / 100.0F;
    datos.hum = _bme.readHumidity();

    if (datos.temp > 80.0f || datos.temp < -20.0f) {
      Serial.println(F("[!] Lectura BME280 inválida, reintentando sensor..."));
      _bme.begin(0x76);
      datos.temp = 0.0f;
      datos.pres = 0.0f;
      datos.hum = 0.0f;
    } else {
      datos.sensacionTermica = calcularSensacionTermica(datos.temp, datos.hum);
    }
  }

  int raw = analogRead(_pinMq135);
  float voltios = (raw / _adcMax) * _vRef;

  if (voltios > 0.05f && voltios < (_vRef - 0.05f) && _r0Kohmios > 0.01f) {
    float rsKohmios = _rlKohmios * ((_vRef - voltios) / voltios);
    float ratioCompensado = (rsKohmios / _r0Kohmios) * factorCompensacionTH(datos.temp, datos.hum);

    float calidad = ((ratioCompensado - 0.15f) / (1.0f - 0.15f)) * 100.0f;
    datos.calidadAirePct = constrain(calidad, 0.0f, 100.0f);

    float coPpm = 3380.4f * powf(ratioCompensado, -2.98f);
    datos.coPct = constrain(coPpm / 10000.0f, 0.0f, 100.0f);
  }

  return datos;
}

String SensorNodo::formatearPayload(const LecturaSensores& datos) const {
  return String(_location) + "|" +
         String(datos.temp, 1) + "|" +
         String(datos.pres, 1) + "|" +
         String(datos.hum, 1) + "|" +
         String(datos.calidadAirePct, 1) + "|" +
         String(datos.coPct, 4) + "|" +
         String(datos.sensacionTermica, 1);
}