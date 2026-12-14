import argparse
import os
import statistics
import sys
from collections import Counter, OrderedDict, defaultdict, namedtuple
from datetime import datetime

import matplotlib

matplotlib.use("Agg")  
import matplotlib.pyplot as plt  
from matplotlib.ticker import MaxNLocator 

PARTIDAS_RECOMENDADAS = 10

ARCHIVOS = OrderedDict([
    ("jugadores_por_equipo", "01_jugadores_por_equipo.png"),
    ("partidas_ganadas", "02_partidas_ganadas.png"),
    ("duracion_partidas", "03_duracion_partidas.png"),
    ("resultados_dado", "04_resultados_dado.png"),
    ("tiempo_respuesta", "05_tiempo_respuesta.png"),
])

Evento = namedtuple("Evento", "id fecha jugador equipo accion valor")


# Configuracion
def leer_env(ruta=".env"):
    """Lee un archivo .env sencillo (CLAVE=valor). Devuelve {} si no existe."""
    datos = {}
    try:
        with open(ruta, encoding="utf-8") as f:
            for linea in f:
                linea = linea.strip()
                if not linea or linea.startswith("#") or "=" not in linea:
                    continue
                clave, valor = linea.split("=", 1)
                datos[clave.strip()] = valor.strip()
    except OSError:
        pass
    return datos


def resolver(argumento, variable, env_archivo):
    """Prioridad: argumento -> variable de entorno -> archivo .env."""
    if argumento:
        return argumento
    return os.environ.get(variable) or env_archivo.get(variable) or ""



# Lectura y validacion del log
def parsear_fecha(texto):
    for formato in ("%Y-%m-%d %H:%M:%S.%f", "%Y-%m-%d %H:%M:%S"):
        try:
            return datetime.strptime(texto.strip(), formato)
        except ValueError:
            continue
    return None


def leer_log(ruta):
    """Devuelve (eventos, lineas_invalidas, lineas_formato_antiguo)."""
    eventos = []
    invalidas = []
    antiguas = 0
    ejecucion_antigua = 0  

    with open(ruta, encoding="utf-8", errors="replace") as f:
        for numero, linea in enumerate(f, 1):
            linea = linea.rstrip("\r\n")
            if not linea.strip():
                continue
            campos = linea.split(";")

            if len(campos) >= 5 and campos[0].strip().isdigit():
                id_partida = int(campos[0])
                resto = campos[1:]
            else:
                id_partida = None
                resto = campos

            if len(resto) < 4:
                invalidas.append(numero)
                continue
            fecha = parsear_fecha(resto[0])
            if fecha is None:
                invalidas.append(numero)
                continue

            jugador, equipo, accion = resto[1], resto[2], resto[3]
            valor = ";".join(resto[4:])

            if id_partida is None:
                antiguas += 1
                if accion == "SERVIDOR_INICIA":
                    ejecucion_antigua += 1
                id_partida = ejecucion_antigua

            eventos.append(Evento(id_partida, fecha, jugador, equipo, accion, valor))
    return eventos, invalidas, antiguas


class Partida:
    def __init__(self, id_partida):
        self.id = id_partida
        self.eventos = []
        self.inicio = None
        self.fin = None
        self.ganador = None
        self.jugadores = set()  # pares (jugador, equipo)
        self.interrumpida = False

    @property
    def finalizada(self):
        return self.inicio is not None and self.fin is not None and self.fin >= self.inicio


def agrupar_partidas(eventos):
    partidas = OrderedDict()
    for e in eventos:
        p = partidas.setdefault(e.id, Partida(e.id))
        p.eventos.append(e)
        if e.accion == "INICIO_PARTIDA" and p.inicio is None:
            p.inicio = e.fecha
        elif e.accion == "FIN_PARTIDA":
            p.fin = e.fecha
            if p.ganador is None and e.valor.startswith("ganador="):
                p.ganador = e.valor.split("=", 1)[1].strip() or None
        elif e.accion == "GANA" and e.equipo not in ("", "-"):
            p.ganador = e.equipo
        elif e.accion == "CIERRE_SERVIDOR":
            p.interrumpida = True
        elif e.accion in ("INGRESA_EQUIPO", "CONECTA") and e.jugador != "SERVIDOR":
            p.jugadores.add((e.jugador, e.equipo))
    return list(partidas.values())



# Utilidades de graficos
def guardar(fig, ruta):
    fig.tight_layout()
    fig.savefig(ruta, dpi=150)
    plt.close(fig)


