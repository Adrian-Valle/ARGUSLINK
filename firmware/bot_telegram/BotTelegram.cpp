// ============================================================================
// BotTelegram.cpp — Lógica de autenticación, lectura JSON y envío a Telegram
// Enfoque 2.º DAM: Integra renovación de tokens, parseo JSON con ArduinoJson,
// manejo de errores en ArduinoHttpClient 0.6.2, escape HTML para mensajes
// formateados, conversión de timestamp y evaluación de alarmas.
// ============================================================================

#include "BotTelegram.h"
#include <math.h>

BotTelegram::BotTelegram(const char* wifiSsid, const char* wifiPass,
                       const char* fbHost, const char* fbApiKey,
                       const char* fbEmail, const char* fbPassword,
                       const char* tgToken, const char* tgChatId,
                       const DefAlarma* alarmas, int numAlarmas,
                       unsigned long reportInterval,
                       unsigned long alarmCheckInterval,
                       unsigned long alarmCooldown,
                       long utcOffsetSeconds)
  : _wifiSsid(wifiSsid),
    _wifiPass(wifiPass),
    _fbHost(fbHost),
    _fbApiKey(fbApiKey),
    _fbEmail(fbEmail),
    _fbPassword(fbPassword),
    _tgToken(tgToken),
    _tgChatId(tgChatId),
    _alarmas(alarmas),
    _numAlarmas(min(numAlarmas, MAX_ALARMAS)),
    _numCacheSensores(0),
    _ultimaActualizacionMeta(0),
    _reportInterval(reportInterval),
    _alarmCheckInterval(alarmCheckInterval),
    _alarmCooldown(alarmCooldown),
    _utcOffsetSeconds(utcOffsetSeconds),
    _fbIdToken(""),
    _fbRefreshToken(""),
    _tokenExpiry(0),
    _ultimoReport(0),
    _ultimoAlarmCheck(0) {
  for (int i = 0; i < MAX_ALARMAS; i++) {
    _alarmaUltimaAlerta[i] = 0;
  }
}

String BotTelegram::authField(const String& json, const String& key) {
  String needle = "\"" + key + "\":";
  int i = json.indexOf(needle);
  if (i < 0) return "";
  i += needle.length();
  while (i < (int)json.length() && json[i] == ' ') i++;
  if (json[i] != '"') return "";
  i++;
  int j = json.indexOf('"', i);
  return (j < 0) ? "" : json.substring(i, j);
}

String BotTelegram::escaparJson(const String& texto) {
  String out;
  out.reserve(texto.length() + 16);
  for (size_t i = 0; i < texto.length(); i++) {
    char c = texto[i];
    switch (c) {
      case '\\': out += F("\\\\"); break;
      case '"':  out += F("\\\""); break;
      case '\n': out += F("\\n");  break;
      case '\r': out += F("\\r");  break;
      case '\t': out += F("\\t");  break;
      default:   out += c;          break;
    }
  }
  return out;
}

bool BotTelegram::signIn() {
  Serial.print(F("[Auth] signIn... "));
  WiFiSSLClient ssl;
  HttpClient http(ssl, "identitytoolkit.googleapis.com", 443);
  http.setHttpResponseTimeout(10000);

  String path = "/v1/accounts:signInWithPassword?key=" + String(_fbApiKey);
  String body = "{\"email\":\""   + escaparJson(String(_fbEmail))    + "\","
                "\"password\":\"" + escaparJson(String(_fbPassword)) + "\","
                "\"returnSecureToken\":true}";

  int postErr = http.post(path, "application/json", body);
  int status = (postErr == 0) ? http.responseStatusCode() : postErr;
  String resp = (status == 200) ? http.responseBody() : "";
  http.stop();
  ssl.stop();

  if (status != 200) {
    Serial.print(F("ERROR status=")); Serial.println(status);
    return false;
  }
  _fbIdToken      = authField(resp, "idToken");
  _fbRefreshToken = authField(resp, "refreshToken");
  long expSec     = authField(resp, "expiresIn").toInt();
  if (expSec < 120) expSec = 3600;
  _tokenExpiry    = millis() + (unsigned long)(expSec - 60) * 1000UL;

  Serial.println(_fbIdToken.isEmpty() ? F("FALLO — token vacío") : F("OK"));
  return !_fbIdToken.isEmpty();
}

