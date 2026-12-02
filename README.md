# Nodo de telemetría seguro: CoAP, API REST y AWS IoT Core

> Integración de tres laboratorios sobre un mismo nodo ESP32.
> Materia: Internet de las Cosas · ITSOEH · Docente: Mtro. Saul Isai Soto Ortiz
> Semestre y grupo: [7° A/B] · Fecha: [completar]

## Equipo

| Integrante |
|---|
| Andrea Jacob Salas |
| Freyra Wendy Martinez Martinez |
| Carol Mera Ibarra |
| Karen Perez Ortiz |
| Melanie Santiago Resendiz |

## Tabla de contenido
1. Introducción
2. Archivos del repositorio
3. Materiales
4. Marco teórico
5. Esquema de funcionamiento
6. Configuración del entorno
7. Código explicado por secciones
8. Procedimiento de pruebas con evidencias
9. Solución de problemas frecuentes
10. Preguntas de análisis
11. Trabajos de mejora
12. Conclusiones
13. Referencias

---

## 1. Introducción
- Problemática a resolver y escenario de aplicación del nodo.
- Qué se hizo en cada fase (Fase 1 CoAP, Fase 2 API REST, Fase 3 AWS IoT Core con mTLS).
- Cómo evoluciona un mismo nodo (ESP32 + sensores) a lo largo de las tres fases.
- Objetivo general y objetivos específicos.

## 2. Archivos
Árbol del repositorio con una línea de descripción por archivo:
```
/
├── README.md
├── fase1-coap/
│   ├── [sketch .ino]
│   └── [cliente .py]
├── fase2-api-rest/
│   ├── [sketch .ino]
│   └── [cliente .py]
├── fase3-aws-iot/
│   ├── [sketch .ino]
│   └── [archivos de configuración (SIN certificados ni llaves privadas)]
├── img/              # capturas y diagramas
└── docs/             # reporte .docx / PDF
```
> ⚠️ **No subir** certificados, llaves privadas ni credenciales Wi-Fi/AWS. Usar un archivo de ejemplo (`secrets.example.h`) y agregar los reales al `.gitignore`.

## 3. Materiales
| Componente / Software | Cantidad / Versión | Uso |
|---|---|---|
| ESP32 [modelo exacto] | | |
| Sensor(es) [DHT22, etc.] | | |
| LED y resistencia | | |
| Arduino IDE [versión] | | |
| Python / librerías del cliente | | |
| Cuenta de AWS (IoT Core) | | |

## 4. Marco teórico
- CoAP: UDP, recursos, observación, por qué es ligero.
- API REST: endpoints, métodos HTTP, JSON, códigos de estado.
- MQTT sobre TLS con autenticación mutua (mTLS), certificados X.509.
- AWS IoT Core: Thing, políticas de mínimos privilegios, reglas, Device Shadow.
- Criptografía y autenticación de dispositivos (subtemas 4.4.1 y 4.4.2).

## 5. Esquema de funcionamiento
- Diagrama de bloques general (imagen) mostrando la evolución del nodo en las tres fases.
- Descripción en párrafos que referencie el diagrama.
- Tabla comparativa de integración:

| Característica | CoAP | API REST | MQTT con mTLS |
|---|---|---|---|
| Protocolo | | | |
| Transporte | | | |
| Puerto | | | |
| Formato de datos | | | |
| Seguridad | | | |
| Consumo de recursos | | | |
| Escenario recomendado | | | |

## 6. Configuración del entorno
6.1 Arduino IDE (placa, librerías y versiones)
6.2 Cliente Python (entorno, dependencias, comandos)
6.3 Red local (SSID, IP del ESP32, puertos)
6.4 AWS IoT Core (Thing, certificados, política, endpoint)
Cada paso con su captura **y su explicación escrita**.

## 7. Código explicado por secciones
### 7.1 Fase 1: Servidor CoAP
Fragmentos clave + explicación (recursos, callbacks, observación, formato del mensaje).
### 7.2 Fase 2: API REST
Fragmentos clave + explicación (endpoints, métodos, JSON, códigos de estado, qué se reutiliza de la Fase 1).
### 7.3 Fase 3: AWS IoT Core
Fragmentos clave + explicación (conexión TLS, publicación periódica, suscripción a comandos).

## 8. Procedimiento de pruebas con evidencias
### Fase 1: CoAP
- Pruebas realizadas, capturas del cliente, peticiones y respuestas.
- **Retos:** LED real desde el recurso · lectura de sensor real. *(Qué falló y cómo se resolvió.)*
### Fase 2: API REST
- Consumo desde navegador/cliente HTTP.
- **Retos:** alarma con umbrales persistentes · red de tres nodos con tablero · telemetría con búfer offline (store-and-forward). *(Qué falló y cómo se resolvió.)*
### Fase 3: AWS IoT Core
- Mensajes en la consola (MQTT test client), comandos desde la nube.
- **Retos:** telemetría real con DHT22 · regla de IoT con alerta · Device Shadow. *(Qué falló y cómo se resolvió.)*
### Resultados comparativos
- Tiempos de respuesta, tamaño de mensajes y fiabilidad de entrega por mecanismo (con 2–3 capturas referenciadas desde el texto).

## 9. Solución de problemas frecuentes
| Problema | Causa probable | Solución |
|---|---|---|
| | | |

## 10. Preguntas de análisis
1. [¿Por qué CoAP es adecuado para dispositivos con recursos limitados?]
2. [¿Qué carencias de seguridad tienen las fases 1 y 2 y cómo las corrige la Fase 3?]
3. [¿En qué escenario conviene cada mecanismo?]
*(Respuestas redactadas con sus propias palabras.)*

## 11. Trabajos de mejora
- Mejoras propuestas por el equipo para cada práctica (técnicas, de seguridad, de documentación, de replicabilidad).

## 12. Conclusiones
Una reflexión por integrante sobre la viabilidad de integrar protocolos ligeros, APIs y telemetría segura en un solo nodo:
- **Andrea Jacob Salas:**
- **Freyra Wendy Martinez Martinez:**
- **Carol Mera Ibarra:**
- **Karen Perez Ortiz:**
- **Melanie Santiago Resendiz:**

## 13. Referencias
Formato IEEE, mínimo 4 fuentes, al menos 1 en inglés.
[1] ...