#!/usr/bin/env python3
"""analizar.py -- Tablas y figuras del informe a partir de resultados/.

Lee los CSV y resúmenes que deja reproducir.sh y genera:
  informe/tablas/*.tex      tablas en LaTeX (booktabs, coma decimal)
  informe/figuras/*.pdf     figuras vectoriales (y una copia .png)
  resultados/resumen_analisis.md   las cifras clave en texto, para redactar

Uso:
  python3 analisis/analizar.py [--resultados resultados] [--informe informe]

Dependencias: Python 3.9+, numpy, pandas, matplotlib.
"""

import argparse
import glob
import math
import os
import re

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import matplotlib.ticker  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402

# Paleta categórica (orden fijo) y marcadores como segunda codificación.
AZUL, NARANJO, AQUA, AMARILLO, MAGENTA = "#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4"
GRIS, TINTA = "#8a8984", "#2b2b29"
COLORES = [AZUL, NARANJO, AQUA, AMARILLO]
MARCADORES = ["o", "s", "^", "D"]

plt.rcParams.update({
    "font.size": 9, "axes.titlesize": 9, "axes.labelsize": 9, "legend.fontsize": 8,
    "xtick.labelsize": 8, "ytick.labelsize": 8, "axes.spines.top": False,
    "axes.spines.right": False, "axes.edgecolor": GRIS, "axes.labelcolor": TINTA,
    "xtick.color": TINTA, "ytick.color": TINTA, "axes.grid": True, "grid.color": "#e4e3df",
    "grid.linewidth": 0.6, "lines.linewidth": 1.6, "lines.markersize": 4,
    "legend.frameon": False, "savefig.bbox": "tight", "pdf.fonttype": 42,
    "axes.formatter.use_locale": False,
})


# ---------------------------------------------------------------- utilidades

def num(x, dec=2):
    """Número con coma decimal y punto de miles (formato del informe)."""
    if x is None or (isinstance(x, float) and math.isnan(x)):
        return "--"
    s = f"{x:,.{dec}f}"
    return s.replace(",", "X").replace(".", ",").replace("X", ".")


def signo(s):
    """Signo menos tipográfico para LaTeX."""
    return "$-$" + s[1:] if s.startswith("-") else s


def cientifico(x):
    """1.5e-12 -> $1{,}5\\cdot 10^{-12}$"""
    m, e = f"{x:.1e}".split("e")
    return f"${m.replace('.', '{,}')}\\cdot 10^{{{int(e)}}}$"


def rango_tex(g):
    """Etiquetas de grupo '2-3' / '>=256' en LaTeX."""
    return g.replace(">=", r"$\geq$").replace("-", "--")


def ent(x):
    return num(float(x), 0)


def pct(x, dec=1):
    return num(100 * x, dec) + r"\,\%"


def leer_resumen(ruta):
    """Archivo 'clave: valor' -> dict (valores numéricos cuando se puede)."""
    d = {}
    with open(ruta, encoding="utf-8") as f:
        for linea in f:
            if ":" not in linea:
                continue
            k, v = linea.split(":", 1)
            v = v.strip()
            try:
                d[k.strip()] = float(v)
            except ValueError:
                d[k.strip()] = v
    return d


def tabla_tex(ruta, columnas, filas, alineacion, nota=None):
    """Escribe un tabular con booktabs (se incluye con \\input en el informe)."""
    with open(ruta, "w", encoding="utf-8") as f:
        f.write(f"% Generado por analisis/analizar.py. No editar a mano.\n")
        f.write(f"\\begin{{tabular}}{{{alineacion}}}\n\\toprule\n")
        f.write(" & ".join(columnas) + r" \\" + "\n\\midrule\n")
        for fila in filas:
            if fila == "---":
                f.write("\\midrule\n")
            else:
                f.write(" & ".join(str(c) for c in fila) + r" \\" + "\n")
        f.write("\\bottomrule\n\\end{tabular}\n")
        if nota:
            f.write(f"% {nota}\n")


