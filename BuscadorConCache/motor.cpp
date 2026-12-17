#include "motor.h"
#include "ipc_config.h"
#include "json.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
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

string normalizarPalabra(const string& palabra) {
    string limpia;
    for (unsigned char c : palabra) {
        if (isalnum(c) || c >= 128) {
            limpia += static_cast<char>(tolower(c));
        }
    }
    return limpia;
}

bool cargarMapaLibros(const string& ruta, unordered_map<int, string>& mapaLibros) {
    ifstream archivo(ruta);
    if (!archivo.is_open()) return false;

    string linea;
    while (getline(archivo, linea)) {
        if (linea.empty()) continue;
        size_t pos = linea.find(';');
        if (pos == string::npos) continue;

        try {
            int id = stoi(linea.substr(0, pos));
            string nombre = linea.substr(pos + 1);
            if (!nombre.empty() && nombre.back() == '\r') nombre.pop_back();
            mapaLibros[id] = nombre;
        } catch (...) {
            continue;
        }
    }
    return true;
}

bool cargarIndiceInvertido(const string& ruta, unordered_map<string, vector<pair<int, int>>>& indice) {
    ifstream archivo(ruta);
    if (!archivo.is_open()) return false;

    string linea;
    while (getline(archivo, linea)) {
        if (linea.empty()) continue;
        if (linea.back() == '\r') linea.pop_back();

        stringstream ss(linea);
        string palabra;
        if (!getline(ss, palabra, ';')) continue;

        palabra = normalizarPalabra(palabra);
        if (palabra.empty()) continue;

        string parStr;
        vector<pair<int, int>> ocurrencias;

        while (getline(ss, parStr, ';')) {
            size_t abre = parStr.find('(');
            size_t coma = parStr.find(',');
            size_t cierra = parStr.find(')');

            if (abre != string::npos && coma != string::npos && cierra != string::npos) {
                try {
                    int idLibro = stoi(parStr.substr(abre + 1, coma - abre - 1));
                    int freq = stoi(parStr.substr(coma + 1, cierra - coma - 1));
                    ocurrencias.emplace_back(idLibro, freq);
                } catch (...) {
                    continue;
                }
            }
        }
        indice[palabra] = move(ocurrencias);
    }
    return true;
}

int main() {
    signal(SIGINT, manejarSenal);
    signal(SIGTERM, manejarSenal);

    const char* indicePath = getenv("INDICE_INVERTIDO_PATH");
    const char* mapaPath   = getenv("MAPA_LIBROS_PATH");
    const char* topkEnv    = getenv("TOPK");

    int topk = 3;
    if (topkEnv != nullptr) {
        try {
            int val = stoi(topkEnv);
            if (val > 0) topk = val;
        } catch (...) {}
    }

    unordered_map<int, string> mapaLibros;
    unordered_map<string, vector<pair<int, int>>> indiceInvertido;

    if (!indicePath || !mapaPath ||
        !cargarMapaLibros(mapaPath, mapaLibros) ||
        !cargarIndiceInvertido(indicePath, indiceInvertido)) {
        cerr << "[MOTOR] Error crítico al cargar archivos de índice o mapa de libros.\n";
        return EXIT_FAILURE;
    }

    ifstream fifoIn(FIFO_CACHE_A_MOTOR);
    ofstream fifoOut(FIFO_MOTOR_A_CACHE);

    if (!fifoIn.is_open() || !fifoOut.is_open()) {
        cerr << "[MOTOR] No se pudieron abrir las FIFOs de comunicación.\n";
        return EXIT_FAILURE;
    }

    string lineaConsulta;
    while (ejecutando && getline(fifoIn, lineaConsulta)) {
        if (lineaConsulta.empty()) continue;

        json req;
        try {
            req = json::parse(lineaConsulta);
        } catch (...) {
            continue;
        }

        if (req.contains("comando") && req["comando"] == CMD_EXIT) {
            break;
        }

        string query = req.value("query", "");

        auto inicio = chrono::high_resolution_clock::now();

        unordered_map<int, int> scoresPorLibro;
        stringstream ss(query);
        string token;

        while (ss >> token) {
            string palabraLimpia = normalizarPalabra(token);
            if (palabraLimpia.empty()) continue;

            auto it = indiceInvertido.find(palabraLimpia);
            if (it != indiceInvertido.end()) {
                for (const auto& par : it->second) {
                    scoresPorLibro[par.first] += par.second;
                }
            }
        }

        vector<pair<int, int>> ranking(scoresPorLibro.begin(), scoresPorLibro.end());
        sort(ranking.begin(), ranking.end(), [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        });

        int limite = min(topk, static_cast<int>(ranking.size()));
        json resultadosJson = json::array();

        for (int i = 0; i < limite; ++i) {
            int idLibro = ranking[i].first;
            int score   = ranking[i].second;
            string nombreLibro = mapaLibros.count(idLibro)
                                 ? mapaLibros[idLibro]
                                 : ("Libro ID " + to_string(idLibro));

            resultadosJson.push_back({
                {"libro", nombreLibro},
                {"score", score}
            });
        }

        auto fin = chrono::high_resolution_clock::now();
        double tiempoMotorMs = chrono::duration<double, milli>(fin - inicio).count();

        json respuesta = {
            {"query", query},
            {"origen_respuesta", "MOTOR_BUSQUEDA"},
            {"tiempo_motor_ms", tiempoMotorMs},
            {"topk", topk},
            {"respuesta", resultadosJson}
        };

        fifoOut << respuesta.dump() << "\n";
        fifoOut.flush();
    }

    fifoIn.close();
    fifoOut.close();
    return 0;
}