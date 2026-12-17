#include "buscador.h"
#include "ipc_config.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <cstdlib>
#include <csignal>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

using namespace std;

volatile sig_atomic_t interrumpido = 0;

void manejarSenalBuscador(int) {
    interrumpido = 1;
}

bool crearFifos() {
    const char* fifos[] = {
        FIFO_BUSCADOR_A_CACHE,
        FIFO_CACHE_A_BUSCADOR,
        FIFO_CACHE_A_MOTOR,
        FIFO_MOTOR_A_CACHE
    };

    for (const char* fifo : fifos) {
        unlink(fifo); 
        if (mkfifo(fifo, 0666) != 0) {
            perror("[BUSCADOR] Error al crear FIFO");
            return false;
        }
    }
    return true;
}

void limpiarFifos() {
    unlink(FIFO_BUSCADOR_A_CACHE);
    unlink(FIFO_CACHE_A_BUSCADOR);
    unlink(FIFO_CACHE_A_MOTOR);
    unlink(FIFO_MOTOR_A_CACHE);
}

pid_t lanzarProceso(const string& rutaEjecutable) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("[BUSCADOR] Error en fork()");
        return -1;
    }
    if (pid == 0) {
        execl(rutaEjecutable.c_str(), rutaEjecutable.c_str(), nullptr);
        perror("[BUSCADOR] Error en execl()");
        _exit(EXIT_FAILURE);
    }
    return pid;
}

