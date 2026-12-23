# Curiosidades de Sniper Elite (2005)

Cosas raras o casi imposibles de ver, encontradas en los archivos del juego y comprobadas jugando. Los detalles técnicos están en `HALLAZGOS.md`.

## Los bomberos del NKVD (Aeropuerto de Tempelhof, Level08d)
*Encontrado el 2026-12-23. Visto en partida.*

**Qué pasa:** al volar el depósito de combustible, un camión sale de un hangar y aparca junto al fuego. Bajan soldados del NKVD con cubos y le tiran agua. Luego entran en un sitio inaccesible para el jugador, como si fueran a por más, y vuelven a empezar. El bucle no termina y el fuego nunca se apaga. Siguen a lo suyo aunque haya un tiroteo.

**Cómo verlo:**
1. Poner una bomba de tiempo en el depósito, al final de la pista (x 49 a 58, z 42 a 48). Vale desde el inicio del nivel, sin cumplir antes otros objetivos.
2. Esperar a que explote e ir a la fila de los cubos (x -80 a -84, z 66).
3. Con el trainer: Teletransporte > "Tempelhof: deposito + bomba de tiempo" y después "Tempelhof: los cubos".

**Por qué casi nadie lo ve** (según los datos del nivel, sin probar cada caso):
- Subir a lo alto de la torre de control antes de la explosión lo cancela.
- Matar a los dos guardias de x 24, z 80 también. Las bajas en el hangar, la torre o la zona de x 60, z -30 pueden cancelarlo.
- Los cubos están a unos 135 m del depósito.

**Cómo apareció:** por el cubo, un objeto de inventario sin utilidad para el jugador (tipo 33). Su modelo solo está en este nivel, junto con la animación `human_special_stand_throwbucket`.

## Los aliados del inicio de Tempelhof se defienden solos
*Visto en partida el 2026-12-23.*

Si no se mata a los dos NKVD del principio, llegan hasta el punto de inicio buscando a los tres aliados. El del MP40 acaba con los dos, pero el NKVD de la MG42 de la torre puede matarlo a él. Que muera ese aliado no hace fallar la misión.

## Stealth y Panzer a la vez
*Visto en partida el 2026-12-23.*

El juego guarda cada truco de nombre por separado, así que con el trainer se pueden juntar: el disparo no hace ruido y la bala explota (la explosión sí se oye). Con los nombres originales no se puede, porque el perfil solo tiene uno.

## Cosas que se quedaron a medias
- **Caja de comida y chapa de identificación:** tienen hueco en el inventario, pero su modelo no está en ningún nivel de la campaña.
- **Granada de humo:** existe, pero explota como una normal.
- **Cuchillo:** funciona como arma, pero no se ve en la mano ni tiene animación de ataque.