# ----------------------------------------------------------------------------
# Estadistica 1 - Jugadores por equipo y partida (barras agrupadas)
# ----------------------------------------------------------------------------
def estadistica_jugadores_por_equipo(partidas, ruta):
    equipos = sorted({eq for p in partidas for (_, eq) in p.jugadores})
    if not equipos:
        return "no hay eventos de ingreso de jugadores a equipos"
    ancho = 0.8 / len(equipos)
    fig, ax = plt.subplots(figsize=(max(7.0, 0.9 * len(partidas) + 3.0), 5.0))
    for k, equipo in enumerate(equipos):
        valores = [len({j for (j, e) in p.jugadores if e == equipo}) for p in partidas]
        posiciones = [i - 0.4 + ancho * (k + 0.5) for i in range(len(partidas))]
        ax.bar(posiciones, valores, ancho, label="Equipo " + equipo)
        for x, v in zip(posiciones, valores):
            ax.text(x, v + 0.05, str(v), ha="center", va="bottom", fontsize=8)
    maximo = max(len({j for (j, e) in p.jugadores if e == eq}) for p in partidas for eq in equipos)
    ax.set_ylim(0, maximo + 1.5)  # margen superior para los numeros y la leyenda
    ax.set_xticks(range(len(partidas)))
    ax.set_xticklabels(["P%d" % p.id for p in partidas])
    ax.yaxis.set_major_locator(MaxNLocator(integer=True))
    ax.set_xlabel("Partida")
    ax.set_ylabel("Jugadores únicos (cantidad)")
    ax.set_title("Jugadores por equipo y partida")
    ax.legend(title="Equipo", loc="upper right", ncol=min(len(equipos), 4))
    guardar(fig, ruta)
    return None


# ----------------------------------------------------------------------------
# Estadistica 2 - Partidas ganadas por equipo (torta)
# ----------------------------------------------------------------------------
def estadistica_partidas_ganadas(partidas, ruta):
    victorias = Counter(p.ganador for p in partidas if p.ganador)
    if not victorias:
        return "ninguna partida finalizada tiene equipo ganador"
    total = sum(victorias.values())
    equipos = sorted(victorias)

    def texto_porcion(porcentaje):
        return "%d (%.1f%%)" % (round(porcentaje * total / 100.0), porcentaje)

    fig, ax = plt.subplots(figsize=(7.0, 6.0))
    ax.pie([victorias[e] for e in equipos], labels=["Equipo " + e for e in equipos], autopct=texto_porcion,
           startangle=90, counterclock=False, textprops={"fontsize": 11})
    ax.set_title("Partidas ganadas por equipo (total: %d partidas)" % total)
    guardar(fig, ruta)
    return None


# ----------------------------------------------------------------------------
# Estadistica 3 - Duracion de partidas (lineas)
# ----------------------------------------------------------------------------
def estadistica_duracion(partidas, ruta):
    ids = [p.id for p in partidas]
    minutos = [(p.fin - p.inicio).total_seconds() / 60.0 for p in partidas]
    if not minutos:
        return "no hay partidas con inicio y término"
    promedio = statistics.mean(minutos)
    fig, ax = plt.subplots(figsize=(max(7.0, 0.7 * len(ids) + 3.0), 5.0))
    ax.plot(ids, minutos, marker="o", label="Duración de la partida")
    for x, y in zip(ids, minutos):
        ax.annotate("%.1f" % y, (x, y), textcoords="offset points", xytext=(0, 7), ha="center", fontsize=8)
    ax.axhline(promedio, linestyle="--", color="tab:orange", label="Promedio: %.1f min" % promedio)
    ax.set_ylim(0, max(minutos) * 1.3)  # eje desde 0 para no exagerar las diferencias
    ax.set_xticks(ids)
    ax.set_xticklabels(["P%d" % i for i in ids])
    ax.set_xlabel("Partida")
    ax.set_ylabel("Duración (minutos)")
    ax.set_title("Duración de partidas")
    ax.grid(alpha=0.3)
    ax.legend()
    guardar(fig, ruta)
    return None


