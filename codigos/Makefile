# Compilación de los programas de la Tarea 2.
#   make            compila todo
#   make test       compila y corre test_validacion
#   make pcap2bin   compila el conversor herramientas/pcap2bin (sólo para convertir trazas)
# Requiere g++ con C++17.

CXX      ?= g++
CXXFLAGS ?= -O2 -march=native -std=c++17 -Wall -Wextra

PROGRAMAS = test_validacion referencia intervalos comparar_dias perfil_dias

all: $(PROGRAMAS)

test_validacion: test_validacion.cpp sketch.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

referencia: referencia.cpp sketch.hpp cache.hpp registro.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

intervalos: intervalos.cpp sketch.hpp cache.hpp registro.hpp exacta.hpp args.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

comparar_dias: comparar_dias.cpp sketch.hpp cache.hpp registro.hpp exacta.hpp args.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

perfil_dias: perfil_dias.cpp sketch.hpp cache.hpp registro.hpp exacta.hpp args.hpp
	$(CXX) $(CXXFLAGS) -o $@ $<

../herramientas/pcap2bin: ../herramientas/pcap2bin.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

pcap2bin: ../herramientas/pcap2bin

test: test_validacion
	./test_validacion

clean:
	rm -f $(PROGRAMAS) ../herramientas/pcap2bin

.PHONY: all clean test pcap2bin
