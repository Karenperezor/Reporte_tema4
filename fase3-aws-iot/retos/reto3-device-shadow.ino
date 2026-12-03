#include <ArduinoJson.h>

char topicShadowUpdate[96], topicShadowDelta[96],
     topicShadowGet[96], topicShadowGetOk[96];

// en setup(), después de construir los otros topics:
snprintf(topicShadowUpdate, 96, "$aws/things/%s/shadow/update", THING_NAME);
snprintf(topicShadowDelta,  96, "$aws/things/%s/shadow/update/delta", THING_NAME);
snprintf(topicShadowGet,    96, "$aws/things/%s/shadow/get", THING_NAME);
snprintf(topicShadowGetOk,  96, "$aws/things/%s/shadow/get/accepted", THING_NAME);

void aplicarLed(bool encendido) {
  ledEncendido = encendido;
  neopixelWrite(RGB_BUILTIN, 0, encendido ? 32 : 0, 0);
}

void reportarShadow() {
  char msg[96];
  snprintf(msg, sizeof(msg),
    "{\"state\":{\"reported\":{\"led\":%s}}}", ledEncendido ? "true" : "false");
  clienteMQTT.publish(topicShadowUpdate, msg);
}

// En conectarAWS(), tras suscribirte a comandos:
clienteMQTT.subscribe(topicShadowDelta);
clienteMQTT.subscribe(topicShadowGetOk);
clienteMQTT.publish(topicShadowGet, "");   // pide el estado guardado

// En alRecibirComando(), al inicio:
if (strstr(topic, "/shadow/")) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, longitud) == DeserializationError::Ok) {
    JsonVariant d = strstr(topic, "/delta") ? doc["state"]["led"]
                                            : doc["state"]["desired"]["led"];
    if (!d.isNull()) { aplicarLed(d.as<bool>()); reportarShadow(); }
  }
  return;
}
// y en las ramas ON/OFF existentes, después de cambiar el LED: reportarShadow();