# Hallazgos (contenido descartado de Sniper Elite)

Herramienta local: `SniperElite.Research.asi` (research.c). No se distribuye.

## Cómo se prueba
- **Dar objetos** (menú y `[Objetos] Dar=`; Re Pág / Av Pág se quitaron): el método +0x10 (0x519c90) del sistema de armas (vtabla 0x70db58, personaje+0x1e8). El número queda en `scripts\SniperElite.Research.log`.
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
El gestor de acciones ofrece "%s to drop %s" (texto 0x331, 0x5e5cdd) para el arma de la mano (hueco 2) si 0x5117d0(tipo) no la bloquea; esa función solo bloquea 19-21 (G43, Mosin, SVT). Además 0x511810(tipo) dice qué se puede soltar (no: cuchillo, pistolas 22-23...) y la usan 0x519220 (antes del aviso) y 0x56aec0 (soltar: jugador local +0x34 sistema de armas, +0x68 manos, objeto de la mano método +0x3c(0)); 0x5e73b0 vuelve a mirar 0x5117d0 al ejecutar la acción. Al terminar la animación, 0x519d70 hace el soltado y vuelve a mirar las dos listas (0x519d92, 0x519da3): si no, el fusil vuelve a la mano. El soltado de verdad lo deja programado el gestor de acciones (0x5e96d0: 2 s) y lo hace 0x5e96f0 -> 0x519d70(sistema de armas). Llamar a 0x519d70 a mano no basta: el juego lo hace desde la actualización del jugador local (0x568a90 → 0x5e96f0 en jugador+0x154) cuando la animación llega al punto de soltar, y saca el arma de la ranura 2. Por eso el trainer cambia esas llamadas (y la de 0x56ae8d) y pide el soltado con 0x56ae60(jugador local, 1) desde esa misma actualización (hilo del juego), igual que la tecla. Si te quedas sin fusil de francotirador (19-21), el gestor de acciones (0x5e6250) recoge solo el más cercano a menos de 6 m (lo elige con 0x5117d0 en 0x5e637b); con la opción activada esa llamada tampoco lo elige. El soltado del juego termina en el mensaje 0x8011 al personaje (0x571280 → quitar ×1 modo 1, 0x571494); 0x518cd0 quita y avisa con ese mensaje.

## Tabla de modelos (0x726448)
0 springfield (G43), 1 nagan_scope (Mosin), 2 mauser_scope (SVT), 3 nagan (Mosin sin mira, solo NPC), 4 mauser (Kar98k sin mira, solo NPC), 5 machgun, 6 Knife, 7 P38, 8 luger, 9 MG42, 10 MP40, 11 dp28, 12 Panzerfaust, 13 panzerschreck, 14 Pineapple, 15 stickgrenade, 16 smokegrenade...

## Resultados (2026-12-01)
- **Kar98k sin mira (`mauser`)**: el rifle "beta" de la intro de U-Bahn y del NPC con dos rifles. Se ve en el jugador con `SVT=mauser` en U-Bahn. Sin icono propio en el HUD (`gunhud.dds` solo trae los tres rifles con mira).
- **Panzerfaust (PF-60)**: funciona completo. Igual que el Panzerschreck, pero al disparar el arma se desecha.
- **Cuchillo (KNIFE)**: es un objeto de inventario con nombre e icono. Su modelo y sus animaciones de llevarlo (`knife_rest`, `knife_sling`, `knife_unsling`, `knife_prone_*`) están en level01a y level08a (Secure the Pilot; ahí también `knife_cut_8a_brother_kens_cut_t` de la escena del prisionero). En el jugador no se ve en la mano y no tiene animación de ataque, pero funciona: cuerpo a cuerpo, munición infinita, cadencia de ametralladora. En U-Bahn no se carga (el nivel no trae el modelo).
- **Granada de humo**: existe como objeto, pero explota como una granada normal (sin efecto de humo).
- **Tank shell**: el proyectil del cañón de los tanques es un arma más del inventario (invisible en la mano; dispara el proyectil explosivo). Los tanques usan el mismo sistema de armas (`Snipe_Weapon_Array_Tank`).
- **MG42** también se puede llevar, pero es la MG42 normal del juego, no la de los trailers: en la versión final se reemplazó el modelo.

## Soltar desde el trainer (2026-12-04)
Funciona con fusiles y pistolas: el trainer pide el soltado con 0x56ae60 desde la actualización del jugador local (0x568a90, hilo del juego) y el juego hace la animación y lo deja en el suelo. El jugador +0x34 no siempre es el sistema de armas que guarda hkAddItem (son objetos distintos), así que el trainer usa el del jugador. En alguna misión pasan dos jugadores distintos por 0x568a90 (se alternan en el log); si el soltado le llega a otro personaje, ahí está la causa. Los rifles sin mira de los NPC (31, 32) no se pueden recoger.

## Godmode (2026-12-15)
- Tecla **Supr** (antes Inicio, chocaba con ReShade), opción "Godmode (invulnerable)" del menú o `[Trucos] Godmode=1` en el ini. Salud = float en personaje + *(int*)([personaje+4]+8) + 0x30; el personaje es el dueño del sistema de armas (id en su +4, 0x464d00 sobre 0x75a4e4). Se rellena hasta la mayor salud vista en cada actualización del jugador local (0x568a90). Un golpe mayor que la salud entera aún mata (no se revive).
- El menú de trucos propio del juego: ver "Trucos del juego" (sus banderas sí están en el exe).