bool BotTelegram::renovarToken() {
  Serial.print(F("[Auth] refresh... "));
  WiFiSSLClient ssl;
  HttpClient http(ssl, "securetoken.googleapis.com", 443);
  http.setHttpResponseTimeout(10000);

  String path = "/v1/token?key=" + String(_fbApiKey);
  String body = "grant_type=refresh_token&refresh_token=" + _fbRefreshToken;

  int postErr = http.post(path, "application/x-www-form-urlencoded", body);
  int status = (postErr == 0) ? http.responseStatusCode() : postErr;
  String resp = (status == 200) ? http.responseBody() : "";
  http.stop();
  ssl.stop();

  // Si el refresh_token falla, hacemos un login completo con signIn()
  if (status != 200) {
    Serial.println(F("ERROR — reintentando signIn"));
    _fbIdToken = "";
    _fbRefreshToken = "";
    return signIn();
  }
  _fbIdToken      = authField(resp, "id_token");
  _fbRefreshToken = authField(resp, "refresh_token");
  long expSec     = authField(resp, "expires_in").toInt();
  if (expSec < 120) expSec = 3600;
  _tokenExpiry    = millis() + (unsigned long)(expSec - 60) * 1000UL;

  if (_fbIdToken.isEmpty()) {
    Serial.println(F("FALLO — reintentando signIn"));
    return signIn();
  }
  Serial.println(F("OK"));
  return true;
}

bool BotTelegram::ensureToken() {
  if (_fbIdToken.isEmpty())      return signIn();
  if (millis() >= _tokenExpiry) return renovarToken();
  return true;
}

String BotTelegram::fbGet(const String& path) {
  WiFiSSLClient ssl;
  HttpClient fb(ssl, _fbHost, 443);
  fb.setHttpResponseTimeout(10000);
  String sep = (path.indexOf('?') >= 0) ? "&" : "?";
  int getErr = fb.get(path + sep + "auth=" + _fbIdToken);
  int status = (getErr == 0) ? fb.responseStatusCode() : getErr;
  String body = (status == 200) ? fb.responseBody() : "null";
  fb.stop();
  ssl.stop();

  // Si el servidor devuelve 401 (no autorizado), renovamos token y reintentamos una vez
  if (status == 401 && renovarToken()) {
    WiFiSSLClient sslRetry;
    HttpClient fbRetry(sslRetry, _fbHost, 443);
    fbRetry.setHttpResponseTimeout(10000);
    int retryErr = fbRetry.get(path + sep + "auth=" + _fbIdToken);
    status = (retryErr == 0) ? fbRetry.responseStatusCode() : retryErr;
    body = (status == 200) ? fbRetry.responseBody() : "null";
    fbRetry.stop();
    sslRetry.stop();
  }

  if (status != 200) {
    Serial.print(F("[fbGet] ERROR status=")); Serial.print(status);
    Serial.print(F(" path=")); Serial.println(path);
    return "null";
  }
  return body;
}

String BotTelegram::iconoSensor(const String& sid, const String& name) {
  String s = sid + " " + name;
  s.toLowerCase();
  if (s.indexOf("sensacion") >= 0 || s.indexOf("termica") >= 0 || s.indexOf("heat") >= 0) return "♨️";
  if (s.indexOf("temp") >= 0) return "🌡️";
  if (s.indexOf("hum")  >= 0) return "💧";
  if (s.indexOf("co2") >= 0 || s.indexOf("co") >= 0) return "⚠️";
  if (s.indexOf("gas") >= 0 || s.indexOf("aire") >= 0) return "🏭";
  if (s.indexOf("pres") >= 0) return "🧭";
  return "📡";
}

String BotTelegram::escaparHtml(const String& texto) {
  // Evita que caracteres como '<', '>' o '&' rompan las etiquetas HTML en Telegram
  String out = texto;
  out.replace("&", "&amp;");
  out.replace("<", "&lt;");
  out.replace(">", "&gt;");
  out.replace("\"", "'");
  return out;
}

