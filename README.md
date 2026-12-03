# Tarea 2 — Sketch de Cauchy para estimar cuánto cambia el tráfico de una red

Tópicos en Grandes Volúmenes de Datos, 2026. Implementación del sketch de Cauchy
(Indyk 2000) con un caché de tamaño fijo, una referencia exacta y los
experimentos sobre trazas MAWI.

> Estado: experimentos, tablas y figuras listos. Pendiente: informe y presentación.

## Estructura

```
codigos/        código C++ y Makefile
herramientas/   pcap2bin.cpp (conversor de la Tarea 1)
analisis/       scripts de Python para tablas y figuras
informe/        tablas/ y figuras/ generadas por reproducir.sh (no se suben)
trazas/         trazas convertidas a .bin (no se suben al repositorio)
resultados/     CSV y resúmenes generados por reproducir.sh (incluidos en el repositorio)
reproducir.sh   corre todos los experimentos
```

## Dependencias

- `g++` con soporte de C++17 (GCC 9 o superior), en Linux.
- `make`, `bash`, `xargs` y `gzip`/`zcat`.
- Python 3.9 o superior con `numpy`, `pandas` y `matplotlib` para `analisis/`
  (listados en `requirements.txt`; probado con Python 3.12, numpy 2.5.5,
  pandas 3.1.1 y matplotlib 3.11.2). Se recomienda un entorno virtual en `.venv/`;
  `reproducir.sh` lo usa automáticamente si existe:

  ```bash
  python3 -m venv .venv
  .venv/bin/pip install -r requirements.txt
  ```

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
make -C codigos          # test_validacion, referencia, intervalos, comparar_dias, perfil_dias
make -C codigos test     # corre test_validacion
```

## Programas

| Programa | Qué hace |
|---|---|
| `codigos/test_validacion` | Act. 1.2 sin trazas: valores de referencia de `Mezclar` y `Entrada`, determinismo, mediana(\|C\|) ≈ 1 sobre 10⁶ entradas y L̂ ≈ c para un sketch con una sola IP. |
| `codigos/referencia <traza> [T] [B]` | Referencia exacta (tabla hash IP → cuenta por intervalo). Valida el caché en el primer par de intervalos (L̂ con caché contra L̂ con un `Actualizar` por paquete) y reporta D, Q y el número de comparaciones. |
| `codigos/intervalos` | Act. 2.1: Algoritmo 2. Para una semilla y un T escribe, por intervalo cerrado, N_q, N_{q−1}, L_q exacto y L̂_q para k = 32, 128 y 512. También mide ϕ_B, throughput y memoria. Sus opciones están documentadas al inicio de `intervalos.cpp`. |
| `codigos/comparar_dias` | Act. 2.2: procesa dos días con T = 60 s y compara el intervalo q de uno con el q del otro, las trazas completas (suma de los sketches de cada día) y los intervalos consecutivos de cada día; con `--semilla-b` repite la comparación usando otra semilla para el segundo día. Con `--top N` lista las IPs de destino que más aportan a L y caracteriza su tráfico (protocolo, puertos, orígenes distintos, SYN sin ACK). Opciones al inicio de `comparar_dias.cpp`. |
| `analisis/servicios_dia30.py` | Lee las trazas de los días 26 y 30 y caracteriza los servicios UDP que cambian (por defecto 53, 50437 y 19053): paquetes en cada sentido, orígenes y destinos distintos, destinos con un solo paquete y tamaño medio. |
| `analisis/analizar.py` | Genera las tablas (`informe/tablas/*.tex`, para `\input` en LaTeX) y figuras (`informe/figuras/*.pdf`) a partir de `resultados/`, y escribe las cifras clave en `resultados/resumen_analisis.md`. |
| `codigos/perfil_dias` | Act. 2.2, contraste sin IPs: compara dos días con la clave (protocolo, puerto de servicio), que el anonimizado no altera, usando el mismo sketch y la referencia exacta; lista las claves que más aportan a L y las principales de cada día, y mide cómo se reparten los paquetes según cuántas veces aparece su IP de destino en el intervalo. Opciones al inicio de `perfil_dias.cpp`. |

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
mediciones de ϕ_B y throughput para B ∈ {256, 4096, 65536} y sin caché, y la
Actividad 2.2 (días 25 vs 26 y 26 vs 30, perfil por servicio y servicios UDP
del día 30), y al final genera tablas y figuras. Tiempo aproximado: ~1 h en un
PC de 16 hilos (ajustable con `HILOS=n`). `resultados/` ya viene con los
resultados de la corrida completa, así que las tablas y figuras se pueden
regenerar sin las trazas con `python3 analisis/analizar.py`.

Salidas en `resultados/`:

| Archivo | Contenido |
|---|---|
| `test_validacion.txt` | Salida de las verificaciones sin trazas. |
| `referencia_T10.txt` | Validación del caché con T = 10 s, D, Q y comparaciones. |
| `act21_T{T}_s{σ}.csv` | `T,q,N_q,N_prev,L,r,semilla,k,L_est,r_est`, una fila por intervalo y k. |
| `act21_T{T}_s{σ}.resumen` | D, Q, comparaciones, ϕ_B, tiempo, throughput y memoria de la corrida. |
| `phi_B{B}.resumen` | ϕ_B y throughput con T = 60 s y k = 512 (B = 0: sin caché). |
| `act22_{25_26,26_30}.csv` | `tipo,q,N_1,N_2,L,r,semilla_1,semilla_2,k,L_est,r_est`; `tipo` es `entre_dias`, `total`, `consecutivo_a`, `consecutivo_b` o sus variantes `_semillas_distintas`. |
| `act22_{25_26,26_30}.resumen` | D, intervalos, N, mezcla de protocolos y ϕ_B de cada día; \|N_a − N_b\|, L y r de las trazas completas. |
| `act22_{25_26,26_30}_top.csv` | Las 20 IPs de destino que más aportan a L, con su fracción de L. |
| `act22_{25_26,26_30}_detalle.csv` | Perfil de esas IPs en cada día: protocolo, puerto más frecuente, orígenes distintos, SYN sin ACK. |
| `act22_25_26_s{2..5}.csv` | Comparación 25 vs 26 con otras semillas (sin referencia exacta). |
| `perfil_{25_26,26_30}.csv` | Igual que `act22_*.csv` pero con la clave (protocolo, puerto de servicio) y 5 semillas. |
| `perfil_{25_26,26_30}_claves.csv` | Las 20 claves (protocolo, puerto) que más aportan a L entre las trazas completas. |
| `perfil_{25_26,26_30}_principales.csv` | Las 20 claves con más paquetes de cada día. |
| `perfil_{25_26,26_30}_frecuencias.csv` | Paquetes según cuántas veces aparece su IP de destino en el intervalo (1, 2-3, 4-15, 16-255, ≥256). |
| `servicios_udp.csv` | Detalle de los servicios UDP 53, 50437 y 19053 en los días 26 y 30. |
| `resumen_analisis.md` | Cifras clave de todas las actividades, en texto. |

Tablas y figuras en `informe/` (se generan con `reproducir.sh` y no se suben al
repositorio; el informe se escribe aparte y usa estos archivos):

| Archivo | Contenido |
|---|---|
| `tablas/verificacion.tex` | Valores de referencia, mediana(\|C\|), L̂ con una IP y validación del caché. |
| `tablas/error_21.tex` | Error medio, percentil 95 y desv(L̂/L) contra π/(2√k), por T y k. |
| `tablas/memoria_21.tex` | D, Q, comparaciones, IPs distintas y memoria (exacta contra sketch + caché), por T. |
| `tablas/phi_B.tex` | ϕ_B, throughput y memoria del caché por B. |
| `tablas/dias_ip.tex`, `tablas/dias_servicio.tex` | Comparación entre días por IP y por servicio. |
| `tablas/semillas.tex` | Misma semilla contra semillas distintas. |
| `tablas/servicios_26_30.tex` | Servicios que más aportan al cambio entre los días 26 y 30. |
| `tablas/frecuencias.tex` | Paquetes según las apariciones de su IP y cota de ϕ_B. |
| `tablas/servicios_udp.tex` | Detalle de los servicios UDP 53, 50437 y 19053 en los días 26 y 30. |
| `figuras/r_por_T.pdf` | r_q exacto y estimado (k = 32 y 512) a lo largo de la traza, un panel por T. |
| `figuras/error_vs_k.pdf` | desv(L̂/L) contra k para cada T, con π/(2√k). |
| `figuras/r_dias.pdf` | r por minuto: entre días (por IP y por servicio) y entre minutos consecutivos. |
| `figuras/semillas.pdf` | Efecto de usar semillas distintas en minutos consecutivos. |
| `figuras/servicios_26_30.pdf` | Paquetes por servicio en los días 26 y 30. |
| `figuras/frecuencias.pdf` | Reparto de los paquetes según las apariciones de su IP de destino. |

## Nota sobre el anonimizado de MAWI

MAWI anonimiza las direcciones IP con Crypto-PAn, y el mapeo es consistente
sólo dentro de una misma traza diaria (https://mawi.wide.ad.jp/mawi/faq.html).
Por eso, entre días distintos casi no hay IPs de destino comunes y
‖xₐ − x_b‖₁ ≈ Nₐ + N_b (r ≈ 1): la comparación por IP mide sobre todo el
cambio de nombres. `perfil_dias` repite la comparación con una clave que no se
anonimiza.

## Parámetros usados

- Semillas σ de la Actividad 2.1: 1, 2, 3, 4 y 5.
- Actividad 2.2: σ = 1 en ambos días (y 2 a 5 para 25 vs 26); semilla distinta para el segundo día: 101.
- Validación del caché (`referencia`): σ = 42, k = 512, B = 4096, T = 10 s.
- Caché por defecto: B = 4096.
