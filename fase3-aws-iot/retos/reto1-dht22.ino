#include <DHT.h>

const int PIN_DHT = 15;          // el de la práctica; verifica el pinout de tu C6
DHT dht(PIN_DHT, DHT22);

// en setup(), agrega:
dht.begin();

// publicarTelemetria() queda así (cambia solo el sensor):
void publicarTelemetria() {
  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  if (isnan(temp) || isnan(hum)) {
    Serial.println("[ERROR] Lectura del DHT22 fallida");
    return;
  }
  char payload[256];
  snprintf(payload, sizeof(payload),
    "{\"dispositivo\":\"%s\",\"temperatura_c\":%.1f,\"humedad\":%.1f,"
    "\"rssi_dbm\":%d,\"heap_libre\":%u,\"led\":%s,\"contador\":%lu}",
    THING_NAME, temp, hum, WiFi.RSSI(),
    (unsigned int)ESP.getFreeHeap(),
    ledEncendido ? "true" : "false",
    (unsigned long)(contador + 1));
  if (clienteMQTT.publish(topicTelemetria, payload)) contador++;
}