String BotTelegram::formatValor(float val) {
  // Mostramos 4 decimales para valores pequeños (como porcentajes bajos de CO)
  if (fabsf(val) > 0.0f && fabsf(val) < 1.0f) {
    return String(val, 4);
  }
  return String(val, 2);
}

bool BotTelegram::tgSend(const String& texto) {
  Serial.print(F("[Telegram] enviando... "));

  WiFiSSLClient ssl;
  HttpClient tg(ssl, "api.telegram.org", 443);
  tg.setHttpResponseTimeout(10000);

  String path = "/bot";
  path += _tgToken;
  path += "/sendMessage";

  String body = "{\"chat_id\":\"";
  body += escaparJson(String(_tgChatId));
  body += "\",\"text\":\"";
  body += escaparJson(texto);
  body += "\",\"parse_mode\":\"HTML\"}";

  int postErr = tg.post(path, "application/json", body);
  int status = (postErr == 0) ? tg.responseStatusCode() : postErr;
  String resp = (postErr == 0) ? tg.responseBody() : "";
  tg.stop();
  ssl.stop();

  if (status != 200) {
    Serial.print(F("ERROR status=")); Serial.println(status);
    if (resp.length() > 0) {
      Serial.print(F("  resp: ")); Serial.println(resp.substring(0, 120));
    }
    return false;
  }
  Serial.println(F("OK"));
  return true;
}

String BotTelegram::formatTs(long long tsMs) const {
  if (tsMs <= 0) return "--";

  // Convertimos milisegundos desde Unix Epoch a segundos aplicando el desfase horario
  long long tsSigned = (tsMs / 1000LL) + (long long)_utcOffsetSeconds;
  if (tsSigned < 0) tsSigned = 0;
  unsigned long ts = (unsigned long)tsSigned;

  unsigned long t2 = ts % 86400UL;
  int hh = t2 / 3600, mm2 = (t2 % 3600) / 60;

  // Cálculo de fecha (DD/MM/YYYY) a partir de días desde 1970-01-01
  unsigned long days = ts / 86400UL;
  days += 719468;
  unsigned long era = days / 146097;
  unsigned long doe = days - era * 146097;
  unsigned long yoe = (doe - doe/1460 + doe/36524 - doe/146096) / 365;
  unsigned long doy = doe - (365*yoe + yoe/4 - yoe/100);
  unsigned long mp  = (5*doy + 2) / 153;
  int day   = doy - (153*mp + 2) / 5 + 1;
  int month = mp + (mp < 10 ? 3 : -9);
  int year  = (int)(yoe + era * 400) + (month <= 2 ? 1 : 0);

  char buf[20];
  snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d", day, month, year, hh, mm2);
  return String(buf);
}

bool BotTelegram::actualizarMetadatosSensores(const JsonObject& sensObj) {
  _numCacheSensores = 0;
  for (JsonPair kv : sensObj) {
    if (_numCacheSensores >= MAX_SENSORES_CACHE) break;
    String sid = kv.key().c_str();
    JsonObject sv = kv.value().as<JsonObject>();
    _cacheSensores[_numCacheSensores].id       = sid;
    _cacheSensores[_numCacheSensores].name     = escaparHtml(sv["name"]     | sid);
    _cacheSensores[_numCacheSensores].unit     = escaparHtml(sv["unit"]     | "");
    _cacheSensores[_numCacheSensores].location = escaparHtml(sv["location"] | "");
    _numCacheSensores++;
  }
  _ultimaActualizacionMeta = millis();
  return true;
}

bool BotTelegram::obtenerMetaSensor(const String& sid, MetaSensor& metaOut) {
  // Reutiliza la caché si tiene menos de 5 minutos para ahorrar peticiones HTTP
  if (_numCacheSensores > 0 && (millis() - _ultimaActualizacionMeta < 300000UL)) {
    for (int i = 0; i < _numCacheSensores; i++) {
      if (_cacheSensores[i].id == sid) {
        metaOut = _cacheSensores[i];
        return true;
      }
    }
  }

  String sJson = fbGet("/sensors/" + sid + ".json");
  metaOut.id       = sid;
  metaOut.name     = sid;
  metaOut.unit     = "";
  metaOut.location = "";

  if (sJson != "null" && sJson.length() > 2) {
    JsonDocument sDoc;
    if (!deserializeJson(sDoc, sJson)) {
      metaOut.name     = escaparHtml(sDoc["name"]     | sid);
      metaOut.unit     = escaparHtml(sDoc["unit"]     | "");
      metaOut.location = escaparHtml(sDoc["location"] | "");
      return true;
    }
  }
  return false;
}