def guardar(fig, carpeta, nombre):
    fig.savefig(os.path.join(carpeta, nombre + ".pdf"))
    fig.savefig(os.path.join(carpeta, nombre + ".png"), dpi=200)
    plt.close(fig)


# ---------------------------------------------------------------- lectura

def cargar_act21(res):
    archivos = sorted(glob.glob(os.path.join(res, "act21_T*_s*.csv")))
    if not archivos:
        raise SystemExit(f"no hay act21_T*_s*.csv en {res}; corre primero reproducir.sh")
    df = pd.concat([pd.read_csv(a) for a in archivos], ignore_index=True)
    df["cociente"] = df["L_est"] / df["L"]
    df["err"] = (df["cociente"] - 1).abs()
    resumenes = {}
    for a in sorted(glob.glob(os.path.join(res, "act21_T*_s*.resumen"))):
        m = re.search(r"act21_T(\d+)_s(\d+)\.resumen$", a)
        resumenes[(int(m.group(1)), int(m.group(2)))] = leer_resumen(a)
    return df, resumenes


# ---------------------------------------------------------------- Actividad 1

def actividad1(res, tablas, notas):
    filas = []
    ref = os.path.join(res, "referencia_T10.txt")
    val = os.path.join(res, "test_validacion.txt")
    if os.path.exists(val):
        t = open(val, encoding="utf-8").read()
        m0 = re.search(r"MEZCLAR\(0\) = (0x[0-9A-F]+)", t)
        ents = re.findall(r"ENTRADA\(42, (\d), 192\.168\.0\.1\) = (-?[\d.]+)", t)
        med = re.search(r"mediana\(\|C_ji\|\) en 10\^6 entradas = ([\d.]+)", t)
        unos = re.findall(r"k =\s*(\d+) -> L_estimado =\s*([\d.]+)", t)
        if m0:
            filas.append([r"\textsc{Mezclar}(0)", r"\texttt{" + m0.group(1) + "}",
                          r"\texttt{0xE220A8397B1DCDAF}"])
        refs = {"1": -0.889927650, "2": -2.088573016, "3": -26.926917514}
        for j, v in ents:
            filas.append([rf"\textsc{{Entrada}}(42, {j}, 192.168.0.1)", signo(num(float(v), 9)),
                          signo(num(refs[j], 9))])
        if med:
            filas.append([r"mediana$(|C_{ji}|)$, $10^6$ entradas", num(float(med.group(1)), 4), "1"])
        for k, v in unos:
            filas.append([rf"$\widehat L$, una IP con $c=10\,000$, $k={k}$", ent(float(v)), "10.000"])
    if os.path.exists(ref):
        t = open(ref, encoding="utf-8").read()
        con = re.search(r"L_hat \(con cache B=\d+\) = ([\d.]+)", t)
        sin = re.search(r"L_hat \(sin cache\)\s+= ([\d.]+)", t)
        dif = re.search(r"Diferencia relativa\s+= ([\d.e+-]+)", t)
        phi = re.search(r"Fraccion llamadas phi_B\s+= ([\d.]+)", t)
        Lx = re.search(r"L_exacto \(referencia\)\s+= (\d+)", t)
        if con and sin and dif:
            filas.append("---")
            filas.append([r"$\widehat L$ con caché ($B=4096$, $T=10$\,s)", num(float(con.group(1)), 3), ""])
            filas.append([r"$\widehat L$ sin caché", num(float(sin.group(1)), 3), ""])
            filas.append(["diferencia relativa", cientifico(float(dif.group(1))), "0 (redondeo)"])
            if Lx:
                filas.append([r"$L$ exacto", ent(float(Lx.group(1))), ""])
            if phi:
                filas.append([r"$\phi_B$ (primer par de intervalos)", num(float(phi.group(1)), 4), ""])
            notas.append(f"- Caché (T = 10 s, B = 4096): L^ con caché {con.group(1)}, sin caché "
                         f"{sin.group(1)}, diferencia relativa {dif.group(1)}.")
    if filas:
        tabla_tex(os.path.join(tablas, "verificacion.tex"), ["Verificación", "Obtenido", "Esperado"],
                  filas, "lrr")


