"""
cliente_api.py - Cliente para los nodos ESP32 (con token X-API-Key)
Requiere: pip install requests
"""
import requests

API_KEY = "mi-clave-secreta-2026"   # debe ser igual a la del firmware
TIMEOUT = 3                         # segundos antes de dar el nodo por caído

# Cambia las IPs por las que imprime cada ESP32 en su Monitor Serie
NODOS = [
    {"nombre": "Mesa 1", "ip": "10.6.0.23"},
    {"nombre": "Mesa 2", "ip": "10.6.0.3"},
    {"nombre": "Mesa 3", "ip": "192.168.1.47"},
]

HEADERS = {"X-API-Key": API_KEY}


def _url(ip, ruta):
    return f"http://{ip}{ruta}"


def _revisar(r):
    if r.status_code == 401:
        raise PermissionError("401 No autorizado (token invalido)")
    r.raise_for_status()
    return r.json()


def get(ip, ruta, timeout=TIMEOUT):
    return _revisar(requests.get(_url(ip, ruta), headers=HEADERS, timeout=timeout))


def post(ip, ruta, datos, timeout=TIMEOUT):
    return _revisar(requests.post(_url(ip, ruta), json=datos, headers=HEADERS, timeout=timeout))


def get_lectura(nodo):
    """Lee temperatura, humedad y luz de un nodo. Lanza excepcion si falla."""
    return get(nodo["ip"], "/api/lecturas")


if __name__ == "__main__":
    # Prueba rápida contra el primer nodo
    n = NODOS[0]
    print(get_lectura(n))
    print(post(n["ip"], "/api/umbrales", {"temp_max": 30, "humedad_min": 40, "luz_min": 20}))
    print(get(n["ip"], "/api/eventos"))