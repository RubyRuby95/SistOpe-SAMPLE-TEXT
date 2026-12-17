#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Juega partidas completas contra el servidor REAL del juego usando clientes automaticos.

Por cada partida: levanta ./servidor_juego, conecta varios jugadores (2 equipos), pide el inicio
y cada jugador "tira" cuando le toca, esperando un tiempo aleatorio como si pensara.
El servidor escribe su log normal, igual que en una partida jugada por personas.

IMPORTANTE: estas partidas las juegan programas, no personas. Si usan este script para completar
las partidas de la evaluacion, indiquenlo en el README (cuantas se jugaron a mano y cuantas
con clientes automaticos). Los tiempos de respuesta de los bots NO representan a jugadores humanos.

Uso (desde la carpeta del proyecto, donde esta el .env y ./servidor_juego):
    python3 FuncionesEntrega4/jugar_partidas_bots.py --partidas 8
    python3 FuncionesEntrega4/jugar_partidas_bots.py --partidas 3 --min-espera 0.5 --max-espera 3
"""

import argparse
import random
import socket
import subprocess
import sys
import threading
import time

NOMBRES = ["Ana", "Luis", "Maria", "Pedro", "Sofia", "Diego", "Camila", "Jorge", "Valentina", "Matias"]
EQUIPOS = ["ROJO", "AZUL"]


def leer_env(ruta=".env"):
    datos = {}
    try:
        with open(ruta, encoding="utf-8") as f:
            for linea in f:
                linea = linea.strip()
                if linea and not linea.startswith("#") and "=" in linea:
                    clave, valor = linea.split("=", 1)
                    datos[clave.strip()] = valor.strip()
    except OSError:
        pass
    return datos


class Bot(threading.Thread):
    """Un jugador automatico que habla el mismo protocolo que cliente_juego."""

    def __init__(self, nombre, equipo, host, puerto, espera_min, espera_max):
        super().__init__(daemon=True)
        self.nombre, self.equipo = nombre, equipo
        self.espera_min, self.espera_max = espera_min, espera_max
        self.sock = socket.create_connection((host, puerto), timeout=10)
        self.archivo = self.sock.makefile("rw", encoding="utf-8", newline="\n")
        self.unido = threading.Event()

    def enviar(self, texto):
        try:
            self.archivo.write(texto + "\n")
            self.archivo.flush()
        except OSError:
            pass

    def run(self):
        try:
            self.archivo.readline()  # saludo del servidor
            self.enviar("JOIN %s %s" % (self.nombre, self.equipo))
            for linea in self.archivo:
                linea = linea.rstrip("\n")
                if linea.startswith("OK"):
                    self.unido.set()
                elif linea.startswith("Turno de: %s " % self.nombre):
                    time.sleep(random.uniform(self.espera_min, self.espera_max))
                    self.enviar("TIRAR")
                elif linea.startswith("FIN"):
                    break
        except (OSError, ValueError):
            pass
        finally:
            self.unido.set()
            try:
                self.sock.close()
            except OSError:
                pass


def esperar_servidor(host, puerto, segundos=10.0):
    fin = time.time() + segundos
    while time.time() < fin:
        try:
            socket.create_connection((host, puerto), timeout=0.5).close()
            return True
        except OSError:
            time.sleep(0.1)
    return False


def jugar_una_partida(args, host, puerto, numero):
    # cantidad de jugadores por equipo (variada para que las estadisticas tengan diversidad)
    por_equipo = [random.randint(2, args.max_por_equipo) for _ in EQUIPOS]
    nombres = random.sample(NOMBRES, sum(por_equipo))
    servidor = subprocess.Popen([args.servidor], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        if not esperar_servidor(host, puerto):
            print("  [!] El servidor no respondio (revise el .env y que ./servidor_juego exista).")
            return False
        bots = []
        indice = 0
        for equipo, cantidad in zip(EQUIPOS, por_equipo):
            for _ in range(cantidad):
                bot = Bot(nombres[indice], equipo, host, puerto, args.min_espera, args.max_espera)
                bots.append(bot)
                bot.start()
                bot.unido.wait(5)
                indice += 1
        time.sleep(0.3)
        bots[0].enviar("INICIAR")
        servidor.wait(timeout=args.tiempo_maximo)  # el servidor termina solo al acabar la partida
        print("  partida %d lista (%s)" % (numero, " vs ".join("%s=%d" % (e, c) for e, c in zip(EQUIPOS, por_equipo))))
        return servidor.returncode == 0
    except subprocess.TimeoutExpired:
        print("  [!] La partida %d excedio %d s; se cierra el servidor." % (numero, args.tiempo_maximo))
        servidor.terminate()
        servidor.wait()
        return False
    finally:
        if servidor.poll() is None:
            servidor.terminate()
            servidor.wait()


def main():
    parser = argparse.ArgumentParser(description="Juega partidas completas contra el servidor real con clientes automaticos.")
    parser.add_argument("--partidas", type=int, default=1, help="cantidad de partidas a jugar")
    parser.add_argument("--servidor", default="./servidor_juego", help="ejecutable del servidor")
    parser.add_argument("--min-espera", type=float, default=0.3, help="espera minima antes de tirar (segundos)")
    parser.add_argument("--max-espera", type=float, default=2.0, help="espera maxima antes de tirar (segundos)")
    parser.add_argument("--max-por-equipo", type=int, default=3, help="maximo de jugadores por equipo (<= GAME_MAX_PLAYERS_PER_TEAM)")
    parser.add_argument("--tiempo-maximo", type=int, default=600, help="limite por partida (segundos)")
    args = parser.parse_args()

    env = leer_env()
    host = env.get("GAME_HOST", "127.0.0.1")
    try:
        puerto = int(env.get("GAME_PORT", ""))
    except ValueError:
        print("[!] GAME_PORT no esta definido o no es valido en el .env")
        return 1
    if args.partidas < 1 or args.max_por_equipo < 2 or args.min_espera < 0 or args.max_espera < args.min_espera:
        print("[!] Argumentos invalidos.")
        return 1

    print("Jugando %d partida(s) contra %s (servidor %s)..." % (args.partidas, "%s:%d" % (host, puerto), args.servidor))
    terminadas = 0
    for numero in range(1, args.partidas + 1):
        if jugar_una_partida(args, host, puerto, numero):
            terminadas += 1
    print("Partidas terminadas correctamente: %d de %d" % (terminadas, args.partidas))
    return 0 if terminadas == args.partidas else 1


if __name__ == "__main__":
    sys.exit(main())
