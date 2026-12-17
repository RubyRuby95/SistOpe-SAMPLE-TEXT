CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

TARGETS = buscador cache motor

all: $(TARGETS)

buscador: buscador.cpp buscador.h ipc_config.h json.hpp
	$(CXX) $(CXXFLAGS) buscador.cpp -o buscador

cache: cache.cpp cache.h ipc_config.h json.hpp
	$(CXX) $(CXXFLAGS) cache.cpp -o cache

motor: motor.cpp motor.h ipc_config.h json.hpp
	$(CXX) $(CXXFLAGS) motor.cpp -o motor

clean:
	rm -f $(TARGETS)