# ----------------------------------------------------------------------------
# Estadistica 4 - Resultados del dado (barras)
# ----------------------------------------------------------------------------
def estadistica_resultados_dado(partidas, ruta):
    frecuencia = Counter()
    for p in partidas:
        for e in p.eventos:
            if e.accion == "LANZA_DADO":
                try:
                    frecuencia[int(e.valor.strip())] += 1
                except ValueError:
                    continue
    if not frecuencia:
        return "no hay eventos LANZA_DADO con un valor numérico"
    caras = max(frecuencia)
    valores = list(range(1, caras + 1))
    cuentas = [frecuencia.get(v, 0) for v in valores]
    esperado = sum(cuentas) / float(caras)
    fig, ax = plt.subplots(figsize=(7.5, 5.0))
    ax.bar(valores, cuentas, color="tab:blue", label="Frecuencia observada")
    for x, y in zip(valores, cuentas):
        ax.text(x, y + max(cuentas) * 0.01, str(y), ha="center", va="bottom", fontsize=9)
    ax.axhline(esperado, linestyle="--", color="tab:orange",
               label="Frecuencia esperada si fuera uniforme (%.1f)" % esperado)
    ax.set_ylim(0, max(max(cuentas), esperado) * 1.25)  # margen para los numeros y la leyenda
    ax.set_xticks(valores)
    ax.set_xlabel("Valor del dado")
    ax.set_ylabel("Frecuencia (cantidad de lanzamientos)")
    ax.set_title("Resultados del dado (%d lanzamientos)" % sum(cuentas))
    ax.legend()
    guardar(fig, ruta)
    return None


# ----------------------------------------------------------------------------
# Estadistica 5 - Tiempo de respuesta de los jugadores (cajas y bigotes)
# ----------------------------------------------------------------------------
def tiempos_de_respuesta(partidas):
    """Segundos entre el inicio del turno de un jugador (TURNO) y su LANZA_DADO."""
    tiempos = defaultdict(list)
    for p in partidas:
        turno_desde = {}
        for e in p.eventos:
            if e.accion == "TURNO":
                turno_desde[e.jugador] = e.fecha
            elif e.accion == "LANZA_DADO" and e.jugador in turno_desde:
                dt = (e.fecha - turno_desde.pop(e.jugador)).total_seconds()
                if dt >= 0:
                    tiempos[e.jugador].append(dt)
    return tiempos


def estadistica_tiempo_respuesta(partidas, ruta):
    tiempos = tiempos_de_respuesta(partidas)
    if not tiempos:
        return "no hay pares TURNO → LANZA_DADO para calcular tiempos"
    jugadores = sorted(tiempos, key=lambda j: j.casefold())
    datos = [tiempos[j] for j in jugadores]
    muchos = len(jugadores) > 8  # con muchos jugadores las etiquetas se rotan para que quepan
    etiquetas = [("%s (n=%d)" if muchos else "%s\n(n=%d)") % (j, len(tiempos[j])) for j in jugadores]
    fig, ax = plt.subplots(figsize=(min(14.0, max(7.0, 0.8 * len(jugadores) + 3.0)), 6.0))
    caja = ax.boxplot(datos, showmeans=True)
    ax.set_xticks(range(1, len(jugadores) + 1))
    if muchos:
        ax.set_xticklabels(etiquetas, rotation=45, ha="right")
    else:
        ax.set_xticklabels(etiquetas)
    ax.set_xlabel("Jugador (n = turnos medidos)")
    ax.set_ylabel("Tiempo de respuesta (segundos)")
    ax.set_title("Tiempo de respuesta de los jugadores")
    ax.grid(axis="y", alpha=0.3)
    ax.legend([caja["medians"][0], caja["means"][0]], ["Mediana", "Promedio"], loc="upper right")
    guardar(fig, ruta)
    return None


ESTADISTICAS = [
    ("jugadores_por_equipo", "Jugadores por equipo y partida", estadistica_jugadores_por_equipo),
    ("partidas_ganadas", "Partidas ganadas por equipo", estadistica_partidas_ganadas),
    ("duracion_partidas", "Duración de partidas", estadistica_duracion),
    ("resultados_dado", "Resultados del dado", estadistica_resultados_dado),
    ("tiempo_respuesta", "Tiempo de respuesta de jugadores", estadistica_tiempo_respuesta),
]


# ----------------------------------------------------------------------------
# Programa principal
# ----------------------------------------------------------------------------
def error(mensaje):
    print("[!] Error: " + mensaje)
    return 1


