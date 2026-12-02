"""
tablero.py - Tablero de 3 nodos ESP32 (consulta en paralelo, tolera nodos caídos)
Requiere: pip install requests
Uso: python tablero.py   (Ctrl+C para salir)
"""
import csv
import os
import time
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime

from cliente import NODOS, get_lectura

CSV_FILE = "lecturas.csv"
INTERVALO = 2.0   # segundos entre ciclos de lectura

os.system("")     # habilita colores ANSI en la consola de Windows

VERDE, ROJO, AMARILLO, RESET = "\033[92m", "\033[91m", "\033[93m", "\033[0m"

# Estado de cada nodo: última lectura buena, cuándo fue, y si está en línea
estado = {
    n["nombre"]: {"lectura": None, "ultima": None, "online": False, "error": ""}
    for n in NODOS
}


def consultar(nodo):
    """Corre en un hilo. Nunca lanza excepción: devuelve (nodo, datos, error)."""
    try:
        return nodo, get_lectura(nodo), ""
    except Exception as e:
        return nodo, None, type(e).__name__ if not str(e) else str(e)[:60]


def guardar_csv(nodo, d):
    nuevo = not os.path.exists(CSV_FILE)
    ahora = datetime.now()
    with open(CSV_FILE, "a", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        if nuevo:
            w.writerow(["fecha", "hora", "nodo", "temperatura", "humedad", "luz"])
        w.writerow([
            ahora.strftime("%Y-%m-%d"), ahora.strftime("%H:%M:%S"),
            nodo["nombre"], round(d["temperatura"], 1),
            round(d["humedad"], 1), round(d["luz"], 1),
        ])


def dibujar():
    print("\033[H\033[J", end="")   # limpia pantalla
    print(f"TABLERO DE NODOS  -  {datetime.now():%Y-%m-%d %H:%M:%S}\n")
    print(f"{'Nodo':<8} {'Estado':<14} {'Temp °C':>8} {'Hum %':>8} {'Luz %':>8}   Última lectura")
    print("-" * 74)
    for n in NODOS:
        s = estado[n["nombre"]]
        d = s["lectura"]
        if d is None:
            print(f"{n['nombre']:<8} {ROJO}{'SIN CONEXIÓN':<14}{RESET} "
                  f"{'--':>8} {'--':>8} {'--':>8}   nunca  ({s['error']})")
            continue
        edad = int(time.time() - s["ultima"])
        vals = f"{d['temperatura']:>8.1f} {d['humedad']:>8.1f} {d['luz']:>8.1f}"
        if s["online"]:
            print(f"{n['nombre']:<8} {VERDE}{'EN LÍNEA':<14}{RESET} {vals}   hace {edad}s")
        else:
            print(f"{n['nombre']:<8} {ROJO}{'SIN CONEXIÓN':<14}{RESET} "
                  f"{AMARILLO}{vals}   DESACTUALIZADO (hace {edad}s){RESET}  [{s['error']}]")
    print(f"\nGuardando en {CSV_FILE}  |  Ctrl+C para salir")


def main():
    with ThreadPoolExecutor(max_workers=len(NODOS)) as pool:
        try:
            while True:
                inicio = time.time()
                # Los 3 nodos se consultan al mismo tiempo; uno caído no frena a los demás
                for nodo, datos, error in pool.map(consultar, NODOS):
                    s = estado[nodo["nombre"]]
                    if datos is not None:
                        if not s["online"] and s["lectura"] is not None:
                            pass  # reincorporado automáticamente
                        s.update(lectura=datos, ultima=time.time(), online=True, error="")
                        guardar_csv(nodo, datos)
                    else:
                        s.update(online=False, error=error)   # conserva la última lectura
                dibujar()
                time.sleep(max(0, INTERVALO - (time.time() - inicio)))
        except KeyboardInterrupt:
            print("\nTablero detenido.")


if __name__ == "__main__":
    main()