# ---------------------------------------------------------------- Actividad 2.1

def actividad21(df, resumenes, res, tablas, figuras, notas):
    # --- error por T y k
    g = df.groupby(["T", "k"]).agg(n=("err", "size"), err_medio=("err", "mean"),
                                   p95=("err", lambda x: np.percentile(x, 95)),
                                   desv=("cociente", "std"), media=("cociente", "mean")).reset_index()
    g["teo"] = math.pi / (2 * np.sqrt(g["k"]))
    filas, T_ant = [], None
    for _, r in g.iterrows():
        if T_ant is not None and r["T"] != T_ant:
            filas.append("---")
        filas.append([int(r["T"]) if r["T"] != T_ant else "", int(r["k"]), int(r["n"]),
                      pct(r["err_medio"]), pct(r["p95"]), num(r["desv"], 3), num(r["teo"], 3),
                      num(r["media"], 3)])
        T_ant = r["T"]
    tabla_tex(os.path.join(tablas, "error_21.tex"),
              ["$T$ [s]", "$k$", "$n$", "error medio", "percentil 95",
               r"desv$(\widehat L_q/L_q)$", r"$\pi/(2\sqrt{k})$", r"media$(\widehat L_q/L_q)$"],
              filas, "rrrrrrrr", "n = comparaciones x 5 semillas")
    for k in sorted(g["k"].unique()):
        sub = g[g["k"] == k]
        notas.append(f"- k = {k}: desv(L^/L) entre {sub.desv.min():.3f} y {sub.desv.max():.3f} "
                     f"según T (teórico {math.pi / (2 * math.sqrt(k)):.3f}); error medio "
                     f"{100 * sub.err_medio.min():.1f}-{100 * sub.err_medio.max():.1f} %.")

    # --- duración, Q, comparaciones y memoria por T
    filas = []
    for T in sorted(df["T"].unique()):
        rs = [v for (t, s), v in resumenes.items() if t == T]
        r0 = rs[0]
        mem_cache = r0.get("memoria_cache_bytes", 0)
        mem_ex = max(v.get("memoria_exacta_max_bytes", 0) for v in rs)
        ips = max(v.get("max_ips_distintas_intervalo", 0) for v in rs)
        sk = {k: (2 * k * 8 + mem_cache) / 1024 for k in (32, 128, 512)}
        filas.append([int(T), num(r0["D_s"], 3), int(r0["Q"]), int(r0["comparaciones"]),
                      int(r0["comparaciones_esperadas"]), ent(ips), num(mem_ex / 2**20, 0),
                      num(sk[32], 1), num(sk[128], 1), num(sk[512], 1)])
    tabla_tex(os.path.join(tablas, "memoria_21.tex"),
              ["$T$ [s]", "$D$ [s]", "$Q$", "comparaciones", "$Q-2$", "IPs distintas (máx.)",
               "exacta [MiB]", "$k=32$ [KiB]", "$k=128$ [KiB]", "$k=512$ [KiB]"],
              filas, "rrrrrrrrrr", "memoria del sketch = 2k doubles + caché")
    r60 = resumenes[next(k for k in resumenes if k[0] == 60)]
    notas.append(f"- D del día 26 = {r60['D_s']:.3f} s; comparaciones = Q-2 en los cuatro T.")

    # --- phi_B y throughput por B
    filas, base = [], None
    for B in (0, 256, 4096, 65536):
        ruta = os.path.join(res, f"phi_B{B}.resumen")
        if not os.path.exists(ruta):
            continue
        r = leer_resumen(ruta)
        if B == 0:
            base = r["throughput_pps"]
        filas.append(["sin caché" if B == 0 else ent(B), num(r["phi_B"], 3),
                      ent(r["throughput_pps"] / 1000),
                      num(r["throughput_pps"] / base, 2) if base else "--",
                      num(r["memoria_cache_bytes"] / 1024, 1), ent(r["paquetes_procesados"] / 1e6)])
        notas.append(f"- B = {B}: phi_B = {r['phi_B']:.3f}, {r['throughput_pps']:.0f} paq/s.")
    if filas:
        tabla_tex(os.path.join(tablas, "phi_B.tex"),
                  ["$B$", r"$\phi_B$", "throughput [miles paq/s]", "aceleración", "caché [KiB]",
                   "paquetes [M]"], filas, "rrrrrr",
                  "T = 60 s, k = 512, una semilla, un hilo, sin referencia exacta")

    # --- figura: r_q exacto y estimado, un panel por T
    Ts = sorted(df["T"].unique())
    fig, ejes = plt.subplots(len(Ts), 1, figsize=(6.3, 1.75 * len(Ts)), sharex=True)
    for ax, T in zip(np.atleast_1d(ejes), Ts):
        d = df[df["T"] == T]
        t_min = lambda q: q * T / 60.0  # noqa: E731  (fin del intervalo q, en minutos)
        ex = d.drop_duplicates("q").sort_values("q")
        for k, color, etiqueta in ((32, NARANJO, "$k=32$"), (512, AZUL, "$k=512$")):
            e = d[d["k"] == k].groupby("q")["r_est"].agg(["min", "max", "mean"]).reset_index()
            ax.fill_between(t_min(e["q"]), e["min"], e["max"], color=color, alpha=0.18, lw=0)
            ax.plot(t_min(e["q"]), e["mean"], color=color, lw=1.2, label=etiqueta + " (media y rango, 5 semillas)")
        ax.plot(t_min(ex["q"]), ex["r"], color=TINTA, lw=1.4, label="exacto")
        ax.set_ylabel("$r_q$")
        ax.set_title(f"$T = {int(T)}$ s", loc="left")
    ejes[-1].set_xlabel("tiempo desde el inicio de la traza [min]")
    ejes[0].legend(ncol=3, loc="upper left", bbox_to_anchor=(0, 1.45))
    guardar(fig, figuras, "r_por_T")

    # --- figura: desviación de L^/L contra k
    fig, ax = plt.subplots(figsize=(4.2, 3.0))
    ks = np.array(sorted(df["k"].unique()))
    kk = np.geomspace(ks.min() * 0.8, ks.max() * 1.25, 50)
    ax.plot(kk, math.pi / (2 * np.sqrt(kk)), color=GRIS, ls="--", lw=1.2, label=r"$\pi/(2\sqrt{k})$")
    for i, T in enumerate(Ts):
        s = g[g["T"] == T]
        ax.plot(s["k"], s["desv"], color=COLORES[i], marker=MARCADORES[i], label=f"$T={int(T)}$ s")
    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.set_xticks(ks, [str(k) for k in ks])
    ax.set_yticks([0.05, 0.1, 0.2, 0.3], ["0,05", "0,1", "0,2", "0,3"])
    ax.yaxis.set_minor_formatter(matplotlib.ticker.NullFormatter())
    ax.set_xlabel("$k$")
    ax.set_ylabel(r"desv$(\widehat L_q / L_q)$")
    ax.legend()
    guardar(fig, figuras, "error_vs_k")


