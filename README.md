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
- **Trucos** que ya trae el juego: Reb00, Panzer, Stealth y Ratbomb.
- **Aliados**: hacer aparecer soldados de la resistencia, agentes de la OSS y civiles, con el arma que elijas. Se puede ajustar su puntería, hacerlos inmortales y pedirles que te sigan.
- **Teletransporte** y posición guardada.
- **Nombre al apuntar** en todos los niveles.
- Quienes te siguen corren de verdad, también los que escoltas por misión.

## Requisitos

- Tu propia copia de Sniper Elite de Steam (`SniperElite.exe` original).
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) de 32 bits (x86), como `dinput8.dll` junto a `SniperElite.exe`.

## Instalación

1. Compila el plugin (ver abajo) y copia `SniperElite.Research.asi` en la carpeta `scripts` del juego.
2. Abre el juego. Se crea `scripts\SniperElite.Research.ini`.

### Modelos para los aliados

Los aliados y algunas armas usan modelos que no están en todos los niveles. El extractor los prepara **a partir de tu propia copia del juego**. Desde la carpeta del juego:

```
extraer_modelos.exe @aliado mauser nagan bucket resistance1 resistance2 resistance3 resistance4 resistance5 agent1 agent4 agent5 agent8 1aresistance4 1aresistance5 scientist1 scientist2 scientist5 pilot mechanic1 mechanic2
```

Después, en `SniperElite.Research.ini`:

```ini
[Modelos]
Extra=mauser,nagan,bucket,resistance1,resistance2,resistance3,resistance4,resistance5,agent1,agent4,agent5,agent8,1aresistance4,1aresistance5,scientist1,scientist2,scientist5,pilot,mechanic1,mechanic2
```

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

## Hecho por amor al juego

Este proyecto es **gratuito y sin ánimo de lucro**. Está hecho por aficionados, por puro amor a Sniper Elite: no se vende ni se gana dinero con él.

**Si tienes derechos sobre el juego** y crees que algo de este repositorio cruza un límite, avísanos abriendo un [issue](../../issues), por favor. Lo revisaremos y retiraremos lo que haga falta lo antes posible, sin necesidad de llegar a una reclamación formal (DMCA).

*This is a **free, non-profit** fan project, made purely out of love for Sniper Elite. It is not sold and makes no money. **If you hold rights to the game** and believe anything here crosses a line, please let us know by opening an [issue](../../issues). We will review it and remove whatever is needed as soon as possible, with no need for a formal DMCA claim.*

## Créditos

- **Mohammed47107**: idea del proyecto, pruebas, investigación del juego y dirección.
- **Claude (Anthropic)**: asistente de IA; código e ingeniería inversa del ejecutable, hecho junto al autor.

## Licencia

MIT (ver [LICENSE](LICENSE)). Se aplica solo al código y las notas de este repositorio, no al juego.
