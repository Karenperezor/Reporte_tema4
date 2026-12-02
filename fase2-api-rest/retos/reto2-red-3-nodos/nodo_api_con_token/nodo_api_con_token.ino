/*
  Reto 2 - Nodo ESP32 con API protegida por token (X-API-Key)
  Sensores simulados (como en la versión del Reto 1). Se carga el MISMO código
  en las 3 placas cambiando solo NODO_ID y NODO_NOMBRE.

  Librerías: ArduinoJson v7
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>

// ---------- CONFIG (cambia esto en cada placa) ----------
const int   NODO_ID     = 3;          // 1, 2 o 3
const char* NODO_NOMBRE = "Mesa 3";   // "Mesa 2", "Mesa 3"

const char* WIFI_SSID = "Docentes-ITSOEH";   // cambia por tu red si usas placa real
const char* WIFI_PASS = "b0;(ka6,$1u-";

const char* API_KEY = "mi-clave-secreta-2026";   // misma clave en cliente_api.py

#define PIN_LED 2

const float HIST_TEMP = 2.0, HIST_HUM = 5.0, HIST_LUZ = 5.0;
const unsigned long INTERVALO_LECTURA_MS = 2000;
const int MAX_EVENTOS = 20;

// ---------- GLOBALES ----------
WebServer server(80);
Preferences prefs;

struct Umbrales { float temp_max, humedad_min, luz_min; } umbrales;
struct Evento { char umbral[16]; char estado[12]; float valor, limite; unsigned long uptime_s; };

Evento eventos[MAX_EVENTOS];
int eventosCount = 0, eventosHead = 0;

bool alarmaTemp = false, alarmaHum = false, alarmaLuz = false;
float lastTemp = NAN, lastHum = NAN, lastLuz = NAN;
unsigned long lastRead = 0;

// ---------- SIMULACIÓN ----------
float ruido(float a) { return (random(-1000, 1001) / 1000.0) * a; }

void simularSensores() {
  float t = millis() / 1000.0;
  float fase = NODO_ID * 1.3;   // cada nodo con valores distintos
  lastTemp = 27.0 + 5.0  * sin(2 * PI * t / 60.0 + fase)  + ruido(0.3);
  lastHum  = 55.0 + 20.0 * sin(2 * PI * t / 90.0 + fase)  + ruido(1.0);
  lastLuz  = 50.0 + 40.0 * sin(2 * PI * t / 120.0 + fase) + ruido(1.0);
  lastHum = constrain(lastHum, 0, 100);
  lastLuz = constrain(lastLuz, 0, 100);
}

// ---------- NVS ----------
void cargarUmbrales() {
  prefs.begin("umbrales", true);
  umbrales.temp_max    = prefs.getFloat("temp_max", 30.0);
  umbrales.humedad_min = prefs.getFloat("humedad_min", 40.0);
  umbrales.luz_min     = prefs.getFloat("luz_min", 20.0);
  prefs.end();
}

void guardarUmbrales() {
  prefs.begin("umbrales", false);
  prefs.putFloat("temp_max", umbrales.temp_max);
  prefs.putFloat("humedad_min", umbrales.humedad_min);
  prefs.putFloat("luz_min", umbrales.luz_min);
  prefs.end();
}

// ---------- EVENTOS / ALARMAS ----------
void registrarEvento(const char* umbral, const char* estado, float valor, float limite) {
  Evento &e = eventos[eventosHead];
  strncpy(e.umbral, umbral, sizeof(e.umbral) - 1);  e.umbral[sizeof(e.umbral) - 1] = '\0';
  strncpy(e.estado, estado, sizeof(e.estado) - 1);  e.estado[sizeof(e.estado) - 1] = '\0';
  e.valor = valor; e.limite = limite; e.uptime_s = millis() / 1000;
  eventosHead = (eventosHead + 1) % MAX_EVENTOS;
  if (eventosCount < MAX_EVENTOS) eventosCount++;
  Serial.printf("[EVENTO] %s %s valor=%.1f limite=%.1f\n", umbral, estado, valor, limite);
}

void evaluarAlarmas() {
  if (!alarmaTemp && lastTemp >= umbrales.temp_max) { alarmaTemp = true; registrarEvento("temp_max", "ACTIVADA", lastTemp, umbrales.temp_max); }
  else if (alarmaTemp && lastTemp <= umbrales.temp_max - HIST_TEMP) { alarmaTemp = false; registrarEvento("temp_max", "RESTAURADA", lastTemp, umbrales.temp_max); }

  if (!alarmaHum && lastHum <= umbrales.humedad_min) { alarmaHum = true; registrarEvento("humedad_min", "ACTIVADA", lastHum, umbrales.humedad_min); }
  else if (alarmaHum && lastHum >= umbrales.humedad_min + HIST_HUM) { alarmaHum = false; registrarEvento("humedad_min", "RESTAURADA", lastHum, umbrales.humedad_min); }

  if (!alarmaLuz && lastLuz <= umbrales.luz_min) { alarmaLuz = true; registrarEvento("luz_min", "ACTIVADA", lastLuz, umbrales.luz_min); }
  else if (alarmaLuz && lastLuz >= umbrales.luz_min + HIST_LUZ) { alarmaLuz = false; registrarEvento("luz_min", "RESTAURADA", lastLuz, umbrales.luz_min); }

  digitalWrite(PIN_LED, (alarmaTemp || alarmaHum || alarmaLuz) ? HIGH : LOW);
}

// ---------- HTTP + AUTENTICACIÓN ----------
void enviarJSON(int code, JsonDocument &doc) {
  String out; serializeJson(doc, out);
  server.send(code, "application/json", out);
}

void enviarError(int code, const char* msg) {
  JsonDocument doc; doc["error"] = msg; enviarJSON(code, doc);
}

// Devuelve true si el encabezado X-API-Key es correcto; si no, responde 401
bool autorizado() {
  String key = server.header("X-API-Key");
  if (key.length() == 0 || key != API_KEY) {
    Serial.println("[AUTH] 401 - token ausente o invalido");
    enviarError(401, "No autorizado: falta X-API-Key o es invalida");
    return false;
  }
  return true;
}

// Registra una ruta protegida con token
void ruta(const char* uri, HTTPMethod metodo, void (*h)()) {
  server.on(uri, metodo, [h]() { if (autorizado()) h(); });
}

// ---------- ENDPOINTS ----------
void handleGetLecturas() {
  JsonDocument doc;
  doc["nodo"] = NODO_NOMBRE;
  doc["temperatura"] = lastTemp;
  doc["humedad"] = lastHum;
  doc["luz"] = lastLuz;
  doc["alarma"] = (alarmaTemp || alarmaHum || alarmaLuz);
  doc["uptime_s"] = millis() / 1000;
  enviarJSON(200, doc);
}

void handleGetUmbrales() {
  JsonDocument doc;
  doc["temp_max"] = umbrales.temp_max;
  doc["humedad_min"] = umbrales.humedad_min;
  doc["luz_min"] = umbrales.luz_min;
  enviarJSON(200, doc);
}

void handlePostUmbrales() {
  if (!server.hasArg("plain")) { enviarError(400, "Falta el cuerpo JSON"); return; }
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) { enviarError(400, "JSON invalido"); return; }

  Umbrales n = umbrales;
  bool alguno = false;
  if (doc["temp_max"].is<float>())    { n.temp_max = doc["temp_max"];       alguno = true; }
  if (doc["humedad_min"].is<float>()) { n.humedad_min = doc["humedad_min"]; alguno = true; }
  if (doc["luz_min"].is<float>())     { n.luz_min = doc["luz_min"];         alguno = true; }
  if (!alguno) { enviarError(400, "Envia temp_max, humedad_min o luz_min"); return; }

  if (n.temp_max < -40 || n.temp_max > 80 || n.humedad_min < 0 || n.humedad_min > 100 ||
      n.luz_min < 0 || n.luz_min > 100) { enviarError(400, "Valor fuera de rango"); return; }

  umbrales = n;
  guardarUmbrales();
  handleGetUmbrales();
}

void handleGetEventos() {
  JsonDocument doc;
  doc["total"] = eventosCount;
  JsonArray arr = doc["eventos"].to<JsonArray>();
  int start = (eventosCount < MAX_EVENTOS) ? 0 : eventosHead;
  for (int i = 0; i < eventosCount; i++) {
    Evento &e = eventos[(start + i) % MAX_EVENTOS];
    JsonObject o = arr.add<JsonObject>();
    o["umbral"] = e.umbral; o["estado"] = e.estado;
    o["valor"] = e.valor;   o["limite"] = e.limite; o["uptime_s"] = e.uptime_s;
  }
  enviarJSON(200, doc);
}

// ---------- SETUP / LOOP ----------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  randomSeed(esp_random());
  cargarUmbrales();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\n%s - IP: %s\n", NODO_NOMBRE, WiFi.localIP().toString().c_str());

  // Necesario para poder leer el encabezado X-API-Key
  const char* headerKeys[] = {"X-API-Key"};
  server.collectHeaders(headerKeys, 1);

  ruta("/api/lecturas", HTTP_GET,  handleGetLecturas);
  ruta("/api/umbrales", HTTP_GET,  handleGetUmbrales);
  ruta("/api/umbrales", HTTP_POST, handlePostUmbrales);
  ruta("/api/eventos",  HTTP_GET,  handleGetEventos);
  server.onNotFound([]() { enviarError(404, "Ruta no encontrada"); });
  server.begin();

  simularSensores();
}

void loop() {
  server.handleClient();
  if (millis() - lastRead >= INTERVALO_LECTURA_MS) {
    lastRead = millis();
    simularSensores();
    evaluarAlarmas();
  }
}