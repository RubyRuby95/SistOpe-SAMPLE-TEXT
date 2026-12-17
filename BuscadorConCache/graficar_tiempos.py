import json
import os
import matplotlib.pyplot as plt

LOG_PATH = os.getenv("LOG_BUSCADOR_PATH", "./BuscadorConCache/consultas.jsonl")
OUTPUT_IMG = "./BuscadorConCache/comparacion_tiempos.png"
MAX_CONSULTAS = 5

def main():
    if not os.path.exists(LOG_PATH):
        print(f"No se encontró el archivo de log en: {LOG_PATH}")
        return

    tiempos_motor = {}
    tiempos_cache = {}
    orden_consultas = []

    with open(LOG_PATH, "r", encoding="utf-8") as f:
        for linea in f:
            linea = linea.strip()
            if not linea:
                continue
            try:
                dato = json.loads(linea)
            except json.JSONDecodeError:
                continue

            q = dato.get("query", "").strip()
            if not q:
                continue

            if q not in orden_consultas:
                orden_consultas.append(q)

            if dato.get("origen_respuesta") == "CACHE":
                tiempos_cache[q] = float(dato.get("tiempo_total_ms", 0.0))
            else:
                tiempos_motor[q] = float(dato.get("tiempo_total_ms", 0.0))

    if not orden_consultas:
        print("El archivo de log está vacío. Realiza consultas primero.")
        return

    consultas_comparables = [q for q in orden_consultas if q in tiempos_motor and q in tiempos_cache]
    if not consultas_comparables:
        consultas_comparables = orden_consultas

    consultas_mostrar = consultas_comparables[-MAX_CONSULTAS:]

    etiquetas = consultas_mostrar
    valores_motor = [tiempos_motor.get(q, 0.0) for q in consultas_mostrar]
    valores_cache = [tiempos_cache.get(q, 0.0) for q in consultas_mostrar]

    posiciones = list(range(len(etiquetas)))
    ancho = 0.35

    plt.figure(figsize=(8, 4))
    plt.bar([p - ancho / 2 for p in posiciones], valores_motor, width=ancho, label="Motor", color="#1f77b4")
    plt.bar([p + ancho / 2 for p in posiciones], valores_cache, width=ancho, label="Caché", color="#ff7f0e")

    plt.title("Rendimiento del buscador")
    plt.ylabel("Tiempo total (ms)")
    plt.xticks(posiciones, etiquetas)
    plt.legend()
    plt.tight_layout()
    plt.savefig(OUTPUT_IMG, dpi=150)
    plt.close()

    print(f"Gráfico guardado exitosamente en: {OUTPUT_IMG}")

if __name__ == "__main__":
    main()