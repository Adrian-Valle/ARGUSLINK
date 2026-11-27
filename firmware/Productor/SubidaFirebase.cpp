// ============================================================================
// SubidaFirebase.cpp — Autenticación y subida de lecturas por HTTP POST
// Enfoque 2.º DAM: Trabaja con APIs REST JSON, escape de caracteres para no
// romper el JSON, comprobación de errores de petición en ArduinoHttpClient
// 0.6.2, cierre limpio de conexiones TLS y reintento ante HTTP 401.
// ============================================================================

#include "SubidaFirebase.h"

SubidaFirebase::SubidaFirebase(const char* wifiSsid, const char* wifiPass,
                               const char* fbHost, const char* fbApiKey,
                               const char* fbEmail, const char* fbPassword)
  : _wifiSsid(wifiSsid),
    _wifiPass(wifiPass),
    _fbHost(fbHost),
    _fbApiKey(fbApiKey),
    _fbEmail(fbEmail),
    _fbPassword(fbPassword),
    _idToken(""),
    _tokenExpiry(0) {}

String SubidaFirebase::extraerCampoJson(const String& json, const String& key) {
  // Busca un campo de texto simple en la respuesta JSON ("key": "valor")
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

String SubidaFirebase::escaparJson(const String& in) {
  // Escapa caracteres especiales para que el JSON enviado sea siempre válido
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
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

bool SubidaFirebase::conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;

  Serial.print(F("Conectando WiFi..."));
  WiFi.begin(_wifiSsid, _wifiPass);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print('.');
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(F(" ¡OK!"));
    delay(300);
    return true;
  }
  Serial.println(F(" FALLO"));
  return false;
}

bool SubidaFirebase::autenticar() {
  for (int intento = 1; intento <= 3; intento++) {
    Serial.print(F("[Auth] Intento "));
    Serial.print(intento);
    Serial.print(F("... "));

    WiFiSSLClient ssl;
    HttpClient http(ssl, "identitytoolkit.googleapis.com", 443);
    http.setHttpResponseTimeout(8000);

    String path = "/v1/accounts:signInWithPassword?key=" + String(_fbApiKey);
    String body = "{\"email\":\"" + escaparJson(String(_fbEmail)) +
                  "\",\"password\":\"" + escaparJson(String(_fbPassword)) +
                  "\",\"returnSecureToken\":true}";

    // En ArduinoHttpClient 0.6.2 verificamos el código de envío antes de leer el estado HTTP
    int postErr = http.post(path, "application/json", body);
    int status = (postErr == 0) ? http.responseStatusCode() : postErr;
    String resp = (status == 200) ? http.responseBody() : "";

    // Cerramos explícitamente el cliente HTTP y el socket seguro TLS
    http.stop();
    ssl.stop();

    if (status == 200) {
      _idToken = extraerCampoJson(resp, "idToken");
      long expiresSec = extraerCampoJson(resp, "expiresIn").toInt();
      if (expiresSec < 120) expiresSec = 3600;

      // Marcamos la expiración 60 s antes para renovar con margen
      _tokenExpiry = millis() + (unsigned long)(expiresSec - 60) * 1000UL;
      Serial.println(F("OK"));
      return !_idToken.isEmpty();
    }
    Serial.print(F("Error "));
    Serial.println(status);
    delay(1000);
  }
  return false;
}

int SubidaFirebase::enviarValor(const String& sensorId, float valor, const String& location, int decimales) {
  WiFiSSLClient ssl;
  HttpClient fb(ssl, _fbHost, 443);
  fb.setHttpResponseTimeout(5000);

  // POST a /readings/<sensorId>.json crea un nuevo registro con ID único generado por Firebase
  String path = "/readings/" + sensorId + ".json?auth=" + _idToken;

  // {".sv":"timestamp"} delega en el servidor de Firebase la hora exacta (epoch en ms)
  String body = "{\"value\":" + String(valor, decimales) +
                ",\"ts\":{\".sv\":\"timestamp\"},\"location\":\"" + escaparJson(location) + "\"}";

  Serial.print(F("Subiendo "));
  Serial.print(sensorId);
  Serial.print(F("... "));
  int postErr = fb.post(path, "application/json", body);
  int status = (postErr == 0) ? fb.responseStatusCode() : postErr;
  if (status == 200) {
    fb.responseBody();
  }
  fb.stop();
  ssl.stop();

  if (status == 200) {
    Serial.println(F("OK"));
  } else {
    Serial.print(F("Fallo "));
    Serial.println(status);
  }
  return status;
}

bool SubidaFirebase::subirLecturaCompleta(const PaqueteSensor& pkt) {
  if (!pkt.valido) return false;
  if (!conectarWiFi()) return false;

  // Si aún no tenemos token o va a caducar, iniciamos sesión
  if (_idToken.isEmpty() || millis() >= _tokenExpiry) {
    if (!autenticar()) {
      Serial.println(F("Abortando por falta de Auth"));
      return false;
    }
  }

  // Si Firebase responde 401 (token no válido/caducado), reautenticamos una vez y reintentamos
  int st = enviarValor("temp_01", pkt.temp, pkt.location, 2);
  if (st == 401 && autenticar()) {
    st = enviarValor("temp_01", pkt.temp, pkt.location, 2);
  }

  // Enviamos el resto de métricas del paquete
  delay(50);
  enviarValor("pres_01", pkt.pres, pkt.location, 2);
  delay(50);
  enviarValor("hum_01", pkt.hum, pkt.location, 2);
  delay(50);
  enviarValor("gas_01", pkt.calidadAirePct, pkt.location, 2);
  delay(50);
  enviarValor("co_01", pkt.coPct, pkt.location, 4);
  delay(50);
  enviarValor("heat_01", pkt.sensacionTermica, pkt.location, 2);

  Serial.println(F(">>> CICLO COMPLETADO"));
  return true;
}