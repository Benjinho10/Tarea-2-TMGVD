#!/usr/bin/env bash
# reproducir.sh -- Corre los experimentos de la Tarea 2 sin intervención manual.
#
# Uso (desde la raíz del repositorio, con las trazas ya convertidas):
#     ./reproducir.sh
#     TRAZAS=/otra/ruta ./reproducir.sh      # si las trazas están en otro lugar
#     HILOS=8 ./reproducir.sh                # corridas en paralelo (por defecto: nproc)
#
# Espera en $TRAZAS los archivos 20180125.bin, 20180126.bin y 20180130.bin
# generados con herramientas/pcap2bin (ver README.md). Todo lo generado queda


set -euo pipefail
cd "$(dirname "$0")"

TRAZAS="${TRAZAS:-trazas}"
HILOS="${HILOS:-$(nproc)}"
RES=resultados
SEMILLAS="1 2 3 4 5"          # semillas sigma de la Actividad 2.1
D26="$TRAZAS/20180126.bin"

for f in 20180125.bin 20180126.bin 20180130.bin; do
    [[ -f "$TRAZAS/$f" ]] || { echo "falta $TRAZAS/$f (ver README.md)"; exit 1; }
done
mkdir -p "$RES"

# ---------------------------------------------------------------- compilación
echo "== Compilando"
make -C codigos

# ------------------------------------------------ Actividad 1.2: verificaciones
# Valores de referencia de Mezclar/Entrada, determinismo, mediana(|C|) ~ 1 y
# L^ ~ c para un sketch con una sola IP contra uno vacío.
echo "== Act. 1.2: verificación de pesos y sketch"
./codigos/test_validacion | tee "$RES/test_validacion.txt"

# Caché sobre la traza real (T = 10 s, B = 4096): L^ con caché contra L^ con un
# Actualizar por paquete en el primer par de intervalos. También reporta D, Q y
# el número de comparaciones de la referencia exacta.
echo "== Act. 1.2: caché con y sin caché (T = 10 s, B = 4096)"
./codigos/referencia "$D26" 10 4096 2>&1 | tee "$RES/referencia_T10.txt"

# ------------------------------- Actividad 2.1: intervalos consecutivos (día 26)
# Una corrida por (T, semilla), con k = 512: las filas 1..32 y 1..128 dan
# k = 32 y 128. Cada corrida calcula también la referencia exacta (N_q, L_q).
# Las corridas son independientes, así que se lanzan en paralelo.
echo "== Act. 2.1: intervalos consecutivos (${HILOS} corridas en paralelo)"
correr_intervalos() {   # $1 = T, $2 = semilla
    ./codigos/intervalos --traza "$D26" --T "$1" --semilla "$2" --k 512 --ks 32,128,512 \
        --B 4096 --salida "$RES/act21_T$1_s$2.csv" --resumen "$RES/act21_T$1_s$2.resumen" \
        2> "$RES/act21_T$1_s$2.log"
    echo "   listo: T = $1 s, semilla $2"
}
export -f correr_intervalos
export D26 RES
for T in 10 30 60 120; do
    for s in $SEMILLAS; do echo "$T $s"; done
done | xargs -P "$HILOS" -n 2 bash -c 'correr_intervalos "$@"' _

# phi_B y throughput con T = 60 s y k = 512, una semilla y sin referencia
# exacta, para medir sólo el costo del sketch más el caché. Se corren en serie
# para que el tiempo no se mezcle con otras corridas. Con caché se miden los
# primeros 3 intervalos (~20 M paquetes); sin caché basta con el primero.
echo "== Act. 2.1: phi_B y throughput por B"
for B in 256 4096 65536; do
    echo "-- B = $B"
    ./codigos/intervalos --traza "$D26" --T 60 --k 512 --semilla 1 --sin-exacta \
        --B "$B" --max-intervalos 3 --resumen "$RES/phi_B$B.resumen" 2> /dev/null
done
echo "-- sin caché (primer intervalo)"
./codigos/intervalos --traza "$D26" --T 60 --k 512 --semilla 1 --sin-exacta \
    --B 0 --max-intervalos 1 --resumen "$RES/phi_B0.resumen" 2> /dev/null
grep -H -E "^(phi_B|throughput_pps)" "$RES"/phi_B*.resumen

# ------------------------------------------------ pendiente (próximos pasos)
# Act. 2.2 (días 25 vs 26, semillas distintas, contraste con el día 30) y los
# scripts de analisis/ que generan tablas y figuras.

echo "== Listo. Resultados en $RES/"