def main():
    parser = argparse.ArgumentParser(description="Estadísticas del juego multiplayer (cinco gráficos PNG).")
    parser.add_argument("--log", help="archivo de log del juego (por defecto GAME_LOG_FILE)")
    parser.add_argument("--out", help="carpeta de salida (por defecto PATH_GRAFICOS_JUEGO)")
    args = parser.parse_args()

    env = leer_env()
    ruta_log = resolver(args.log, "GAME_LOG_FILE", env)
    carpeta = resolver(args.out, "PATH_GRAFICOS_JUEGO", env)

    # ---- validacion de entradas ----
    if not ruta_log:
        return error("no se indicó el archivo de log (variable GAME_LOG_FILE o argumento --log).")
    if not carpeta:
        return error("no se indicó la carpeta de gráficos (variable PATH_GRAFICOS_JUEGO o argumento --out).")
    if not os.path.isfile(ruta_log):
        return error("el archivo de log '%s' no existe o no es un archivo." % ruta_log)
    if not os.access(ruta_log, os.R_OK):
        return error("no hay permiso de lectura sobre '%s'." % ruta_log)
    if os.path.getsize(ruta_log) == 0:
        return error("el archivo de log '%s' está vacío: juegue al menos una partida." % ruta_log)
    try:
        os.makedirs(carpeta, exist_ok=True)
    except OSError as exc:
        return error("no se pudo crear la carpeta de gráficos '%s' (%s)." % (carpeta, exc))

    eventos, invalidas, antiguas = leer_log(ruta_log)
    if not eventos:
        return error("el log no contiene eventos con formato válido.")

    partidas = agrupar_partidas(eventos)
    finalizadas = [p for p in partidas if p.finalizada]
    sin_iniciar = [p for p in partidas if p.inicio is None]
    interrumpidas = [p for p in partidas if p.inicio is not None and not p.finalizada]

    avisos = []
    if invalidas:
        avisos.append("%d línea(s) del log no tienen formato válido y se ignoraron (ej. línea %d)."
                      % (len(invalidas), invalidas[0]))
    if antiguas:
        avisos.append("%d línea(s) están en el formato antiguo (sin id_partida): la partida se deduce "
                      "de cada SERVIDOR_INICIA." % antiguas)
    if sin_iniciar:
        avisos.append("%d ejecución(es) del servidor no llegaron a iniciar partida (solo sala de espera): "
                      "excluidas." % len(sin_iniciar))
    if interrumpidas:
        avisos.append("%d partida(s) iniciada(s) no terminaron (servidor cerrado antes del final): excluidas."
                      % len(interrumpidas))
    if len(finalizadas) < PARTIDAS_RECOMENDADAS:
        avisos.append("hay %d partida(s) finalizada(s); se recomiendan al menos %d para que las estadísticas "
                      "sean representativas." % (len(finalizadas), PARTIDAS_RECOMENDADAS))
    if not finalizadas:
        for a in avisos:
            print("[!] " + a)
        return error("no hay ninguna partida finalizada, no se puede calcular ninguna estadística.")

    # ---- calculo y graficos ----
    generados = []
    for clave, nombre, funcion in ESTADISTICAS:
        ruta_png = os.path.join(carpeta, ARCHIVOS[clave])
        motivo = funcion(finalizadas, ruta_png)
        if motivo is None:
            generados.append(ruta_png)
        else:
            avisos.append("estadística «%s» no calculada: %s." % (nombre, motivo))

    # ---- resumen final ----
    jugadores = {e.jugador for e in eventos if e.jugador not in ("SERVIDOR", "-", "")}
    equipos = {e.equipo for e in eventos if e.equipo not in ("", "-")}
    print("=" * 62)
    print("ESTADÍSTICAS DEL JUEGO MULTIPLAYER")
    print("=" * 62)
    print("Archivo procesado   : %s" % os.path.abspath(ruta_log))
    print("Eventos leídos      : %d" % len(eventos))
    print("Partidas en el log  : %d (finalizadas: %d, excluidas: %d)"
          % (len(partidas), len(finalizadas), len(partidas) - len(finalizadas)))
    print("Jugadores distintos : %d" % len(jugadores))
    print("Equipos distintos   : %d (%s)" % (len(equipos), ", ".join(sorted(equipos))))
    print("Estadísticas        : %d de %d calculadas" % (len(generados), len(ESTADISTICAS)))
    print("Gráficos generados  :")
    for ruta_png in generados:
        print("   - " + os.path.basename(ruta_png))
    print("Carpeta de resultados: %s" % os.path.abspath(carpeta))
    if avisos:
        print("-" * 62)
        for a in avisos:
            print("[!] " + a)
    print("=" * 62)
    return 0 if generados else 1


if __name__ == "__main__":
    sys.exit(main())