string obtenerTimestampISO() {
    auto ahora = chrono::system_clock::now();
    time_t tiempo = chrono::system_clock::to_time_t(ahora);
    tm tmLocal{};
    localtime_r(&tiempo, &tmLocal);

    ostringstream oss;
    oss << put_time(&tmLocal, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void registrarLogJsonl(const string& rutaLog, pid_t pid, const json& respuesta) {
    if (rutaLog.empty()) return;

    ofstream archivoLog(rutaLog, ios::app);
    if (!archivoLog.is_open()) {
        cerr << "[BUSCADOR] Advertencia: No se pudo abrir el archivo de log: " << rutaLog << "\n";
        return;
    }

    int cantResultados = respuesta.contains("respuesta") && respuesta["respuesta"].is_array()
                         ? static_cast<int>(respuesta["respuesta"].size())
                         : 0;

    json entradaLog = {
        {"fecha_hora", obtenerTimestampISO()},
        {"pid", pid},
        {"query", respuesta.value("query", "")},
        {"origen_respuesta", respuesta.value("origen_respuesta", "")},
        {"tiempo_cache_ms", respuesta.value("tiempo_cache_ms", 0.0)},
        {"tiempo_motor_ms", respuesta.value("tiempo_motor_ms", 0.0)},
        {"tiempo_total_ms", respuesta.value("tiempo_total_ms", 0.0)},
        {"cantidad_resultados", cantResultados}
    };

    archivoLog << entradaLog.dump() << "\n";
    archivoLog.close();
}

void cerrarSubsistema(pid_t pidCache, pid_t pidMotor, ofstream& fifoOut) {
    if (fifoOut.is_open()) {
        json msgExit = {{"comando", CMD_EXIT}};
        fifoOut << msgExit.dump() << "\n";
        fifoOut.flush();
        fifoOut.close();
    }

    if (pidCache > 0) waitpid(pidCache, nullptr, 0);
    if (pidMotor > 0) waitpid(pidMotor, nullptr, 0);

    limpiarFifos();
}

int main() {
    signal(SIGINT, manejarSenalBuscador);
    signal(SIGTERM, manejarSenalBuscador);

    const char* cacheSizeEnv = getenv("CACHE_SIZE");
    int cacheSize = 0;
    if (cacheSizeEnv != nullptr) {
        try {
            string s(cacheSizeEnv);
            size_t idx = 0;
            cacheSize = stoi(s, &idx);
            if (idx != s.size() || cacheSize <= 0) cacheSize = 0;
        } catch (...) {
            cacheSize = 0;
        }
    }
    if (cacheSize <= 0) {
        cerr << "[BUSCADOR] Error: La variable de entorno CACHE_SIZE debe ser un entero positivo.\n";
        return EXIT_FAILURE;
    }

    const char* logPathEnv = getenv("LOG_BUSCADOR_PATH");
    string logPath = logPathEnv ? logPathEnv : "./BuscadorConCache/consultas.jsonl";

    const char* buscadorPathEnv = getenv("BUSCADOR_PATH");
    string dirBase = "./BuscadorConCache";
    if (buscadorPathEnv != nullptr) {
        string full(buscadorPathEnv);
        size_t slash = full.find_last_of('/');
        if (slash != string::npos) dirBase = full.substr(0, slash);
    }

    if (!crearFifos()) {
        limpiarFifos();
        return EXIT_FAILURE;
    }

    pid_t pidCache = lanzarProceso(dirBase + "/cache");
    pid_t pidMotor = lanzarProceso(dirBase + "/motor");

    if (pidCache < 0 || pidMotor < 0) {
        cerr << "[BUSCADOR] Error al iniciar procesos de caché o motor.\n";
        if (pidCache > 0) kill(pidCache, SIGTERM);
        if (pidMotor > 0) kill(pidMotor, SIGTERM);
        cerrarSubsistema(pidCache, pidMotor, *(new ofstream()));
        return EXIT_FAILURE;
    }

    ofstream fifoCacheOut(FIFO_BUSCADOR_A_CACHE);
    ifstream fifoCacheIn(FIFO_CACHE_A_BUSCADOR);

    if (!fifoCacheOut.is_open() || !fifoCacheIn.is_open()) {
        cerr << "[BUSCADOR] Error al conectar canales IPC con caché.\n";
        kill(pidCache, SIGTERM);
        kill(pidMotor, SIGTERM);
        cerrarSubsistema(pidCache, pidMotor, fifoCacheOut);
        return EXIT_FAILURE;
    }

    pid_t miPid = getpid();
    cout << "========================================\n";
    cout << "BUSCADOR SistOpe\n";
    cout << "PID: " << miPid << "\n";
    cout << "(Escriba 'salir' o 'exit' para terminar)\n";
    cout << "========================================\n";

    string consulta;
    bool primeraConsulta = true;

    while (!interrumpido) {
        cout << (primeraConsulta ? "Ingrese consulta: " : "\nIngrese nueva consulta: ");
        if (!getline(cin, consulta)) {
            break; 
        }

        size_t ini = consulta.find_first_not_of(" \t\r\n");
        if (ini == string::npos) continue; 
        size_t fin = consulta.find_last_not_of(" \t\r\n");
        consulta = consulta.substr(ini, fin - ini + 1);

        if (consulta == "salir" || consulta == "SALIR" ||
            consulta == "exit"  || consulta == "EXIT") {
            break;
        }

        primeraConsulta = false;

        auto inicioTotal = chrono::high_resolution_clock::now();

        json req = {{"query", consulta}};
        fifoCacheOut << req.dump() << "\n";
        fifoCacheOut.flush();

        string lineaRespuesta;
        if (!getline(fifoCacheIn, lineaRespuesta) || lineaRespuesta.empty()) {
            cerr << "[BUSCADOR] Se perdió la comunicación con el proceso CACHE.\n";
            break;
        }

        auto finTotal = chrono::high_resolution_clock::now();
        double tiempoTotalMs = chrono::duration<double, milli>(finTotal - inicioTotal).count();

        json respuesta = json::parse(lineaRespuesta);
        respuesta["tiempo_total_ms"] = tiempoTotalMs;

        cout << "\n" << respuesta.dump(4) << "\n";

        registrarLogJsonl(logPath, miPid, respuesta);
    }

    cout << "\nCerrando procesos y liberando recursos...\n";
    fifoCacheIn.close();
    cerrarSubsistema(pidCache, pidMotor, fifoCacheOut);
    
    cout << "[BUSCADOR] Generando gráfico de tiempos...\n";
    string cmdGrafico = "python3 " + dirBase + "/graficar_tiempos.py";
    int ret = system(cmdGrafico.c_str());
    if (ret != 0) {
        cerr << "[BUSCADOR] Advertencia: No se pudo generar el gráfico automáticamente.\n";
    }
    
    cout << "Buscador finalizado correctamente.\n";

    return 0;
}