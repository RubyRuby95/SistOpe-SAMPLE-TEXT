import os
import sys
import pandas as pd
import matplotlib

# Backend sin interfaz gráfica: guarda PNG sin mostrar ventanas (2.A.10)
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def obtener_env(nombre: str) -> str:
    valor = os.getenv(nombre, "").strip()
    if not valor:
        print(f"[Python Error] Variable de entorno faltante o vacia: {nombre}", file=sys.stderr)
        sys.exit(1)
    return valor


def main() -> None:
    path_log = obtener_env("PATH_LOG_RENDIMIENTO")
    path_graficos = obtener_env("PATH_GRAFICOS_RENDIMIENTO")

    if not os.path.isfile(path_log):
        print(f"[Python Error] Archivo de log no encontrado: {path_log}", file=sys.stderr)
        sys.exit(1)

    os.makedirs(path_graficos, exist_ok=True)

    try:
        df = pd.read_csv(path_log, sep=";")
    except Exception as exc:
        print(f"[Python Error] No se pudo leer el log: {exc}", file=sys.stderr)
        sys.exit(1)

    columnas_requeridas = {"ID", "Inicio", "Termino", "Threads", "Libros", "Tiempo_s"}
    if not columnas_requeridas.issubset(df.columns) or df.empty:
        print("[Python Error] El log no contiene las columnas esperadas o esta vacio.", file=sys.stderr)
        sys.exit(1)

    df = df.sort_values("Threads").reset_index(drop=True)

    if (df["Tiempo_s"] <= 0).any():
        print("[Python Error] Existen tiempos <= 0 en el log; no se pueden calcular indicadores.", file=sys.stderr)
        sys.exit(1)

    threads = df["Threads"].tolist()
    tiempos = df["Tiempo_s"].tolist()
    libros = int(df["Libros"].iloc[0])

    # 1. Gráfico obligatorio: Tiempo total vs Threads (2.A.8)
    plt.figure(figsize=(9, 4.8))
    plt.plot(threads, tiempos, marker="o", linewidth=2)
    for t, seg in zip(threads, tiempos):
        plt.annotate(
            f"{seg:.2f} s",
            (t, seg),
            textcoords="offset points",
            xytext=(0, 8),
            ha="center",
            fontsize=9,
        )
    plt.title(f"Tiempo de procesamiento · {libros} libros")
    plt.xlabel("Threads")
    plt.ylabel("Tiempo (s)")
    plt.xticks(threads)
    plt.grid(True, linestyle="--", alpha=0.5)
    plt.tight_layout()
    plt.savefig(os.path.join(path_graficos, "01_tiempo_procesamiento.png"), dpi=150)
    plt.close()

    # 2. Indicador complementario: Productividad = libros / tiempo (2.A.9)
    df["Productividad"] = df["Libros"] / df["Tiempo_s"]
    posiciones = range(len(threads))

    plt.figure(figsize=(9, 4.8))
    barras = plt.bar(posiciones, df["Productividad"])
    for barra, val in zip(barras, df["Productividad"]):
        plt.text(
            barra.get_x() + barra.get_width() / 2.0,
            barra.get_height(),
            f"{val:.2f}",
            ha="center",
            va="bottom",
            fontsize=9,
        )
    plt.title("Productividad")
    plt.xlabel("Threads")
    plt.ylabel("Libros/s")
    plt.xticks(posiciones, [str(t) for t in threads])
    plt.grid(True, axis="y", linestyle="--", alpha=0.5)
    plt.tight_layout()
    plt.savefig(os.path.join(path_graficos, "02_productividad.png"), dpi=150)
    plt.close()

    # 3. Indicador complementario: Speedup = T1 / Tp (2.A.9)
    fila_t1 = df[df["Threads"] == 1]
    if not fila_t1.empty:
        t1 = float(fila_t1["Tiempo_s"].iloc[0])
        df["Speedup"] = t1 / df["Tiempo_s"]

        plt.figure(figsize=(9, 4.8))
        plt.plot(threads, threads, linestyle="--", label="Ideal")
        plt.plot(threads, df["Speedup"], marker="o", linewidth=2, label="Obtenido")
        for t, sp in zip(threads, df["Speedup"]):
            plt.annotate(
                f"{sp:.2f}x",
                (t, sp),
                textcoords="offset points",
                xytext=(0, 8),
                ha="center",
                fontsize=9,
            )
        plt.title("Factor de aceleración")
        plt.xlabel("Threads")
        plt.ylabel("Speedup")
        plt.xticks(threads)
        plt.legend()
        plt.grid(True, linestyle="--", alpha=0.5)
        plt.tight_layout()
        plt.savefig(os.path.join(path_graficos, "03_speedup.png"), dpi=150)
        plt.close()
    else:
        print("[Python Aviso] No existe ejecucion con 1 thread; se omite grafico de speedup.")


if __name__ == "__main__":
    main()