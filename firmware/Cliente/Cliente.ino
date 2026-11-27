// ============================================================================
// Cliente.ino — Nodo Sensor Emisor (LoRa)
// Enfoque 2.º DAM: Actúa como un "cliente/productor" de datos dentro de un
// sistema distribuido. Lee sensores físicos y envía una trama por radio LoRa
// sin necesitar conexión WiFi ni acceso a Internet en este nodo.
// ============================================================================

#include "SensorNodo.h"
#include "EnlaceLoRa.h"

// Pines de comunicación SPI y control del transceptor LoRa
static const int PIN_LORA_NSS  = 10; // Chip Select (selecciona el esclavo en el bus SPI)
static const int PIN_LORA_DIO0 = 4;  // Pin de interrupción para fin de transmisión/recepción
static const int PIN_LORA_RST  = 9;  // Reset hardware del módulo radio
static const int PIN_LORA_DIO1 = 3;  // Pin de interrupción auxiliar

// Parámetros de radiofrecuencia: deben coincidir exactamente en emisor y receptor
static const float FRECUENCIA    = 868.0f; // Frecuencia en MHz (banda libre 868 MHz en Europa)
static const byte SYNC_WORD      = 0x3A;   // Identificador de red para filtrar tramas ajenas
static const int8_t POTENCIA_DBM = 17;     // Potencia de salida en dBm

// Ubicación lógica del nodo, intervalo de envío (ms) y pin analógico del MQ-135
static const char LOCATION[]          = "Sala principal";
static const unsigned long INTERVALO_MS = 10000UL; // 10 segundos (UL = unsigned long)
static const int PIN_MQ135            = A0;

// Instanciación de objetos de dominio (composición/colaboración entre módulos)
SensorNodo sensores(LOCATION, PIN_MQ135);
EnlaceLoRa enlaceLoRa(PIN_LORA_NSS, PIN_LORA_DIO0, PIN_LORA_RST, PIN_LORA_DIO1,
                      FRECUENCIA, SYNC_WORD, POTENCIA_DBM);

// Guardamos el instante del último envío con unsigned long para evitar fallos
// cuando millis() desborde tras ~49,7 días encendida la placa
unsigned long ultimoEnvio = 0;

void setup() {
  Serial.begin(115200);

  // Espera máxima de 3 s al monitor serie: evita que el dispositivo se quede
  // bloqueado si arranca sin ordenador conectado (por ejemplo, con batería)
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000) {}

  Serial.println(F("\n--- INICIANDO EMISOR ---"));
  sensores.begin();

  // Si el chip LoRa no inicializa, detenemos la ejecución de forma controlada
  if (!enlaceLoRa.begin()) {
    while (true) {
      delay(1000);
    }
  }
}

void loop() {
  // Temporización no bloqueante: comprobamos si ya ha pasado INTERVALO_MS
  if (millis() - ultimoEnvio < INTERVALO_MS) return;
  ultimoEnvio = millis();

  Serial.println(F("\n--- Ciclo de Lectura ---"));

  // 1. Leemos los sensores y obtenemos una estructura con los valores
  LecturaSensores datos = sensores.leer();

  // 2. Serializamos la estructura a un String delimitado por '|'
  String mensaje = sensores.formatearPayload(datos);

  // 3. Transmitimos el mensaje por el enlace LoRa
  enlaceLoRa.enviar(mensaje);
}