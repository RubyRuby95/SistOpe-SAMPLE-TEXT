#ifndef BUSCADOR_H
#define BUSCADOR_H

#include <string>
#include <sys/types.h>
#include "json.hpp"

using namespace std;
using json = nlohmann::json;

bool crearFifos();
void limpiarFifos();
pid_t lanzarProceso(const string& rutaEjecutable);
string obtenerTimestampISO();
void registrarLogJsonl(const string& rutaLog, pid_t pid, const json& respuesta);
void cerrarSubsistema(pid_t pidCache, pid_t pidMotor, ofstream& fifoOut);

#endif