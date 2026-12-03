# 🛰️ Nodo de telemetría seguro: CoAP → API REST → AWS IoT Core (mTLS)

> Reporte técnico y repositorio único de los tres laboratorios de **Internet de las Cosas**
> ITIC · Instituto Tecnológico Superior del Occidente del Estado de Hidalgo (ITSOEH)

**Equipo:** Jacob Salas Andrea, Martínez Martínez Freyra Wendy, Mera Ibarra Carol, Pérez Ortiz Karen, Santiago Resendiz Melanie · 7.° semestre, grupo B
**Asignatura / Profesor:** Internet de las Cosas · Prof. Saúl Isaí Soto Ortiz
**Placa principal:** ESP32 (ESP32-C6 en Fase 1 y 3; ESP32 Dev Module / LilyGO TTGO T-Display en Fase 2)

---

## 📑 Índice

1. [Introducción](#1-introducción)
2. [Estructura de archivos](#2-estructura-de-archivos)
3. [Materiales](#3-materiales)
4. [Marco teórico](#4-marco-teórico)
5. [Esquema de funcionamiento](#5-esquema-de-funcionamiento)
6. [Configuración del entorno](#6-configuración-del-entorno)
7. [Fase 1: CoAP](#7-fase-1-telemetría-ligera-con-coap)
8. [Fase 2: API REST](#8-fase-2-api-rest-en-el-esp32)
9. [Fase 3: AWS IoT Core con mTLS](#9-fase-3-telemetría-segura-en-aws-iot-core-con-mtls)
10. [Integración y tabla comparativa](#10-integración-de-las-tres-fases)
11. [Resultados](#11-resultados)
12. [Solución de problemas frecuentes](#12-solución-de-problemas-frecuentes)
13. [Preguntas de análisis](#13-preguntas-de-análisis)
14. [Trabajos de mejora](#14-trabajos-de-mejora)
15. [Conclusiones](#15-conclusiones)
16. [Referencias](#16-referencias)

---

## 1. Introducción

**Problemática.** Un nodo IoT (ESP32 con sensores) debe entregar sus datos de forma útil y segura. Según el escenario, no sirve el mismo mecanismo: en una red local con recursos mínimos basta un protocolo ligero; para integrarse con aplicaciones web conviene una API; y para llegar a internet se necesita cifrado y autenticación del dispositivo.

**Escenario de aplicación.** Un nodo de monitoreo ambiental (temperatura, humedad, luz) en una mesa de laboratorio. El **mismo nodo** evoluciona en tres fases:

| Fase | Qué se construye | Qué aporta | Qué le falta (y la siguiente fase corrige) |
|---|---|---|---|
| 1 | Servidor **CoAP** en el ESP32 | Telemetría ligera sobre UDP | Sin cifrado ni autenticación |
| 2 | **API REST** generada por el ESP32 | Datos en JSON, códigos HTTP, token `X-API-Key` | HTTP sin TLS: el token viaja en texto plano |
| 3 | **MQTT sobre TLS (mTLS)** hacia AWS IoT Core | Cifrado + autenticación mutua con certificados X.509 | — |

Cada fase reutiliza la capa de percepción de la anterior (lectura de sensores y actuador) y cambia **solo la forma de entregar los datos**.

---

## 2. Estructura de archivos

El repositorio agrupa el firmware y los clientes de cada fase en su propia carpeta; las capturas de evidencia se guardan en `img/`.

```
Reporte_tema4/
├── fase1-coap/
│   ├── Practica_.ino              # Servidor CoAP (/sensor, /led con LED real)
│   └── cliente_coap.py            # Cliente aiocoap (pruebas P1-P4)
├── fase2-api-rest/
│   └── retos/
│       ├── reto1-alarma-umbrales/
│       │   └── reto1_alarma_umbrales.ino   # API + umbrales en NVS + alarma con histéresis
│       ├── reto2-red-3-nodos/
│       │   ├── nodo_api_con_token/
│       │   │   └── nodo_api_con_token.ino   # Nodo con X-API-Key
│       │   ├── cliente_api.py     # Cliente HTTP con token
│       │   └── tablero.py         # Tablero de 3 nodos + CSV
│       └── reto3-store-forward/
│           └── reto3_store_forward.ino      # Búfer fuera de línea
├── fase3-aws-iot/
│   ├── ESP32_AWS_IoT/
│   │   ├── ESP32_AWS_IoT.ino      # Telemetría MQTT + comandos
│   │   ├── credenciales.h         # Wi-Fi, endpoint, Thing (NO subir con datos reales)
│   │   └── certificados.h         # CA, certificado y clave (NO subir con datos reales)
│   ├── retos/
│   │   ├── reto1-dht22.ino        # Telemetría con DHT22 real
│   │   ├── reto2-regla-iot.txt    # Regla de IoT con alerta (consulta SQL)
│   │   └── reto3-device-shadow.ino# Device Shadow
│   └── cliente_aws.py             # Cliente MQTT de escritorio (mTLS)
├── img/                           # Capturas p1.jpeg a p14.jpeg (Fig. 4 a 8)
└── README.md
```

### 🔐 Seguridad del repositorio

En el repositorio, `certificados.h` y `credenciales.h` se publican como **plantillas vacías**: la contraseña del Wi-Fi, el endpoint, la CA, el certificado y la clave privada se llenan solo en la copia local de cada equipo. Para que los archivos `.pem`/`.key` y el CSV de lecturas no lleguen a GitHub, el `.gitignore` recomendado es:

```gitignore
*.pem
*.key
*.crt
lecturas.csv
```

La clave privada es la identidad del dispositivo: quien la tenga puede suplantar al ESP32. Si llegara a publicarse por error, el certificado correspondiente debe **desactivarse y eliminarse en AWS** y reemplazarse por uno nuevo.

---

## 3. Materiales

| Material | Uso |
|---|---|
| ESP32-C6 (Fase 1 y 3) | Nodo con Wi-Fi 2.4 GHz |
| ESP32 Dev Module / LilyGO TTGO T-Display (Fase 2) | Nodo de la API REST |
| LED + resistencia | Actuador (Fase 1: GPIO 3; Fase 2: GPIO 4 en el reto 1 y GPIO 2 en los nodos del reto 2) |
| LED RGB integrado del ESP32-C6 | Actuador de la Fase 3 (controlado con `neopixelWrite`) |
| Buzzer o relé | Alarma automática (Fase 2, GPIO 25) |
| Sensor DHT22 | Telemetría real (Fase 3, reto 1, GPIO 15) |
| Cuenta de AWS (región `us-east-1` en este proyecto) | AWS IoT Core |
| PC con Python 3 | Clientes y tablero |
| Red Wi-Fi 2.4 GHz con salida a internet | Conectividad (NTP y AWS) |

**Software y librerías**

| Herramienta | Para qué |
|---|---|
| Arduino IDE + soporte ESP32 | Compilar y cargar firmware |
| `CoAPSimple` (hirotakster) | Servidor CoAP en Arduino |
| `ArduinoJson` 7.x | JSON en la API REST y Device Shadow |
| `PubSubClient` | Cliente MQTT |
| `DHT sensor library` | Lectura del DHT22 |
| `aiocoap` (Python) | Cliente CoAP |
| `requests` (Python) | Cliente de la API REST |
| `paho-mqtt` (Python) | Cliente MQTT de escritorio |

---

## 4. Marco teórico

**CoAP (RFC 7252).** Protocolo de aplicación pensado para dispositivos con recursos limitados. Usa **UDP** (puerto 5683), tiene mensajes compactos y un modelo parecido a REST (`GET`, `POST`, códigos como `2.05 Content` o `4.04 Not Found`). Cada petición lleva un **Message ID** y un **Token** que permite al cliente relacionar la respuesta. Es ligero porque evita el costo de TCP, aunque por eso mismo la fiabilidad y la seguridad hay que añadirlas (mensajes confirmables, DTLS).

**API REST sobre HTTP.** Estilo de arquitectura basado en recursos identificados por URL, métodos HTTP (`GET`/`POST`) y representaciones, aquí en **JSON**. Los **códigos de estado** (200, 400, 401, 404, 503) comunican el resultado. Sobre TCP/80 es simple de consumir desde un navegador o `requests`, pero sin TLS el tráfico (incluido el token) es legible en la red.

**MQTT sobre TLS (mTLS) y AWS IoT Core.** MQTT es un protocolo de publicación/suscripción sobre TCP. En AWS IoT Core se usa el puerto **8883** con **TLS**. La **autenticación mutua (mTLS)** significa que:

- el dispositivo valida al servidor con la **CA raíz de Amazon**, y
- el servidor valida al dispositivo con su **certificado X.509** y la clave privada.

Una **política de mínimos privilegios** limita qué `Client ID` puede conectar y a qué *topics* puede publicar o suscribirse. Un **Device Shadow** es un documento JSON en la nube que guarda el estado *reported* y *desired* del dispositivo.

**Por qué importa la hora (NTP).** Los certificados X.509 tienen fecha de inicio y de caducidad; si el reloj del ESP32 marca 1970, el handshake TLS falla.

---

## 5. Esquema de funcionamiento

```mermaid
flowchart LR
    subgraph NODO["Nodo ESP32 (misma capa de percepción)"]
        S[Sensores<br/>temperatura / humedad / luz] --> L[Lógica + actuador<br/>LED / buzzer]
    end

    L -- "Fase 1 · UDP 5683<br/>CoAP GET/POST" --> C1[Cliente CoAP<br/>cliente_coap.py]
    L -- "Fase 2 · TCP 80<br/>HTTP + JSON + X-API-Key" --> C2[Cliente REST<br/>cliente_api.py / tablero.py]
    L -- "Fase 3 · TCP 8883<br/>MQTT + TLS (mTLS)" --> AWS[(AWS IoT Core)]
    AWS --> T[MQTT Test Client<br/>cliente_aws.py]
    T -- "comandos ON/OFF" --> AWS
```

**Secuencia de arranque en Fase 3**

```
Wi-Fi → NTP (hora válida) → cargar CA + cert + clave → MQTT/TLS :8883
      → suscribir  esp32/<THING>/comandos
      → publicar   esp32/<THING>/telemetria  (cada 10 s)
```

---

## 6. Configuración del entorno

### 6.1 Arduino IDE
1. Se instaló el soporte de placas **ESP32** desde el Gestor de Placas.
2. Se instalaron las librerías `CoAPSimple`, `ArduinoJson` (7.x), `PubSubClient` y `DHT sensor library`.
3. En cada fase se seleccionó la placa correspondiente (ESP32-C6 o *ESP32 Dev Module*) y su puerto COM.
4. El Monitor Serie se usó a **115200** baudios, la velocidad que fijan todos los sketches con `Serial.begin(115200)`.

### 6.2 Python
Los clientes de escritorio dependen de tres paquetes:
```bash
pip install aiocoap requests paho-mqtt
```

### 6.3 Direcciones IP
Cada ESP32 imprime su IP en el Monitor Serie al conectarse. Esa IP es la que usan los clientes:

- `IP_ESP32` en `cliente_coap.py`
- la lista `NODOS` en `cliente_api.py`

### 6.4 Configuración de AWS IoT Core (Fase 3)
1. Se creó el **Thing** `ESP32_Mesa_01`.
2. Se generó un **certificado X.509** con claves automáticas y se descargaron el certificado del dispositivo, la clave privada y `AmazonRootCA1.pem`. La clave privada solo se puede descargar una vez.
3. Se **activó** el certificado.
4. Se creó y adjuntó una **política** de mínimos privilegios, limitada a la región `us-east-1`, al Client ID del Thing y a sus topics (el ID de cuenta se omite):
```json
{
  "Version": "2012-10-17",
  "Statement": [
    { "Effect": "Allow", "Action": "iot:Connect",
      "Resource": "arn:aws:iot:us-east-1:<ID_CUENTA>:client/ESP32_Mesa_01" },
    { "Effect": "Allow", "Action": "iot:Publish",
      "Resource": "arn:aws:iot:us-east-1:<ID_CUENTA>:topic/esp32/ESP32_Mesa_01/*" },
    { "Effect": "Allow", "Action": "iot:Subscribe",
      "Resource": "arn:aws:iot:us-east-1:<ID_CUENTA>:topicfilter/esp32/ESP32_Mesa_01/*" },
    { "Effect": "Allow", "Action": "iot:Receive",
      "Resource": "arn:aws:iot:us-east-1:<ID_CUENTA>:topic/esp32/ESP32_Mesa_01/*" }
  ]
}
```
   Para el reto del Device Shadow, la política también necesita permitir los topics reservados `$aws/things/ESP32_Mesa_01/shadow/*`. Además, `cliente_aws.py` se conecta con el Client ID `ESP32_Mesa_01_pc`, por lo que ese identificador también debe estar permitido en `iot:Connect` para que AWS acepte al cliente de escritorio.
5. Se tomó el **endpoint** de *Configuración → Endpoint de datos de dispositivo*.
6. Con esos datos se llenaron las copias locales de `credenciales.h` y `certificados.h`, cuya estructura es la siguiente.

**`credenciales.h`**
```cpp
const char* WIFI_SSID     = "";
const char* WIFI_PASSWORD = "";
const char* AWS_ENDPOINT  = "";            // xxxxxx-ats.iot.us-east-1.amazonaws.com
const char* THING_NAME    = "ESP32_Mesa_01";
```

**`certificados.h`** (el contenido de cada `.pem` va entre las marcas `R"EOF(` y `)EOF"`)
```cpp
const char* AWS_CA_RAIZ = R"EOF(
-----BEGIN CERTIFICATE-----
...
-----END CERTIFICATE-----
)EOF";

const char* AWS_CERT_DISPOSITIVO = R"EOF(
-----BEGIN CERTIFICATE-----
...
-----END CERTIFICATE-----
)EOF";

const char* AWS_CLAVE_PRIVADA = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
...
-----END RSA PRIVATE KEY-----
)EOF";
```

---

## 7. Fase 1: Telemetría ligera con CoAP

**Archivos:** `fase1-coap/Practica_.ino`, `fase1-coap/cliente_coap.py`
**Transporte:** UDP · puerto **5683** · formato `text/plain`

### 7.1 Recursos del servidor

| Recurso | Método | Qué hace | Respuesta |
|---|---|---|---|
| `/sensor` | GET | Devuelve temperatura **simulada** (25.4–30.3 °C) | `Temp: 27.10 C` |
| `/led` | POST | Payload `ON` enciende y `OFF` apaga el LED (GPIO 3) | `Estado: OK ... LED ON/OFF` |
| otra ruta | cualquiera | No existe | `4.04 Not Found` (esperado) |

### 7.2 Código explicado por secciones

**a) Librerías y objetos**
```cpp
#include <WiFi.h>
#include <WiFiUdp.h>
#include <coap-simple.h>
WiFiUDP udp;
Coap coap(udp);
```
CoAP viaja sobre UDP, por eso se crea un `WiFiUDP` y se le pasa a la librería.

**b) `callback_led()`**: copia el payload a un arreglo con `\0` final (el payload llega como bytes sin terminador), lo convierte en `String`, le aplica `trim()` y decide: `ON` → `digitalWrite(HIGH)`, `OFF` → `LOW`, otro → mensaje de comando no reconocido.

**c) `callback_sensor()`**: genera `25.4 + random(0,50)/10.0` y responde en texto plano.

**d) Respuesta con Token**
```cpp
coap.sendResponse(ip, port, packet.messageid, msg, strlen(msg),
                  COAP_CONTENT, COAP_TEXT_PLAIN,
                  packet.token, packet.tokenlen);
```
Se devuelven el *Message ID* y el **Token** de la petición para que el cliente pueda asociar la respuesta.

**e) `setup()`**: LED apagado al arrancar, conexión Wi-Fi, impresión de la IP, registro de rutas (`coap.server(callback_led, "led")`, `coap.server(callback_sensor, "sensor")`) y `coap.start()` (abre UDP 5683). La IP que imprime el servidor en el Monitor Serie (Fig. 1) es la que se configura en el cliente.

**f) `loop()`**: solo `coap.loop()`. No hay `delay()` largos para no dejar de atender peticiones.

### 7.3 Cliente CoAP (`cliente_coap.py`)

Usa `aiocoap` de forma asíncrona. La función `pedir()` arma el mensaje, espera la respuesta con *timeout* de 10 s e imprime `código | payload`; si no hay respuesta, imprime el tipo de excepción (por ejemplo `TimeoutError`) en lugar de detenerse. El script ejecuta las pruebas siguientes, cuya salida se ve en la Fig. 2:

| Prueba | Acción | Resultado esperado |
|---|---|---|
| P1 / P4 | `GET /sensor` ×5 | `2.05 Content` con valores distintos |
| P2 | `POST /led` `ON`, espera 2 s, `OFF` | LED enciende y apaga |
| P3 | `GET /temperatura` | `4.04 Not Found` |

```bash
python cliente_coap.py
```

### 7.4 Retos de la fase

| Reto | Cómo se resolvió | Consideraciones de implementación |
|---|---|---|
| Encender un LED real desde `/led` | Recurso `/led` con `pinMode`/`digitalWrite` en GPIO 3; el LED arranca apagado en `setup()` y el resultado se ve en la Fig. 3 | El payload CoAP llega como bytes sin terminador, así que se copia a un arreglo con `\0` final. Además se aplica `trim()` para que un espacio o salto de línea enviado por el cliente no impida reconocer `ON`/`OFF`; cualquier otro texto recibe la respuesta "comando no reconocido" |
| Leer un sensor real | En el firmware del repositorio, `callback_sensor()` conserva la temperatura simulada (`25.4 + random(0,50)/10.0`) | Sustituir la simulación solo requiere cambiar el cálculo dentro de `callback_sensor()`: el recurso `/sensor`, el formato `text/plain` y la respuesta con Token se mantienen iguales |

### 7.5 Evidencias

| # | Captura | Referenciada en |
|---|---|---|
| Fig. 1 | Monitor Serie con la IP del servidor | §7.2 e |
| Fig. 2 | Salida de `cliente_coap.py` (P1–P4) | §7.3 |
| Fig. 3 | LED encendido por `/led` | §7.4 |

![Fig. 1: IP del servidor CoAP en el Monitor Serie](evidencias/fase1_serial.png)

![Fig. 2: salida de cliente_coap.py en las pruebas P1 a P4](evidencias/fase1_cliente.png)

![Fig. 3: LED encendido mediante POST /led](evidencias/fase1_led.jpg)

**Sobre la observación (CoAP Observe).** El servidor trabaja con el modelo petición/respuesta: cada `GET /sensor` genera una lectura nueva y la devuelve una sola vez. El código no registra observadores ni envía notificaciones (opción Observe, RFC 7641), por lo que el cliente obtiene valores actualizados repitiendo la petición, como hace la prueba P1/P4 con cinco `GET` seguidos.

---

## 8. Fase 2: API REST en el ESP32

**Transporte:** HTTP/TCP puerto **80** · formato **JSON**
Reutiliza la capa de percepción (sensores simulados + LED/actuador) y cambia la forma de entregar los datos: de mensajes UDP cortos a recursos HTTP con JSON y códigos de estado.

Se trabajó con cinco placas: una LilyGO TTGO T-Display para el reto 1, tres nodos para la red del reto 2 (Mesa 1 ESP32-C6 en `10.6.0.74`, Mesa 2 Heltec WiFi LoRa 32 V3 en `10.6.0.32`, Mesa 3 ESP32 en `10.6.0.134`) y una ESP32-C6 para el reto 3. Sin DHT22 ni LDR, la temperatura y la humedad se simularon por software. El consumo desde un cliente HTTP se ve en la Fig. 4: el navegador pide `GET /api/sensores` y el ESP32 responde con el JSON de temperatura, humedad, luz, estado del LED y `uptime_s`.

![Fig. 4: GET /api/sensores consumido desde el navegador](img/p9.jpeg)

### 8.1 Endpoints (reto 1, `reto1_alarma_umbrales.ino`)

| Método | Ruta | Descripción |
|---|---|---|
| GET | `/api` | Índice de endpoints |
| GET | `/api/estado` | IP, RSSI, memoria libre, uptime, voltaje, botones, alarma y umbrales |
| GET | `/api/sensores` | Temperatura, humedad, luz, LED y alarma |
| GET | `/api/sensores/temperatura` | Solo temperatura |
| GET | `/api/historial` | Últimas 10 lecturas |
| GET | `/api/eventos` | Registro de eventos de alarma (hasta 20) |
| POST | `/api/led` | `{"led": true}` enciende/apaga |
| POST | `/api/umbrales` | `{"temp_max":30,"humedad_min":40,"luz_min":20}` |
| * | otra ruta | `404` JSON |

### 8.2 Códigos de estado usados

| Código | Cuándo |
|---|---|
| 200 | Petición correcta |
| 400 | Falta el cuerpo, JSON inválido o campo faltante/fuera de rango |
| 401 | Falta `X-API-Key` o es incorrecta (reto 2) |
| 404 | Ruta no encontrada |
| 503 | Sensor no disponible (`SIMULAR_DHT 0`) |

### 8.3 Código explicado por secciones (reto 1)

- **Utilidades `enviarJson()` / `enviarError()`**: serializan con ArduinoJson y responden con `application/json`. Todas las respuestas, incluso los errores, son JSON.
- **NVS (`Preferences`)**: `cargarUmbrales()` y `guardarUmbrales()` guardan `tmax`, `hmin`, `lmin` en memoria no volátil; los umbrales **sobreviven a un reinicio**.
- **Lectura de sensores**: cada 10 s (`INTERVALO_MS`) `leerSensores()` genera temperatura y humedad simuladas (senoide + ruido) y toma la luz de un pin táctil (`touchRead`) mapeado a 0–100 %. Guarda la lectura en un **búfer circular** de 10 posiciones.
- **Alarma con histéresis (`evaluarAlarma()`)**: se activa al cruzar un umbral y solo se apaga cuando **todas** las variables regresan con margen (`HIST_TEMP=2`, `HIST_HUM=5`, `HIST_LUZ=5`). Así se evita que el actuador parpadee cerca del límite. Cada cambio se guarda con `registrarEvento()` en otro búfer circular (20 eventos).
- **Handlers**: `handleLed()` y `handleUmbrales()` validan el cuerpo (`hasArg("plain")`, `deserializeJson`, tipo de campo) y devuelven `400` con mensaje claro si algo falla.
- **`loop()`**: `server.handleClient()` + temporizador con `millis()` (sin `delay()`).

### 8.4 Reto 1: Alarma automática con umbrales persistentes

Probar:
```bash
curl http://<IP>/api/estado
curl -X POST http://<IP>/api/umbrales -H "Content-Type: application/json" \
     -d "{\"temp_max\":26,\"humedad_min\":40,\"luz_min\":20}"
curl http://<IP>/api/eventos
# Reiniciar la placa y volver a consultar /api/estado: los umbrales deben conservarse
```

**Evidencia.** En los nodos de la red se usó la misma lógica, pero con una alarma independiente por umbral y eventos `ACTIVADA` / `RESTAURADA`. En el Monitor Serie de la Mesa 1 y la Mesa 2 (Fig. 5a) se ve la histéresis: `temp_max` se activa con 30.2 °C y no se restaura hasta 27.5 °C, por debajo de 28 °C (30 − 2); `humedad_min` se activa con 37.7 % y se restaura con 46.3 %, por encima de 45 % (40 + 5). La Fig. 5b muestra en el código el registro de rutas y el ciclo de lectura que llama a `evaluarAlarmas()`, y la Fig. 5c la consulta desde Python de los umbrales guardados y de 8 eventos.

![Fig. 5a: eventos de alarma en la Mesa 1 y la Mesa 2](img/p7.jpeg)

![Fig. 5b: registro de rutas y ciclo de lectura en el código del nodo](img/p2.jpeg)

![Fig. 5c: lectura, umbrales y eventos consultados desde Python](img/p8.jpeg)

**Qué falló / cómo se resolvió:**
- **Sin sensores físicos.** No contábamos con DHT22 ni LDR. La temperatura y la humedad se simularon (`SIMULAR_DHT 1`) y la luz se tomó del sensor táctil del GPIO 13, calibrado al arrancar promediando 20 lecturas.
- **Alarma inestable cerca del límite.** Cuando el valor rondaba el umbral, la alarma cambiaba en cada lectura y llenaba la lista de eventos. Se resolvió con histéresis: 2 °C en temperatura y 5 % en humedad y luz.
- **Error de compilación en `/api/estado`.** La sintaxis anidada de versiones anteriores de ArduinoJson no compila en la 7.x; se corrigió creando el objeto con `doc["umbrales"].to<JsonObject>()`.
- **Actuador.** Sin buzzer ni relé disponibles, en los nodos de la red la alarma se mostró con el LED del GPIO 2; el firmware del reto 1 ya deja el GPIO 25 listo para conectar uno.

### 8.5 Reto 2: Red de tres nodos con tablero (y token)

Se carga **el mismo firmware** en las 3 placas cambiando solo `NODO_ID` y `NODO_NOMBRE`; cada nodo simula valores con una **fase distinta** (`NODO_ID * 1.3`) para que las lecturas no coincidan. Cada nodo actualiza sus lecturas cada 2 s (`INTERVALO_LECTURA_MS`) y aplica la misma histéresis del reto 1 (2 °C, 5 % y 5 %), con una alarma independiente por umbral que enciende el LED del GPIO 2.

**Autenticación con token (`X-API-Key`)**

- `server.collectHeaders()` es necesario para que el servidor pueda leer ese encabezado.
- `ruta(uri, metodo, handler)` envuelve cada handler: si `autorizado()` es falso responde **401** y no ejecuta el handler.

| Método | Ruta (protegida) |
|---|---|
| GET | `/api/lecturas` |
| GET / POST | `/api/umbrales` (valida rangos: temp −40 a 80, humedad y luz 0–100) |
| GET | `/api/eventos` |

**`cliente_api.py`**: librería cliente con `get()`, `post()` y `get_lectura()`; agrega el encabezado, aplica *timeout* de 3 s y traduce el 401 a `PermissionError`. Las IPs se definen en `NODOS`.

**`tablero.py`**: cada 2 s consulta los 3 nodos **en paralelo** con `ThreadPoolExecutor`, guarda cada lectura en `lecturas.csv`, redibuja una tabla en consola con colores ANSI y **tolera nodos caídos**: la función `consultar()` nunca lanza excepciones, conserva la última lectura del nodo y la marca como `DESACTUALIZADO (hace Ns)`. Cuando el nodo vuelve a responder, se reincorpora solo. El tablero importa `NODOS` y `get_lectura` de un módulo llamado `cliente`; en el repositorio ese módulo está guardado como `cliente_api.py`, por lo que el import y el nombre del archivo deben coincidir para ejecutarlo.

```bash
python cliente_api.py     # prueba rápida contra el primer nodo
python tablero.py         # tablero (Ctrl+C para salir)
```

**Evidencia.** Sin el encabezado, los tres nodos responden `401 Unauthorized` con `{"error":"No autorizado: falta X-API-Key o es invalida"}` (Fig. 6). En el tablero, a las 16:47:42 la Mesa 1 no responde y aparece SIN CONEXIÓN mientras las otras dos siguen en línea (Fig. 7a); a las 16:48:02 están fuera la Mesa 1 y la Mesa 2 y la Mesa 3 se sigue leyendo sin que el programa se detenga (Fig. 7b); a las 16:48:23 las tres se reincorporaron solas (Fig. 7c). Cada lectura queda en `lecturas.csv` con fecha, hora, nodo y valores (Fig. 7d).

![Fig. 6: peticiones sin token rechazadas con 401](img/p3.jpeg)

![Fig. 7a: tablero con la Mesa 1 sin conexión](img/p4.jpeg)

![Fig. 7b: tablero con dos nodos caídos; la Mesa 3 se sigue leyendo](img/p5.jpeg)

![Fig. 7c: los tres nodos reincorporados](img/p6.jpeg)

![Fig. 7d: lecturas.csv con las tres mesas](img/p1.jpeg)

**Qué falló / cómo se resolvió:**
- **Las IP cambiaron entre sesiones.** La primera lista de `cliente_api.py` tenía `10.6.0.23`, `10.6.0.3` y `192.168.1.47`; la Mesa 3 incluso estaba en otra red. El router asigna las IP por DHCP, así que se tomaron de nuevo del Monitor Serie, se conectaron las tres placas a la misma red y se actualizó `NODOS`.
- **Tiempo de espera agotado.** Un `curl` a la Mesa 1 se quedó sin respuesta mientras la placa se reconectaba (Fig. 6). Por eso se usó un límite de 3 s (`-m 3` en curl y `TIMEOUT = 3` en el cliente): el nodo se marca fuera de línea en lugar de bloquear el tablero.
- **Lectura del token.** El `WebServer` descarta los encabezados que no se le piden; sin `server.collectHeaders()` el nodo no puede leer `X-API-Key`.

### 8.6 Reto 3: Telemetría con búfer fuera de línea (store-and-forward)

Para la nube se eligió **MQTT** con el broker público de HiveMQ (`broker.hivemq.com:1883`). El nodo (ESP32-C6, `esp32-mesa-03`) mantiene su API REST y, en cada vuelta del `loop()`, la función `tareaNube()` maneja el búfer y la conexión:

1. Cada 30 s genera una lectura con un `id` consecutivo y una marca de tiempo `ts` (hora UTC obtenida por NTP) y la guarda en un **búfer circular** local.
2. Si hay Wi-Fi y broker, vacía el búfer **en orden** y publica cada lectura en `itsoeh/iot/Duwiduwa/mesa03/telemetria`. Una lectura solo sale del búfer cuando el broker la acepta.
3. Si se cae el Wi-Fi o el broker, las lecturas se siguen acumulando y el nodo reintenta la conexión; al volver, publica las pendientes.
4. Un suscriptor en Python guarda los mensajes en un CSV y descarta repetidos comparando `dispositivo`, `id` y `ts`.

```cpp
configTime(0, 0, "pool.ntp.org", "time.nist.gov");  // hora UTC
mqtt.setServer(MQTT_HOST, MQTT_PORT);
mqtt.setBufferSize(512);   // el default (256) queda justo

void loop() {
  server.handleClient();   // la API sigue viva siempre
  tareaNube();             // búfer + MQTT
  ...
}
```

Cada mensaje es un JSON como: `{"dispositivo":"esp32-mesa-03","id":4,"ts":1795131610,"temperatura_c":27.8,"humedad_pct":59.5,"luz_pct":38}`.

**Evidencia.** En la Fig. 8a cada lectura se guarda en el búfer y se publica (`pendientes: 0`), y llega al cliente web de HiveMQ. En la Fig. 8b se corta el Wi-Fi: el nodo guarda la lectura `id=6` en el búfer y, al reconectar con el broker, la publica en orden después de la 5. Las Fig. 8c y 8d muestran las lecturas 33 a 47, consecutivas y sin huecos, en HiveMQ y en el suscriptor de Python, que las guarda en el CSV de la Fig. 8e.

![Fig. 8a: publicaciones en el búfer y en HiveMQ](img/p14.jpeg)

![Fig. 8b: lectura guardada sin Wi-Fi y publicada al reconectar](img/p12.jpeg)

![Fig. 8c: lecturas 44 a 47 en HiveMQ](img/p10.jpeg)

![Fig. 8d: suscriptor de Python recibiendo las lecturas 33 a 47](img/p11.jpeg)

![Fig. 8e: CSV generado por el suscriptor](img/p13.jpeg)

**Qué falló / cómo se resolvió:**
- **Mensajes que no se publicaban.** PubSubClient reserva 256 bytes por mensaje y el JSON con el encabezado MQTT quedaba al límite; se amplió con `mqtt.setBufferSize(512)`.
- **`wifi:sta is connecting, cannot set config`.** Aparecía al reintentar `WiFi.begin()` mientras la placa ya intentaba conectarse (Fig. 8b). No afectó: las lecturas siguieron en el búfer y se publicaron al volver la red.
- **Duplicados al reiniciar.** El `id` vuelve a 1 cada vez que la ESP32 se reinicia, así que el suscriptor identifica cada lectura con `(dispositivo, id, ts)`.
- **Hora en UTC.** `configTime(0, 0, ...)` deja el `ts` en UTC; el suscriptor lo convierte a la hora local de México al guardar el CSV.

### 8.7 Evidencias

| # | Captura | Archivo | Referenciada en |
|---|---|---|---|
| Fig. 4 | `GET /api/sensores` en el navegador | `img/p9.jpeg` | §8 |
| Fig. 5a–5c | Eventos de alarma, código del nodo, umbrales y eventos desde Python | `p7.jpeg`, `p2.jpeg`, `p8.jpeg` | §8.4 |
| Fig. 6 | Respuesta `401` sin token | `p3.jpeg` | §8.5 |
| Fig. 7a–7d | Tablero con nodos caídos y reincorporados, `lecturas.csv` | `p4.jpeg`, `p5.jpeg`, `p6.jpeg`, `p1.jpeg` | §8.5 |
| Fig. 8a–8e | Store-and-forward: búfer, HiveMQ, suscriptor y CSV | `p14.jpeg`, `p12.jpeg`, `p10.jpeg`, `p11.jpeg`, `p13.jpeg` | §8.6 |

---

## 9. Fase 3: Telemetría segura en AWS IoT Core con mTLS

**Transporte:** MQTT sobre TLS 1.2 · TCP **8883** · formato JSON
Topics: `esp32/<THING_NAME>/telemetria` (publica) y `esp32/<THING_NAME>/comandos` (se suscribe).

### 9.1 Código explicado por secciones (`ESP32_AWS_IoT.ino`)

| Sección | Qué hace |
|---|---|
| `#include "credenciales.h"` / `"certificados.h"` | Separan configuración e identidad del programa |
| `sincronizarHora()` | Sincroniza NTP en hasta 3 rondas (10 s cada una) usando UTC; sin hora válida no hay TLS |
| `alRecibirComando()` | *Callback* MQTT: copia el payload, agrega `\0`, y con `ON`/`OFF` controla el LED RGB integrado (`neopixelWrite`) |
| `conectarAWS()` | Carga `setCACert`, `setCertificate`, `setPrivateKey`; fija servidor/puerto, búfer de 512 B y *keep-alive* de 60 s; conecta con `Client ID = THING_NAME` y se suscribe a comandos. Si falla imprime `rc` y el error TLS |
| `publicarTelemetria()` | Arma el JSON con `snprintf`: dispositivo, temperatura (sensor interno), RSSI, heap libre, estado del LED y contador |
| `setup()` | Construye los topics, conecta Wi-Fi, sincroniza hora y conecta a AWS |
| `loop()` | Recupera Wi-Fi si cae; reconecta MQTT **sin bloquear** (un intento cada 5 s); `clienteMQTT.loop()`; publica cada 10 s con `millis()` |

**Cómo la criptografía y la autenticación corrigen las fases 1 y 2**

| Carencia | Corrección en Fase 3 |
|---|---|
| Tráfico en texto plano (CoAP/HTTP) | Canal cifrado con **TLS** |
| Token estático en HTTP, copiable | Identidad por **certificado X.509 + clave privada** (nunca viaja) |
| El cliente no verifica al servidor | El ESP32 valida a AWS con la **CA raíz** |
| Cualquiera en la red puede consultar | **Política de mínimos privilegios** limita Client ID y topics |

### 9.2 Cliente de escritorio (`cliente_aws.py`)

Se conecta al mismo endpoint por el puerto 8883 con mTLS (`tls_set` con la CA, el certificado y la clave, forzando TLS 1.2), se suscribe a la telemetría e imprime cada mensaje. Al escribir `ON`/`OFF` en la consola publica el comando en el topic de comandos, y con `salir` cierra la sesión.

```bash
python cliente_aws.py
```

Los valores de conexión se definen al inicio del script: `ENDPOINT`, `THING_NAME` y las rutas `RUTA_CA`, `RUTA_CERT` y `RUTA_CLAVE` de los archivos descargados de AWS.

AWS IoT Core **no admite dos sesiones con el mismo Client ID**: si un segundo cliente se conecta con el ID del ESP32, el broker cierra la sesión anterior y el ESP32 se desconecta. Por eso el script usa el Client ID `ESP32_Mesa_01_pc`, distinto al del dispositivo. La telemetría también puede observarse sin abrir otra sesión MQTT desde el **MQTT Test Client** de la consola de AWS.

### 9.3 Retos

**Reto 1: Telemetría real con DHT22.** Se agrega `DHT dht(15, DHT22)`, `dht.begin()` en `setup()` y se reescribe `publicarTelemetria()` para usar `readTemperature()` y `readHumidity()`. Si alguna lectura es `NaN`, se imprime error y **no se publica** un dato inválido. Se añade el campo `humedad` al JSON.
Consideraciones de implementación: el DHT22 puede devolver `NaN` cuando una lectura falla (cableado, pin o falta de resistencia *pull-up*). Por eso se valida antes de armar el mensaje y el `contador` solo avanza cuando la publicación se confirma. El campo `humedad` agrega pocos bytes, de modo que el JSON cabe en el arreglo de 256 caracteres y en el búfer MQTT de 512 B.

**Reto 2: Regla de IoT con alerta.** Regla (Enrutamiento de mensajes → Reglas) con esta consulta:
```sql
SELECT temperatura_c, dispositivo, contador
FROM 'esp32/ESP32_Mesa_01/telemetria'
WHERE temperatura_c > 30
```
La consulta lee cada mensaje del topic de telemetría del Thing y solo deja pasar los que tienen `temperatura_c` mayor a 30 °C. De esos mensajes conserva únicamente los campos `temperatura_c`, `dispositivo` y `contador`, que se entregan a la acción de la regla como alerta (Fig. 12). La regla se dispara calentando el sensor o publicando desde el MQTT Test Client un mensaje de prueba con `temperatura_c` mayor a 30.
Consideraciones de implementación: el nombre de los campos en la consulta debe coincidir exactamente con las claves del JSON que publica el ESP32 (`temperatura_c`, no `temperatura`); de lo contrario, la condición `WHERE` nunca se cumple. El campo `contador` permite identificar qué lectura disparó la alerta.

**Reto 3: Device Shadow.** Se suscribe a `.../shadow/update/delta` y `.../shadow/get/accepted`, y publica en `.../shadow/get` al conectar para recuperar el estado guardado.

- `aplicarLed(bool)` cambia el LED.
- `reportarShadow()` publica `{"state":{"reported":{"led":true|false}}}`.
- En `alRecibirComando()`, si el topic contiene `/shadow/`, se parsea el JSON: en `delta` se lee `state.led`; en `get/accepted` se lee `state.desired.led`. Luego se aplica el LED y se reporta.
- Tras un comando `ON`/`OFF` normal también se llama `reportarShadow()`.

Consideraciones de implementación: los mensajes del Shadow se procesan al inicio de `alRecibirComando()`, antes de que el payload se copie al arreglo de 32 caracteres que usan los comandos `ON`/`OFF`, porque un documento JSON del Shadow no cabría en él. La política debe autorizar los topics reservados `$aws/things/<THING>/shadow/*`, y los documentos deben caber en el búfer MQTT de 512 B. El resultado se ve en la Fig. 13: al editar `desired`, el LED cambia y `reported` se actualiza.

### 9.4 Pruebas con evidencias

| Prueba | Cómo | Resultado esperado |
|---|---|---|
| P1 | Monitor Serie | `¡Conexión mTLS establecida!` |
| P2 | MQTT Test Client → suscribir a `esp32/ESP32_Mesa_01/telemetria` | Un JSON cada 10 s |
| P3 | Publicar `ON` / `OFF` en `.../comandos` | El LED cambia |
| P4 | Reto 3: editar `desired` del shadow | LED cambia y `reported` se actualiza |

La configuración en la consola de AWS se documenta en la Fig. 9 (Thing con su certificado activo) y la Fig. 10 (política adjunta). La prueba P2 corresponde a la Fig. 11, donde la telemetría llega al MQTT Test Client cada 10 s. La regla del reto 2 se muestra en la Fig. 12 y el Device Shadow del reto 3 en la Fig. 13.

| # | Captura |
|---|---|
| Fig. 9 | Thing y certificado activo en AWS |
| Fig. 10 | Política adjunta |
| Fig. 11 | Telemetría llegando al MQTT Test Client |
| Fig. 12 | Regla de IoT / alerta |
| Fig. 13 | Device Shadow (reported/desired) |

---

## 10. Integración de las tres fases

| Característica | CoAP | API REST | MQTT con mTLS (AWS IoT) |
|---|---|---|---|
| Protocolo | CoAP | HTTP | MQTT |
| Transporte | UDP | TCP | TCP + TLS |
| Puerto | 5683 | 80 | 8883 |
| Modelo | Petición/respuesta | Petición/respuesta | Publicación/suscripción |
| Formato de datos (este proyecto) | Texto plano | JSON | JSON |
| Seguridad | Ninguna (DTLS opcional, no usado) | Token `X-API-Key` en claro | Cifrado TLS + certificados X.509 mutuos |
| Consumo de recursos | Bajo | Medio | Mayor (TLS, NTP, certificados) |
| Alcance | Red local | Red local | Internet / nube |

**¿Cuándo usar cada uno?**

- **CoAP:** sensores y actuadores muy limitados dentro de una red local, donde importa el bajo consumo.
- **API REST:** cuando otras aplicaciones (web, scripts, tablero) necesitan consultar o configurar el nodo con herramientas estándar, en red de confianza.
- **MQTT + mTLS:** cuando la telemetría debe salir a internet con identidad verificable, comandos remotos y servicios en la nube (reglas, Shadow).

---

## 11. Resultados

| Métrica | CoAP | API REST | AWS IoT (MQTT) |
|---|---|---|---|
| Tiempo de respuesta | Rápido (red local) | Rápido (red local) | **El más lento** (observado en las pruebas) |
| Tamaño del mensaje (solo payload, calculado del código) | 13 B (`Temp: 27.10 C`) | ≈ 140 B (JSON de `/api/sensores`) | ≈ 110 B (JSON de telemetría) |
| Fiabilidad (cómo se detecta una pérdida) | UDP sin confirmación: el cliente registra `TimeoutError` si no llega respuesta en 10 s | TCP: el tablero marca el nodo como SIN CONEXIÓN tras 3 s sin respuesta y conserva la última lectura | TCP + sesión MQTT: el campo `contador` es consecutivo, así que un salto en la numeración revela un mensaje perdido |

**Notas sobre la tabla**

- **Tiempo:** CoAP y la API REST se probaron dentro de la red local; AWS IoT Core requiere salir a internet hacia la región `us-east-1`, además del handshake TLS (mTLS) y la sincronización NTP. Por eso AWS fue el más lento, y el retraso se debe principalmente a la **conexión a internet** y no al protocolo en sí. La comparación de tiempos es cualitativa: se basa en lo observado durante las pruebas, no en una medición en milisegundos.
- **Tamaño:** son cálculos con valores de ejemplo (el JSON varía unos bytes según los números). No incluyen encabezados de CoAP (4 B fijos más token y opciones), HTTP ni MQTT.
- **Fiabilidad:** la tabla describe el mecanismo con que cada fase detecta un mensaje perdido; no se registró una tasa de mensajes recibidos contra enviados.

**Análisis:** En las pruebas, AWS IoT Core fue el mecanismo que más tardó en responder. La causa principal fue la conexión a internet: CoAP y la API REST viajan por la red local, mientras que AWS exige salir a la nube, completar el handshake TLS con autenticación mutua y tener la hora sincronizada por NTP antes de conectar. En tamaño, CoAP fue el más compacto (13 bytes de payload en texto plano), seguido de la telemetría MQTT (≈ 110 B en JSON) y la API REST (≈ 140 B en JSON, sin contar los encabezados HTTP). Esto confirma que CoAP es el más ligero, pero también el que no ofrece ninguna seguridad. A cambio de la mayor latencia, AWS aporta cifrado, identidad del dispositivo, comandos remotos y servicios en la nube. Las respuestas del cliente CoAP (Fig. 14), el consumo de la API REST (Fig. 15) y los mensajes en la consola de AWS IoT Core (Fig. 16) son la base de esta comparación.

| # | Captura | Referenciada desde |
|---|---|---|
| Fig. 14 | Respuestas del cliente CoAP | Análisis |
| Fig. 15 | Consumo de la API REST (ver Fig. 4, `img/p9.jpeg`) | Análisis |
| Fig. 16 | Mensajes en la consola de AWS IoT Core | Análisis |

---

## 12. Solución de problemas frecuentes

| Síntoma | Causa probable | Solución |
|---|---|---|
| El ESP32 no conecta al Wi-Fi | Red de 5 GHz | Usar una red de **2.4 GHz** |
| CoAP: `fallo: TimeoutError` | IP incorrecta, otra red o firewall con UDP bloqueado | Confirmar la IP en el Monitor Serie y que la PC y el ESP32 estén en la misma red |
| LED no enciende | GPIO equivocado o LED sin resistencia/polaridad | Revisar el pinout de la placa y ajustar `LED_PIN` |
| La API devuelve `401` | `X-API-Key` distinta entre firmware y cliente | Usar la misma clave en ambos |
| `tablero.py`: `ModuleNotFoundError: cliente` | El import no coincide con el nombre del archivo | Importar desde `cliente_api` o guardar el módulo como `cliente.py` |
| Un nodo del tablero aparece "SIN CONEXIÓN" | Nodo apagado o IP cambió (DHCP) | Tomar la IP del Monitor Serie y actualizar `NODOS` |
| Sensor DHT22 devuelve `NaN` | Cableado, pin o falta de pull-up | Revisar conexiones y el pin |
| AWS: `rc=-2` | No se abrió el canal seguro: certificados mal pegados, hora sin sincronizar o endpoint incorrecto | Revisar `certificados.h`, la sincronización NTP y el endpoint |
| AWS: `rc=5` | AWS rechazó la identidad | Activar el certificado y adjuntarle la política |
| AWS: `rc=2` | Client ID no permitido | Hacer coincidir el Client ID con el permitido en la política (el nombre del Thing) |
| La ESP32 se desconecta al abrir otro cliente | Dos sesiones con el mismo Client ID | Usar un Client ID distinto en el segundo cliente o el MQTT Test Client |
| `cliente_aws.py` falla al crear `mqtt.Client(...)` | En paho-mqtt 2.x el constructor exige `callback_api_version` como primer argumento | Instalar paho-mqtt 1.x (`pip install "paho-mqtt<2"`) o pasar `mqtt.CallbackAPIVersion.VERSION1` |
| El Shadow no actualiza el LED | Mensaje mayor que el búfer MQTT (512 B) o política sin permisos `$aws/things/.../shadow/*` | Aumentar `setBufferSize()` y ampliar la política |

---

## 13. Preguntas de análisis

1. **¿Por qué CoAP es adecuado para dispositivos con recursos limitados?** Usa UDP, encabezados compactos y no mantiene conexión; el servidor de la Fase 1 cabe en un sketch corto y no requiere TLS ni sincronizar hora.
2. **¿Qué cambia entre entregar datos con CoAP y con la API REST?** Cambia el transporte (UDP→TCP), el formato (texto→JSON) y la expresividad (códigos HTTP, endpoints múltiples, validación). Los sensores y el actuador son los mismos.
3. **¿Para qué sirve la histéresis en la alarma?** Para que la alarma no se active y desactive repetidamente cuando el valor oscila cerca del umbral.
4. **¿Qué protege realmente el token `X-API-Key`?** Evita usos casuales, pero al viajar por HTTP sin cifrar puede ser capturado. Por eso la Fase 3 usa certificados y TLS.
5. **¿Por qué falla TLS si el reloj está en 1970?** Porque el certificado aún "no es válido" para esa fecha; por eso se sincroniza NTP antes de conectar.
6. **¿Qué significa autenticación mutua?** Ambos lados prueban su identidad: el ESP32 valida a AWS con la CA raíz y AWS valida al ESP32 con su certificado y clave privada.
7. **¿Qué ocurre si dos clientes usan el mismo Client ID en AWS IoT?** El broker mantiene una sola sesión y desconecta a la anterior.
8. **¿Qué ventaja da el Device Shadow?** Guarda el estado deseado/reportado en la nube: el dispositivo puede recuperar su estado al reconectarse aunque haya estado desconectado.
9. **¿Cuál mecanismo usarías para cada escenario y por qué?** CoAP para sensores con batería en una red local, porque fue el mensaje más pequeño y no necesita conexión ni TLS. La API REST cuando otras aplicaciones (navegador, scripts, el tablero) deben consultar o configurar el nodo dentro de una red de confianza, porque se consume con herramientas estándar y sus códigos de estado dejan claro qué pasó. MQTT con mTLS cuando los datos deben salir a internet: aunque fue el más lento, es el único que cifra el canal y verifica la identidad del dispositivo, y en el reto 3 de la Fase 2 vimos que publicación/suscripción con búfer local entrega las lecturas en orden aunque se caiga la red.

---

## 14. Trabajos de mejora

- **Fase 1:** usar mensajes CoAP confirmables, implementar CoAP Observe si la librería lo permite, y evaluar DTLS.
- **Fase 2:** pasar la API a **HTTPS**, o al menos no dejar la clave `mi-clave-secreta-2026` escrita en el código (leerla de NVS o de un archivo ignorado por Git).
- **Tablero:** añadir gráficas históricas leyendo `lecturas.csv`, o una interfaz web.
- **Fase 3:** rotación periódica de certificados, aprovisionamiento automático (*fleet provisioning*), y política con variables de Thing para no editarla por equipo.
- **Reto 2 de AWS:** conectar la regla a una notificación real (correo o mensajería).
- **General:** unificar la capa de sensores en una sola librería compartida entre las tres fases; sustituir los sensores simulados por reales en todos los nodos.
- **Medición:** cuantificar la latencia con `time.perf_counter()` alrededor de cada petición (al menos 20 por mecanismo), el tamaño con `len(resp.payload)` y la fiabilidad comparando el `contador` de MQTT contra los mensajes recibidos.
- **Repositorio:** automatizar compilación con `arduino-cli`, incluir un `.gitignore` y validar que no se suban credenciales.

---

## 15. Conclusiones

**Jacob Salas Andrea:** Integrar los tres mecanismos en un solo nodo sí es viable porque la capa de percepción se reutiliza y solo cambia la forma de entregar los datos. Lo comprobamos al pasar del servidor CoAP a la API REST sin tocar la lectura de sensores. El reto está en la memoria y la energía: un ESP32 puede atender HTTP y MQTT con TLS a la vez, pero cada capa agrega consumo, así que conviene activar solo lo que el escenario necesita.

**Martínez Martínez Freyra Wendy:** Lo que más me mostró la viabilidad fue la red de tres nodos: con consultas en paralelo y un tiempo máximo de espera, el tablero siguió funcionando aunque cayeran dos mesas. Un sistema real combina varios nodos y varios protocolos, y la clave es diseñar suponiendo que alguno va a fallar: CoAP y la API REST para la red local y la nube para concentrar los datos.

**Mera Ibarra Carol:** La integración solo es viable si la seguridad crece con el alcance del nodo. En la red local un token como `X-API-Key` bastó para evitar usos casuales, pero viaja en texto plano; al salir a internet hizo falta TLS con autenticación mutua y una política de mínimos privilegios. Usar los tres mecanismos juntos tiene sentido mientras cada uno se limite al entorno que puede proteger.

**Pérez Ortiz Karen:** Integrar telemetría segura en la nube es viable aun con conexiones inestables, siempre que el nodo no dependa de estar conectado todo el tiempo. En la Fase 2, el búfer local guardó las lecturas sin Wi-Fi y las publicó en orden al volver, y en AWS IoT Core el Device Shadow conserva el estado en la nube. Combinar almacenamiento local, una API para la red y MQTT seguro hace al nodo confiable.

**Santiago Resendiz Melanie:** Aunque trabajamos con sensores simulados, las tres fases corrieron en placas reales, lo que demuestra que la parte difícil de la integración está en la red y no en el sensor. Los problemas que resolvimos (IP que cambian por DHCP, hora sin sincronizar para TLS, búferes MQTT pequeños) son los mismos que aparecerían en un despliegue real, por eso integrar los tres mecanismos en un solo nodo es viable si se documentan y prueban bien.

---

## 16. Referencias

[1] Z. Shelby, K. Hartke y C. Bormann, "The Constrained Application Protocol (CoAP)," IETF, RFC 7252, jun. 2014. [En línea]. Disponible: https://www.rfc-editor.org/rfc/rfc7252

[2] OASIS, "MQTT Version 3.1.1," OASIS Standard, oct. 2014. [En línea]. Disponible: https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/mqtt-v3.1.1.html

[3] T. Dierks y E. Rescorla, "The Transport Layer Security (TLS) Protocol Version 1.2," IETF, RFC 5246, ago. 2008. [En línea]. Disponible: https://www.rfc-editor.org/rfc/rfc5246

[4] T. Bray (Ed.), "The JavaScript Object Notation (JSON) Data Interchange Format," IETF, RFC 8259, dic. 2017. [En línea]. Disponible: https://www.rfc-editor.org/rfc/rfc8259

[5] Amazon Web Services, "AWS IoT Core Developer Guide." [En línea]. Disponible: https://docs.aws.amazon.com/iot/ (consultado: 3 dic. 2026).

[6] R. T. Fielding, "Architectural Styles and the Design of Network-based Software Architectures," tesis doctoral, Univ. of California, Irvine, 2000.

[7] "aiocoap: The Python CoAP library." [En línea]. Disponible: https://aiocoap.readthedocs.io (consultado: 3 dic. 2026).

[8] S. I. Soto Ortiz, "Práctica de laboratorio: API REST con ESP32," material de la asignatura Internet de las Cosas, Instituto Tecnológico Superior del Occidente del Estado de Hidalgo, Mixquiahuala de Juárez, Hgo., México, 2026.

[9] B. Blanchon, "ArduinoJson 7 Documentation." [En línea]. Disponible: https://arduinojson.org/ (consultado: 3 dic. 2026).

---

## Repositorio

🔗 https://github.com/Karenperezor/Reporte_tema4
