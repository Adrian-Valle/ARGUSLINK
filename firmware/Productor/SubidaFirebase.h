// ============================================================================
// SubidaFirebase.h — Cliente REST sobre HTTPS para Firebase Auth y RTDB
// Enfoque 2.º DAM: Encapsula la autenticación con email/contraseña para
// obtener un token temporal y el envío de objetos JSON a Firebase Realtime DB.
// ============================================================================

#ifndef SUBIDA_FIREBASE_H
#define SUBIDA_FIREBASE_H

#include <Arduino.h>
#include <WiFiS3.h>
#include <ArduinoHttpClient.h>
#include "ReceptorLoRa.h"

class SubidaFirebase {
public:
  SubidaFirebase(const char* wifiSsid, const char* wifiPass,
                 const char* fbHost, const char* fbApiKey,
                 const char* fbEmail, const char* fbPassword);

  bool subirLecturaCompleta(const PaqueteSensor& pkt);

private:
  const char* _wifiSsid;
  const char* _wifiPass;
  const char* _fbHost;
  const char* _fbApiKey;
  const char* _fbEmail;
  const char* _fbPassword;

  // Guardamos el idToken en memoria y cuándo conviene renovarlo
  String _idToken;
  unsigned long _tokenExpiry;

  static String extraerCampoJson(const String& json, const String& key);
  static String escaparJson(const String& in);
  bool conectarWiFi();
  bool autenticar();
  int enviarValor(const String& sensorId, float valor, const String& location, int decimales = 2);
};

#endif