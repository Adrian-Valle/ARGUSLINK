// ============================================================================
// 14.Secretos.h — Credenciales y parámetros sensibles de configuración
// Enfoque 2.º DAM: Separa configuración/secretos del código fuente (similar a
// un archivo .env). Nunca debe subirse a repositorios públicos; añádelo a .gitignore.
// ============================================================================

#ifndef SECRETOS_H
#define SECRETOS_H

// Red WiFi
static const char SECRET_WIFI_SSID[]   = "Mr.Robot";
static const char SECRET_WIFI_PASS[]   = "Cw4cL.Ikyd";

// Firebase Realtime Database y Firebase Authentication
static const char SECRET_FB_HOST[]     = "arguslink-default-rtdb.europe-west1.firebasedatabase.app";
static const char SECRET_FB_API_KEY[]  = "AIzaSyCaFxyDqldwG48IqOrjmZjqxH6THaFqA98";
static const char SECRET_FB_EMAIL[]    = "arguslink10@gmail.com";
static const char SECRET_FB_PASSWORD[] = "avelino2000";

// Bot de Telegram
static const char SECRET_TG_TOKEN[]    = "8657938432:AAFL7-CWTtmCs5DF7ndOdf-Sv_5wiOa2i6s";
static const char SECRET_TG_CHAT_ID[]  = "-1003734937541";

#endif