bool BotTelegram::leerSensores(String& mensajeOut) {
  if (!ensureToken()) return false;

  String sensJson = fbGet("/sensors.json");
  if (sensJson == "null" || sensJson.length() < 3) {
    Serial.println(F("[Report] sin sensores"));
    return false;
  }

  JsonDocument sensDoc;
  if (deserializeJson(sensDoc, sensJson)) return false;
  JsonObject sensObj = sensDoc.as<JsonObject>();

  actualizarMetadatosSensores(sensObj);

  mensajeOut  = "━━━━━━━━━━━━━━━━━━━━\n";
  mensajeOut += "🛰️ <b>ARGUSLINK · ESTADO EN VIVO</b>\n";
  mensajeOut += "━━━━━━━━━━━━━━━━━━━━\n";

  for (JsonPair kv : sensObj) {
    String sid      = kv.key().c_str();
    JsonObject sv   = kv.value().as<JsonObject>();
    String name     = escaparHtml(sv["name"]     | sid);
    String unit     = escaparHtml(sv["unit"]     | "");
    String location = escaparHtml(sv["location"] | "");
    String ico      = iconoSensor(sid, name);

    mensajeOut += "\n" + ico + " <b>" + name + "</b>";
    if (location.length()) {
      mensajeOut += " · <i>" + location + "</i>";
    }
    mensajeOut += "\n";

    // Consultamos solo la última lectura registrada (limitToLast=1)
    String rJson = fbGet("/readings/" + sid + ".json?orderBy=%22%24key%22&limitToLast=1");
    if (rJson == "null" || rJson.length() < 3) {
      mensajeOut += "   └ ⚪ <i>Sin lecturas registradas</i>\n";
      continue;
    }

    JsonDocument rDoc;
    if (deserializeJson(rDoc, rJson)) {
      mensajeOut += "   └ ⚠️ <i>Error al leer datos</i>\n";
      continue;
    }
    JsonObject rObj = rDoc.as<JsonObject>();

    for (JsonPair rk : rObj) {
      float     val = rk.value()["value"] | 0.0f;
      long long ts  = rk.value()["ts"]    | (long long)0;

      mensajeOut += "   ├ Lectura: <code>" + formatValor(val);
      if (unit.length()) mensajeOut += " " + unit;
      mensajeOut += "</code>\n";
      mensajeOut += "   └ 🕒 <code>" + formatTs(ts) + "</code>\n";
    }
  }

  mensajeOut += "\n━━━━━━━━━━━━━━━━━━━━\n";
  mensajeOut += "⏱️ <i>Próximo reporte en " + String(_reportInterval / 1000) + " s</i>";

  return true;
}

