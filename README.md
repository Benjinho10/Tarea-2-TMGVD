# Tarea 2 — Sketch de Cauchy para estimar cuánto cambia el tráfico de una red

Tópicos en Grandes Volúmenes de Datos, 2026. Implementación del sketch de Cauchy
(Indyk 2000) con un caché de tamaño fijo, una referencia exacta y los
experimentos sobre trazas MAWI.

> Estado: Actividad 1 y Actividad 2.1 listas. Pendiente: Actividad 2.2
> (`codigos/comparar_dias.cpp`), scripts de `analisis/` e informe.

## Estructura

```
codigos/        código C++ y Makefile
herramientas/   pcap2bin.cpp (conversor de la Tarea 1)
analisis/       scripts de Python para tablas y figuras (pendiente)
informe/        informe (pendiente)
trazas/         trazas convertidas a .bin (no se suben al repositorio)
resultados/     CSV y resúmenes generados por reproducir.sh (no se suben)
reproducir.sh   corre todos los experimentos
```

## Dependencias

- `g++` con soporte de C++17 (GCC 9 o superior), en Linux.
- `make`, `bash`, `xargs` y `gzip`/`zcat`.
- Python 3 para los scripts de `analisis/` (pendiente; se listarán aquí sus paquetes).

## Trazas

Se usan tres trazas de 15 minutos del MAWI Working Group Traffic Archive,
punto de captura samplepoint-F, a las 14:00 h:

| Archivo | Día (2018) |
|---|---|
| `201801251400.pcap.gz` | jue 25 ene |
| `201801261400.pcap.gz` | vie 26 ene |
| `201801301400.pcap.gz` | mar 30 ene |

Todas se descargan desde https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/

Para convertirlas al formato binario de 24 bytes por paquete (los paquetes IPv6
se descartan):

```bash
make -C codigos pcap2bin
mkdir -p trazas
for d in 25 26 30; do
  zcat 201801${d}1400.pcap.gz | ./herramientas/pcap2bin > trazas/201801${d}.bin
done
```

`reproducir.sh` busca las trazas en `trazas/`. Si están en otra carpeta:
`TRAZAS=/ruta/a/trazas ./reproducir.sh`.

## Compilación

```bash
make -C codigos          # test_validacion, referencia, intervalos
make -C codigos test     # corre test_validacion
```

## Programas

| Programa | Qué hace |
|---|---|
| `codigos/test_validacion` | Act. 1.2 sin trazas: valores de referencia de `Mezclar` y `Entrada`, determinismo, mediana(\|C\|) ≈ 1 sobre 10⁶ entradas y L̂ ≈ c para un sketch con una sola IP. |
| `codigos/referencia <traza> [T] [B]` | Referencia exacta (tabla hash IP → cuenta por intervalo). Valida el caché en el primer par de intervalos (L̂ con caché contra L̂ con un `Actualizar` por paquete) y reporta D, Q y el número de comparaciones. |
| `codigos/intervalos` | Act. 2.1: Algoritmo 2. Para una semilla y un T escribe, por intervalo cerrado, N_q, N_{q−1}, L_q exacto y L̂_q para k = 32, 128 y 512. También mide ϕ_B, throughput y memoria. Sus opciones están documentadas al inicio de `intervalos.cpp`. |

Archivos de código:

| Archivo | Contenido |
|---|---|
| `sketch.hpp` | `Mezclar`, `Entrada`, `CauchySketch` y `estimar_distancia` (Algoritmo 1). |
| `cache.hpp` | Caché de tamaño fijo (`InicializarCaché`, `Registrar`, `Vaciar`). |
| `registro.hpp` | Registro binario de 24 bytes. |
| `exacta.hpp` | Tabla exacta IP → cuenta que crece sola, y ‖a − b‖₁ exacto. |
| `args.hpp` | Lectura de argumentos `--clave valor`. |

## Reproducir los resultados

```bash
./reproducir.sh
```

Corre la compilación, las verificaciones de la Actividad 1, las 20 corridas de
la Actividad 2.1 (T ∈ {10, 30, 60, 120} s × 5 semillas, en paralelo) y las
mediciones de ϕ_B y throughput para B ∈ {256, 4096, 65536} y sin caché. Tiempo
aproximado: ~30 min en un PC de 16 hilos (ajustable con `HILOS=n`).

Salidas en `resultados/`:

| Archivo | Contenido |
|---|---|
| `test_validacion.txt` | Salida de las verificaciones sin trazas. |
| `referencia_T10.txt` | Validación del caché con T = 10 s, D, Q y comparaciones. |
| `act21_T{T}_s{σ}.csv` | `T,q,N_q,N_prev,L,r,semilla,k,L_est,r_est`, una fila por intervalo y k. |
| `act21_T{T}_s{σ}.resumen` | D, Q, comparaciones, ϕ_B, tiempo, throughput y memoria de la corrida. |
| `phi_B{B}.resumen` | ϕ_B y throughput con T = 60 s y k = 512 (B = 0: sin caché). |

## Parámetros usados

- Semillas σ de la Actividad 2.1: 1, 2, 3, 4 y 5.
- Validación del caché (`referencia`): σ = 42, k = 512, B = 4096, T = 10 s.
- Caché por defecto: B = 4096.
