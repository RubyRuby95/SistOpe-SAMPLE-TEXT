#ifndef CACHE_H
#define CACHE_H

#include <string>

using namespace std;

int obtenerCacheSize();
string normalizarQueryKey(const string& query);

#endif