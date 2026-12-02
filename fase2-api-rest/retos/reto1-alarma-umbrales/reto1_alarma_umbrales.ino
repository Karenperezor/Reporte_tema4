/*
  API REST en ESP32 — Reto 1: Alarma automática con umbrales persistentes
  Placa: LilyGO TTGO T-Display (o cualquier ESP32 Dev Module)

  Endpoints:
    GET  /api
    GET  /api/estado
    GET  /api/sensores
    GET  /api/sensores/temperatura
    GET  /api/historial
    GET  /api/eventos
    POST /api/led
    POST /api/umbrales   -> {"temp_max":30,"humedad_min":40,"luz_min":20}
    (404 JSON para cualquier otra ruta)

  Extras del Reto 1:
    - Umbrales guardados en NVS (Preferences) y persisten tras reinicio
    - Alarma automática con histéresis sobre un actuador físico (buzzer/relé)
    - Registro de eventos consultable en GET /api/eventos

  Librería: ArduinoJson 7.x
  Placa en Arduino IDE: "ESP32 Dev Module"
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>

// ==================== CONFIGURA AQUÍ ====================
const char* WIFI_SSID   = "KXC";
const char* WIFI_PASS   = "123456789";
const char* NOMBRE_NODO = "esp32-mesa-03";

#define SIMULAR_DHT 1   // 1 = valores simulados, 0 = responde 503
// =======================================================

// ---------------- Pines ----------------
const int PIN_TOQUE     = 13;  // Touch T4 (sustituye al LDR)
const int PIN_BTN1      = 0;   // Botón izquierdo
const int PIN_BTN2      = 35;  // Botón derecho (pull-up externo)
const int PIN_BAT       = 34;  // Medición de voltaje (divisor 1:2)
const int PIN_ADC_EN    = 14;  // Habilita divisor de voltaje
const int PIN_LED       = 4;   // Retroiluminación (LED manual)
const int PIN_ACTUADOR  = 25;  // Buzzer o relé (alarma automática)

// ---------------- Constantes ----------------
const unsigned long INTERVALO_MS = 10000;  // lectura cada 10 s
const int HIST_MAX = 10;
const int EVT_MAX  = 20;

// Histéresis (margen para apagar sin parpadeo)
const float HIST_TEMP = 2.0;
const float HIST_HUM  = 5.0;
const float HIST_LUZ  = 5.0;

// ---------------- Estado ----------------
struct Lectura {
  float temp;
  float hum;
  int luz;
  float volt;
  bool valida;
  unsigned long uptime;
};

struct Evento {
  char umbral[16];
  float valor;
  unsigned long uptime;
};

WebServer server(80);
Preferences prefs;

Lectura ultima;
Lectura historial[HIST_MAX];
int histCount = 0, histIdx = 0;

Evento eventos[EVT_MAX];
int evCount = 0, evIdx = 0;

bool ledOn = false;
bool alarmaActiva = false;
int baseToque = 0;
unsigned long ultimaLectura = 0;

// Umbrales configurables (por defecto)
float umbralTempMax = 30.0;
float umbralHumMin  = 40.0;
float umbralLuzMin  = 20.0;

// ---------------- Utilidades ----------------
void enviarJson(int codigo, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  server.send(codigo, "application/json", out);
}

void enviarError(int codigo, const char* msg) {
  JsonDocument doc;
  doc["error"] = msg;
  doc["codigo"] = codigo;
  enviarJson(codigo, doc);
}

float leerVoltaje() {
  digitalWrite(PIN_ADC_EN, HIGH);
  delay(2);
  float v = analogReadMilliVolts(PIN_BAT) * 2 / 1000.0;
  return round(v * 100) / 100.0;
}

// ---------------- NVS: umbrales ----------------
void cargarUmbrales() {
  prefs.begin("api", true);
  umbralTempMax = prefs.getFloat("tmax", 30.0);
  umbralHumMin  = prefs.getFloat("hmin", 40.0);
  umbralLuzMin  = prefs.getFloat("lmin", 20.0);
  prefs.end();
  Serial.printf("Umbrales cargados: T>%.1f H<%.1f L<%.1f\n",
                umbralTempMax, umbralHumMin, umbralLuzMin);
}

void guardarUmbrales() {
  prefs.begin("api", false);
  prefs.putFloat("tmax", umbralTempMax);
  prefs.putFloat("hmin", umbralHumMin);
  prefs.putFloat("lmin", umbralLuzMin);
  prefs.end();
}

// ---------------- Eventos ----------------
void registrarEvento(const char* umbral, float valor) {
  strncpy(eventos[evIdx].umbral, umbral, sizeof(eventos[evIdx].umbral) - 1);
  eventos[evIdx].umbral[sizeof(eventos[evIdx].umbral) - 1] = '\0';
  eventos[evIdx].valor  = valor;
  eventos[evIdx].uptime = millis() / 1000;
  evIdx = (evIdx + 1) % EVT_MAX;
  if (evCount < EVT_MAX) evCount++;
  Serial.printf("EVENTO: %s = %.2f @ %lus\n", umbral, valor, millis() / 1000);
}

// ---------------- Alarma con histéresis ----------------
void evaluarAlarma(const Lectura& l) {
  if (!l.valida) return;

  bool cruzando = false;
  if (l.temp > umbralTempMax) cruzando = true;
  if (l.hum  < umbralHumMin)  cruzando = true;
  if (l.luz  < umbralLuzMin)  cruzando = true;

  // Condición de "seguro" (con histéresis)
  bool seguro = (l.temp < umbralTempMax - HIST_TEMP) &&
                (l.hum  > umbralHumMin  + HIST_HUM)  &&
                (l.luz  > umbralLuzMin  + HIST_LUZ);

  if (cruzando && !alarmaActiva) {
    alarmaActiva = true;
    digitalWrite(PIN_ACTUADOR, HIGH);
    Serial.println("ALARMA ON");
    if (l.temp > umbralTempMax) registrarEvento("temp_max", l.temp);
    if (l.hum  < umbralHumMin)  registrarEvento("humedad_min", l.hum);
    if (l.luz  < umbralLuzMin)  registrarEvento("luz_min", (float)l.luz);
  } else if (seguro && alarmaActiva) {
    alarmaActiva = false;
    digitalWrite(PIN_ACTUADOR, LOW);
    Serial.println("ALARMA OFF");
    registrarEvento("recuperacion", l.temp);
  }
}

// ---------------- Lectura de sensores ----------------
void leerSensores() {
  Lectura l;
#if SIMULAR_DHT
  float s = millis() / 60000.0;
  l.temp = round((25.0 + 2.0 * sin(s) + random(-10, 11) / 10.0) * 10) / 10.0;
  l.hum  = round((55.0 + 5.0 * cos(s) + random(-10, 11) / 10.0) * 10) / 10.0;
  l.valida = true;
#else
  l.temp = 0;
  l.hum  = 0;
  l.valida = false;
#endif
  int v = touchRead(PIN_TOQUE);
  l.luz = constrain(map(v, baseToque, baseToque / 4, 0, 100), 0, 100);
  l.volt = leerVoltaje();
  l.uptime = millis() / 1000;

  ultima = l;
  historial[histIdx] = l;
  histIdx = (histIdx + 1) % HIST_MAX;
  if (histCount < HIST_MAX) histCount++;

  Serial.printf("T=%.1f H=%.1f luz(touch)=%d%% V=%.2f alarma=%d\n",
                l.temp, l.hum, l.luz, l.volt, alarmaActiva);

  evaluarAlarma(l);
}

// ---------------- Endpoints ----------------
void handleIndice() {
  JsonDocument doc;
  doc["api"] = "API REST sensores ESP32";
  doc["version"] = "1.1";
  doc["dispositivo"] = NOMBRE_NODO;
  JsonArray eps = doc["endpoints"].to<JsonArray>();
  eps.add("GET /api");
  eps.add("GET /api/estado");
  eps.add("GET /api/sensores");
  eps.add("GET /api/sensores/temperatura");
  eps.add("GET /api/historial");
  eps.add("GET /api/eventos");
  eps.add("POST /api/led {\"led\": true}");
  eps.add("POST /api/umbrales {\"temp_max\":30,\"humedad_min\":40,\"luz_min\":20}");
  enviarJson(200, doc);
}

void handleEstado() {
  JsonDocument doc;
  doc["dispositivo"] = NOMBRE_NODO;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi_dbm"] = WiFi.RSSI();
  doc["memoria_libre"] = ESP.getFreeHeap();
  doc["uptime_s"] = millis() / 1000;
  doc["voltaje_v"] = leerVoltaje();
  doc["boton1"] = digitalRead(PIN_BTN1) == LOW;
  doc["boton2"] = digitalRead(PIN_BTN2) == LOW;
  doc["alarma_activa"] = alarmaActiva;

  // --- Umbrales como objeto anidado (sintaxis correcta ArduinoJson 7.x) ---
  JsonObject umb = doc["umbrales"].to<JsonObject>();
  umb["temp_max"]    = umbralTempMax;
  umb["humedad_min"] = umbralHumMin;
  umb["luz_min"]     = umbralLuzMin;

  enviarJson(200, doc);
}

void handleSensores() {
  if (!ultima.valida) { enviarError(503, "sensor no disponible"); return; }
  JsonDocument doc;
  doc["dispositivo"] = NOMBRE_NODO;
  doc["temperatura_c"] = ultima.temp;
  doc["humedad_pct"] = ultima.hum;
  doc["luz_pct"] = ultima.luz;
  doc["led"] = ledOn;
  doc["alarma"] = alarmaActiva;
  doc["uptime_s"] = millis() / 1000;
  doc["simulado"] = (bool)SIMULAR_DHT;
  enviarJson(200, doc);
}

void handleTemperatura() {
  if (!ultima.valida) { enviarError(503, "sensor no disponible"); return; }
  JsonDocument doc;
  doc["temperatura_c"] = ultima.temp;
  enviarJson(200, doc);
}

void handleHistorial() {
  JsonDocument doc;
  doc["dispositivo"] = NOMBRE_NODO;
  JsonArray arr = doc["lecturas"].to<JsonArray>();
  int inicio = (histCount < HIST_MAX) ? 0 : histIdx;
  for (int i = 0; i < histCount; i++) {
    Lectura& l = historial[(inicio + i) % HIST_MAX];
    JsonObject o = arr.add<JsonObject>();
    if (l.valida) {
      o["temperatura_c"] = l.temp;
      o["humedad_pct"] = l.hum;
    }
    o["luz_pct"] = l.luz;
    o["uptime_s"] = l.uptime;
  }
  enviarJson(200, doc);
}

void handleEventos() {
  JsonDocument doc;
  doc["dispositivo"] = NOMBRE_NODO;
  doc["total"] = evCount;
  JsonArray arr = doc["eventos"].to<JsonArray>();
  int inicio = (evCount < EVT_MAX) ? 0 : evIdx;
  for (int i = 0; i < evCount; i++) {
    Evento& e = eventos[(inicio + i) % EVT_MAX];
    JsonObject o = arr.add<JsonObject>();
    o["umbral"] = e.umbral;
    o["valor"] = e.valor;
    o["uptime_s"] = e.uptime;
  }
  enviarJson(200, doc);
}

void handleLed() {
  if (!server.hasArg("plain")) { enviarError(400, "falta el cuerpo JSON"); return; }
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain"))) { enviarError(400, "JSON invalido"); return; }
  if (!in["led"].is<bool>()) { enviarError(400, "falta el campo 'led' (true/false)"); return; }

  ledOn = in["led"].as<bool>();
  digitalWrite(PIN_LED, ledOn ? HIGH : LOW);

  JsonDocument doc;
  doc["led"] = ledOn;
  doc["mensaje"] = ledOn ? "LED encendido" : "LED apagado";
  enviarJson(200, doc);
}

void handleUmbrales() {
  if (!server.hasArg("plain")) { enviarError(400, "falta el cuerpo JSON"); return; }
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain"))) { enviarError(400, "JSON invalido"); return; }

  bool cambio = false;
  if (in["temp_max"].is<float>() || in["temp_max"].is<int>()) {
    umbralTempMax = in["temp_max"].as<float>(); cambio = true;
  }
  if (in["humedad_min"].is<float>() || in["humedad_min"].is<int>()) {
    umbralHumMin = in["humedad_min"].as<float>(); cambio = true;
  }
  if (in["luz_min"].is<float>() || in["luz_min"].is<int>()) {
    umbralLuzMin = in["luz_min"].as<float>(); cambio = true;
  }

  if (!cambio) {
    enviarError(400, "ningun campo valido: usa temp_max, humedad_min o luz_min");
    return;
  }

  guardarUmbrales();

  JsonDocument doc;
  doc["guardado"] = true;
  doc["temp_max"] = umbralTempMax;
  doc["humedad_min"] = umbralHumMin;
  doc["luz_min"] = umbralLuzMin;
  enviarJson(200, doc);
}

void handleNoEncontrado() {
  enviarError(404, "ruta no encontrada");
}

// ---------------- Setup / loop ----------------
void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  pinMode(PIN_ACTUADOR, OUTPUT);
  digitalWrite(PIN_ACTUADOR, LOW);
  pinMode(PIN_ADC_EN, OUTPUT);
  pinMode(PIN_BTN1, INPUT_PULLUP);
  pinMode(PIN_BTN2, INPUT);

  cargarUmbrales();

  long suma = 0;
  for (int i = 0; i < 20; i++) { suma += touchRead(PIN_TOQUE); delay(10); }
  baseToque = suma / 20;
  Serial.printf("Base del sensor tactil: %d\n", baseToque);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando a Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\nConectado. IP: http://%s/api\n", WiFi.localIP().toString().c_str());

  server.on("/api", HTTP_GET, handleIndice);
  server.on("/api/estado", HTTP_GET, handleEstado);
  server.on("/api/sensores", HTTP_GET, handleSensores);
  server.on("/api/sensores/temperatura", HTTP_GET, handleTemperatura);
  server.on("/api/historial", HTTP_GET, handleHistorial);
  server.on("/api/eventos", HTTP_GET, handleEventos);
  server.on("/api/led", HTTP_POST, handleLed);
  server.on("/api/umbrales", HTTP_POST, handleUmbrales);
  server.onNotFound(handleNoEncontrado);
  server.begin();

  leerSensores();
  ultimaLectura = millis();
}

void loop() {
  server.handleClient();
  if (millis() - ultimaLectura >= INTERVALO_MS) {
    ultimaLectura = millis();
    leerSensores();
  }
}