# Hallazgos (contenido descartado de Sniper Elite)

Herramienta local: `SniperElite.Research.asi` (research.c). No se distribuye.

## Cómo se prueba
- **Re Pág / Av Pág:** dan al jugador el objeto de inventario siguiente/anterior (tipos 1-39), con el método +0x10 (0x519c90) del sistema de armas (vtabla 0x70db58, personaje+0x1e8). El número queda en `scripts\SniperElite.Research.log`.
- **`[Rifles]` del ini:** cambian el modelo que se ve en cada rifle del jugador (tabla de modelos 0x726448).
- **Menú tipo trainer (Insert, ¿ o Ctrl+M):** capa dibujada encima de la ventana del juego (no le quita el foco), con categorías: armas, munición, granadas y explosivos, curación y equipo, objetos raros, todo el arsenal, munición llena, quitar el arma de las manos y soltarla al suelo. Flechas o teclado numérico: arriba/abajo moverse, Enter/5 elegir, Retroceso/0 volver, izquierda/derecha cantidad.
- **`[Volcado]`:** guarda cada nivel descomprimido (AsuraCmp) en `scripts\research\`.

## Tipos de objeto del inventario (1-39)
El nombre de cada tipo es el texto 830 + 2 * tipo de English.asr. 1 munición de pistola, 2 de rifle, 3 de PPSh-41, 4 de MP-40, 5 de MG-42, 6 de DP-28, 7 proyectil de tanque, 8 Panzerfaust (PF-60), 9 granada de palo, 10 de fragmentación, 11 de humo, 12 cuchillo, 13 botiquín, 14 venda, 15 TNT, 16 casco, 17 prismáticos, 18 piedra, 19 G43, 20 M91 (Mosin con mira), 21 SVT, 22 Luger, 23 P-38, 24 PPSh-41, 25 MP-40, 26 MG-42, 27 DP-28, 28 bomba de tiempo, 29 Panzerschreck, 30 granada trampa, 31 M91 sin mira, 32 98K (Kar98k sin mira), 33 cubo, 34 Panzerfaust usado, 35 caja de comida, 36 estaca, 37 cohete de Panzerschreck, 38 chapa, 39 desconocido. `[Objetos] Dar=` del ini los da al empezar cada misión.

## Arma en las manos
Sistema de armas + 0x5c = manos (4 ranuras; 0x513f90(ranura) devuelve el tipo del objeto de esa ranura, que está en manos+4+ranura*4 con el tipo en +0xc); 0x517ff0 devuelve el tipo de la ranura 3, si no la 2 (el arma en la mano). 0x5182f0(tipo) = cuántos hay en el inventario. Método +0x14 = 0x518790(tipo, cantidad, modo): modo 1 o 2 lo quita del inventario; modo 0 se lo pide al objeto de la mano (soltarlo).

## NPC
Cuatro tablas de entidades por clase (+0 cubetas, +4 cuántas; nodo +0 objeto, +8 siguiente): 0x75a340 cuerpos (clase 0x710a28, los que nombra el HUD al apuntar), 0x75a35c y 0x75a378 la IA de cada NPC (clase 0x714b98; la 0x75a378 también tiene al jugador, 0x7197f8), 0x75a390 la del juego en red.
- IA: +0xec actitud (amigos 1, enemigos -1), +0x1f8 (civil 0, piloto 1, enemigos 2), +0x178 tipo de soldado, +0x2f0 a quién sigue (1000 = jugador 1, 999 = nadie; cambiarlo hace que te siga), +0x324 id de su cuerpo.
- Cuerpo: +0xcc id, +0xf4 tipo de soldado. 0x5dd0d0(tipo) da el nombre (texto): 61-73 y 109-118 NKVD, 1/5/6/10/11/20/21/33-40 RUS, 3/4/23-32/41-48 GER, 74-77/120-122 GR (resistencia), 7/100-108 OSS Agent, 95-99 Sniper...
- Extract the Pilot: 27 NKVD, 5 RUS, el piloto (tipo 75, GR) y un civil (19, Mechanic).
- El bando sale del tipo de soldado: 0x72620c[tipo] (0x5dd0b0) = 0 neutral, 1 resistencia GR, 2 alemanes, 3 rusos/NKVD; 0x726014[tipo] = nombre interno. Cambiar el tipo a 75 (GR) en la IA y en el cuerpo pone el nombre "GR" en celeste al apuntar.
- Cambiar solo +0x1f8 no cambia el bando (siguen atacando y salen en naranja); seguir (+0x2f0) sí funciona.

## Soltar armas
El gestor de acciones ofrece "%s to drop %s" (texto 0x331, 0x5e5cdd) para el arma de la mano (hueco 2) si 0x5117d0(tipo) no la bloquea; esa función solo bloquea 19-21 (G43, Mosin, SVT). Además 0x511810(tipo) dice qué se puede soltar (no: cuchillo, pistolas 22-23...) y la usan 0x519220 (antes del aviso) y 0x56aec0 (soltar: jugador local +0x34 sistema de armas, +0x68 manos, objeto de la mano método +0x3c(0)); 0x5e73b0 vuelve a mirar 0x5117d0 al ejecutar la acción. Al terminar la animación, 0x519d70 hace el soltado y vuelve a mirar las dos listas (0x519d92, 0x519da3): si no, el fusil vuelve a la mano. El soltado de verdad lo deja programado el gestor de acciones (0x5e96d0: 2 s) y lo hace 0x5e96f0 -> 0x519d70(sistema de armas). El trainer cambia esas seis llamadas, pide la animación como 0x56aec0 y llama a 0x519d70 a los 1,6 s. El soltado del juego termina en el mensaje 0x8011 al personaje (0x571280 → quitar ×1 modo 1, 0x571494); 0x518cd0 quita y avisa con ese mensaje.

## Tabla de modelos (0x726448)
0 springfield (G43), 1 nagan_scope (Mosin), 2 mauser_scope (SVT), 3 nagan (Mosin sin mira, solo NPC), 4 mauser (Kar98k sin mira, solo NPC), 5 machgun, 6 Knife, 7 P38, 8 luger, 9 MG42, 10 MP40, 11 dp28, 12 Panzerfaust, 13 panzerschreck, 14 Pineapple, 15 stickgrenade, 16 smokegrenade...

## Resultados (2026-12-01)
- **Kar98k sin mira (`mauser`)**: el rifle "beta" de la intro de U-Bahn y del NPC con dos rifles. Se ve en el jugador con `SVT=mauser` en U-Bahn. Sin icono propio en el HUD (`gunhud.dds` solo trae los tres rifles con mira).
- **Panzerfaust (PF-60)**: funciona completo. Igual que el Panzerschreck, pero al disparar el arma se desecha.
- **Cuchillo (KNIFE)**: es un objeto de inventario con nombre e icono. Su modelo y sus animaciones de llevarlo (`knife_rest`, `knife_sling`, `knife_unsling`, `knife_prone_*`) están en level01a y level08a (Secure the Pilot; ahí también `knife_cut_8a_brother_kens_cut_t` de la escena del prisionero). En el jugador no se ve en la mano y no tiene animación de ataque, pero funciona: cuerpo a cuerpo, munición infinita, cadencia de ametralladora. En U-Bahn no se carga (el nivel no trae el modelo).
- **Granada de humo**: existe como objeto, pero explota como una granada normal (sin efecto de humo).
- **Tank shell**: el proyectil del cañón de los tanques es un arma más del inventario (invisible en la mano; dispara el proyectil explosivo). Los tanques usan el mismo sistema de armas (`Snipe_Weapon_Array_Tank`).
- **MG42** también se puede llevar, pero es la MG42 normal del juego, no la de los trailers: en la versión final se reemplazó el modelo.
