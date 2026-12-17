#include "../FuncionesAdministrador/Config.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

static bool obtenerEnv(const char* nombre, std::string& valor) {
    valor = obtenerVariableEnv(nombre);
    if (valor.empty()) {
        std::cerr << "[Error] Variable de entorno faltante o vacia: " << nombre << "\n";
        return false;
    }
    return true;
}

static std::string formatearFechaHora(std::chrono::system_clock::time_point tp) {
    std::time_t tiempo = std::chrono::system_clock::to_time_t(tp);
    std::tm tmLocal{};
    localtime_r(&tiempo, &tmLocal);
    std::ostringstream oss;
    oss << std::put_time(&tmLocal, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

static int contarLibrosTxt(const std::string& carpetaLibros) {
    if (!fs::exists(carpetaLibros) || !fs::is_directory(carpetaLibros)) {
        return -1;
    }
    int contador = 0;
    for (const auto& entry : fs::directory_iterator(carpetaLibros)) {
        if (entry.is_regular_file() && entry.path().extension() == ".txt") {
            ++contador;
        }
    }
    return contador;
}

static int ejecutarProceso(const std::string& comando,
                           const std::vector<std::string>& argumentos,
                           const std::string& envNombre = "",
                           const std::string& envValor = "") {
    pid_t pid = fork();
    if (pid < 0) {
        perror("[Error] fork fallo");
        return -1;
    }

    if (pid == 0) {
        // Proceso hijo
        if (!envNombre.empty()) {
            if (setenv(envNombre.c_str(), envValor.c_str(), 1) != 0) {
                perror("[Error] setenv fallo");
                _exit(126);
            }
        }

        std::vector<char*> argv;
        argv.reserve(argumentos.size() + 1);
        for (const auto& arg : argumentos) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);

        execvp(comando.c_str(), argv.data());
        perror("[Error] execvp fallo");
        _exit(127);
    }

    // Proceso padre: esperar finalizacion antes de continuar (2.A.3 y 5.4)
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("[Error] waitpid fallo");
        return -1;
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
}

int main() {
    // 1. Validacion de variables de entorno / .env (3.4)
    std::string pathGenerador, pathLibros, pathLog, pathPythonScript, pathGraficos;
    bool ok = true;
    ok &= obtenerEnv("PATH_GENERADOR_INDICE", pathGenerador);
    ok &= obtenerEnv("LIBROS_DIR", pathLibros);
    ok &= obtenerEnv("PATH_LOG_RENDIMIENTO", pathLog);
    ok &= obtenerEnv("PATH_PYTHON_RENDIMIENTO", pathPythonScript);
    ok &= obtenerEnv("PATH_GRAFICOS_RENDIMIENTO", pathGraficos);

    if (!ok) {
        std::cerr << "Abortando analisis de rendimiento por configuracion incompleta.\n";
        return 1;
    }

    if (!fs::exists(pathGenerador)) {
        std::cerr << "[Error] No se encuentra el ejecutable generador: " << pathGenerador << "\n";
        return 1;
    }
    if (!fs::exists(pathPythonScript)) {
        std::cerr << "[Error] No se encuentra el script Python: " << pathPythonScript << "\n";
        return 1;
    }

    int cantLibros = contarLibrosTxt(pathLibros);
    if (cantLibros <= 0) {
        std::cerr << "[Error] No se encontraron archivos .txt en: " << pathLibros << "\n";
        return 1;
    }

    // Crear directorios de salida si no existen
    fs::path rutaLog(pathLog);
    if (rutaLog.has_parent_path()) {
        fs::create_directories(rutaLog.parent_path());
    }
    fs::create_directories(pathGraficos);

    // 2. Configuracion de ejecuciones (2.A.2)
    int CANT_THREADS[] = {1, 2, 4, 8, 16};
    constexpr int NUM_CONFIGS = sizeof(CANT_THREADS) / sizeof(CANT_THREADS[0]);

    std::ofstream logFile(pathLog, std::ios::out | std::ios::trunc);
    if (!logFile.is_open()) {
        std::cerr << "[Error] No se pudo crear el archivo de log: " << pathLog << "\n";
        return 1;
    }

    // Encabezado del log (2.A.6)
    logFile << "ID;Inicio;Termino;Threads;Libros;Tiempo_s\n";

    std::cout << "=== Analisis de Rendimiento del Indice Invertido ===\n";
    std::cout << "Libros detectados: " << cantLibros << "\n";
    std::cout << "Ejecuciones programadas: " << NUM_CONFIGS << "\n\n";

    int ejecucionesExitosas = 0;

    // 3. Ejecucion automatica secuencial y medicion monotonica (2.A.3, 2.A.4, 2.A.5)
    for (int i = 0; i < NUM_CONFIGS; ++i) {
        int threads = CANT_THREADS[i];
        int idEjecucion = i + 1;

        std::cout << "[Ejecucion " << idEjecucion << "/" << NUM_CONFIGS
                  << "] Ejecutando con N_THREADS=" << threads << "..." << std::flush;

        auto inicioCalendario = std::chrono::system_clock::now();
        auto inicioMono = std::chrono::steady_clock::now();

        int codigoSalida = ejecutarProceso(
            pathGenerador,
            {pathGenerador},
            "N_THREADS",
            std::to_string(threads)
        );

        auto finMono = std::chrono::steady_clock::now();
        auto finCalendario = std::chrono::system_clock::now();

        if (codigoSalida != 0) {
            std::cerr << " FALLO (codigo " << codigoSalida << ")\n";
            logFile.close();
            return 1;
        }

        double tiempoSegundos =
            std::chrono::duration<double>(finMono - inicioMono).count();

        std::cout << " OK (" << std::fixed << std::setprecision(4)
                  << tiempoSegundos << " s)\n";

        logFile << idEjecucion << ";"
                << formatearFechaHora(inicioCalendario) << ";"
                << formatearFechaHora(finCalendario) << ";"
                << threads << ";"
                << cantLibros << ";"
                << std::fixed << std::setprecision(4) << tiempoSegundos << "\n";

        ++ejecucionesExitosas;
    }

    // Cerrar el archivo antes de invocar a Python (5.4)
    logFile.close();

    // 4. Invocacion automatica del programa Python (2.A.7 y 2.A.11)
    // Propagar las rutas al entorno real del proceso para que Python las lea con os.getenv()
    setenv("PATH_LOG_RENDIMIENTO", pathLog.c_str(), 1);
    setenv("PATH_GRAFICOS_RENDIMIENTO", pathGraficos.c_str(), 1);

    std::string pythonBin = obtenerVariableEnv("PATH_PYTHON_BIN");
    if (pythonBin.empty()) {
        pythonBin = "python3";
    }

    std::cout << "\nGenerando graficos con Python...\n";
    int pyStatus = ejecutarProceso(pythonBin, {pythonBin, pathPythonScript});
    if (pyStatus != 0) {
        std::cerr << "[Error] El script Python finalizo con codigo " << pyStatus << "\n";
        return 1;
    }

    // 5. Resumen de finalizacion (2.A.11)
    std::cout << "\n=== Resumen del Analisis de Rendimiento ===\n";
    std::cout << "Cantidad de ejecuciones : " << ejecucionesExitosas << "\n";
    std::cout << "Cantidad de libros      : " << cantLibros << "\n";
    std::cout << "Configuraciones threads : ";
    for (int i = 0; i < NUM_CONFIGS; ++i) {
        std::cout << CANT_THREADS[i] << (i + 1 < NUM_CONFIGS ? ", " : "\n");
    }
    std::cout << "Ubicacion del log       : " << pathLog << "\n";
    std::cout << "Ubicacion de graficos   : " << pathGraficos << "\n";
    std::cout << "  - 01_tiempo_procesamiento.png\n";
    std::cout << "  - 02_productividad.png\n";
    std::cout << "  - 03_speedup.png\n";

    return 0;
}