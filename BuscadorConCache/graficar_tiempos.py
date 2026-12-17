import json
import os
import matplotlib.pyplot as plt

LOG_PATH = os.getenv("LOG_BUSCADOR_PATH", "./BuscadorConCache/consultas.jsonl")
OUTPUT_IMG = "./BuscadorConCache/comparacion_tiempos.png"
MAX_BARRAS_DETALLE = 20

def main():
    if not os.path.exists(LOG_PATH):
        print(f"No se encontró el archivo de log en: {LOG_PATH}")
        return

    datos = []
    with open(LOG_PATH, "r", encoding="utf-8") as f:
        for linea in f:
            linea = linea.strip()
            if not linea:
                continue
            datos.append(json.loads(linea))

    if not datos:
        print("El archivo de log está vacío. Realiza consultas primero.")
        return

    plt.figure(figsize=(10, 5))

    if len(datos) <= MAX_BARRAS_DETALLE:
        consultas = []
        tiempos = []
        colores = []
        for i, dato in enumerate(datos, start=1):
            es_hit = dato["origen_respuesta"] == "CACHE"
            consultas.append(f"#{i}: {dato['query']}\n({'HIT' if es_hit else 'MISS'})")
            tiempos.append(dato["tiempo_total_ms"])
            colores.append("#2ecc71" if es_hit else "#e74c3c")

        barras = plt.bar(consultas, tiempos, color=colores)
        for barra, t in zip(barras, tiempos):
            plt.text(
                barra.get_x() + barra.get_width() / 2,
                barra.get_height(),
                f"{t:.2f} ms",
                ha="center",
                va="bottom",
                fontsize=9,
            )
        plt.xlabel("Consultas ejecutadas")
        plt.xticks(rotation=25, ha="right")
        plt.title("Comparación de Tiempos de Respuesta: Caché (HIT) vs Motor (MISS)")
    else:
        tiempos_hit = [d["tiempo_total_ms"] for d in datos if d["origen_respuesta"] == "CACHE"]
        tiempos_miss = [d["tiempo_total_ms"] for d in datos if d["origen_respuesta"] != "CACHE"]

        etiquetas = []
        promedios = []
        colores = []

        if tiempos_miss:
            etiquetas.append(f"Motor (MISS)\nn={len(tiempos_miss)}")
            promedios.append(sum(tiempos_miss) / len(tiempos_miss))
            colores.append("#e74c3c")
        if tiempos_hit:
            etiquetas.append(f"Caché (HIT)\nn={len(tiempos_hit)}")
            promedios.append(sum(tiempos_hit) / len(tiempos_hit))
            colores.append("#2ecc71")

        barras = plt.bar(etiquetas, promedios, color=colores, width=0.5)
        for barra, t in zip(barras, promedios):
            plt.text(
                barra.get_x() + barra.get_width() / 2,
                barra.get_height(),
                f"{t:.3f} ms",
                ha="center",
                va="bottom",
                fontsize=11,
            )
        plt.xlabel("Origen de respuesta")
        plt.title(f"Tiempo Promedio de Respuesta ({len(datos)} consultas)")

    plt.ylabel("Tiempo total (ms)")
    plt.grid(axis="y", linestyle="--", alpha=0.5)
    plt.tight_layout()
    plt.savefig(OUTPUT_IMG, dpi=150)
    print(f"Gráfico guardado exitosamente en: {OUTPUT_IMG}")

if __name__ == "__main__":
    main()