# ---------------------------------------------------------------- Actividad 2.2

def media_r(d, tipo, col="r", k=512):
    s = d[(d["tipo"] == tipo) & (d["k"] == k)]
    return s[col].mean() if len(s) else float("nan")


def actividad22(res, tablas, figuras, notas):
    pares = [("25_26", "25", "26"), ("26_30", "26", "30")]
    act, perf, resu = {}, {}, {}
    for p, _, _ in pares:
        a = os.path.join(res, f"act22_{p}.csv")
        if not os.path.exists(a):
            print(f"aviso: falta {a}; se omite la Actividad 2.2")
            return
        act[p] = pd.read_csv(a)
        resu[p] = leer_resumen(os.path.join(res, f"act22_{p}.resumen"))
        pf = os.path.join(res, f"perfil_{p}.csv")
        perf[p] = pd.read_csv(pf) if os.path.exists(pf) else None

    # --- tabla resumen entre días
    filas = []
    for p, da, db in pares:
        d, r = act[p], resu[p]
        tot = d[(d["tipo"] == "total") & (d["k"] == 512)].iloc[0]
        fila = [f"{da} vs {db}", ent(r["N_a"]), ent(r["N_b"]), ent(r["|N_a-N_b|"]), ent(tot["L"]),
                ent(tot["L_est"]), num(tot["r"], 4), num(media_r(d, "entre_dias"), 4),
                num(media_r(d, "consecutivo_a"), 3), num(media_r(d, "consecutivo_b"), 3)]
        filas.append(fila)
        notas.append(f"- Por IP, {da} vs {db}: L total {tot['L']:.0f} (L^ {tot['L_est']:.0f}, k=512), "
                     f"r total {tot['r']:.4f}; |N_a-N_b| = {r['|N_a-N_b|']:.0f}; r consecutivo "
                     f"{media_r(d, 'consecutivo_a'):.3f} (día {da}) y {media_r(d, 'consecutivo_b'):.3f} (día {db}).")
    tabla_tex(os.path.join(tablas, "dias_ip.tex"),
              ["días", "$N_a$", "$N_b$", r"$|N_a-N_b|$", r"$L$ total", r"$\widehat L$ total",
               "$r$ total", r"$\bar r$ por minuto", r"$\bar r$ consec. $a$", r"$\bar r$ consec. $b$"],
              filas, "lrrrrrrrrr", "clave = IP de destino; L^ con k = 512 y semilla 1")

    # --- tabla por servicio (protocolo, puerto)
    if all(perf[p] is not None for p, _, _ in pares):
        filas = []
        for p, da, db in pares:
            d = perf[p]
            tot = d[(d["tipo"] == "total") & (d["k"] == 512)]
            Lt = tot["L"].iloc[0]
            filas.append([f"{da} vs {db}", ent(Lt), f"{ent(tot['L_est'].min())}--{ent(tot['L_est'].max())}",
                          num(tot["r"].iloc[0], 3), num(media_r(d, "entre_dias"), 3),
                          num(media_r(d, "consecutivo_a"), 3), num(media_r(d, "consecutivo_b"), 3)])
            notas.append(f"- Por servicio, {da} vs {db}: r total {tot['r'].iloc[0]:.3f}, r por minuto "
                         f"{media_r(d, 'entre_dias'):.3f}, r consecutivo {media_r(d, 'consecutivo_a'):.3f}"
                         f" / {media_r(d, 'consecutivo_b'):.3f}; L^/L total (k=512, 5 semillas) "
                         f"{(tot.L_est / Lt).min():.3f}-{(tot.L_est / Lt).max():.3f}.")
        tabla_tex(os.path.join(tablas, "dias_servicio.tex"),
                  ["días", r"$L$ total", r"$\widehat L$ total (5 semillas)", "$r$ total",
                   r"$\bar r$ por minuto", r"$\bar r$ consec. $a$", r"$\bar r$ consec. $b$"],
                  filas, "lrrrrrr", "clave = (protocolo, puerto de servicio); k = 512")

    # --- tabla misma semilla vs semillas distintas
    filas = []
    for p, da, db in pares:
        d = act[p]
        filas.append([f"min. consecutivos, día {db}", num(media_r(d, "consecutivo_b"), 3),
                      num(media_r(d, "consecutivo_b", "r_est"), 3),
                      num(media_r(d, "consecutivo_b_semillas_distintas", "r_est"), 3)])
    for p, da, db in pares:
        d = act[p]
        filas.append([f"mismo minuto, {da} vs {db}", num(media_r(d, "entre_dias"), 4),
                      num(media_r(d, "entre_dias", "r_est"), 3),
                      num(media_r(d, "entre_dias_semillas_distintas", "r_est"), 3)])
    tabla_tex(os.path.join(tablas, "semillas.tex"),
              ["comparación", r"$\bar r$ exacto", r"$\bar{\hat r}$ misma semilla",
               r"$\bar{\hat r}$ semillas distintas"], filas, "lrrr", "k = 512; semillas 1 y 101")
    d = act["26_30"]
    notas.append(f"- Semillas distintas (min. consecutivos del día 30): r exacto "
                 f"{media_r(d, 'consecutivo_b'):.3f}, r^ misma semilla {media_r(d, 'consecutivo_b', 'r_est'):.3f}, "
                 f"r^ semillas distintas {media_r(d, 'consecutivo_b_semillas_distintas', 'r_est'):.3f}.")

    # --- figura: r por minuto en cada par de días (el color de "consecutivos"
    #     sigue al día, no a su posición a/b, para que coincida entre paneles)
    color_dia = {"25": NARANJO, "26": AMARILLO, "30": MAGENTA}
    marca_dia = {"25": "s", "26": "^", "30": "v"}
    fig, ejes = plt.subplots(1, 2, figsize=(6.6, 2.6), sharey=True)
    etiquetas = {}
    for ax, (p, da, db) in zip(ejes, pares):
        d = act[p]
        series = [("entre_dias", d, AZUL, "o", "entre días, por IP"),
                  ("entre_dias", perf[p], AQUA, "D", "entre días, por servicio"),
                  ("consecutivo_a", d, color_dia[da], marca_dia[da], f"consecutivos, día {da}"),
                  ("consecutivo_b", d, color_dia[db], marca_dia[db], f"consecutivos, día {db}")]
        for tipo, fuente, color, mk, etq in series:
            if fuente is None:
                continue
            s = fuente[(fuente["tipo"] == tipo) & (fuente["k"] == 512)]
            if "semilla" in s.columns:
                s = s[s["semilla"] == s["semilla"].min()]
            ex = s.drop_duplicates("q").sort_values("q")
            linea, = ax.plot(ex["q"], ex["r"], color=color, lw=1.4)
            ax.plot(ex["q"], ex["r_est"], color=color, ls="none", marker=mk, ms=3.5, mfc="white", mew=1)
            etiquetas.setdefault(etq, linea)
        ax.set_title(f"días {da} y {db}", loc="left")
        ax.set_xlabel("minuto $q$")
        ax.set_ylim(0, 1.15)
        ax.xaxis.set_major_locator(matplotlib.ticker.MaxNLocator(integer=True))
    ejes[0].set_ylabel("$r_q$ (línea: exacto; marcas: $k=512$)")
    fig.legend(etiquetas.values(), etiquetas.keys(), loc="upper center", bbox_to_anchor=(0.5, -0.06), ncol=3)
    guardar(fig, figuras, "r_dias")

    # --- figura: efecto de usar semillas distintas
    fig, ejes = plt.subplots(1, 2, figsize=(6.6, 2.4), sharey=True)
    for ax, (p, da, db) in zip(ejes, pares):
        d = act[p]
        a = d[(d["tipo"] == "consecutivo_b") & (d["k"] == 512)].sort_values("q")
        b = d[(d["tipo"] == "consecutivo_b_semillas_distintas") & (d["k"] == 512)].sort_values("q")
        ax.plot(a["q"], a["r"], color=TINTA, lw=1.4, label="exacto")
        ax.plot(a["q"], a["r_est"], color=AZUL, marker="o", lw=1.0, label="misma semilla")
        ax.plot(b["q"], b["r_est"], color=NARANJO, marker="s", lw=1.0, label="semillas distintas")
        ax.set_title(f"minutos consecutivos, día {db}", loc="left")
        ax.set_xlabel("minuto $q$")
        ax.set_ylim(0, 1.35)
        ax.xaxis.set_major_locator(matplotlib.ticker.MaxNLocator(integer=True))
    ejes[0].set_ylabel(r"$r_q$, $\hat r_q$ ($k=512$)")
    ejes[0].legend(loc="center left", bbox_to_anchor=(0, 0.66))
    guardar(fig, figuras, "semillas")

    # --- servicios que más cambian entre 26 y 30, y perfil de cada día
    cl = os.path.join(res, "perfil_26_30_claves.csv")
    if os.path.exists(cl):
        c = pd.read_csv(cl).head(10)
        nombre = {6: "TCP", 17: "UDP", 1: "ICMP", 47: "GRE"}
        n26, n30 = resu["26_30"]["N_a"], resu["26_30"]["N_b"]
        filas = [[int(r.rango), f"{nombre.get(r.proto, r.proto)} {r.puerto if r.proto in (6, 17) else ''}".strip(),
                  ent(r.paquetes_a), pct(r.paquetes_a / n26), ent(r.paquetes_b), pct(r.paquetes_b / n30),
                  pct(r.frac_de_L)] for r in c.itertuples()]
        tabla_tex(os.path.join(tablas, "servicios_26_30.tex"),
                  ["", "servicio", "día 26", "", "día 30", "", r"parte de $L$"], filas, "rlrrrrr",
                  "servicio = (protocolo, puerto de servicio = min(sport, dport))")
        for r in c.head(3).itertuples():
            notas.append(f"- Servicio {nombre.get(r.proto, r.proto)} {r.puerto}: {r.paquetes_a:.0f} -> "
                         f"{r.paquetes_b:.0f} paquetes ({100 * r.frac_de_L:.1f} % de L).")
        fig, ax = plt.subplots(figsize=(5.0, 2.8))
        c8 = c.head(8).iloc[::-1]
        etq = [f"{nombre.get(p, p)} {q if p in (6, 17) else ''}".strip() for p, q in zip(c8.proto, c8.puerto)]
        y = np.arange(len(c8))
        ax.barh(y + 0.2, c8.paquetes_a / 1e6, height=0.38, color=AZUL, label="día 26")
        ax.barh(y - 0.2, c8.paquetes_b / 1e6, height=0.38, color=NARANJO, label="día 30")
        ax.set_yticks(y, etq)
        ax.set_xlabel("paquetes [millones]")
        ax.grid(axis="y", visible=False)
        ax.legend(loc="lower right")
        guardar(fig, figuras, "servicios_26_30")

    # --- detalle de los servicios UDP del día 30 (servicios_dia30.py)
    su = os.path.join(res, "servicios_udp.csv")
    if os.path.exists(su):
        u = pd.read_csv(su)
        u = u[u["paquetes"] > 0]
        filas = []
        for r in u.itertuples():
            filas.append([str(r.dia), int(r.puerto_udp), r.sentido.replace("el puerto", ""), ent(r.paquetes),
                          ent(r.origenes_distintos), ent(r.destinos_distintos), ent(r.destinos_con_1_paquete),
                          pct(r.frac_origen_mas_activo), num(r.bytes_medio, 0)])
        tabla_tex(os.path.join(tablas, "servicios_udp.tex"),
                  ["día", "puerto UDP", "sentido", "paquetes", "orígenes", "destinos",
                   "destinos con 1 paq.", "origen más activo", "bytes medio"], filas, "lllrrrrrr",
                  "hacia = el puerto es el de destino; desde = el puerto es el de origen")
        d53 = u[(u["dia"].astype(str) == "30") & (u["puerto_udp"] == 53) & (u["sentido"] == "hacia el puerto")]
        if len(d53):
            r = d53.iloc[0]
            notas.append(f"- Día 30, UDP 53 hacia el puerto: {r.paquetes:.0f} paquetes a {r.destinos_distintos:.0f} "
                         f"destinos distintos ({r.destinos_con_1_paquete:.0f} con un solo paquete); el origen más "
                         f"activo envía el {100 * r.frac_origen_mas_activo:.1f} %; {r.bytes_medio:.0f} bytes en promedio.")

    # --- reparto de paquetes según apariciones de la IP y cota de phi_B
    filas, datos = [], {}
    for p, da, db in pares:
        f = os.path.join(res, f"perfil_{p}_frecuencias.csv")
        if not os.path.exists(f):
            continue
        fr = pd.read_csv(f)
        for lado, dia, phi in (("a", da, resu[p]["phi_B_a"]), ("b", db, resu[p]["phi_B_b"])):
            if dia in datos:
                continue
            s = fr[fr["dia"] == lado]
            N = s["paquetes"].sum()
            cota = s["pares_ip_intervalo"].sum() / N
            datos[dia] = (s, cota, phi)
    for dia, (s, cota, phi) in datos.items():
        filas.append([dia] + [pct(v) for v in s["frac_paquetes"]] + [num(cota, 3), num(phi, 3)])
        notas.append(f"- Día {dia}: {100 * s['frac_paquetes'].iloc[0]:.1f} % de los paquetes van a IPs que "
                     f"aparecen una vez en el minuto; cota phi_B >= {cota:.3f}, phi_B medido {phi:.3f}.")
    if filas:
        grupos = list(next(iter(datos.values()))[0]["cuenta_ip"])
        tabla_tex(os.path.join(tablas, "frecuencias.tex"),
                  ["día"] + [rango_tex(g) for g in grupos] + [r"cota $\phi_B$", r"$\phi_B$ ($B=4096$)"],
                  filas, "l" + "r" * (len(grupos) + 2),
                  "columnas: % de paquetes cuya IP de destino aparece esa cantidad de veces en el minuto")
        fig, ax = plt.subplots(figsize=(5.0, 2.4))
        x = np.arange(len(grupos))
        w = 0.8 / len(datos)
        for i, (dia, (s, _, _)) in enumerate(datos.items()):
            ax.bar(x + (i - (len(datos) - 1) / 2) * w, 100 * s["frac_paquetes"], width=w * 0.92,
                   color=COLORES[i], label=f"día {dia}")
        ax.set_xticks(x, grupos)
        ax.set_xlabel("veces que aparece la IP de destino en el minuto")
        ax.set_ylabel("% de los paquetes")
        ax.grid(axis="x", visible=False)
        ax.legend()
        guardar(fig, figuras, "frecuencias")


# ---------------------------------------------------------------- principal

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--resultados", default="resultados")
    ap.add_argument("--informe", default="informe")
    a = ap.parse_args()
    tablas = os.path.join(a.informe, "tablas")
    figuras = os.path.join(a.informe, "figuras")
    os.makedirs(tablas, exist_ok=True)
    os.makedirs(figuras, exist_ok=True)

    notas = ["# Cifras clave (generado por analisis/analizar.py)", "", "## Actividad 1"]
    actividad1(a.resultados, tablas, notas)
    notas += ["", "## Actividad 2.1"]
    df, resumenes = cargar_act21(a.resultados)
    actividad21(df, resumenes, a.resultados, tablas, figuras, notas)
    notas += ["", "## Actividad 2.2"]
    actividad22(a.resultados, tablas, figuras, notas)

    ruta = os.path.join(a.resultados, "resumen_analisis.md")
    with open(ruta, "w", encoding="utf-8") as f:
        f.write("\n".join(notas) + "\n")
    print(f"tablas en {tablas}/, figuras en {figuras}/, cifras en {ruta}")


if __name__ == "__main__":
    main()
