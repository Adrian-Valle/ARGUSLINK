// ============================================================================
// bot_telegram.ino — Servicio de reportes periódicos y alarmas en Telegram
// Enfoque 2.º DAM: Consume datos desde Firebase RTDB, evalúa reglas de umbral
// y envía notificaciones a Telegram aplicando un cooldown antispam.
// ============================================================================

#include "BotTelegram.h"
#include "Secretos.h"

// ============================================================
//  CONFIGURACIÓN DE INTERVALOS Y ALARMAS
// ============================================================

static const unsigned long REPORT_INTERVAL      = 30000UL;   // Cada 30 s envía reporte de estado
static const unsigned long ALARM_CHECK_INTERVAL = 30000UL;   // Cada 30 s comprueba umbrales
static const unsigned long ALARM_COOLDOWN       = 600000UL;  // 10 min entre alertas repetidas de la misma regla
static const long          UTC_OFFSET_SECONDS   = 3600L;     // Ajuste horario local en segundos (+3600 = UTC+1)

// ============================================================
//  ALARMAS — reglas de negocio basadas en umbrales
//  superarUmbral = true  -> alerta si valor > umbral
//  superarUmbral = false -> alerta si valor < umbral
// ============================================================
static const DefAlarma ALARMAS[] = {
  { "temp_01", 25.0f,  true,  "Temperatura ALTA"        },
  { "temp_01", 10.0f,  false, "Temperatura BAJA"        },
  { "hum_01",  90.0f,  true,  "Humedad ALTA"            },
  { "hum_01",  20.0f,  false, "Humedad BAJA"            },
  { "gas_01",  40.0f,  false, "Calidad de aire BAJA"    },
  { "gas_01",  99.0f,  true,  "Calidad de aire MUY ALTA"},
  { "co_01",   0.005f, true,  "Presencia de CO ALTA"    },
  { "co_01",   0.0f,   false, "Presencia de CO BAJA"    },
  { "heat_01", 30.0f,  true,  "Sensacion termica ALTA"  },
};
static const int N_ALARMAS = sizeof(ALARMAS) / sizeof(ALARMAS[0]);

BotTelegram bot(SECRET_WIFI_SSID, SECRET_WIFI_PASS,
                SECRET_FB_HOST, SECRET_FB_API_KEY,
                SECRET_FB_EMAIL, SECRET_FB_PASSWORD,
                SECRET_TG_TOKEN, SECRET_TG_CHAT_ID,
                ALARMAS, N_ALARMAS,
                REPORT_INTERVAL, ALARM_CHECK_INTERVAL, ALARM_COOLDOWN,
                UTC_OFFSET_SECONDS);

void setup() {
  Serial.begin(115200);
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000) {}

  Serial.println(F("\n=== Servidor Telegram ArgusLink ==="));
  bot.begin();
}

void loop() {
  bot.actualizar();
}