#include "EstadisticasJuego.h"
#include "../FuncionesAdministrador/Config.h"   
#include "../funcionesGenerales.h"               
#include <sys/wait.h>  
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

using namespace std;
namespace fs = std::filesystem;

namespace {

// Encierra un texto entre comillas simples para pasarlo al shell sin que se interprete.
string entrecomillar(const string& texto){
  string resultado = "'";
  for (char c : texto){
    if (c == '\'') resultado += "'\\''";   // cierra la comilla, agrega ' escapada y la vuelve a abrir
    else resultado += c;
  }
  resultado += "'";
  return resultado;
}

// true si el archivo existe, es un archivo normal y se puede abrir para leer.
bool archivoLegible(const string& ruta, string& motivo){
  error_code ec;
  if (!fs::exists(ruta, ec)){ motivo = "no existe"; return false; }
  if (!fs::is_regular_file(ruta, ec)){ motivo = "no es un archivo"; return false; }
  ifstream prueba(ruta);
  if (!prueba.is_open()){ motivo = "no se puede leer (revise los permisos)"; return false; }
  return true;
}

// Valida todo lo necesario ANTES de ejecutar Python.
// Si algo falla informa el motivo y devuelve false.
bool validarEntorno(string& python, string& script, string& log, string& carpeta){
  string motivo;

  script = obtenerVariableEnv("PATH_PYTHON_ESTADISTICAS");
  if (script.empty()){
    cout << "[!] La variable PATH_PYTHON_ESTADISTICAS no esta definida." << endl;
    return false;
  }
  if (!archivoLegible(script, motivo)){
    cout << "[!] El programa Python \"" << script << "\" (PATH_PYTHON_ESTADISTICAS): " << motivo << "." << endl;
    return false;
  }

  log = obtenerVariableEnv("GAME_LOG_FILE");
  if (log.empty()){
    cout << "[!] La variable GAME_LOG_FILE (log del juego) no esta definida." << endl;
    return false;
  }
  if (!archivoLegible(log, motivo)){
    cout << "[!] El log del juego \"" << log << "\" (GAME_LOG_FILE): " << motivo
         << ". Juegue al menos una partida primero." << endl;
    return false;
  }
  error_code ec;
  if (fs::file_size(log, ec) == 0){
    cout << "[!] El log del juego \"" << log << "\" esta vacio. Juegue al menos una partida primero." << endl;
    return false;
  }

  carpeta = obtenerVariableEnv("PATH_GRAFICOS_JUEGO");
  if (carpeta.empty()){
    cout << "[!] La variable PATH_GRAFICOS_JUEGO (carpeta de graficos) no esta definida." << endl;
    return false;
  }
  if (fs::exists(carpeta, ec) && !fs::is_directory(carpeta, ec)){
    cout << "[!] \"" << carpeta << "\" (PATH_GRAFICOS_JUEGO) existe pero no es una carpeta." << endl;
    return false;
  }
  fs::create_directories(carpeta, ec);   // se crea si no existe
  if (ec){
    cout << "[!] No se pudo crear la carpeta de graficos \"" << carpeta << "\": " << ec.message() << "." << endl;
    return false;
  }

  python = obtenerVariableEnv("PYTHON_CMD");   // opcional
  if (python.empty()) python = "python3";
  string comprobarPython = "command -v " + entrecomillar(python) + " > /dev/null 2>&1";
  if (system(comprobarPython.c_str()) != 0){
    cout << "[!] No se encontro el interprete de Python \"" << python << "\". "
         << "Instale Python 3 o defina PYTHON_CMD." << endl;
    return false;
  }
  string comprobarMatplotlib = entrecomillar(python) + " -c \"import matplotlib\" > /dev/null 2>&1";
  if (system(comprobarMatplotlib.c_str()) != 0){
    cout << "[!] A Python le falta la biblioteca matplotlib. "
         << "Instale las dependencias con: pip install -r requirements.txt" << endl;
    return false;
  }
  return true;
}

}  // namespace

void EstadisticasJuego(){
  cout << "\n===== ESTADISTICAS DEL JUEGO MULTIPLAYER =====" << endl;

  string python, script, log, carpeta;
  if (validarEntorno(python, script, log, carpeta)){
    // El programa Python recibe las rutas como argumentos y genera todos los graficos en una sola ejecucion.
    string comando = entrecomillar(python) + " " + entrecomillar(script)
                   + " --log " + entrecomillar(log) + " --out " + entrecomillar(carpeta);
    cout << "Analizando el log del juego...\n" << endl;
    int estado = system(comando.c_str());

    if (estado == -1 || !WIFEXITED(estado) || WEXITSTATUS(estado) != 0){
      cout << "\n[!] El analisis no se pudo completar (revise los mensajes anteriores)." << endl;
    }
  }

  // Espera a que el usuario vuelva al menu principal
  cout << "\n0) Volver" << endl;
  cout << "Opcion: ";
  while (verificarNumero() != 0){
    cout << "Opcion invalida, ingrese 0 para volver." << endl;
    cout << "Opcion: ";
  }
}