void BotTelegram::comprobarAlarmas() {
  if (!ensureToken()) return;

  unsigned long ahora = millis();

  for (int a = 0; a < _numAlarmas; a++) {
    // Si la alarma está dentro de su periodo de enfriamiento (cooldown), no vuelve a avisar aún
    if (_alarmaUltimaAlerta[a] != 0 && ahora - _alarmaUltimaAlerta[a] < _alarmCooldown) continue;

    String sid   = String(_alarmas[a].sensorId);
    String rJson = fbGet("/readings/" + sid + ".json?orderBy=%22%24key%22&limitToLast=1");

    if (rJson == "null" || rJson.length() < 3) continue;

    JsonDocument rDoc;
    if (deserializeJson(rDoc, rJson)) continue;
    JsonObject rObj = rDoc.as<JsonObject>();

    for (JsonPair rk : rObj) {
      float val = rk.value()["value"] | 0.0f;
      bool  disparar = _alarmas[a].superarUmbral ? (val > _alarmas[a].umbral)
                                                  : (val < _alarmas[a].umbral);
      if (!disparar) continue;

      MetaSensor meta;
      obtenerMetaSensor(sid, meta);

      String ico = iconoSensor(sid, meta.name);
      String tipoUmbral = _alarmas[a].superarUmbral ? "Superado máximo" : "Por debajo del mínimo";

      String msg  = "🚨🚨🚨 <b>ALERTA ARGUSLINK</b> 🚨🚨🚨\n";
      msg += "━━━━━━━━━━━━━━━━━━━━\n";
      msg += "⚠️ <b>" + escaparHtml(_alarmas[a].descripcion) + "</b>\n\n";
      msg += ico + " <b>Sensor:</b> " + meta.name + "\n";
      if (meta.location.length()) {
        msg += "📍 <b>Zona:</b> " + meta.location + "\n";
      }
      msg += "📌 <b>Valor actual:</b> <code>" + formatValor(val);
      if (meta.unit.length()) msg += " " + meta.unit;
      msg += "</code>\n";
      msg += "🎯 <b>Umbral:</b> <code>" + formatValor(_alarmas[a].umbral);
      if (meta.unit.length()) msg += " " + meta.unit;
      msg += "</code> (" + tipoUmbral + ")\n";
      msg += "🕒 <b>Hora:</b> <code>" + formatTs(rk.value()["ts"] | (long long)0) + "</code>\n";
      msg += "━━━━━━━━━━━━━━━━━━━━";

      Serial.print(F("[Alarma] ")); Serial.println(_alarmas[a].descripcion);
      if (tgSend(msg)) {
        _alarmaUltimaAlerta[a] = ahora;
      }
    }
  }
}

bool BotTelegram::verificarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  Serial.print(F("WiFi caído — reconectando"));
  WiFi.begin(_wifiSsid, _wifiPass);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) {
    delay(500); Serial.print('.');
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(F(" OK"));
    delay(2000);
    return true;
  }
  Serial.println(F(" FALLO — se reintentará en el siguiente ciclo"));
  return false;
}

void BotTelegram::begin() {
  Serial.print(F("Conectando a '")); Serial.print(_wifiSsid); Serial.print(F("'"));
  WiFi.begin(_wifiSsid, _wifiPass);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) {
    delay(500); Serial.print('.');
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(F(" OK"));
    Serial.print(F("  IP: ")); Serial.println(WiFi.localIP());
    delay(2000);
  } else {
    Serial.println(F(" FALLO — se reintentará en loop()"));
    return;
  }

  for (int i = 1; i <= 3 && _fbIdToken.isEmpty(); i++) {
    if (i > 1) delay(3000);
    signIn();
  }
  if (_fbIdToken.isEmpty()) {
    Serial.println(F("AVISO: sin token Firebase — se reintentará en el primer reporte"));
  }

  String inicioMsg  = "🟢 <b>ARGUSLINK BOT ACTIVO</b>\n";
  inicioMsg += "━━━━━━━━━━━━━━━━━━━━\n";
  inicioMsg += "📡 <b>Red:</b> " + escaparHtml(String(_wifiSsid)) + "\n";
  inicioMsg += "🔄 <b>Reporte cada:</b> <code>" + String(_reportInterval / 1000) + " s</code>\n";
  inicioMsg += "🔔 <b>Alarmas configuradas:</b> <code>" + String(_numAlarmas) + "</code>\n";
  inicioMsg += "━━━━━━━━━━━━━━━━━━━━";
  tgSend(inicioMsg);

  // Forzamos la primera ejecución al entrar en actualizar()
  _ultimoReport     = millis() - _reportInterval;
  _ultimoAlarmCheck = millis() - _alarmCheckInterval;
}

void BotTelegram::actualizar() {
  if (!verificarWiFi()) {
    delay(5000);
    return;
  }

  unsigned long ahora = millis();

  if (ahora - _ultimoReport >= _reportInterval) {
    _ultimoReport = ahora;
    Serial.println(F("\n--- Reporte periódico ---"));
    String msg;
    if (leerSensores(msg)) {
      tgSend(msg);
    } else {
      Serial.println(F("  Sin datos para reportar"));
    }
  }

  if (ahora - _ultimoAlarmCheck >= _alarmCheckInterval) {
    _ultimoAlarmCheck = ahora;
    Serial.println(F("\n--- Comprobando alarmas ---"));
    comprobarAlarmas();
  }
}