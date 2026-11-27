// ============================================================================
// Productor.ino — Pasarela / Gateway (LoRa -> WiFi -> Firebase)
// Enfoque 2.º DAM: Actúa como componente intermedio ("gateway"): recibe
// mensajes desde un canal local (LoRa), los parsea y los envía a un backend
// en la nube (Firebase Realtime Database) mediante HTTPS.
// ============================================================================

#include "ReceptorLoRa.h"
#include "SubidaFirebase.h"
#include "Secretos.h"

// Pines y parámetros LoRa iguales a los del emisor
static const int PIN_LORA_NSS  = 10;
static const int PIN_LORA_DIO0 = 4;
static const int PIN_LORA_RST  = 9;
static const int PIN_LORA_DIO1 = 3;

static const float FRECUENCIA = 868.0f;
static const byte SYNC_WORD   = 0x3A;

ReceptorLoRa receptor(PIN_LORA_NSS, PIN_LORA_DIO0, PIN_LORA_RST, PIN_LORA_DIO1,
                      FRECUENCIA, SYNC_WORD);
SubidaFirebase firebase(SECRET_WIFI_SSID, SECRET_WIFI_PASS,
                        SECRET_FB_HOST, SECRET_FB_API_KEY,
                        SECRET_FB_EMAIL, SECRET_FB_PASSWORD);

void setup() {
  Serial.begin(115200);
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000) {}

  Serial.println(F("\n=== RECEPTOR R4 INICIADO ==="));

  if (!receptor.begin()) {
    while (true) {
      delay(1000);
    }
  }
}

void loop() {
  String mensaje;

  // Si llega una trama LoRa completa, la procesamos y la subimos a la nube
  if (receptor.recibir(mensaje)) {
    Serial.println(F("\n[LoRa] Mensaje recibido!"));
    Serial.print(F("RAW: [")); Serial.print(mensaje); Serial.println(F("]"));

    mensaje.trim();
    if (mensaje.length() == 0) {
      Serial.println(F("[LoRa] Trama vacia ignorada"));
      receptor.iniciarRecepcion();
      return;
    }

    // Dormimos el radio mientras realizamos las peticiones de red
    receptor.dormir();
    delay(50);

    // Parseamos y validamos la trama recibida antes de enviarla a Firebase
    PaqueteSensor pkt = ReceptorLoRa::parsear(mensaje);
    if (pkt.valido) {
      firebase.subirLecturaCompleta(pkt);
    }

    // Volvemos a poner el módulo LoRa en modo recepción
    Serial.println(F("--- Regresando a LoRa ---"));
    receptor.iniciarRecepcion();
  }
}