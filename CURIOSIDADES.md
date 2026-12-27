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

## El cambiazo del Panzerschreck (The Schloss, level06e)
*Dato de juego del usuario; la explicación sale de los datos del nivel (2026-12-23).*

En The Schloss los aliados de la resistencia empiezan sin Panzerschreck, lo llevan a partir de cierto objetivo y al acabarlo ya no lo tienen. En realidad no se lo dan ni se lo quitan: el juego **apaga al soldado y enciende un doble** con el mismo aspecto que ya lo lleva puesto. Más tarde apaga también a los dobles. En Supply Raid (level02b), en cambio, lo llevan desde el principio.

## El agente fantasma del Panzerfaust (Meet the Courier, level03b)
*Encontrado el 2026-12-23 en los datos del nivel.*

El nivel tiene colocado un agente de la OSS (`agent1`) con un **Panzerfaust**, el único NPC de la campaña que lo lleva. Ningún evento, orden ni cinemática lo menciona, así que no aparece nunca. Está en x -51, z -75.

Y tiene truco: **nace con 0 de vida**. No es un aliado olvidado, es un **cadáver escondido**. En el mismo nivel hay otro `agent1` que también nace muerto, este sí visible (x -66, z 12).

**Teoría del usuario:** en esa misión hay un tanque, y quizá la idea era que el agente lo destruyera. Los datos apuntan más bien a un cadáver con el arma al lado, puesto para que el jugador la recogiera contra el tanque, pero es otra suposición.

## El Tiger que cambia de sitio (Meet the Courier, level03b)
*Encontrado el 2026-12-23 en los datos y el código; en partida se ve un solo tanque.*

A mitad del mapa sale un King Tiger, pero el nivel tiene **cuatro** preparados y elige uno:
1. **Según por dónde llegues:** hay dos zonas de aviso (x -21 a -17, z -18 a -6, y x 20 a 47, z -67 a -47). La primera que pises apaga la otra y decide la pareja de tanques.
2. **Al azar:** el juego sortea al 50 % cuál de los dos de esa pareja aparece.

| Zona | Tanque A | Tanque B |
|---|---|---|
| x -21 | x 46, z 0 | x 15, z 29 |
| x 20 a 47 | x 39, z 7 | x 71, z 27 |

Cada uno trae además un soldado distinto. El blindado de la zona de escape es un BA-20 (x 105, z 65), identificado por el usuario comparándolo con fotos reales.

## Los dos del Panzerschreck de Supply Raid (level02b)
Para el jugador son los mismos dos soldados toda la misión. En realidad son **seis**: una pareja al principio, que se va en camión y desaparece; otra que "vuelve" en el objetivo 3, y otra en el escape, a partir del objetivo 8.

## Cosas que se quedaron a medias
- **Caja de comida y chapa de identificación:** tienen hueco en el inventario, pero su modelo no está en ningún nivel de la campaña.
- **Granada de humo:** existe, pero explota como una normal.
- **Cuchillo:** funciona como arma, pero no se ve en la mano ni tiene animación de ataque.

## Asomarse: el jugador casi pudo

Todos los NPC saben asomarse a los lados para disparar. El jugador no, pero dentro del juego queda la mitad del trabajo hecho: las cámaras del jugador ya preguntan si está asomado para moverse a un lado, y hay una función que siempre les contesta que no. Parece una idea que se descartó. El trainer la enciende con Ctrl+A y Ctrl+D.

## El sistema de rehenes que no se usó
El juego tiene escritos los avisos "tomar rehén" y "liberar rehén", y el código para que un NPC desarmado te siga. Pero una comprobación lo descarta para cualquiera que no sea compañero, así que el jugador nunca ve ese aviso. Solo queda la parte amable: decir "Sígueme". Aparte, level02a trae animaciones de un oficial con una víctima (`human_special_hostage_officer_talk`, `human_special_hostage_victim_rest`...).

## Etiquetas de los soldados
| Bando | Etiquetas (cuántos hay colocados en los 28 niveles) |
|---|---|
| Alemán | ALE 229, Oficial 77, SS 55, Bormann 2 |
| Ruso | NKVD 679, RUS 139, Francotirador 5, Oficial 2, Kralovek 1 |
| Aliado | RA 54, Agente OSS 6 |
| Neutral | Científico 10, Mecánico 2 |

