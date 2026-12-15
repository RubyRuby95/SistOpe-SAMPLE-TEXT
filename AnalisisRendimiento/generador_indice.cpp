#include "../FuncionesAdministrador/Config.h"
#include "../FuncionesEntrega3/CarpetaLibros.h"
#include "../FuncionesEntrega3/ConstruccionIndice.h"
#include "../FuncionesEntrega3/Finalizacion.h"
#include "../FuncionesEntrega3/IdentificacionLibros.h"
#include "../FuncionesEntrega3/NumeroThreads.h"

#include <iostream>
#include <string>
#include <vector>

using namespace std;

int main() {
    string error;

    // 1. Leer rutas desde entorno / .env (N_THREADS exportado por el coordinador tiene prioridad)
    string archivoIndice = obtenerVariableEnv("INDEX_FILE");
    if (archivoIndice.empty()) {
        cerr << "[Generador] Falta la variable INDEX_FILE.\n";
        return 1;
    }

    string archivoMapa = obtenerVariableEnv("BOOKS_MAP_FILE");
    if (archivoMapa.empty()) {
        cerr << "[Generador] Falta la variable BOOKS_MAP_FILE.\n";
        return 1;
    }

    // 2. Validar N_THREADS
    int nThreads = 0;
    if (!leerNThreads(nThreads, error)) {
        cerr << "[DEBUG] Ejecutando con nThreads = " << nThreads << "\n";
        cerr << "[Generador] " << error << "\n";
        return 1;
    }

    // 3. Listar los libros .txt desde LIBROS_DIR
    vector<string> rutas;
    if (!listarArchivosTxt(rutas, error)) {
        cerr << "[Generador] " << error << "\n";
        return 1;
    }

    // 4. Asignar IDs y guardar mapa de libros
    vector<Libro> libros = asignarIds(rutas);
    if (!guardarMapaLibros(archivoMapa, libros, error)) {
        cerr << "[Generador] " << error << "\n";
        return 1;
    }

    // 5. Ejecutar procesamiento paralelo con los nThreads configurados
    IndiceGlobal indice;
    Progreso progreso(libros.size());

    bool completo = ejecutarProcesamiento(libros, nThreads, indice, progreso, error);
    if (!completo) {
        cerr << "[Generador] " << error << "\n";
        return 1;
    }

    // 6. Guardar indice invertido resultante
    if (!indice.guardar(archivoIndice, error)) {
        cerr << "[Generador] " << error << "\n";
        return 1;
    }

    return 0;
}