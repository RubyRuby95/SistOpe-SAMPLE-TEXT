#ifndef MOTOR_H
#define MOTOR_H

#include <string>
#include <vector>
#include <unordered_map>
#include <utility>

using namespace std;

string normalizarPalabra(const string& palabra);
bool cargarMapaLibros(const string& ruta, unordered_map<int, string>& mapaLibros);
bool cargarIndiceInvertido(const string& ruta, unordered_map<string, vector<pair<int, int>>>& indice);

#endif