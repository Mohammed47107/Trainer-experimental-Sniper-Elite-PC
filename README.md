# Trainer experimental Sniper Elite PC

> [!IMPORTANT]
> **Este trainer está diseñado especialmente para un jugador (campaña).** No está pensado para competir contra otras personas: en las partidas online que no son coop, sus funciones de juego se bloquean.
>
> **This trainer is designed specifically for single player (campaign).** It is not meant for playing against other people: its gameplay features are blocked in online matches that are not co-op.

Trainer y herramienta de investigación para **Sniper Elite (2005, PC Steam)**, hecho para divertirse con la campaña y curiosear lo que esconde el juego.

No contiene ni distribuye archivos del juego: todo es código propio. Es experimental: puede fallar o cerrar el juego, así que guarda la partida antes de probar.

**Es un trainer común, no un hack.** No lleva aimbot, ESP, wallhack ni nada parecido: no apunta por ti ni muestra enemigos a través de las paredes.

*This is an ordinary trainer, not a hack: no aimbot, no ESP, no wallhack or anything of the sort.*

## Qué hace

Menú encima del juego con **Insert**, **¿** o **Ctrl+M**. Se maneja con las flechas o el teclado numérico, Enter para elegir y Retroceso para volver.

- **Armas, munición y objetos**, incluidos algunos que el jugador no puede conseguir normalmente.
- **Godmode** (tecla **Supr**).
- **Fuego amigo** SI / NO: si está encendido, tú y los tuyos os podéis herir. En el coop en red, solo si eres el anfitrión.
- **Noclip** (tecla **Av Pág**): volar y atravesar paredes hacia donde miras; con Mayús, más rápido. Solo en campaña y coop local.
- **Asomarse** (**Ctrl+A** izquierda, **Ctrl+D** derecha): mantén pulsado, estando parado, de pie o agachado. El jugador usa las mismas animaciones con las que se asoman los NPC y da el mismo paso hacia el lado (hasta 0,7 m, o menos si hay una pared), también con la mira. Al soltar vuelve al punto de partida. Se apaga en el menú o con `Asomarse=0` en `[Trucos]`. Solo en campaña y coop local (jugador 1).
- **Apuntar al hombro** (mantener **Espacio**): con PPSh-41, MP-40, MG-42, DP-28 y los rifles sin mira, el jugador levanta el arma como los NPC en vez de disparar desde la cadera. También asomado. El botón derecho sigue siendo la mira de siempre. Se apaga en el menú o con `ApuntarAlHombro=0` en `[Trucos]`; ahí también se cambia la tecla (`TeclaHombro`, código VK).
- **Trucos** que ya trae el juego: Reb00, Panzer, Stealth y Ratbomb. En el coop en red también valen las casillas de Reb00 (modo dios, munición...), si el anfitrión las permite, y Panzer y Stealth, si eres el anfitrión.
- **Generar aliados (experimental)**: hacer aparecer soldados de la resistencia, agentes de la OSS y civiles, con el arma que elijas y 5 granadas cada uno. También repartidos por el mapa, hasta 500 de una vez, con personaje y arma al azar (MP-40 o MG-42; uno de cada diez, un rifle, la mitad de las veces el SVT). Se puede ajustar su puntería, hacerlos inmortales y pedirles que te sigan, que se queden donde están o que vayan libres por el mapa a buscar enemigos.
- **Generar enemigos (experimental)**: alemanes, rusos o los dos, hasta 500 de una vez, en los puntos de aparición de cada nivel, lejos de ti, con uniforme y accesorios como los del juego y un arma al azar de su bando (rifle, uno de cada cinco). Se ajusta la puntería y si salen a cazar.
- **Los caídos que generaste desaparecen** a los 5 segundos, para que no se acumulen. El tiempo se cambia en el menú de enemigos o con `RetirarCaidos` en `[Enemigos]` (0 = se quedan). Los del propio nivel no se tocan.
- **Teletransporte** y posición guardada.
- **Nombre al apuntar** en todos los niveles.
- Quienes te siguen corren de verdad, también los que escoltas por misión. La velocidad máxima se ajusta con `[Seguir] Velocidad` en el `.ini`.

