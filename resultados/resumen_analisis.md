# Cifras clave (generado por analisis/analizar.py)

## Actividad 1
- Caché (T = 10 s, B = 4096): L^ con caché 960999.582889616024, sin caché 960999.582888166653, diferencia relativa 1.508191e-12.

## Actividad 2.1
- k = 32: desv(L^/L) entre 0.256 y 0.296 según T (teórico 0.278); error medio 20.7-23.2 %.
- k = 128: desv(L^/L) entre 0.103 y 0.142 según T (teórico 0.139); error medio 8.5-11.1 %.
- k = 512: desv(L^/L) entre 0.060 y 0.073 según T (teórico 0.069); error medio 4.5-5.8 %.
- D del día 26 = 899.927 s; comparaciones = Q-2 en los cuatro T.
- B = 0: phi_B = 1.000, 133847 paq/s.
- B = 256: phi_B = 0.257, 371275 paq/s.
- B = 4096: phi_B = 0.205, 467723 paq/s.
- B = 65536: phi_B = 0.185, 519504 paq/s.

## Actividad 2.2
- Por IP, 25 vs 26: L total 205680305 (L^ 207242977, k=512), r total 0.9989; |N_a-N_b| = 1502125; r consecutivo 0.377 (día 25) y 0.388 (día 26).
- Por IP, 26 vs 30: L total 195036458 (L^ 193644669, k=512), r total 0.9983; |N_a-N_b| = 9031374; r consecutivo 0.388 (día 26) y 0.508 (día 30).
- Por servicio, 25 vs 26: r total 0.167, r por minuto 0.180, r consecutivo 0.077 / 0.079; L^/L total (k=512, 5 semillas) 0.913-1.010.
- Por servicio, 26 vs 30: r total 0.194, r por minuto 0.225, r consecutivo 0.079 / 0.104; L^/L total (k=512, 5 semillas) 0.929-1.014.
- Semillas distintas (min. consecutivos del día 30): r exacto 0.508, r^ misma semilla 0.527, r^ semillas distintas 1.062.
- Servicio TCP 80: 27059322 -> 12946170 paquetes (37.2 % de L).
- Servicio UDP 53: 342343 -> 7083751 paquetes (17.8 % de L).
- Servicio TCP 443: 34282748 -> 31785985 paquetes (6.6 % de L).
- Día 30, UDP 53 hacia el puerto: 6853712 paquetes a 6679050 destinos distintos (6670740 con un solo paquete); el origen más activo envía el 97.2 %; 72 bytes en promedio.
- Día 25: 15.4 % de los paquetes van a IPs que aparecen una vez en el minuto; cota phi_B >= 0.164, phi_B medido 0.203.
- Día 26: 15.7 % de los paquetes van a IPs que aparecen una vez en el minuto; cota phi_B >= 0.168, phi_B medido 0.210.
- Día 30: 24.5 % de los paquetes van a IPs que aparecen una vez en el minuto; cota phi_B >= 0.257, phi_B medido 0.300.
