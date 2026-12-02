%
(0_prueba_profundidad.nc)
(Prueba en un pedazo de placa sobrante: 4 lineas de 10 mm a Z -0.05 -0.08 -0.11 -0.14)
(Placa 59.5 x 83 mm. Placa virgen minima 63.5 x 87 mm)
(X0 Y0 = esquina inferior izquierda de la placa virgen, cobre hacia arriba. Z0 = superficie del cobre)
G21 G90 G17 G94
G0 Z3
M3 S12000
G4 P2
G0 X3 Y3
G1 Z-0.05 F30
G1 X13 F100
G0 Z3
G0 X3 Y6
G1 Z-0.08 F30
G1 X13 F100
G0 Z3
G0 X3 Y9
G1 Z-0.11 F30
G1 X13 F100
G0 Z3
G0 X3 Y12
G1 Z-0.14 F30
G1 X13 F100
G0 Z3
G0 Z13
M5
G0 X0 Y0
M30
%