Los cinco francotiradores rusos están en Exfiltrate Nordsig (level05f, 1) y Holzmarkt Train Yard (level06d, 4).

## Por qué los SS se recuerdan como los más duros
Solo están en tres niveles: Exfiltrate the Square (level03e, 26 de 36 NPC), Approach to Nordsig (level05b, los 24) y Eliminate Guardpost (level05c, 5 de 17). De media no apuntan mejor que un soldado corriente. En Exfiltrate the Square, el que el usuario recuerda como de los más difíciles por sus NPC, 19 de los 26 son "rastreadores expertos", como los llama el propio juego: buscan al jugador por su cuenta y persiguen sin la espera de los demás. Varios corren además un 30 % más rápido. Los 9 soldados y el oficial de ese mismo nivel son los que casi no fallan: 5 % o menos a 30 m en la mayoría, frente al 75 % habitual.

## Por qué Nordsig HW Plant es tan difícil
No es porque sus soldados sean mejores. De los 28 niveles es el segundo donde peor disparan (fallan de media el 73,5 % a 30 m; solo Via the U-Bahn es peor, 75 %), y solo 4 de 59 son rastreadores. Lo que tiene es mucha gente muy junta (59 enemigos), casi todos con armas automáticas (34 MP-40 y al menos 15 MG-42; solo The Reichstag tiene más MG-42, 18) y 39 que empiezan inactivos y aparecen después. De cerca, fallar mucho a 30 m importa poco.

## Aliados al vacío
Un aliado inmortal que recibe el cañonazo del King Tiger no muere: atraviesa el suelo y cae para siempre. En Meet the Courier había siete a la vez, los que más a 190 km de profundidad. Uno seguía teniendo al tanque como objetivo. (Al principio creímos que volaban: en este motor la altura crece hacia abajo.)

## El hermano del piloto
El mecánico de Extract the Pilot (`mechanic2`) es, según la historia, el hermano del piloto (dato del usuario). El de Via the U-Bahn (`mechanic1`) es un mecánico cualquiera.

## El agente 7, solo en PS2
El juego prevé diez agentes de la OSS. En PC solo tienen modelo cuatro: 1, 4, 5 y 8. En la versión de PS2 hay uno más, `agent7`, en Infiltrate the Square (LEVEL03C.PS2), junto al 8. En PC queda su nombre en el .exe y la textura que comparte con el 8 (`agent6-10.bmp`). Los agentes 2, 3, 6, 9 y 10 no aparecen en ninguna de las dos versiones. Tampoco hay ninguno en los mapas multijugador de PC.

## Los científicos
`scientist1` es el Dr. Lohmann, `scientist5` es exclusivo de Anhalter Station y `scientist2` sale en Anhalter y en Tempelhof Airport (datos del usuario).

## El ruso del bando alemán (Karlshorst)
En level01a hay dos tanquistas rusos (`RTankCrew`) colocados por los desarrolladores en el bando alemán: al apuntarles sale "RUS", pero no se pelean con los alemanes y sí con el NKVD. Lo descubrió el usuario. Son los únicos dos así entre los más de mil soldados alemanes y rusos del juego.

## El fallo que nadie vio en 20 años: cuerpos congelados

El juego guarda los cuerpos de todos los personajes en cajones de 64 y los mueve uno a uno. Si se encuentra un cajón vacío, cree que ha terminado, y todos los que están en los cajones siguientes se quedan clavados en el sitio: se les ve, giran y disparan, pero no pueden andar. En la campaña nunca pasa, porque no hay tantos personajes. Salió al generar cientos de NPC con el trainer y borrarlos de golpe: el propio jugador se quedó congelado. El trainer lo corrige.

## Los rusos sin gorro por culpa de una palabra

Los cinco soldados rusos de camuflaje (`russian_soldier`) salen siempre con el pelo al aire. No es a propósito: el juego les asigna gorros y cascos, pero el punto de la cabeza donde se cuelgan se llama `helmet` en sus modelos y `hel` en todos los demás. El juego busca `hel`, no lo encuentra y no pone nada. Una errata de 2005. El trainer la corrige y, por primera vez, llevan puesto lo que les tocaba.
