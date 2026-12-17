#include "BuscadorSistOpe.h"
#include "../FuncionesAdministrador/Config.h"   
#include <iostream>
#include <string>
#include <cstdlib>
#include <unistd.h>      
#include <sys/wait.h>    

using namespace std;

void ejecutarBuscadorSistOpe() {
    string buscadorPath = obtenerVariableEnv("BUSCADOR_PATH");
    string indicePath   = obtenerVariableEnv("INDICE_INVERTIDO_PATH");
    string mapaPath     = obtenerVariableEnv("MAPA_LIBROS_PATH");
    obtenerVariableEnv("CACHE_SIZE");
    obtenerVariableEnv("TOPK");
    obtenerVariableEnv("LOG_BUSCADOR_PATH");

    if (buscadorPath.empty() || access(buscadorPath.c_str(), X_OK) != 0) {
        cerr << "[Error] Ejecutable BUSCADOR_PATH inválido o sin permisos: " << buscadorPath << "\n";
        return;
    }
    if (indicePath.empty() || access(indicePath.c_str(), R_OK) != 0) {
        cerr << "[Error] No se puede leer INDICE_INVERTIDO_PATH: " << indicePath << "\n";
        return;
    }
    if (mapaPath.empty() || access(mapaPath.c_str(), R_OK) != 0) {
        cerr << "[Error] No se puede leer MAPA_LIBROS_PATH: " << mapaPath << "\n";
        return;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("[Error] Falló fork");
        return;
    }

    if (pid == 0) {
        execl(buscadorPath.c_str(), buscadorPath.c_str(), nullptr);
        perror("[Error] Falló execl");
        _exit(EXIT_FAILURE);
    } else {
        waitpid(pid, nullptr, 0);
    }
}