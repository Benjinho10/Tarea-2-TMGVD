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
# Python para analisis/: usa el entorno virtual .venv si existe (ver README.md).
if [[ -x .venv/bin/python3 ]]; then PY=.venv/bin/python3; else PY=python3; fi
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

# ---------------------------------------- Actividad 2.2: comparación entre días
# T = 60 s. Con la semilla 1 en ambos días se compara el intervalo q de un día
# con el q del otro y las trazas completas (suma de sketches); --semilla-b 101
# repite lo mismo con otra semilla para el segundo día. Estas dos corridas
# usan la referencia exacta y listan las 20 IPs que más aportan a L.
D25="$TRAZAS/20180125.bin"
D30="$TRAZAS/20180130.bin"
echo "== Act. 2.2: días 25 vs 26 y 26 vs 30 (semilla 1, y 101 para el segundo día)"
comparar() {   # $1 = traza a, $2 = traza b, $3 = nombre
    ./codigos/comparar_dias --a "$1" --b "$2" --T 60 --k 512 --B 4096 \
        --semilla 1 --semilla-b 101 --top 20 \
        --salida "$RES/act22_$3.csv" --resumen "$RES/act22_$3.resumen" \
        --salida-top "$RES/act22_$3_top.csv" --detalle-top "$RES/act22_$3_detalle.csv" \
        2> "$RES/act22_$3.log"
    echo "   listo: $3"
}
comparar "$D25" "$D26" 25_26 &
comparar "$D26" "$D30" 26_30 &
wait

# Semillas 2 a 5 para 25 vs 26, sin referencia exacta (las cifras exactas ya
# están en act22_25_26.csv): sirven para ver la variabilidad de L^ entre días.
echo "== Act. 2.2: días 25 vs 26 con semillas 2 a 5"
comparar_semilla() {   # $1 = semilla
    ./codigos/comparar_dias --a "$D25" --b "$D26" --T 60 --k 512 --B 4096 \
        --semilla "$1" --sin-exacta \
        --salida "$RES/act22_25_26_s$1.csv" 2> "$RES/act22_25_26_s$1.log"
    echo "   listo: semilla $1"
}
export -f comparar_semilla
export D25
printf '%s\n' 2 3 4 5 | xargs -P "$HILOS" -n 1 bash -c 'comparar_semilla "$@"' _

# Contraste sin IPs. MAWI anonimiza las IP con un mapeo distinto cada día, así
# que entre días casi no hay IPs comunes. perfil_dias compara los días con la
# clave (protocolo, puerto de servicio), que no se anonimiza: sketch y
# referencia exacta por intervalo y para las trazas completas (5 semillas),
# claves que más aportan a L, claves principales de cada día y reparto de los
# paquetes según cuántas veces aparece su IP de destino en el intervalo.
echo "== Act. 2.2: perfil por protocolo y puerto (25 vs 26 y 26 vs 30)"
perfil() {   # $1 = traza a, $2 = traza b, $3 = nombre
    ./codigos/perfil_dias --a "$1" --b "$2" --T 60 --semillas 1,2,3,4,5 --top 20 \
        --salida "$RES/perfil_$3.csv" --salida-claves "$RES/perfil_$3_claves.csv" \
        --salida-perfil "$RES/perfil_$3_principales.csv" \
        --salida-frecuencias "$RES/perfil_$3_frecuencias.csv" 2> "$RES/perfil_$3.log"
    echo "   listo: $3"
}
perfil "$D25" "$D26" 25_26 &
perfil "$D26" "$D30" 26_30 &
wait

# Detalle de los servicios UDP que aparecen el día 30 (sentido, orígenes y
# destinos distintos, tamaño). Lee las trazas directamente.
echo "== Act. 2.2: servicios UDP de los días 26 y 30"
"$PY" analisis/servicios_dia30.py --trazas "$TRAZAS" --dias 26,30 \
    --puertos 53,50437,19053 --salida "$RES/servicios_udp.csv"

# ------------------------------------------------ tablas y figuras del informe
# Lee resultados/ y escribe informe/tablas/*.tex, informe/figuras/*.pdf y
# resultados/resumen_analisis.md (cifras clave en texto).
echo "== Tablas y figuras"
"$PY" analisis/analizar.py --resultados "$RES" --informe informe

echo "== Listo. Resultados en $RES/"
