#!/usr/bin/env python3
"""servicios_dia30.py -- Caracteriza los servicios UDP que aparecen el día 30.

perfil_dias muestra que el cambio del día 30 se concentra en algunos servicios
(sobre todo UDP 53). Este script lee las trazas y, para cada día y cada puerto
UDP pedido, cuenta los paquetes en cada sentido (puerto como destino = hacia el
servicio, como origen = desde el servicio), los orígenes y destinos distintos,
cuántos destinos reciben un solo paquete, el tamaño medio y qué fracción aporta
el origen más activo. Las IP están anonimizadas por día, así que sólo se
comparan cantidades, no direcciones.

Uso:
  python3 analisis/servicios_dia30.py [--trazas trazas] [--dias 26,30]
                                      [--puertos 53,50437,19053] [--salida resultados/servicios_udp.csv]

Dependencias: numpy, pandas. Lee cada traza con np.memmap (no la carga entera).
"""

import argparse
import os

import numpy as np
import pandas as pd

REGISTRO = np.dtype([("ts", "<u8"), ("src", "<u4"), ("dst", "<u4"), ("sport", "<u2"),
                     ("dport", "<u2"), ("len", "<u2"), ("proto", "u1"), ("flags", "u1")])


def describir(r, sentido):
    """Estadísticas de un subconjunto de registros."""
    n = len(r)
    if n == 0:
        return {"sentido": sentido, "paquetes": 0}
    src, cuenta_src = np.unique(r["src"], return_counts=True)
    dst, cuenta_dst = np.unique(r["dst"], return_counts=True)
    return {
        "sentido": sentido,
        "paquetes": n,
        "origenes_distintos": len(src),
        "destinos_distintos": len(dst),
        "destinos_con_1_paquete": int((cuenta_dst == 1).sum()),
        "frac_origen_mas_activo": cuenta_src.max() / n,
        "frac_destino_mas_activo": cuenta_dst.max() / n,
        "bytes_medio": float(r["len"].mean()),
        "paquetes_por_segundo": n / max(1e-6, (r["ts"].max() - r["ts"].min()) / 1e6),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--trazas", default="trazas")
    ap.add_argument("--dias", default="26,30")
    ap.add_argument("--puertos", default="53,50437,19053")
    ap.add_argument("--salida", default="resultados/servicios_udp.csv")
    a = ap.parse_args()
    puertos = [int(p) for p in a.puertos.split(",")]

    filas = []
    for dia in a.dias.split(","):
        ruta = os.path.join(a.trazas, f"201801{dia}.bin")
        t = np.memmap(ruta, dtype=REGISTRO, mode="r")
        udp = t[t["proto"] == 17]           # copia sólo los paquetes UDP
        for p in puertos:
            hacia = udp[udp["dport"] == p]
            desde = udp[(udp["sport"] == p) & (udp["dport"] != p)]
            for sub, sentido in ((hacia, "hacia el puerto"), (desde, "desde el puerto")):
                fila = {"dia": dia, "puerto_udp": p}
                fila.update(describir(sub, sentido))
                filas.append(fila)
        del udp, t

    df = pd.DataFrame(filas)
    os.makedirs(os.path.dirname(a.salida) or ".", exist_ok=True)
    df.to_csv(a.salida, index=False, float_format="%.6g")
    with pd.option_context("display.width", 200, "display.max_columns", 20):
        print(df.to_string(index=False, float_format=lambda x: f"{x:.4g}"))
    print(f"\nguardado en {a.salida}")


if __name__ == "__main__":
    main()
