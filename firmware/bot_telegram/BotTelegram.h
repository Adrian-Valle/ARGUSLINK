// ============================================================================
// BotTelegram.h — Definiciones de alarmas, caché de sensores y clase bot
// Enfoque 2.º DAM: Usa arrays estáticos con tamaño máximo (MAX_ALARMAS y
// MAX_SENSORES_CACHE) para mantener el consumo de memoria controlado y
// cachear metadatos de sensores evitando llamadas HTTP repetidas.
// ============================================================================

#ifndef BOT_TELEGRAM_H
#define BOT_TELEGRAM_H

#include <Arduino.h>
#include <WiFiS3.h>
#include <ArduinoHttpClient.h>
#include <ArduinoJson.h>

// Define una condición de alerta para un sensor concreto
struct DefAlarma {
  const char* sensorId;
  float       umbral;
  bool        superarUmbral;
  const char* descripcion;
};

// Datos descriptivos del sensor (nombre, unidad y zona) obtenidos de /sensors
struct MetaSensor {
  String id;
  String name;
  String unit;
  String location;
};

class BotTelegram {
public:
  static constexpr int MAX_ALARMAS = 16;
  static constexpr int MAX_SENSORES_CACHE = 12;

  BotTelegram(const char* wifiSsid, const char* wifiPass,
              const char* fbHost, const char* fbApiKey,
              const char* fbEmail, const char* fbPassword,
              const char* tgToken, const char* tgChatId,
              const DefAlarma* alarmas, int numAlarmas,
              unsigned long reportInterval,
              unsigned long alarmCheckInterval,
              unsigned long alarmCooldown,
              long utcOffsetSeconds = 3600L);

  void begin();
  void actualizar();

private:
  const char* _wifiSsid;
  const char* _wifiPass;
  const char* _fbHost;
  const char* _fbApiKey;
  const char* _fbEmail;
  const char* _fbPassword;
  const char* _tgToken;
  const char* _tgChatId;

  const DefAlarma* _alarmas;
  int _numAlarmas;
  unsigned long _alarmaUltimaAlerta[MAX_ALARMAS]; // Momento en que saltó cada alarma

  MetaSensor _cacheSensores[MAX_SENSORES_CACHE];
  int _numCacheSensores;
  unsigned long _ultimaActualizacionMeta;

  unsigned long _reportInterval;
  unsigned long _alarmCheckInterval;
  unsigned long _alarmCooldown;
  long _utcOffsetSeconds;

  String _fbIdToken;
  String _fbRefreshToken;
  unsigned long _tokenExpiry;

  unsigned long _ultimoReport;
  unsigned long _ultimoAlarmCheck;

  static String authField(const String& json, const String& key);
  static String iconoSensor(const String& sid, const String& name);
  static String escaparHtml(const String& texto);
  static String escaparJson(const String& texto);
  static String formatValor(float val);
  String formatTs(long long tsMs) const;

  bool signIn();
  bool renovarToken();
  bool ensureToken();
  String fbGet(const String& path);
  bool tgSend(const String& texto);
  bool actualizarMetadatosSensores(const JsonObject& sensObj);
  bool obtenerMetaSensor(const String& sid, MetaSensor& metaOut);
  bool leerSensores(String& mensajeOut);
  void comprobarAlarmas();
  bool verificarWiFi();
};

#endif