## Jugador 1 / 2 en coop local (2026-12-23)
- Jugadores locales: `*(BYTE***)0x7adb10`, cuántos en 0x7adb14 (0 = J1, 1 = J2). Su +0x34 es de clase 0x70dbd0 (no el sistema de armas 0x70db58): +4 = GUID (1000/1001), +0x68 manos, +0xdc = el propio jugador local. El sistema de armas 0x70db58 está en el personaje (vtabla 0x7197f8, tabla 0x75a378) +0x1e8, con el mismo GUID en +4 (comprobado en memoria con dos jugadores).
- El trainer elige jugador con Re Pág o la primera opción del menú; dar, quitar, soltar, godmode (por jugador), NPC cercanos y "que me siga" (GUID del elegido) van a ese jugador. Con un solo jugador local se usa el sistema de armas que guarda hkAddItem, como antes.

## Trucos del juego (2026-12-23)
- **Nombres de jugador:** 0x611850 compara el nombre del perfil con textos UTF-16 en 0x733754 y guarda un bit en perfil+0xe28: 1 panzer, 2 stealth, 4 ratbomb, 8 cualquier nombre que empiece por reb00. Valen también unidos (reb00panzer, reb00stealth, reb00ratbomb: los dos trucos a la vez). En esa comprobación no hay más nombres. Con reb00, 0x611940 además desbloquea misiones en el perfil (+0xf64).
- **Consultas:** 0x60d8b0 panzer, 0x60d990 stealth, 0x60d920 ratbomb, 0x60da00 reb00 (página 0x58 en el menú de pausa), 0x60da70 alguno (marca perfil+0xfbf). Solo en un jugador y coop local (0x60d650 = partida en red).
- **Menú Reb00:** bits de jugador local+0x74: 0 dios, 1 silencio, 2 invisible, 3 munición, 4 proyectiles. Los alternan 0x563ec0 + 0x10 * bit, que mandan el mensaje 0x800d al personaje (0x56c4b0: +0x238). La correspondencia sale del orden de las casillas y los textos.
- El trainer engancha las cuatro consultas (sin tocar el perfil ni la marca) y alterna los bits desde 0x568a90.

## Modelos que el nivel no trae (2026-12-23)
- Los niveles `.pc` son trozos Asura (tipo, tamaño, versión) comprimidos con Huffman (AsuraCmp; algoritmo en `extraer_modelos.c`). Un modelo = RSCF textura + TEXT/TXFL/MTRL + HSKN/HMPT/HSBB + RSCF malla + sus HCAN. Cada modelo es idéntico en todos los niveles que lo traen.
- `0x43ffa0(archivo, 0)` añade un `.asr` encima del nivel cargado; el juego lo hace con CoChars.asr en 0x4aefd0 (0x4af044) y el trainer usa ese mismo punto. `0x42fb50(nombre)` = modelo cargado o NULL. Las animaciones y texturas repetidas se saltan; RSFL no hace falta.
- De la tabla de armas y objetos (0x726448) solo faltan en algunos niveles: nagan (13 de 28), mauser (8), bucket (1) y las gorras y cascos. foodcrate y dogtag no están en ningún nivel. El cuchillo está en todos.
- También se pueden extraer personajes (german_soldier1, resistance1, bormann...), pero cargarlos no los hace aparecer: hace falta crear la entidad (sin investigar).

## Teletransporte y los cubos de Tempelhof (2026-12-23)
- 0x40dae0(cuerpo, posición) mueve al personaje; cuerpo = *(personaje + *(int*)([personaje+4]+8) + 0x10), posición (pies) en +8, Y negativa = arriba. Lo usa "Transportar jugador" (0x562800 → 0x56cc20). 0x56df90 es la reaparición completa (salud 100), no usar.
- Level08d: cuatro entidades (tipo 0x8029) en x -80.4 / -81.5 / -82.6 / -83.7, z 66 usan la animación human_special_stand_throwbucket; cerca, cuatro entidades 0x8042 en fila (x -76 a -72, z 60) que parecen apariciones de NPC. Visto en partida: ver `CURIOSIDADES.md`. El "grupo" 100917 (0x8006) es el camión que trae a los soldados.
- Los nombres se referencian por hash: h = h * 31 + c, en minúsculas y con \ como / (0x403fb0).
- **Qué dispara los cubos (Level08d, datos de SMSG/ENTI):** zona 100446 (tipo 11 = bomba de tiempo; x 49-58, z 42-48; activa desde el inicio). Bomba dentro = evento 39, bomba desaparece (explota) = evento 63 → 0 → 100952 → 92: activa el grupo de los cubos. Lo cancelan: llegar a lo alto de la torre (zona 100207, x -43 a -33, y -19 a -14, z -101 a -90; evento 23 apaga la 100446) y los refuerzos (100914: 7 bajas del grupo hangar/torre 100345, 101317-101319, 100040, 100042, 100043, 100058, 100062, 100075 más otra condición, evento 2, sin localizar; 100915: 5 bajas del grupo x 58, z -30 más otra condición sin localizar; 101444: las 2 bajas de 101376 y 101377 en x 24, z 80).
- SMSG: nº de bloques, un byte por bloque con sus mensajes, y mensajes {u16 tipo, u16 extra, u32 guid}: 3 activar, 4 desactivar, 5 disparar. ENTI 0xb = relé (lista de bloques), 0xd = contador, 0x8010 = zona (evento al entrar, evento al salir, caja), 0x801a = temporizador. NPC 0x8001: guid al que avisa al morir en tamaño - 88, posición en tamaño - 76.