> [!NOTE]
> **Generar personajes es experimental.** El juego tiene un tope de cuerpos y objetos a la vez: con el mapa lleno, el trainer avisa y no genera más. En el coop en red está apagado de fábrica (`Aliados=1` en `[Red]` lo enciende); solo puede generar el anfitrión y no se ha probado con otros PC.

## Requisitos

- Tu propia copia de Sniper Elite de Steam (`SniperElite.exe` original).
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) de 32 bits (x86), como `dinput8.dll` junto a `SniperElite.exe`.

## Instalación

1. Instala Ultimate ASI Loader (`dinput8.dll`) en la carpeta del juego, si no lo tienes.
2. Descarga el `.zip` de [Releases](../../releases) y descomprímelo en la carpeta del juego (donde está `SniperElite.exe`).
3. Con el juego cerrado, haz doble clic en `PrepararAliados.bat`. Solo hace falta una vez.
4. Abre el juego. Se crea `scripts\SniperElite.Research.ini` con las opciones.

### Modelos para los aliados y los enemigos

Los aliados, los enemigos y algunas armas usan modelos que no están en todos los niveles. `PrepararAliados.bat` ejecuta el extractor, que los prepara **a partir de tu propia copia del juego**. Cómo funciona y qué límites tiene: [disclaimer](#disclaimer-aliados-y-extracción-de-modelos).

Sin ese paso el resto del trainer funciona igual, pero no se pueden generar aliados ni enemigos.

**Si vienes de la v0.1 o la v0.2**, vuelve a ejecutar `PrepararAliados.bat`: los enemigos necesitan modelos nuevos.

Si vienes de una versión compilada por ti, tu `.ini` se conserva; comprueba que `[Modelos] Extra=` tenga los modelos que quieras.

> [!WARNING]
> Lo que genera el extractor (y la opción `[Volcado]`) **son archivos del juego** y pertenecen a sus dueños. Son solo para tu PC: no los compartas ni los subas a ningún sitio.

## Compilar

MinGW de 32 bits:

```
gcc -O2 -shared -s -o SniperElite.Research.asi research.c -static-libgcc -lgdi32
gcc -O2 -Wall -s -o extraer_modelos.exe extraer_modelos.c
```

## Notas

- [CURIOSIDADES.md](CURIOSIDADES.md): cosas raras o casi imposibles de ver.
- [FANTASMAS.md](FANTASMAS.md): personajes colocados en los niveles que nunca aparecen.
- [HALLAZGOS.md](HALLAZGOS.md): notas técnicas.
- [IDEAS.md](IDEAS.md): ideas para más adelante.

## Aviso

Proyecto no oficial, sin relación con Rebellion. Sniper Elite, sus nombres y su contenido pertenecen a sus dueños. Necesitas tu propia copia del juego (Steam). Este repositorio no contiene ningún archivo del juego.

## Disclaimer: aliados y extracción de modelos

**Qué hace la función.** El trainer permite al jugador hacer aparecer aliados y enemigos a su gusto en la campaña: elige el personaje (resistencia, agentes de la OSS, civiles, alemanes o rusos), cuántos salen y, en los aliados, el arma y si le siguen. Son personajes que **ya existen en el juego**; el trainer no crea ni añade personajes nuevos.

**Por qué hace falta extraer modelos.** Cada nivel solo carga los personajes que usa. Para que un personaje aparezca en un nivel que no lo trae, el juego necesita su modelo, y ese modelo está en otro nivel de la misma campaña.

**Cómo funciona, paso a paso:**

1. El usuario ejecuta `extraer_modelos.exe` en su PC, sobre **su propia copia** del juego.
2. El programa lee los niveles instalados y copia los modelos pedidos, con sus texturas y animaciones, en `scripts\research\modelos`. Con `@aliado` copia también los datos de un soldado de la resistencia, que sirven de plantilla; con `@enemigos`, los datos de un soldado de cada bando y una lista de los uniformes y puntos de aparición de cada nivel.
3. Al cargar un nivel, el trainer le pide al juego que cargue también esos modelos.
4. Los personajes se crean en la memoria del juego mientras se juega. **Los archivos originales no se modifican.**

**Qué no hace:**

- Este repositorio **no incluye** modelos, texturas, animaciones ni ningún otro archivo del juego.
- El extractor y el trainer no descargan ni envían nada por Internet.
- No sirve para jugar sin tener el juego.

Los modelos extraídos siguen siendo de sus dueños. Son solo para uso personal en el PC de quien los extrae: **no se deben compartir, subir ni vender**.

**Para Rebellion o quien tenga los derechos del juego:** si esta función, el extractor o cualquier otra parte del proyecto supone un problema, avísanos abriendo un [issue](../../issues), por favor. **La retiraremos lo antes posible.** Este proyecto nace del cariño por el juego y no busca perjudicar a nadie; preferimos resolverlo hablando y evitar cualquier problema legal.

<details>
<summary><b>English</b></summary>

**What it does.** The trainer lets the player spawn allies and enemies of their choice in the campaign: character (resistance, OSS agents, civilians, Germans or Russians), how many and, for allies, weapon and whether they follow. These characters **already exist in the game**; the trainer does not create or add new ones.

**Why models are extracted.** Each level only loads the characters it uses. For a character to appear in a level that lacks them, the game needs their model, which is stored in another level of the same campaign.

**How it works:**

1. The user runs `extraer_modelos.exe` on their PC, on **their own copy** of the game.
2. It reads the installed levels and copies the requested models, with their textures and animations, to `scripts\research\modelos`. With `@aliado` it also copies the data of one resistance soldier, used as a template; with `@enemigos`, the data of one soldier per side and a list of the uniforms and spawn points of each level.
3. When a level loads, the trainer asks the game to load those models too.
4. Characters are created in the game's memory during play. **The original files are not modified.**

**What it does not do:**

- This repository **does not include** models, textures, animations or any other game files.
- The extractor and the trainer do not download or send anything over the Internet.
- It cannot be used to play without owning the game.

Extracted models still belong to their owners. They are for personal use only, on the PC of the person who extracts them: **they must not be shared, uploaded or sold**.

**To Rebellion or whoever holds the rights to the game:** if this feature, the extractor or any other part of the project is a problem, please let us know by opening an [issue](../../issues). **We will remove it as soon as possible.** This project comes from love for the game and is not meant to harm anyone; we would rather talk it through and avoid any legal trouble.

</details>

## Hecho por amor al juego

Este proyecto es **gratuito y sin ánimo de lucro**. Está hecho por aficionados, por puro amor a Sniper Elite: no se vende ni se gana dinero con él.

**Si tienes derechos sobre el juego** y crees que algo de este repositorio cruza un límite, avísanos abriendo un [issue](../../issues), por favor. Lo revisaremos y retiraremos lo que haga falta lo antes posible, sin necesidad de llegar a una reclamación formal (DMCA).

*This is a **free, non-profit** fan project, made purely out of love for Sniper Elite. It is not sold and makes no money. **If you hold rights to the game** and believe anything here crosses a line, please let us know by opening an [issue](../../issues). We will review it and remove whatever is needed as soon as possible, with no need for a formal DMCA claim.*

## Créditos

- **Mohammed47107**: idea del proyecto, pruebas, investigación del juego y dirección.
- **Claude (Anthropic)**: asistente de IA; código e ingeniería inversa del ejecutable, hecho junto al autor.

## Licencia

MIT (ver [LICENSE](LICENSE)). Se aplica solo al código y las notas de este repositorio, no al juego.
