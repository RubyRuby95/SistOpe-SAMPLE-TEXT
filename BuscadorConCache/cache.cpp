#include "cache.h"
#include "ipc_config.h"
#include "json.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <deque>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <csignal>

using namespace std;
using json = nlohmann::json;

volatile sig_atomic_t ejecutando = 1;

void manejarSenal(int) {
    ejecutando = 0;
}

int obtenerCacheSize() {
    const char* cacheSizeEnv = getenv("CACHE_SIZE");
    if (cacheSizeEnv == nullptr) return 0;

    try {
        string s(cacheSizeEnv);
        size_t idx = 0;
        int val = stoi(s, &idx);
        if (idx != s.size() || val <= 0) return 0;
        return val;
    } catch (...) {
        return 0;
    }
}

string normalizarQueryKey(const string& query) {
    stringstream ss(query);
    string palabra, resultado;
    while (ss >> palabra) {
        for (unsigned char c : palabra) {
            resultado += static_cast<char>(tolower(c));
        }
        resultado += ' ';
    }
    if (!resultado.empty()) resultado.pop_back();
    return resultado;
}

int main() {
    signal(SIGINT, manejarSenal);
    signal(SIGTERM, manejarSenal);

    int cacheSize = obtenerCacheSize();
    if (cacheSize <= 0) {
        cerr << "[CACHE] Error: CACHE_SIZE debe ser un entero positivo.\n";
        return EXIT_FAILURE;
    }

    ifstream fifoBuscadorIn(FIFO_BUSCADOR_A_CACHE);
    ofstream fifoBuscadorOut(FIFO_CACHE_A_BUSCADOR);
    ofstream fifoMotorOut(FIFO_CACHE_A_MOTOR);
    ifstream fifoMotorIn(FIFO_MOTOR_A_CACHE);

    if (!fifoBuscadorIn.is_open() || !fifoBuscadorOut.is_open() ||
        !fifoMotorOut.is_open()   || !fifoMotorIn.is_open()) {
        cerr << "[CACHE] Error al abrir las FIFOs de comunicación.\n";
        return EXIT_FAILURE;
    }

    unordered_map<string, json> almacenamiento;
    deque<string> colaFifo;

    string lineaEntrada;
    while (ejecutando && getline(fifoBuscadorIn, lineaEntrada)) {
        if (lineaEntrada.empty()) continue;

        json req;
        try {
            req = json::parse(lineaEntrada);
        } catch (...) {
            continue;
        }

        if (req.contains("comando") && req["comando"] == CMD_EXIT) {
            fifoMotorOut << req.dump() << "\n";
            fifoMotorOut.flush();
            break;
        }

        string queryOriginal = req.value("query", "");
        string claveCache = normalizarQueryKey(queryOriginal);

        auto inicioCache = chrono::high_resolution_clock::now();
        auto it = almacenamiento.find(claveCache);

        if (it != almacenamiento.end()) {
            // CACHE HIT
            auto finCache = chrono::high_resolution_clock::now();
            double tiempoCacheMs = chrono::duration<double, milli>(finCache - inicioCache).count();

            json respuestaHit = it->second;
            respuestaHit["query"] = queryOriginal;
            respuestaHit["origen_respuesta"] = "CACHE";
            respuestaHit["tiempo_cache_ms"] = tiempoCacheMs;
            respuestaHit["tiempo_motor_ms"] = 0;

            fifoBuscadorOut << respuestaHit.dump() << "\n";
            fifoBuscadorOut.flush();
        } else {
            // CACHE MISS
            auto finCache = chrono::high_resolution_clock::now();
            double tiempoCacheMs = chrono::duration<double, milli>(finCache - inicioCache).count();

            fifoMotorOut << req.dump() << "\n";
            fifoMotorOut.flush();

            string lineaMotor;
            if (!getline(fifoMotorIn, lineaMotor) || lineaMotor.empty()) {
                break;
            }

            json respuestaMotor = json::parse(lineaMotor);
            respuestaMotor["origen_respuesta"] = "MOTOR_BUSQUEDA";
            respuestaMotor["tiempo_cache_ms"] = tiempoCacheMs;

            // Política FIFO
            if (static_cast<int>(almacenamiento.size()) >= cacheSize) {
                string masAntigua = colaFifo.front();
                colaFifo.pop_front();
                almacenamiento.erase(masAntigua);
            }
            almacenamiento[claveCache] = respuestaMotor;
            colaFifo.push_back(claveCache);

            fifoBuscadorOut << respuestaMotor.dump() << "\n";
            fifoBuscadorOut.flush();
        }
    }

    fifoBuscadorIn.close();
    fifoBuscadorOut.close();
    fifoMotorOut.close();
    fifoMotorIn.close();
    return 0;
}