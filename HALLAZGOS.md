# Hallazgos (contenido descartado de Sniper Elite)

Herramienta local: `SniperElite.Research.asi` (research.c). No se distribuye.

## Cómo se prueba
- **Re Pág / Av Pág:** dan al jugador el objeto de inventario siguiente/anterior (tipos 1-39), con el método +0x10 (0x519c90) del sistema de armas (vtabla 0x70db58, personaje+0x1e8). El número queda en `scripts\SniperElite.Research.log`.
- **`[Rifles]` del ini:** cambian el modelo que se ve en cada rifle del jugador (tabla de modelos 0x726448).
- **`[Volcado]`:** guarda cada nivel descomprimido (AsuraCmp) en `scripts\research\`.

## Tabla de modelos (0x726448)
0 springfield (G43), 1 nagan_scope (Mosin), 2 mauser_scope (SVT), 3 nagan (Mosin sin mira, solo NPC), 4 mauser (Kar98k sin mira, solo NPC), 5 machgun, 6 Knife, 7 P38, 8 luger, 9 MG42, 10 MP40, 11 dp28, 12 Panzerfaust, 13 panzerschreck, 14 Pineapple, 15 stickgrenade, 16 smokegrenade...

## Resultados (2026-12-01)
- **Kar98k sin mira (`mauser`)**: el rifle "beta" de la intro de U-Bahn y del NPC con dos rifles. Se ve en el jugador con `SVT=mauser` en U-Bahn. Sin icono propio en el HUD (`gunhud.dds` solo trae los tres rifles con mira).
- **Panzerfaust (PF-60)**: funciona completo. Igual que el Panzerschreck, pero al disparar el arma se desecha.
- **Cuchillo (KNIFE)**: es un objeto de inventario con nombre e icono. Su modelo y sus animaciones de llevarlo (`knife_rest`, `knife_sling`, `knife_unsling`, `knife_prone_*`) están en level01a y level08a (Secure the Pilot; ahí también `knife_cut_8a_brother_kens_cut_t` de la escena del prisionero). En el jugador no se ve en la mano y no tiene animación de ataque, pero funciona: cuerpo a cuerpo, munición infinita, cadencia de ametralladora. En U-Bahn no se carga (el nivel no trae el modelo).
- **Granada de humo**: existe como objeto, pero explota como una granada normal (sin efecto de humo).
- **Tank shell**: el proyectil del cañón de los tanques es un arma más del inventario (invisible en la mano; dispara el proyectil explosivo). Los tanques usan el mismo sistema de armas (`Snipe_Weapon_Array_Tank`).
- **MG42** también se puede llevar, pero es la MG42 normal del juego, no la de los trailers: en la versión final se reemplazó el modelo.
