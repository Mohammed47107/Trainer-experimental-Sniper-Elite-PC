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
- **Noclip** (tecla **Av Pág**): volar y atravesar paredes hacia donde miras; con Mayús, más rápido. Solo en campaña y coop local.
- **Trucos** que ya trae el juego: Reb00, Panzer, Stealth y Ratbomb.
- **Aliados**: hacer aparecer soldados de la resistencia, agentes de la OSS y civiles, con el arma que elijas y 5 granadas cada uno. Se puede ajustar su puntería, hacerlos inmortales y pedirles que te sigan, que se queden donde están o que vayan libres por el mapa a buscar enemigos.
- **Teletransporte** y posición guardada.
- **Nombre al apuntar** en todos los niveles.
- Quienes te siguen corren de verdad, también los que escoltas por misión. La velocidad máxima se ajusta con `[Seguir] Velocidad` en el `.ini`.

## Requisitos

- Tu propia copia de Sniper Elite de Steam (`SniperElite.exe` original).
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) de 32 bits (x86), como `dinput8.dll` junto a `SniperElite.exe`.

## Instalación

1. Instala Ultimate ASI Loader (`dinput8.dll`) en la carpeta del juego, si no lo tienes.
2. Descarga el `.zip` de [Releases](../../releases) y descomprímelo en la carpeta del juego (donde está `SniperElite.exe`).
3. Con el juego cerrado, haz doble clic en `PrepararAliados.bat`. Solo hace falta una vez.
4. Abre el juego. Se crea `scripts\SniperElite.Research.ini` con las opciones.

### Modelos para los aliados

Los aliados y algunas armas usan modelos que no están en todos los niveles. `PrepararAliados.bat` ejecuta el extractor, que los prepara **a partir de tu propia copia del juego**. Cómo funciona y qué límites tiene: [disclaimer](#disclaimer-aliados-y-extracción-de-modelos).

Sin ese paso el resto del trainer funciona igual, pero no se pueden hacer aparecer aliados.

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

**Qué hace la función.** El trainer permite al jugador hacer aparecer aliados a su gusto en la campaña: elige el personaje (resistencia, agentes de la OSS o civiles), el arma, cuántos salen y si le siguen. Son personajes que **ya existen en el juego**; el trainer no crea ni añade personajes nuevos.

**Por qué hace falta extraer modelos.** Cada nivel solo carga los personajes que usa. Para que un aliado aparezca en un nivel que no lo trae, el juego necesita su modelo, y ese modelo está en otro nivel de la misma campaña.

**Cómo funciona, paso a paso:**

1. El usuario ejecuta `extraer_modelos.exe` en su PC, sobre **su propia copia** del juego.
2. El programa lee los niveles instalados y copia los modelos pedidos, con sus texturas y animaciones, en `scripts\research\modelos`. Con `@aliado` copia también los datos de un soldado de la resistencia, que sirven de plantilla.
3. Al cargar un nivel, el trainer le pide al juego que cargue también esos modelos.
4. Los aliados se crean en la memoria del juego mientras se juega. **Los archivos originales no se modifican.**

**Qué no hace:**

- Este repositorio **no incluye** modelos, texturas, animaciones ni ningún otro archivo del juego.
- El extractor y el trainer no descargan ni envían nada por Internet.
- No sirve para jugar sin tener el juego.

Los modelos extraídos siguen siendo de sus dueños. Son solo para uso personal en el PC de quien los extrae: **no se deben compartir, subir ni vender**.

**Para Rebellion o quien tenga los derechos del juego:** si esta función, el extractor o cualquier otra parte del proyecto supone un problema, avísanos abriendo un [issue](../../issues), por favor. **La retiraremos lo antes posible.** Este proyecto nace del cariño por el juego y no busca perjudicar a nadie; preferimos resolverlo hablando y evitar cualquier problema legal.

<details>
<summary><b>English</b></summary>

**What it does.** The trainer lets the player spawn allies of their choice in the campaign: character (resistance, OSS agents or civilians), weapon, how many, and whether they follow. These characters **already exist in the game**; the trainer does not create or add new ones.

**Why models are extracted.** Each level only loads the characters it uses. For an ally to appear in a level that lacks them, the game needs their model, which is stored in another level of the same campaign.

**How it works:**

1. The user runs `extraer_modelos.exe` on their PC, on **their own copy** of the game.
2. It reads the installed levels and copies the requested models, with their textures and animations, to `scripts\research\modelos`. With `@aliado` it also copies the data of one resistance soldier, used as a template.
3. When a level loads, the trainer asks the game to load those models too.
4. Allies are created in the game's memory during play. **The original files are not modified.**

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
