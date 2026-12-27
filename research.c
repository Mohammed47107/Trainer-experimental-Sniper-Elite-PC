/* SniperElite.Research.asi - trainer experimental y herramienta de investigacion de Sniper Elite (2005)
 * Proyecto de aficionados, gratuito y sin animo de lucro. No oficial. No incluye archivos del juego.
 *
 * Guarda una copia descomprimida de los archivos "AsuraCmp" que lee el juego (los niveles .pc) en
 * scripts\research\<n>.bin, para buscar dentro los modelos y cinematicas. Solo uso personal.
 *   0x46b720(i): prepara el descompresor del archivo abierto en la ranura i
 *   0x46b270(i, destino, n): lee n bytes de la ranura i (descomprimidos si el archivo lo esta)
 * Modelos de rifle: la tabla 0x726448 da el nombre del modelo de cada tipo de arma (0 springfield = G43,
 * 1 nagan_scope = Mosin, 2 mauser_scope = SVT, 3 nagan y 4 mauser = solo NPC; 6 Knife = el cuchillo
 * descartado, con modelo y animaciones en level01a y level08a). [Rifles] del ini cambia a que
 * modelo apunta cada tipo (para todos los que lo lleven). El modelo tiene que estar en el nivel: mauser
 * esta en U-Bahn (level04a); en otros niveles puede no verse o colgar el juego.
 * Objetos: el sistema de armas del jugador (vtabla 0x70db58, objeto en personaje+0x1e8) recibe su equipo
 * inicial con el metodo +0x10 = 0x519c90(tipo 1..39, cantidad, municion, opcion) desde 0x56d4b0. Se guarda
 * el del jugador (llamada que vuelve a 0x56d549/0x56d558) para darle objetos desde el menu y [Objetos] Dar=.
 * Menu tipo trainer (Insert): capa encima de la ventana del juego, con el teclado numerico. Llama al mismo
 * metodo desde su hilo.
 * Jugador (coop local): Re Pag o el menu eligen a quien van las acciones (jugador 1 / 2).
 * Godmode: tecla Supr (del jugador elegido), la opcion del menu o [Trucos] Godmode=1 en el ini: rellena la salud del jugador cada fotograma.
 * Compilar (MinGW 32 bits): gcc -O2 -shared -s -o SniperElite.Research.asi research.c -static-libgcc -lgdi32
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

static char g_dir[MAX_PATH];
static FILE *g_out[16];
static int g_n, g_dump;

static void *detour(DWORD addr, void *hook, int len, const BYTE *expect)
{
    BYTE *src = (BYTE *)addr, *tr;
    DWORD old;
    if (IsBadReadPtr(src, len) || memcmp(src, expect, len)) return NULL;
    tr = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return NULL;
    memcpy(tr, src, len);
    tr[len] = 0xE9; *(DWORD *)(tr + len + 1) = (DWORD)(src + len) - (DWORD)(tr + len + 5);
    VirtualProtect(src, len, PAGE_EXECUTE_READWRITE, &old);
    src[0] = 0xE9; *(DWORD *)(src + 1) = (DWORD)hook - (DWORD)(src + 5);
    memset(src + 5, 0x90, len - 5);
    VirtualProtect(src, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), src, len);
    return tr;
}

typedef void *(__cdecl *PFN_CMP)(int);
typedef int (__cdecl *PFN_READ)(int, void *, int);
static PFN_CMP oCmp;
static PFN_READ oRead;

static void *__cdecl hkCmp(int i)
{
    if (g_dump && i >= 0 && i < 16) {
        char p[MAX_PATH];
        if (g_out[i]) fclose(g_out[i]);
        snprintf(p, sizeof p, "%sresearch%c%03d.bin", g_dir, 92, g_n++);
        g_out[i] = fopen(p, "wb");
    }
    return oCmp(i);
}
static int __cdecl hkRead(int i, void *dst, int n)
{
    int r = oRead(i, dst, n);
    if (i >= 0 && i < 16 && g_out[i] && dst && n > 0) { fwrite(dst, 1, n, g_out[i]); fflush(g_out[i]); }
    return r;
}

typedef void (__fastcall *PFN_ADDITEM)(void *, void *, int, int, int, int);
static PFN_ADDITEM oAddItem;
static void *volatile g_wsys;
/* ---- Jugador elegido (coop local) ----
 * Jugadores locales: *(BYTE ***)0x7adb10 (cuantos en 0x7adb14; 0 = jugador 1, 1 = jugador 2). Su +0x34 (clase
 * 0x70dbd0) tiene en +4 el GUID (1000, 1001) y en +0x68 las manos. El sistema de armas que usa el trainer (clase
 * 0x70db58) esta en el personaje (vtabla 0x7197f8, tabla 0x75a378) +0x1e8, con el mismo GUID en +4. Con un solo
 * jugador local (campana, online) se usa el que guardo hkAddItem, como siempre. Re Pag o el menu alternan. */
static volatile int g_player;
static int local_count(void)
{
    int n;
    if (IsBadReadPtr((void *)0x7adb10, 8)) return 0;
    n = *(int *)0x7adb14;
    return n > 0 && n <= 8 && *(void **)0x7adb10 ? n : 0;
}
static BYTE *local_at(int i)
{
    BYTE **a, *p, *ws;
    int n = local_count();
    if (i < 0 || i >= n) return NULL;
    a = *(BYTE ***)0x7adb10;
    if (IsBadReadPtr(a, n * 4)) return NULL;
    p = a[i];
    if (!p || IsBadReadPtr(p, 0x180)) return NULL;
    ws = *(BYTE **)(p + 0x34);
    if (!ws || IsBadReadPtr(ws, 0x70) || !*(void **)(ws + 0x68)) return NULL;
    return p;
}
static int sel_player(void) { return g_player && local_count() >= 2 ? 1 : 0; }
static int ws_valid(void *w) { return w && !IsBadReadPtr(w, 0x100) && *(DWORD *)w == 0x70db58; }
static void *wsys_of(int i)
{
    if (local_count() >= 2) {
        BYTE *p = local_at(i);
        if (p) {
            DWORD guid = ((DWORD *)*(BYTE **)(p + 0x34))[1], *list = (DWORD *)0x75a378, **bk;
            int b, n;
            if (!IsBadReadPtr(list, 8)) {
                bk = (DWORD **)list[0]; n = (int)list[1];
                if (bk && n > 0 && n <= 100000 && !IsBadReadPtr(bk, n * 4))
                    for (b = 0; b < n; b++) {
                        DWORD *node;
                        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
                            BYTE *o = (BYTE *)node[0], *w;
                            if (!o || IsBadReadPtr(o, 0x1ec) || *(DWORD *)o != 0x7197f8) continue;
                            w = *(BYTE **)(o + 0x1e8);
                            if (ws_valid(w) && ((DWORD *)w)[1] == guid) return w;
                        }
                    }
            }
        }
        if (i) return NULL;
    } else if (i) return NULL;
    return ws_valid(g_wsys) ? g_wsys : NULL;
}
static void *cur_wsys(void) { return wsys_of(sel_player()); }
/* ojo: en los textos 37 es el cohete y 38 la placa, pero en el codigo la municion del Panzerschreck es el 38 (0x511720) */
/* nombre de cada tipo de objeto: texto 830 + 2 * tipo de English.asr (el que muestra el HUD) */
static const char *const g_items[40] = {"(nada)", "municion de pistola", "municion de rifle", "municion de PPSh-41",
    "municion de MP-40", "municion de MG-42", "municion de DP-28", "proyectil de tanque", "Panzerfaust (PF-60)",
    "granada de palo", "granada de fragmentacion", "granada de humo", "cuchillo", "botiquin", "venda", "TNT", "casco",
    "prismaticos", "piedra", "G43 (fusil de francotirador)", "M91 / Mosin (fusil de francotirador)",
    "SVT (fusil de francotirador)", "Luger", "P-38", "PPSh-41", "MP-40", "MG-42", "DP-28", "bomba de tiempo",
    "Panzerschreck", "granada trampa", "M91 / Mosin sin mira", "98K / Kar98k sin mira", "cubo", "Panzerfaust usado",
    "caja de comida", "estaca", "chapa de identificacion", "cohete de Panzerschreck", "desconocido"};
static void logr(const char *fmt, int a)
{
    char p[MAX_PATH]; FILE *f;
    snprintf(p, sizeof p, "%sSniperElite.Research.log", g_dir);
    f = fopen(p, "a");
    if (!f) return;
    fprintf(f, fmt, a); fputc(10, f); fclose(f);
}
/* partida en red que no es coop (0x60d650 = en red; modo 0x7e33b0, 4 = coop): ahi el trainer no hace nada, para que no
 * sirva de ventaja contra otros jugadores */
static int net_block(void)
{
    return ((char (__cdecl *)(void))0x60d650)() && *(DWORD *)0x7e33b0 != 4;
}
/* [Objetos] Dar=12,8,32 : tipos que se dan al jugador al empezar cada mision (junto con su equipo) */
static int g_give[40], g_giveN;
static void give_list(void *ws)
{
    static void *done;
    int i;
    if (ws == done) return;
    done = ws;
    for (i = 0; i < g_giveN; i++) {
        char m[96];
        oAddItem(ws, NULL, g_give[i], 1, -1, 0);
        snprintf(m, sizeof m, "dado al empezar: tipo %%d (%s)", g_items[g_give[i]]);
        logr(m, g_give[i]);
    }
}
/* metodo +0x14 (quitar: 0x518790(tipo, cantidad, modo)): se registra cada llamada del juego para copiar como suelta
 * un arma (p. ej. al tirar la ametralladora) */
typedef void (__fastcall *PFN_REMITEM)(void *, void *, int, int, int);
static PFN_REMITEM oRemItem;
static void __fastcall hkRemItem(void *self, void *unused, int type, int n, int mode)
{
    char m[200];
    int k, sl[4];
    for (k = 0; k < 4; k++) sl[k] = ((int (__thiscall *)(void *, int))0x513f90)((BYTE *)self + 0x5c, k);
    snprintf(m, sizeof m, "quitar (juego): tipo %%d x%d modo %d, desde %08lx; manos antes %d %d %d %d", n, mode,
             (DWORD)__builtin_return_address(0), sl[0], sl[1], sl[2], sl[3]);
    logr(m, type);
    oRemItem(self, unused, type, n, mode);
    for (k = 0; k < 4; k++) sl[k] = ((int (__thiscall *)(void *, int))0x513f90)((BYTE *)self + 0x5c, k);
    snprintf(m, sizeof m, "  manos despues %%d %d %d %d", sl[1], sl[2], sl[3]);
    logr(m, sl[0]);
}
static void __fastcall hkAddItem(void *self, void *unused, int type, int n, int ammo, int opt)
{
    DWORD ra = (DWORD)__builtin_return_address(0);
    int mine = ra == 0x56d549 || ra == 0x56d558 || ra == 0x56d516;
    if (mine) { g_wsys = self; logr("sistema de armas del jugador guardado (rifle tipo %d)", type); }
    oAddItem(self, unused, type, n, ammo, opt);
    if (mine && !net_block()) give_list(self);
}
static void dump_npcs(void);
static void god_toggle(void);
static void player_toggle(void);
static int god_any(void);
static void god_tick(void);
static void menu_refresh(void);
static volatile int g_godOn[2];
static void *g_oPlayerUpd;
static volatile DWORD g_localTick;
static volatile int g_ncOn[2];
static void nc_toggle(void);
static DWORD WINAPI key_thread(LPVOID p)
{
    (void)p;
    for (;;) {
        Sleep(30);
        {
            static int wasEnd;
            int e = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
            if (e && !wasEnd) { dump_npcs(); MessageBeep(MB_OK); }
            wasEnd = e;
        }
        {   /* Supr: godmode si / no (solo con el juego en primer plano) */
            static int wasDel;
            int e = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
            HWND fg = GetForegroundWindow();
            DWORD pid = 0;
            if (fg) GetWindowThreadProcessId(fg, &pid);
            if (e && !wasDel && pid == GetCurrentProcessId()) {
                god_toggle(); MessageBeep(g_godOn[sel_player()] ? MB_OK : MB_ICONHAND); menu_refresh();
            }
            wasDel = e;
        }
        {   /* Av Pag: atravesar paredes si / no (solo con el juego en primer plano) */
            static int wasNx;
            int e = (GetAsyncKeyState(VK_NEXT) & 0x8000) != 0;
            HWND fg = GetForegroundWindow();
            DWORD pid = 0;
            if (fg) GetWindowThreadProcessId(fg, &pid);
            if (e && !wasNx && pid == GetCurrentProcessId()) {
                nc_toggle(); MessageBeep(g_ncOn[sel_player()] ? MB_OK : MB_ICONHAND); menu_refresh();
            }
            wasNx = e;
        }
        {   /* Re Pag: jugador 1 / 2 del trainer (coop local; solo con el juego en primer plano) */
            static int wasPg;
            int e = (GetAsyncKeyState(VK_PRIOR) & 0x8000) != 0;
            HWND fg = GetForegroundWindow();
            DWORD pid = 0;
            if (fg) GetWindowThreadProcessId(fg, &pid);
            if (e && !wasPg && pid == GetCurrentProcessId()) { player_toggle(); MessageBeep(MB_OK); menu_refresh(); }
            wasPg = e;
        }
        if (god_any() && !(g_oPlayerUpd && GetTickCount() - g_localTick < 500)) god_tick();
    }
    return 0;
}

static void ally_action(int what);
static void dump_npcs(void);
/* ---- Menu tipo trainer (Insert) ----
 * Capa transparente encima de la ventana del juego (no le quita el foco). Flechas o teclado numerico:
 * arriba/abajo (8/2) moverse, Enter (5) elegir, Retroceso (0) volver, izquierda/derecha (4/6) cantidad.
 * Solo responde con el juego en primer plano. */
typedef struct { const char *label; int type, qty, sub; } MENTRY;   /* sub: >0 submenu, <0 accion especial */
static MENTRY g_m0[] = {
    {"Jugador (coop local) - Re Pag", 0, 0, -23},
    {"Armas", 0, 0, 1}, {"Municion", 0, 0, 2}, {"Granadas y explosivos", 0, 0, 3},
    {"Curacion y equipo", 0, 0, 4}, {"Objetos raros", 0, 0, 5},
    {"Todo el arsenal", 0, 0, -1}, {"Municion llena", 0, 0, -2},
    {"Soltar el arma de las manos", 0, 0, -4}, {"Quitar el arma de las manos (la borra)", 0, 0, -3},
    {"Permitir soltar fusiles y pistolas", 0, 1, -21},
    {"Aliados (experimental)", 0, 0, 6},
    {"Godmode (invulnerable) - Supr", 0, 0, -22},
    {"Fuego amigo", 0, 0, -28},
    {"Atravesar paredes (noclip) - Av Pag", 0, 0, -25},
    {"Asomarse - Ctrl+A / Ctrl+D", 0, 0, -26},
    {"Apuntar al hombro (Espacio)", 0, 0, -27},
    {"Trucos", 0, 0, 7},
    {"Teletransporte", 0, 0, 9},
    {"Generar aliados (experimental)", 0, 0, 10},
    {"Generar enemigos (experimental)", 0, 0, 11},
    {"Nombre al apuntar en todos los niveles", 0, 0, -24}};
static MENTRY g_m1[] = {
    {"G43 (francotirador)", 19, 1, 0}, {"M91 / Mosin (francotirador)", 20, 1, 0}, {"SVT (francotirador)", 21, 1, 0},
    {"M91 / Mosin sin mira", 31, 1, 0}, {"98K / Kar98k sin mira", 32, 1, 0}, {"Luger", 22, 1, 0}, {"P-38", 23, 1, 0},
    {"PPSh-41", 24, 1, 0}, {"MP-40", 25, 1, 0}, {"MG-42", 26, 1, 0}, {"DP-28", 27, 1, 0},
    {"Panzerschreck", 29, 1, 0}, {"Panzerfaust (PF-60)", 8, 1, 0}, {"Cuchillo", 12, 1, 0}, {"Proyectil de tanque", 7, 1, 0}};
static MENTRY g_m2[] = {
    {"Municion de pistola", 1, 50, 0}, {"Municion de rifle", 2, 50, 0}, {"Municion de PPSh-41", 3, 100, 0},
    {"Municion de MP-40", 4, 100, 0}, {"Municion de MG-42", 5, 100, 0}, {"Municion de DP-28", 6, 100, 0},
    {"Cohetes de Panzerschreck", 38, 5, 0}};
static MENTRY g_m3[] = {
    {"Granada de fragmentacion", 10, 5, 0}, {"Granada de palo", 9, 5, 0}, {"Granada de humo", 11, 5, 0},
    {"Granada trampa", 30, 3, 0}, {"Bomba de tiempo", 28, 2, 0}, {"TNT", 15, 2, 0}, {"Piedra", 18, 10, 0}};
static MENTRY g_m4[] = {
    {"Botiquin", 13, 1, 0}, {"Venda", 14, 1, 0}, {"Casco", 16, 1, 0}, {"Prismaticos", 17, 1, 0}};
static MENTRY g_m5[] = {
    {"Cubo", 33, 1, 0}, {"Panzerfaust usado", 34, 1, 0}, {"Caja de comida", 35, 1, 0}, {"Estaca", 36, 1, 0},
    {"Chapa de identificacion", 37, 1, 0}, {"Desconocido", 39, 1, 0}};
static MENTRY g_m6[] = {
    {"Tipo de aliado (74-77)", 0, 75, -20},
    {"Hacer aliado al NPC mas cercano", 0, 0, -10}, {"Que el NPC mas cercano me siga", 0, 0, -11},
    {"Que el NPC que me sigue vaya libre", 0, 0, -12}, {"Hacer aliados a todos en 15 m", 0, 0, -13},
    {"Guardar los NPC en el registro", 0, 0, -14}, {"Solo vestir al mas cercano como GR (nombre celeste)", 0, 0, -15}};
static MENTRY g_m7[] = {   /* nombres de jugador con truco: -30 - n (n = bit del juego) */
    {"Reb00: menu de trucos en la pausa", 0, 0, -33}, {"Panzer: balas explosivas de rifle", 0, 0, -30},
    {"Stealth: balas silenciosas de rifle", 0, 0, -31}, {"Ratbomb: las ratas explotan", 0, 0, -32},
    {"Trucos del menu Reb00 (directos)", 0, 0, 8}};
static MENTRY g_m8[] = {   /* casillas del menu Reb00: -40 - bit de jugador local+0x74 */
    {"Modo Dios (el del juego)", 0, 0, -40}, {"Municion infinita", 0, 0, -43}, {"Proyectiles infinitos", 0, 0, -44},
    {"Modo Silencio", 0, 0, -41}, {"Modo Invisible", 0, 0, -42}};
static MENTRY g_m9[] = {   /* -50 - accion */
    {"Tempelhof: deposito + bomba de tiempo", 0, 0, -55}, {"Tempelhof: los cubos (Level08d)", 0, 0, -50}, {"Guardar esta posicion", 0, 0, -51},
    {"Ir a la posicion guardada", 0, 0, -52}, {"Volver a donde estaba", 0, 0, -53}, {"Ver coordenadas", 0, 0, -54}};
static MENTRY g_m10[] = {   /* -60 - accion */
    {"Aparecer a mi lado", 0, 0, -60}, {"Aparecer por el mapa (al azar)", 0, 0, -78},
    {"Cuantos por el mapa", 0, 0, -79},
    {"Aparecer los 5 RA distintos", 0, 0, -73},
    {"Aparecer los 4 agentes OSS", 0, 0, -74},
    {"Aparecer TODOS los aliados", 0, 0, -75},
    {"Aliado", 0, 0, -61}, {"Arma", 0, 0, -62}, {"Que me siga al aparecer", 0, 1, -63},
    {"Que me sigan todos los creados", 0, 0, -64}, {"Que se queden donde estan", 0, 0, -65},
    {"Que vayan libres por el mapa", 0, 0, -76}, {"Los libres salen a cazar", 0, 1, -77},
    {"Aliados inmortales", 0, 1, -66}, {"Borrar al que apunto (solo creados)", 0, 0, -67},
    {"Borrar el ultimo creado", 0, 0, -68}, {"Borrar todos los que cree", 0, 0, -69},
    {"Tope de aliados a la vez", 0, 0, -70}, {"Cuantos de golpe (a mi lado)", 0, 0, -71},
    {"Punteria", 0, 0, -72}};
static MENTRY g_m11[] = {   /* -80 - accion */
    {"Aparecer enemigos", 0, 0, -80}, {"Bando", 0, 0, -81}, {"Cuantos de golpe", 0, 0, -82},
    {"Punteria", 0, 0, -83}, {"Los enemigos salen a cazar", 0, 1, -84},
    {"Los caidos desaparecen", 0, 0, -86}, {"Borrar todos los que cree", 0, 0, -85}};
#define M(m) m, (int)(sizeof m / sizeof m[0])   /* las opciones se cuentan solas */
static struct { const char *title; MENTRY *e; int n; } g_menus[] = {
    {"PRINCIPAL", M(g_m0)}, {"ARMAS", M(g_m1)}, {"MUNICION", M(g_m2)}, {"GRANADAS Y EXPLOSIVOS", M(g_m3)},
    {"CURACION Y EQUIPO", M(g_m4)}, {"OBJETOS RAROS", M(g_m5)}, {"ALIADOS (EXPERIMENTAL)", M(g_m6)},
    {"TRUCOS", M(g_m7)}, {"TRUCOS DEL MENU REB00", M(g_m8)}, {"TELETRANSPORTE", M(g_m9)}, {"GENERAR ALIADOS (EXPERIMENTAL)", M(g_m10)},
    {"GENERAR ENEMIGOS (EXPERIMENTAL)", M(g_m11)}};
#undef M
static int g_cur, g_sel[12], g_back[8], g_depth;
static char g_msg[96] = "Flechas mover - Enter elegir - Retroceso volver";
static HWND g_ov, g_game;
#define MW 380
#define ROWH 28
#define HEADH 58

static int give_ok(void)
{
    return cur_wsys() != NULL;
}
static void give(int t, int n, const char *why)
{
    char m[128];
    void *ws = cur_wsys();
    if (!ws) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    oAddItem(ws, NULL, t, n, -1, 0);
    snprintf(m, sizeof m, "%s: tipo %%d (%s) x%d", why, g_items[t], n);
    logr(m, t);
    if (local_count() >= 2) snprintf(g_msg, sizeof g_msg, "J%d: dado %s x%d", sel_player() + 1, g_items[t], n);
    else snprintf(g_msg, sizeof g_msg, "Dado: %s x%d", g_items[t], n);
}
/* arma en las manos: sistema de armas + 0x5c = manos (4 ranuras; 0x513f90(ranura) devuelve el TIPO del objeto de
 * esa ranura, el objeto esta en manos+4+ranura*4 y su tipo en +0xc). 0x517ff0 devuelve el tipo de la ranura 3, si
 * no la 2 (la del arma en la mano). 0x5182f0(tipo) = cuantos hay. Metodo +0x14 = 0x518790(tipo, cantidad, modo): modo 1 lo quita
 * del inventario, modo 0 lo suelta al suelo (lo deja el objeto de la mano). */
static void drop_held(int mode)
{
    int t, n, k, sl[4];
    char m0[128];
    void *g_wsys = cur_wsys();   /* el del jugador elegido */
    if (!g_wsys) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    for (k = 0; k < 4; k++) sl[k] = ((int (__thiscall *)(void *, int))0x513f90)((BYTE *)g_wsys + 0x5c, k);
    snprintf(m0, sizeof m0, "manos: ranuras %%d %d %d %d", sl[1], sl[2], sl[3]);
    logr(m0, sl[0]);
    t = ((int (__thiscall *)(void *))0x517ff0)(g_wsys);   /* huecos 3/2 = el arma en la mano (al soltar la MG-42 el
                                                            * juego quito el tipo de esos huecos; el 0 es el fusil) */
    if (t < 1 || t > 39) { snprintf(g_msg, sizeof g_msg, "No tienes nada en las manos"); return; }
    n = ((int (__thiscall *)(void *, int))0x5182f0)(g_wsys, t);
    if (n < 1) n = 1;
    /* como el juego al soltar un arma (0x571494): quitar x1 en modo 1; para objetos con varias unidades, todas */
    ((void (__thiscall *)(void *, int, int, int))(*(DWORD **)g_wsys)[5])(g_wsys, t, mode ? n : 1, mode);
    {
        char m[128];
        snprintf(m, sizeof m, "%s: tipo %%d (%s) x%d", mode ? "quitado" : "soltado", g_items[t], mode ? n : 1);
        logr(m, t);
    }
    snprintf(g_msg, sizeof g_msg, "%s: %s", mode ? "Quitado" : "Soltado", g_items[t]);
}
/* soltar fusiles: el gestor de acciones solo ofrece "%s to drop %s" (texto 0x331, 0x5e5cdd) para el arma de la mano
 * si 0x5117d0(tipo) dice que no es intocable; esa funcion bloquea los tipos 19-21 (G43, Mosin, SVT). Se cambia su
 * llamada en 0x5e5c7b: con la opcion activada no se bloquea ninguno y el juego los suelta con su animacion. */
static volatile int g_dropRifles = 1;
static char __cdecl drop_block(int type)
{
    if (g_dropRifles && !net_block()) return 0;
    return ((char (__cdecl *)(int))0x5117d0)(type);
}
/* 0x511810(tipo) = se puede soltar (no: 12 cuchillo, 13-14, 16-18, 22-23 pistolas, 34-35); la usan 0x519220 (antes
 * del aviso) y 0x56aec0 (soltar). Con la opcion, tambien las pistolas. */
static char __cdecl drop_allow(int type)
{
    if (g_dropRifles && !net_block() && type >= 19 && type <= 23) return 1;
    return ((char (__cdecl *)(int))0x511810)(type);
}
/* soltar como el juego: 0x56aec0 (thiscall, jugador local: +0x34 = sistema de armas, +0x68 de este = manos ->
 * objeto de la mano -> metodo +0x3c(0) = soltar con animacion). El jugador local esta en 0x7adb10 (cuantos en 0x7adb14). */
/* el juego suelta en dos tiempos: el gestor de acciones llama a 0x56ae60(jugador local, 1): pide la animacion
 * (objeto de la mano, metodo +0x3c(0)) y deja programado el soltado (0x5e96d0 en jugador+0x154). Cuando la animacion
 * llega al punto de soltar, la actualizacion del jugador local (0x568a90) llama a 0x5e96f0 -> 0x519d70(sistema de
 * armas): saca el arma de la ranura 2 y la deja en el suelo. El trainer pide lo mismo desde esa actualizacion
 * (hilo del juego), con el jugador local cuyo +0x34 es el sistema de armas. */
static volatile int g_dropReq;
static BYTE *volatile g_dropTarget; /* coop local: jugador local que tiene que soltar (NULL = el que pase) */
static void *g_oPlayerUpd;
static void *g_local;
static volatile DWORD g_localTick; /* ultima vez que la actualizacion paso por el jugador local */
static void *g_localWs; /* su sistema de armas (+0x34); no siempre es el que guardo hkAddItem */
static void drop_now(BYTE *p, const char *from)
{
    void *ws = *(void **)(p + 0x34);
    int t = ((int (__thiscall *)(void *, int))0x513f90)((BYTE *)ws + 0x5c, 2);
    char m[160];
    ((void (__thiscall *)(void *, int))0x56ae60)(p, 1);
    snprintf(m, sizeof m, "soltar (%s): 0x56ae60 (jugador local %p), tipo en la mano %d, programado %%d", from, p, t);
    logr(m, *(int *)(p + 0x154 + 0x1c));
}
/* jugador local valido: su sistema de armas (+0x34, clase 0x70db58) lo tiene como dueno en +0xdc
 * (0x519d70 y 0x569786 lo usan asi) */
static BYTE *local_ok(BYTE *p)
{
    BYTE *ws;
    if (!p || IsBadReadPtr(p, 0x180)) return NULL;
    ws = *(BYTE **)(p + 0x34);
    if (!ws || IsBadReadPtr(ws, 0xe0)) return NULL;
    {   /* la primera vez, anota que tiene: clase del sistema de armas, su +0xdc y el +0x154 del jugador */
        static int said;
        if (!said) {
            char m[200];
            said = 1;
            snprintf(m, sizeof m, "jugador %p: sistema de armas %p clase %08lx, su +0xdc %p, jugador+0x154 %p, manos %p (%%d)",
                     p, ws, *(DWORD *)ws, *(void **)(ws + 0xdc), *(void **)(p + 0x154), *(void **)(ws + 0x68));
            logr(m, 0);
        }
    }
    if (!*(void **)(ws + 0x68)) return NULL; /* sin manos no es un jugador */
    return p;
}
static BYTE *local_of_wsys(void)
{
    if (!g_wsys || IsBadReadPtr(g_wsys, 0xe0)) return NULL;
    return local_ok(*(BYTE **)((BYTE *)g_wsys + 0xdc));
}
/* ---- Godmode ----
 * Salud del personaje: float en personaje + *(int *)([personaje+4]+8) + 0x30 (0 o menos = muerto). El personaje es el
 * dueno del sistema de armas (su +4 es el id; 0x464d00 lo busca en la lista de entidades 0x75a4e4). Con el godmode
 * activo se le devuelve la salud llena (la mayor vista en este personaje) en cada actualizacion del jugador local
 * (hilo del juego); si esa actualizacion no pasa, lo hace el hilo de teclas cada 30 ms. Tecla: Supr. Ini: [Trucos] Godmode. */
static volatile int g_godOn[2]; /* por jugador (coop local); en campana solo el 0 */
static float g_godMax[2];      /* salud llena de cada uno: la mayor vista; 0 = aun no se sabe */
static float *player_hp(int i, BYTE **who)
{
    BYTE *pl, *vb, *hp;
    void *ws = wsys_of(i);
    if (!ws) return NULL;
    pl = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, ((DWORD *)ws)[1], 1);
    if (!pl || IsBadReadPtr(pl, 8)) return NULL;
    vb = *(BYTE **)(pl + 4);
    if (!vb || IsBadReadPtr(vb, 12)) return NULL;
    hp = pl + *(int *)(vb + 8) + 0x30;
    if (IsBadWritePtr(hp, 4)) return NULL;
    if (who) *who = pl;
    return (float *)hp;
}
static void god_tick(void)
{
    static BYTE *last[2];
    static int said[2];
    int i;
    if (net_block()) return;
    for (i = 0; i < 2; i++) {
        BYTE *pl = NULL;
        float *hp, h;
        if (i && local_count() < 2) break;
        hp = player_hp(i, &pl);
        if (!hp) continue;
        h = *hp;
        if (pl != last[i]) {
            char m[160];
            last[i] = pl; g_godMax[i] = h > 0.f ? h : 0.f; said[i] = 0;
            snprintf(m, sizeof m, "godmode J%d: personaje %p (vtabla %08lx), salud %.3f (%%d)", i + 1, pl, *(DWORD *)pl, h);
            logr(m, g_godOn[i]);
        }
        if (h > g_godMax[i]) g_godMax[i] = h;
        if (!g_godOn[i] || g_godMax[i] <= 0.f || h >= g_godMax[i]) continue;
        if (h <= 0.f) {   /* ya muerto (un golpe mayor que la salud entera): no se revive */
            if (!said[i]) { said[i] = 1; logr("godmode: el jugador %d murio de un golpe", i + 1); }
            continue;
        }
        *hp = g_godMax[i];
    }
}
static int god_any(void) { return g_godOn[0] || g_godOn[1]; }
static void god_toggle(void)
{
    char m[96];
    int i = sel_player(), on = !g_godOn[i];
    if (net_block()) { snprintf(g_msg, sizeof g_msg, "El trainer no funciona en partidas online"); return; }
    g_godOn[i] = on;
    snprintf(m, sizeof m, "godmode J%d %s, salud llena %.3f (%%d)", i + 1, on ? "activado" : "desactivado", g_godMax[i]);
    logr(m, on);
    if (local_count() >= 2) snprintf(g_msg, sizeof g_msg, "Godmode J%d: %s (Supr)", i + 1, on ? "activado" : "desactivado");
    else snprintf(g_msg, sizeof g_msg, on ? "Godmode: activado (Supr)" : "Godmode: desactivado (Supr)");
}
static void player_toggle(void)
{
    if (local_count() < 2) { g_player = 0; snprintf(g_msg, sizeof g_msg, "Solo hay un jugador local"); return; }
    g_player = !g_player;
    snprintf(g_msg, sizeof g_msg, "Trainer: jugador %d", g_player + 1);
    logr("trainer: jugador elegido %d", g_player + 1);
}
/* ---- Nombre al apuntar ----
 * El HUD (0x50a1d0) pregunta a 0x60e760(id del jugador) si escribe el nombre de quien esta bajo la mira. Solo contesta
 * que si con el modo tutorial del perfil (+0xfb8), en la dificultad mas facil y en los niveles 2, 4 y 6 de la tabla
 * 0x757538 (escritos en el codigo). La misma pregunta decide en 0x56cfbb si se busca a quien apunta el jugador (lo guarda
 * en personaje+0x294, de donde lo lee el HUD), asi que se cambian las dos llamadas. */
typedef char (__cdecl *PFN_CHEAT)(void);
static volatile int g_names;
static char __cdecl hkNames(DWORD id)
{
    if (g_names && !((PFN_CHEAT)0x60d650)()) return 1;
    return ((char (__cdecl *)(DWORD))0x60e760)(id);
}
static void show_names_init(const char *ini)
{
    static const DWORD at[2] = {0x50a6c7, 0x56cfbb};
    int i;
    for (i = 0; i < 2; i++) {
        BYTE *c = (BYTE *)at[i];
        DWORD old;
        if (IsBadReadPtr(c, 5) || c[0] != 0xE8 || (DWORD)(c + 5) + *(DWORD *)(c + 1) != 0x60e760) {
            logr("nombres: no se pudo enganchar la llamada %d", i); continue;
        }
        VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(c + 1) = (DWORD)hkNames - (DWORD)(c + 5);
        VirtualProtect(c, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 5);
    }
    g_names = GetPrivateProfileIntA("HUD", "NombreAlApuntar", 1, ini) != 0;
}
/* ---- Trucos del juego ----
 * Nombres de jugador: 0x611850 compara el nombre del perfil y guarda un bit por truco en perfil+0xe28: 1 panzer,
 * 2 stealth, 4 ratbomb, 8 reb00 (no hay mas). El juego los consulta con cuatro funciones sin parametros: 0x60d8b0
 * (panzer), 0x60d990 (stealth), 0x60d920 (ratbomb) y 0x60da00 (reb00: anade la pagina "Trucos" al menu de pausa).
 * El trainer contesta que si en ellas, sin tocar el perfil; tampoco toca 0x60da70 ("algun truco"), que marca el perfil
 * como tramposo (+0xfbf). Con 0x60d650 (partida en red) el juego no los permite y el trainer tampoco, salvo Panzer y
 * Stealth en el coop en red (modo 4 en 0x7e33b0) si este PC es el anfitrion (0x804a14): los decide el servidor, asi que
 * valen para los tiros de todos.
 * Casillas del menu Reb00: bits de jugador local+0x74 (0 dios, 1 silencio, 2 invisible, 3 municion, 4 proyectiles),
 * que alternan 0x563ec0 + 0x10 * bit (y avisan al personaje con el mensaje 0x800d); se llaman en el hilo del juego. */
static const char *const g_nameKey[4] = {"Panzer", "Stealth", "Ratbomb", "Reb00"};
static volatile int g_nameOn[4];
static PFN_CHEAT g_oName[4];
static int name_net(int i) { return i < 2 && *(DWORD *)0x7e33b0 == 4 && *(BYTE *)0x804a14; }
static char name_query(int i)
{
    if (g_nameOn[i] && (!((PFN_CHEAT)0x60d650)() || name_net(i))) return 1;
    return g_oName[i]();
}
static char __cdecl hkPanzer(void) { return name_query(0); }
static char __cdecl hkStealth(void) { return name_query(1); }
static char __cdecl hkRatbomb(void) { return name_query(2); }
static char __cdecl hkReb00(void) { return name_query(3); }
static void names_init(const char *ini)
{
    static const BYTE e[] = {0xa0, 0x67, 0x3f, 0x7e, 0x00};
    static const DWORD at[4] = {0x60d8b0, 0x60d990, 0x60d920, 0x60da00};
    static void *const fn[4] = {(void *)hkPanzer, (void *)hkStealth, (void *)hkRatbomb, (void *)hkReb00};
    int i;
    for (i = 0; i < 4; i++) {
        g_nameOn[i] = GetPrivateProfileIntA("Trucos", g_nameKey[i], 0, ini) != 0;
        g_oName[i] = (PFN_CHEAT)detour(at[i], fn[i], 5, e);
        if (!g_oName[i]) { g_nameOn[i] = 0; logr("trucos: no se pudo enganchar el nombre %d", i); }
    }
}
static void name_toggle(int i)
{
    if (!g_oName[i]) { snprintf(g_msg, sizeof g_msg, "%s: no disponible en este exe", g_nameKey[i]); return; }
    g_nameOn[i] = !g_nameOn[i];
    if (((PFN_CHEAT)0x60d650)() && !name_net(i))
        snprintf(g_msg, sizeof g_msg, i < 2 ? "%s: en red, solo en el coop y si eres el anfitrion" : "%s: no funciona en red", g_nameKey[i]);
    else if (i == 3 && g_nameOn[i]) snprintf(g_msg, sizeof g_msg, "Reb00: vuelve a abrir la pausa para verlo");
    else snprintf(g_msg, sizeof g_msg, "%s: %s", g_nameKey[i], g_nameOn[i] ? "activado" : "desactivado");
    logr(g_nameOn[i] ? "trucos: nombre %d activado" : "trucos: nombre %d desactivado", i);
}
/* ---- Fuego amigo ----
 * Al calcular el dano (0x5251a8) el juego pregunta a 0x60ea70 por cuanto se multiplica el de alguien del mismo bando, de 0 a 1:
 * en la campana, la opcion del perfil (+0xfb1: 0 o 1); en red, "Dano por fuego amigo" (opciones del modo +0xe4), que en el coop
 * vale 0. Desde el menu se contesta 0 o 1. En red solo cuenta en el PC del anfitrion, que es quien calcula el dano */
typedef float (__cdecl *PFN_FF)(void);
static PFN_FF g_oFF;
static volatile int g_ff = -1;   /* -1 = lo que diga el juego */
static int ff_here(void) { return !((PFN_CHEAT)0x60d650)() || (*(DWORD *)0x7e33b0 == 4 && *(BYTE *)0x804a14); }
static float __cdecl hkFF(void) { return g_ff >= 0 && ff_here() ? (float)g_ff : g_oFF(); }
static int ff_on(void)
{
    if (!g_oFF || !*(BYTE *)0x7e3311) return g_ff > 0;   /* sin partida: aun no hay opciones que mirar */
    return hkFF() > 0.f;
}
static void ff_toggle(void)
{
    if (!g_oFF) { snprintf(g_msg, sizeof g_msg, "Fuego amigo: no disponible en este exe"); return; }
    if (*(BYTE *)0x7e3311 && !ff_here()) { snprintf(g_msg, sizeof g_msg, "En red, solo en el coop y si eres el anfitrion"); return; }
    g_ff = !ff_on();
    snprintf(g_msg, sizeof g_msg, g_ff ? "Fuego amigo: SI, puedes herir a los tuyos" : "Fuego amigo: NO, los tuyos no reciben dano");
    logr("fuego amigo: %d", g_ff);
}
static void ff_init(void)
{
    static const BYTE e[] = {0xa0, 0x74, 0x3f, 0x7e, 0x00};
    g_oFF = (PFN_FF)detour(0x60ea70, (void *)hkFF, 5, e);
    if (!g_oFF) logr("fuego amigo: no se pudo enganchar", 0);
}
static volatile LONG g_bitReq[2]; /* casillas pendientes de alternar, por jugador */
static int bit_on(int b)
{
    int i = sel_player();
    BYTE *p = local_at(i);
    return p ? ((*(DWORD *)(p + 0x74) ^ (DWORD)g_bitReq[i]) >> b) & 1 : 0;
}
/* en red, el personaje solo acepta las casillas si la pregunta "es partida en red?" de 0x56c4b3 (0x56c4b0, mensaje 0x800d)
 * contesta que no. El juego original contesta siempre que si; se le hace la misma pregunta que hara el, sea quien sea el que
 * conteste, para no decir "activado" si se va a rechazar */
static int bits_denied(void)
{
    BYTE *c = (BYTE *)0x56c4b3;
    if (!((PFN_CHEAT)0x60d650)()) return 0;
    if (*(DWORD *)0x7e33b0 != 4 || IsBadReadPtr(c, 5) || c[0] != 0xE8) return 1;
    return ((PFN_CHEAT)(c + 5 + *(int *)(c + 1)))() != 0;
}
static void bit_toggle(int b, const char *label)
{
    static const BYTE e[] = {0x83, 0x71, 0x74};
    int i = sel_player();
    BYTE *f = (BYTE *)(0x563ec0 + 0x10 * b);
    if (!g_oPlayerUpd || IsBadReadPtr(f, 4) || memcmp(f, e, 3) || f[3] != 1 << b) {
        snprintf(g_msg, sizeof g_msg, "No disponible en este exe"); return;
    }
    if (!local_at(i)) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    if (bits_denied()) { snprintf(g_msg, sizeof g_msg, "En red, solo en el coop y si el anfitrion permite Reb00"); return; }
    __sync_fetch_and_xor(&g_bitReq[i], 1L << b);
    snprintf(g_msg, sizeof g_msg, "%s: %s", label, bit_on(b) ? "activado" : "desactivado");
}
static void bits_apply(BYTE *p)
{
    int i, b;
    for (i = 0; i < 2; i++) {
        LONG r;
        if (!g_bitReq[i] || local_at(i) != p) continue;
        r = __sync_fetch_and_and(&g_bitReq[i], 0);
        for (b = 0; b < 5; b++) if (r & (1L << b)) ((void (__thiscall *)(void *))(0x563ec0 + 0x10 * b))(p);
        logr("trucos: casillas del menu Reb00 = %x", *(int *)(p + 0x74));
    }
}
/* ---- Teletransporte ----
 * Igual que "Transportar jugador" del juego (0x56cc20): cuerpo fisico = *(personaje + *(int *)([personaje+4]+8) + 0x10),
 * posicion (pies) en +8 (x, y, z; y negativa = arriba) y 0x40dae0(cuerpo, posicion) lo mueve. Se hace en el hilo del juego.
 * Level08d (Tempelhof): cuatro entidades en fila en x -80.4 a -83.7, z 66 usan human_special_stand_throwbucket. */
typedef struct { float p[3]; char lv[64]; int ok; } SPOT;
static SPOT g_spSave[2], g_spPrev[2], g_tpTo[2];
static volatile LONG g_tpReq[2];
static const char *level_name(void)
{
    const char *l = *(const char **)0x7b7308;
    return l && !IsBadReadPtr(l, 4) ? l : "?";
}
static BYTE *body_of_player(int i)
{
    BYTE *o, *vb, *nd;
    void *ws = wsys_of(i);
    if (!ws) return NULL;
    o = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, ((DWORD *)ws)[1], 1);
    if (!o || IsBadReadPtr(o, 8)) return NULL;
    vb = *(BYTE **)(o + 4);
    if (!vb || IsBadReadPtr(vb, 12) || IsBadReadPtr(o + *(int *)(vb + 8) + 0x10, 4)) return NULL;
    nd = *(BYTE **)(o + *(int *)(vb + 8) + 0x10);
    return nd && !IsBadWritePtr(nd, 0x14) ? nd : NULL;
}
static int spot_here(int i, SPOT *s)
{
    BYTE *nd = body_of_player(i);
    if (!nd) return 0;
    memcpy(s->p, nd + 8, 12);
    snprintf(s->lv, sizeof s->lv, "%s", level_name());
    return s->ok = 1;
}
static void tp_go(int i, const SPOT *to)
{
    if (!g_oPlayerUpd || ((PFN_CHEAT)0x60d650)()) { snprintf(g_msg, sizeof g_msg, "Teletransporte no disponible (partida en red)"); return; }
    if (!to->ok) { snprintf(g_msg, sizeof g_msg, "No hay ninguna posicion guardada"); return; }
    if (_stricmp(to->lv, level_name())) { snprintf(g_msg, sizeof g_msg, "Esa posicion es de otro nivel"); return; }
    if (!body_of_player(i) || !local_at(i)) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    g_tpTo[i] = *to;
    __sync_lock_test_and_set(&g_tpReq[i], 1);
    snprintf(g_msg, sizeof g_msg, "Teletransporte a (%.0f, %.0f, %.0f)", to->p[0], to->p[1], to->p[2]);
}
static void tp_action(int what)
{
    int i = sel_player();
    SPOT s;
    if (what == 0 || what == 5) {
        static const float cc[2][3] = {{-78.1f, -0.1f, 60.7f},   /* punto de paso de los NPC, a unos 6 m de la fila */
                                       {51.1f, -0.15f, 45.1f}};  /* malla de navegacion junto a donde va la bomba */
        const float *c = cc[what == 5];
        const char *l = level_name(), *b = strrchr(l, 92);
        if (_strnicmp(b ? b + 1 : l, "level08d", 8)) { snprintf(g_msg, sizeof g_msg, "Solo en Tempelhof Airport (Level08d)"); return; }
        memcpy(s.p, c, 12); snprintf(s.lv, sizeof s.lv, "%s", l); s.ok = 1;
        if (what == 5) give(28, 1, "deposito");
        tp_go(i, &s);
    } else if (what == 1) {
        snprintf(g_msg, sizeof g_msg, spot_here(i, &g_spSave[i]) ? "Posicion guardada" : "Aun no hay jugador: entra en una mision");
    } else if (what == 2) tp_go(i, &g_spSave[i]);
    else if (what == 3) { s = g_spPrev[i]; tp_go(i, &s); }
    else if (spot_here(i, &s)) {
        char m[160];
        snprintf(g_msg, sizeof g_msg, "x %.1f  y %.1f  z %.1f", s.p[0], s.p[1], s.p[2]);
        snprintf(m, sizeof m, "coordenadas J%%d: %.2f %.2f %.2f en %.60s", s.p[0], s.p[1], s.p[2], s.lv);
        logr(m, i + 1);
    } else snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision");
}
static void tp_apply(BYTE *p)
{
    int i;
    for (i = 0; i < 2; i++) {
        BYTE *nd;
        char m[160];
        if (!g_tpReq[i] || local_at(i) != p) continue;
        __sync_lock_test_and_set(&g_tpReq[i], 0);
        if (_stricmp(g_tpTo[i].lv, level_name()) || !(nd = body_of_player(i))) continue;
        spot_here(i, &g_spPrev[i]);
        ((void (__thiscall *)(void *, float *))0x40dae0)(nd, g_tpTo[i].p);
        snprintf(m, sizeof m, "teletransporte J%%d: de (%.1f %.1f %.1f) a (%.1f %.1f %.1f)", g_spPrev[i].p[0], g_spPrev[i].p[1],
                 g_spPrev[i].p[2], g_tpTo[i].p[0], g_tpTo[i].p[1], g_tpTo[i].p[2]);
        logr(m, i + 1);
    }
}
/* ---- Hacer aparecer aliados ----
 * El nivel crea cada NPC con 0x5a3660(guid, &datos) a partir de su trozo ENTI 0x8001; aqui se hace lo mismo con una
 * plantilla (scripts\research\modelos\aliado.ent, de extraer_modelos.exe @aliado) y un guid libre (0x456330). Lo que
 * cambia (desde el principio del trozo): guid en +168 y +612, tipo de soldado (modelo) en +196, arma en +384 y +408 y
 * su municion en +420 (tipo << 16 | cantidad), arma a la vista (hash del modelo) en +240, +252 o +256, id de sus puntos de paso en
 * +456 (uno que no use el nivel), dormido hasta que un evento lo active en +700 (0 = despierto; con 1
 * existe pero ni se ve ni actua), a quien avisa al morir en +716 (999 nadie), posicion en +728 y giro (cuaternion) en
 * +740. El cuerpo visible lo crea el juego solo. Se hace en el hilo del juego. */
static const struct { int t; const char *skin, *label; } g_ra[] = {
    {22, "resistance1", "Resistencia 1"}, {74, "resistance2", "Resistencia 2"}, {75, "resistance3", "Resistencia 3"},
    {76, "resistance4", "Resistencia 4"}, {77, "resistance5", "Resistencia 5"},
    /* agentes OSS (tambien bando 1); los otros seis tipos no tienen modelo en ningun nivel */
    {7, "agent1", "Agente OSS 1"}, {102, "agent4", "Agente OSS 4"}, {103, "agent5", "Agente OSS 5"}, {106, "agent8", "Agente OSS 8"},
    /* los dos RA armados de Karlshorst (Meet the Informant); el herido, 120, se deja fuera a proposito */
    {121, "1aresistance4", "RA Karlshorst 1"}, {122, "1aresistance5", "RA Karlshorst 2"},
    /* civiles, neutrales para el juego: ra_tick los pasa al equipo 1 */
    {13, "scientist1", "Dr. Lohmann"}, {17, "scientist2", "Cientifico 2"},
    {68, "scientist5", "Cientifico 1"}, {126, "pilot", "Piloto"},
    {19, "mechanic2", "Hermano del piloto"}, {18, "mechanic1", "Mecanico (U-Bahn)"}};
#define N_FIVE 5   /* los RA, que van primero: los de "Aparecer los 5 distintos" */
#define N_OSS 4    /* los OSS, que van justo detras: los de "Aparecer los 4 OSS" */
static const struct { int t, ammo, n, at; DWORD show; const char *label; } g_raw[] = {
    {25, 4, 32, 240, 0x33375f, "MP-40"}, {24, 3, 71, 240, 0x31313da7, "PPSh-41"}, {26, 5, 50, 256, 0x331598, "MG-42"},
    {27, 6, 47, 256, 0x2f1fd2, "DP-28"}, {32, 2, 20, 252, 0xbf8e0f5f, "Kar98k"}, {31, 2, 20, 252, 0x63bc041, "M91"},
    {21, 2, 20, 252, 0x24966d74, "SVT"}, {29, 38, 99, 244, 0xdc7849c9, "Panzerschreck"},
    {22, 1, 80, 248, 0x628a92b, "Luger"}, {23, 1, 80, 248, 0x1aad5, "P-38"}};
#define N_RA ((int)(sizeof g_ra / sizeof g_ra[0]))
#define N_RAW ((int)(sizeof g_raw / sizeof g_raw[0]))
#define N_SLOT 1024
#define N_EN 512             /* enemigos creados; en las tablas comunes van detras de los aliados */
#define N_ALL (N_SLOT + N_EN)
static int g_raMax = 1000, g_raBatch = 1;   /* tope propio, no del juego (1000 = sin limite) y cuantos se crean de golpe */
/* los que salen repartidos por el mapa (aliados al azar y enemigos) llevan su propia cantidad, con mas margen. Se crea uno por
 * fotograma y, si se acaban los puntos libres, los que falten no salen */
static int g_raMapBatch = 20;
static const int g_mapBatch[] = {1, 2, 5, 10, 20, 30, 40, 50, 75, 100, 150, 200, 300, 400, 500};
#define N_MAPB ((int)(sizeof g_mapBatch / sizeof g_mapBatch[0]))
static int map_batch(int cur, int up)   /* el siguiente o el anterior de la lista */
{
    int k = 0;
    while (k < N_MAPB - 1 && g_mapBatch[k] != cur) k++;
    return g_mapBatch[(k + (up ? 1 : N_MAPB - 1)) % N_MAPB];
}
static BYTE g_raTpl[804];
static int g_raTplOk, g_raSel, g_rawSel, g_raFollow = 1, g_raCount;
static DWORD g_raGuid[N_SLOT], g_raLead[N_SLOT]; /* cada aliado creado y a quien sigue (LEAD_*: nadie) */
#define LEAD_FREE 998 /* libre por el mapa */
#define LEAD_STAY 999 /* quieto donde estaba al pedirselo */
static volatile int g_raHunt = 1;   /* los libres buscan enemigos */
static volatile LONG g_raStay[N_SLOT]; /* 1 = acaba de recibir la orden de quedarse */
static BYTE *g_raObj[N_SLOT]; /* objeto de cada uno, para no confundirlo con otro NPC */
static int g_raType[N_SLOT], g_raSeq[N_SLOT];
static struct { DWORD guid, t; } g_raDead[N_ALL];   /* cuerpos por quitar */
static volatile int g_raImmortal = 1;
/* punteria de los creados, IA +0xd4: multiplica la dispersion del arma por 2, 1, 0,5 y 0,25 (0x51ae60); los oficiales buenos llevan 3 */
static volatile int g_raAim = 4;
/* tiros que falla a proposito, en %, a 5, 10, 20 y 30 m (IA +0xc0..+0xcc, 0x5ca4b0). La 1 es la de la plantilla; la 2, la de los ALE buenos de
 * level03e; la 3, algo mejor aun. Con la 3 corren ademas como los SS (+0xd8 = 130) */
static const float g_aimMiss[5][4] = {{25, 35, 70, 90}, {10, 14.85f, 54, 82.5f}, {6, 4.95f, 13.5f, 16.5f}, {3, 3, 4, 5}, {0, 0, 0, 0}};
static const char *const g_aimName[] = {"mala", "normal", "buena", "maquina", "imposible"};
static volatile LONG g_raDel; /* 1 el apuntado por J1, 2 por J2, 3 el ultimo, 4 todos */
/* cola de pedidos de cada jugador: el menu mete por la cola y el hilo del juego saca uno por fotograma. Cada uno lleva su
 * aspecto (byte bajo) y su arma (byte alto), asi que se puede pedir mas mientras salen */
#define N_REQ 4096
static volatile WORD g_raQ[2][N_REQ];
static volatile LONG g_raQin[2], g_raQout[2];
static BYTE *npc_by_guid(DWORD guid)
{
    /* cada entidad esta en la cubeta guid & (cubetas - 1), como la busca el juego (0x549690) */
    DWORD *list = (DWORD *)0x75a35c, *node;
    int n = (int)list[1];
    if (!list[0] || n <= 0 || n > 100000 || (n & (n - 1)) || IsBadReadPtr((void *)list[0], n * 4)) return NULL;
    for (node = ((DWORD **)list[0])[guid & (n - 1)]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
        BYTE *o = (BYTE *)node[0];
        if (o && !IsBadReadPtr(o, 0x328) && *(DWORD *)o == 0x714b98 && *(DWORD *)(o + 0x324) == guid) return o;
    }
    return NULL;
}
static float *npc_hp(BYTE *o)
{
    BYTE *vb = *(BYTE **)(o + 4), *hp;
    if (!vb || IsBadReadPtr(vb, 12)) return NULL;
    hp = o + *(int *)(vb + 8) + 0x30;
    return IsBadWritePtr(hp, 4) ? NULL : (float *)hp;
}
/* el aliado i si sigue siendo el que se creo: guid de la lista, su tipo de soldado y, ademas, el mismo objeto o la vida
 * de los inmortales (ningun NPC del nivel pasa de 100). Asi nunca se toca a uno del mapa aunque se reutilice un guid */
static BYTE *ra_mine(int i)
{
    BYTE *o = g_raGuid[i] ? npc_by_guid(g_raGuid[i]) : NULL;
    float *hp;
    if (!o || *(int *)(o + 0x178) != g_raType[i] || !(hp = npc_hp(o))) return NULL;
    if (*hp > 50000.f) g_raObj[i] = o;   /* tras cargar un punto de control el objeto es otro */
    return g_raObj[i] == o ? o : NULL;
}
static int ra_alive(void)
{
    int i, n = 0;
    for (i = 0; i < N_SLOT; i++) if (ra_mine(i)) n++;
    return n;
}
/* borrar como el juego (0x5700f2): metodo +4 de la base de la entidad (0x455b90), que la marca para eliminarla al
 * acabar el fotograma */
static int net_coop(void);
static int npc_remove(BYTE *o, DWORD guid, int dead)
{
    BYTE *vb, *base;
    DWORD **vt;
    if (!o) return 0;
    vb = *(BYTE **)(o + 4);
    base = o + 4 + *(int *)(vb + 4);
    if (IsBadWritePtr(base, 0x10)) return 0;
    vt = *(DWORD ***)base;
    if ((DWORD)vt != 0x714aec || (DWORD)vt[1] != 0x455b90 || *(DWORD *)(base + 4) != guid) return 0;
    g_raDead[dead].guid = guid; g_raDead[dead].t = GetTickCount();
    /* en red, 0x456000: el mismo +4 y ademas el aviso de borrado (tipo 2) a todos, para que tambien se vaya en los otros PC */
    if (net_coop()) ((void (__thiscall *)(void *))0x456000)(base);
    else ((void (__thiscall *)(void *))vt[1])(base);
    return 1;
}
static int ra_delete(int i)
{
    if (!npc_remove(ra_mine(i), g_raGuid[i], i)) return 0;
    g_raGuid[i] = 0; g_raObj[i] = NULL;
    return 1;
}
/* el cuerpo que se ve (clase 0x710a28, tabla 0x75a340) es otra entidad y no se va con la IA: se borra igual, con el metodo
 * +4 de su base (0x457590), un momento despues para que ningun aviso pendiente lo vuelva a crear */
/* El motor apunta lo que hay que destruir al acabar el fotograma en una lista de 16 (0x784a10, cuantos en 0x784a68). Si se
 * llena, recorre el mundo entero buscando lo marcado (0x456b60). Por eso se borra de 4 en 4 y solo si queda sitio */
#define DEL_FRAME 4
static int del_room(void)
{
    int k = 8 - *(int *)0x784a68;
    return k > DEL_FRAME ? DEL_FRAME : k < 0 ? 0 : k;
}
static void ra_bodies_tick(void)
{
    static DWORD want[N_ALL];
    static int slot[N_ALL];
    DWORD now = GetTickCount(), *list = (DWORD *)0x75a340, **bk;
    int i, b, n, k = 0, room;
    for (i = 0; i < N_ALL; i++) {
        DWORD guid = g_raDead[i].guid, age = now - g_raDead[i].t;
        if (!guid || age < 250) continue;
        if (age > 5000) { g_raDead[i].guid = 0; continue; }
        if (npc_by_guid(guid)) continue;
        want[k] = guid; slot[k++] = i;
    }
    if (!k || !(room = del_room()) || IsBadReadPtr(list, 8)) return;
    bk = (DWORD **)list[0]; n = (int)list[1];
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) return;
    for (b = 0; b < n; b++) {   /* una sola vuelta para todos */
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0], *vb, *base;
            DWORD *vt, guid;
            if (!o || IsBadReadPtr(o, 0x420) || *(DWORD *)o != 0x710a28) continue;
            guid = *(DWORD *)(o + 0xcc);
            for (i = 0; i < k && want[i] != guid; i++) ;
            if (i == k) continue;
            vb = *(BYTE **)(o + 4);
            if (!vb || IsBadReadPtr(vb, 8)) continue;
            base = o + 4 + *(int *)(vb + 4);
            if (IsBadWritePtr(base, 0x10) || *(DWORD *)(base + 4) != guid || (*(DWORD *)(base + 0xc) & 1)) continue;
            vt = *(DWORD **)base;
            if ((DWORD)vt != 0x7109f8 || vt[1] != 0x457590) continue;
            ((void (__thiscall *)(void *))vt[1])(base);
            g_raDead[slot[i]].guid = 0;
            if (!--room) return;
        }
    }
}
static void ra_delete_tick(void)
{
    static int all, total;
    int what = __sync_lock_test_and_set(&g_raDel, 0), k, n = 0;
    if (what == 4) { all = 1; total = 0; }
    if (all) {
        int room = del_room(), left = 0;
        for (k = 0; k < N_SLOT; k++) if (ra_mine(k)) { if (room <= 0) left = 1; else if (ra_delete(k)) { room--; total++; } }
        if (left) return;
        all = 0;
        snprintf(g_msg, sizeof g_msg, total ? "Aliados borrados: %d" : "No hay aliados creados por ti", total);
        logr("borrados %d aliados", total);
        menu_refresh();
        return;
    }
    if (!what) return;
    if (what <= 2) {
        void *ws = wsys_of(what - 1);
        BYTE *me = ws ? ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, ((DWORD *)ws)[1], 1) : NULL;
        DWORD aim = me && !IsBadReadPtr(me, 0x298) && *(DWORD *)me == 0x7197f8 ? *(DWORD *)(me + 0x294) : 999;
        for (k = 0; k < N_SLOT && !n; k++) if (g_raGuid[k] && g_raGuid[k] == aim) n = ra_delete(k);
        snprintf(g_msg, sizeof g_msg, n ? "Aliado borrado" : aim == 999 ? "No apuntas a nadie" : "Ese es del mapa: no se borra");
    } else {
        int last = -1;
        for (k = 0; k < N_SLOT; k++) {
            if (ra_mine(k) && (last < 0 || g_raSeq[k] > g_raSeq[last])) last = k;
        }
        if (last >= 0) n = ra_delete(last);
        snprintf(g_msg, sizeof g_msg, n ? "Aliados borrados: %d" : "No hay aliados creados por ti", n);
    }
    menu_refresh();
}
/* Seguir de verdad: estado 5 de la IA (HOSTAGE OR BEING ESCORTED), en el que se entra con 0x5cc690 despues de poner a
 * quien sigue (+0x2f0). El juego revisa cada fotograma (0x5ccf10) si puede seguir y, si no, lo suelta (0x5cbe20) y lo pone
 * en alerta; con +0x15c = 1 (companero armado, no rehen) solo lo suelta si muere el jugador. En ese estado va hasta el
 * jugador cuando esta a mas de 4 m (0x5cc740) y no hace falta ser su unico acompanante (jugador+0x1ac). Si al ver
 * enemigos pasa a alerta, se le deja pelear y vuelve al estado 5 cuando se aleja mas de 12 m o deja de estar en alerta. */
static DWORD g_raBorn[N_SLOT], g_raDraw[N_SLOT], g_raEmpty[N_SLOT], g_raSide[N_SLOT];
static int ent_pos(BYTE *o, float *p);
/* Zona de la que un NPC no sale al buscar sitio (0x5420b0): centro en IA +0xa0 y radio en +0x9c. Nacen con 1000 m
 * (0x5486e4), pero mientras siguen a alguien el juego la deja en 10 m alrededor de el (0x5cc863) y al soltarlos no la
 * devuelve: por eso se quedaban clavados. Libre = otra vez 1000 m; quedarse = 10 m donde estan */
static void npc_stay(BYTE *o)
{
    BYTE *dir = *(BYTE **)(o + 0x1ec);
    float a[3];
    if (!ent_pos(o, a)) return;
    memcpy(o + 0xa0, a, 12);
    *(float *)(o + 0x9c) = 10.f;
    /* si iba a algun sitio, que se pare (como 0x5cc6f3) */
    if (dir && !IsBadReadPtr(dir, 0x300) && *(DWORD *)dir == 0x721048 && ((char (__thiscall *)(void *))(*(void ***)dir)[1])(dir))
        ((void (__thiscall *)(void *))0x5d2200)(dir);
}
static void npc_follow(BYTE *o, DWORD lead, DWORD born)
{
    DWORD st = *(DWORD *)(o + 0x2f8);
    BYTE *me;
    float a[3], b[3], d;
    if (GetTickCount() - born < 1000) return;   /* recien creado: que termine de prepararse */
    if (lead == LEAD_STAY || lead == LEAD_FREE) {
        if (st == 5 && o[0x15c]) ((void (__thiscall *)(void *))0x5cbe20)(o);
        if (*(DWORD *)(o + 0x2f0) != 999) *(DWORD *)(o + 0x2f0) = 999;   /* peleando no esta en el estado 5 */
        o[0x15c] = 0;
        if (lead == LEAD_FREE && *(float *)(o + 0x9c) < 1000.f) {
            if (ent_pos(o, a)) memcpy(o + 0xa0, a, 12);
            *(float *)(o + 0x9c) = 1000.f;
            logr("NPC %d: libre por el mapa", *(int *)(o + 0x324));
        }
        return;
    }
    me = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, lead, 1);
    if (!me || !ent_pos(me, a) || !ent_pos(o, b) || !npc_hp(me) || *npc_hp(me) <= 0.f) return;
    d = (a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2]);
    if (st == 5 && *(DWORD *)(o + 0x2f0) == lead) return;
    if (st == 2 && d < 12.f * 12.f) return;
    o[0x15c] = 1;
    *(DWORD *)(o + 0x2f0) = lead;
    ((void (__thiscall *)(void *))0x5cc690)(o);
}
/* NPC del nivel a los que se pide seguir al jugador o dejar de hacerlo (menu Aliados): lo hace el hilo del juego */
#define N_FOL 16
static struct { volatile DWORD guid; DWORD lead; } g_fol[N_FOL];
static int fol_set(BYTE *o, DWORD lead)
{
    DWORD guid = *(DWORD *)(o + 0x324);
    int i, k = -1;
    for (i = 0; i < N_SLOT; i++) if (g_raGuid[i] == guid && ra_mine(i)) { g_raLead[i] = lead; return 1; }   /* uno creado */
    for (i = 0; i < N_FOL; i++) {
        if (g_fol[i].guid == guid) { k = i; break; }
        if (!g_fol[i].guid && k < 0) k = i;
    }
    if (k < 0) return 0;
    g_fol[k].lead = lead; g_fol[k].guid = guid;
    return 1;
}
static void fol_tick(void)
{
    int i;
    for (i = 0; i < N_FOL; i++) {
        BYTE *o = g_fol[i].guid ? npc_by_guid(g_fol[i].guid) : NULL;
        float *hp;
        if (!g_fol[i].guid) continue;
        if (!o || !(hp = npc_hp(o)) || *hp <= 0.f) { g_fol[i].guid = 0; continue; }
        npc_follow(o, g_fol[i].lead, 0);
        if (g_fol[i].lead == LEAD_FREE) g_fol[i].guid = 0;
    }
}
/* cada 0,2 s: vida de los creados (inmortales = 100000, que ningun golpe agota; si no, 100 como todos) y a quien siguen */
/* distancia minima para atacar vehiculos con lanzacohetes. El juego los descarta como blanco a menos de 20 m (0x5b419f) y
 * no saca el arma a menos de 25 (0x5d130f); con aliados creados se acorta a 12. Son valores compartidos con otras cosas,
 * asi que se cambia a donde apuntan las dos instrucciones, no el valor */
static float g_vehNear = 20.f, g_vehFar = 25.f;
static void veh_init(void)
{
    static const struct { DWORD at, old; float *v; } h[2] = {{0x5b419f, 0x6fb2e4, &g_vehNear}, {0x5d130f, 0x7039b8, &g_vehFar}};
    int i;
    for (i = 0; i < 2; i++) {
        BYTE *c = (BYTE *)h[i].at;
        DWORD old;
        if (IsBadReadPtr(c, 6) || c[0] != 0xd8 || c[1] != 0x1d || *(DWORD *)(c + 2) != h[i].old) { logr("vehiculos: no coincide %x", h[i].at); continue; }
        VirtualProtect(c, 6, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(c + 2) = (DWORD)h[i].v;
        VirtualProtect(c, 6, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 6);
    }
}
static int ent_pos(BYTE *o, float *p);
/* OJO: en este motor la Y crece hacia ABAJO (los pies en y, la cabeza en y - 1,8; la gravedad suma).
 * Rayo del juego 0x61e3f0(rayo, objetivo, modo): origen +0, direccion unitaria +0xc, id ignorado +0x18, largo +0x1c;
 * resultado +0 = distancia. Modo 1 = escenario y cosas que tapan la vista (no personas); 0 = todo.
 * Devuelve la distancia al primer choque, o "len" si no hay ninguno. Solo en el hilo del juego */
static int g_rays;
static float ray_dist(float x, float y, float z, float dx, float dy, float dz, float len, int mode)
{
    union { float f[16]; DWORD u[16]; } r;
    BYTE *q;
    float l = sqrtf(dx * dx + dy * dy + dz * dz), d;
    if (!(l > 1e-4f)) return len;
    memset(&r, 0, sizeof r);
    r.f[0] = x; r.f[1] = y; r.f[2] = z;
    r.f[3] = dx / l; r.f[4] = dy / l; r.f[5] = dz / l;
    r.u[6] = 999; r.f[7] = len;
    g_rays++;
    q = ((BYTE *(__cdecl *)(void *, DWORD, int))0x61e3f0)(&r, 999, mode);
    d = q ? *(float *)q : len;
    return d >= 0.f && d < len ? d : len;
}
/* posiciones de todo lo que ocupa sitio: jugadores, NPC y vehiculos (tabla 0x75a354) y los recien creados */
#define N_OCC 1500
static struct { float p[3], r; } g_occ[N_OCC];
static int g_occN;
static struct { float p[3]; DWORD t; } g_new[64];
static int g_newN;
static void occ_scan(void)
{
    DWORD *list = (DWORD *)0x75a354, **bk;
    int b, n, k;
    g_occN = 0;
    if (!IsBadReadPtr(list, 8) && (bk = (DWORD **)list[0]) && (n = (int)list[1]) > 0 && n <= 100000 && !IsBadReadPtr(bk, n * 4))
        for (b = 0; b < n; b++) {
            DWORD *node;
            for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
                BYTE *o = (BYTE *)node[0];
                if (g_occN >= N_OCC || !o || IsBadReadPtr(o, 0x20) || !ent_pos(o, g_occ[g_occN].p)) continue;
                g_occ[g_occN++].r = *(DWORD *)o == 0x7174b0 || *(DWORD *)o == 0x714408 ? 4.5f : 1.1f;
            }
        }
    for (k = 0; k < 64; k++)
        if (g_new[k].t && GetTickCount() - g_new[k].t < 2000 && g_occN < N_OCC) {
            memcpy(g_occ[g_occN].p, g_new[k].p, 12); g_occ[g_occN++].r = 1.1f;
        }
}
static int occ_free(float x, float y, float z)
{
    int k;
    for (k = 0; k < g_occN; k++) {
        float dx = x - g_occ[k].p[0], dz = z - g_occ[k].p[2], dy = y - g_occ[k].p[1];
        if (dx * dx + dz * dz < g_occ[k].r * g_occ[k].r && dy < 2.f && dy > -2.f) return 0;
    }
    return 1;
}
/* cabe un cuerpo de pie en (x, z)? Suelo firme (centro y cuatro puntos, casi al mismo nivel), sin nada a menos de 0,5 m a
 * tres alturas y con techo de sobra. Devuelve la y de los pies en *out */
static int body_fits(float x, float y, float z, float *out)
{
    static const float off[5][2] = {{0, 0}, {0.28f, 0}, {-0.28f, 0}, {0, 0.28f}, {0, -0.28f}}, hs[3] = {0.45f, 1.f, 1.6f};
    float top = 0.f, g0 = 0.f, g, d;
    int k, h;
    for (k = 0; k < 5; k++) {
        d = ray_dist(x + off[k][0], y - 1.2f, z + off[k][1], 0.f, 1.f, 0.f, 2.6f, 0);
        if (d >= 2.59f || d < 0.1f) return 0;   /* sin suelo, o el rayo nace dentro de algo */
        g = y - 1.2f + d;
        if (!k) top = g0 = g;
        if (g - g0 > 0.35f || g0 - g > 0.35f) return 0;
        if (g < top) top = g;   /* el punto mas alto */
    }
    if (ray_dist(x, top - 0.3f, z, 0.f, -1.f, 0.f, 1.7f, 0) < 1.69f) return 0;
    for (h = 0; h < 3; h++)
        for (k = 0; k < 8; k++)
            if (ray_dist(x, top - hs[h], z, cosf(k * 0.7854f), 0.f, sinf(k * 0.7854f), 0.5f, 0) < 0.49f) return 0;
    *out = top - 0.04f;
    return 1;
}
/* ---- Atravesar paredes (noclip) ----
 * El bit 0x20 de +0x54 del cuerpo fisico quita la fisica de ese cuerpo: ni gravedad ni choques (0x631894, 0x634bcc). Es lo
 * que hace el juego con quien va sujeto a un vehiculo. Con el puesto, el jugador se mueve aqui hacia donde mira:
 * camara = 0x7716f8 + 0x74 * indice (matriz en +0xc por columnas: derecha 0/3/6, delante 2/5/8) y el movimiento del propio
 * juego, como en 0x59da7e: ejes 2 (delante) y 3 (derecha) del mando o, si estan a 0, las teclas 4-7 de la tabla +0x30 */
static SPOT g_ncStart[2];
static BYTE *g_ncBody[2];
static void nc_toggle(void)
{
    int i = sel_player();
    if (((PFN_CHEAT)0x60d650)()) { snprintf(g_msg, sizeof g_msg, "Noclip: solo en campana y coop local"); return; }
    if (!g_ncOn[i] && (!g_oPlayerUpd || !local_at(i) || !body_of_player(i))) {
        snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return;
    }
    g_ncOn[i] = !g_ncOn[i];
    snprintf(g_msg, sizeof g_msg, g_ncOn[i] ? "Noclip: vuelas hacia donde miras (Mayus = rapido)" : "Noclip desactivado");
}
/* al quitarlo: de pie en el suelo que haya debajo, o en el sitio libre mas cercano; si no hay, donde se activo */
static void nc_land(BYTE *nd, int i)
{
    void (__thiscall *move)(void *, float *) = (void (__thiscall *)(void *, float *))0x40dae0;
    float p[3], away[3], to[3], d, g;
    int r, k, ok = 0;
    memcpy(p, nd + 8, 12);
    memcpy(away, p, 12); away[1] -= 1000.f;
    move(nd, away);   /* que los rayos no den en el propio jugador */
    d = ray_dist(p[0], p[1] - 1.f, p[2], 0.f, 1.f, 0.f, 2000.f, 1);
    if (d < 1999.f) {
        g = p[1] - 1.f + d;
        for (r = 0; r <= 8 && !ok; r++)
            for (k = 0; k < (r ? 8 : 1) && !ok; k++) {
                to[0] = p[0] + cosf(k * 0.7854f) * r * 0.75f; to[2] = p[2] + sinf(k * 0.7854f) * r * 0.75f;
                ok = body_fits(to[0], g, to[2], &to[1]);
            }
    }
    if (!ok) memcpy(to, g_ncStart[i].p, 12);
    move(nd, to);
    memset(nd + 0x58, 0, 0x18); memset(nd + 0x7c, 0, 0x10);
    snprintf(g_msg, sizeof g_msg, ok ? "Noclip desactivado" : "Sin suelo aqui: vuelves a donde lo activaste");
    logr(ok ? "noclip J%d: desactivado" : "noclip J%d: desactivado, sin sitio; vuelve al inicio", i + 1);
}
static void nc_apply(BYTE *p)
{
    static LARGE_INTEGER last[2], hz;
    int i;
    if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
    for (i = 0; i < 2; i++) {
        BYTE *nd;
        LARGE_INTEGER now;
        float dt;
        if ((!g_ncOn[i] && !g_ncBody[i]) || local_at(i) != p) continue;
        nd = body_of_player(i);
        if (!nd || IsBadWritePtr(nd, 0xb0) || *(DWORD *)nd != 0x738318) { g_ncOn[i] = 0; g_ncBody[i] = NULL; continue; }
        if (g_ncBody[i] && (nd != g_ncBody[i] || _stricmp(g_ncStart[i].lv, level_name()))) {   /* otra mision o partida cargada */
            g_ncOn[i] = 0; g_ncBody[i] = NULL;
            *(DWORD *)(nd + 0x54) &= ~0x20u;
            continue;
        }
        if (!g_ncOn[i]) {
            g_ncBody[i] = NULL;
            nc_land(nd, i);
            *(DWORD *)(nd + 0x54) &= ~0x20u;
            menu_refresh();
            continue;
        }
        QueryPerformanceCounter(&now);
        if (!g_ncBody[i]) {
            spot_here(i, &g_ncStart[i]);
            g_ncBody[i] = nd; last[i] = now;
            logr("noclip J%d: activado", i + 1);
        }
        dt = (float)(now.QuadPart - last[i].QuadPart) / (float)hz.QuadPart;
        last[i] = now;
        if (dt > 0.1f) dt = 0.1f;
        *(DWORD *)(nd + 0x54) |= 0x21;   /* sin fisica y "con los pies en el suelo" */
        memset(nd + 0x58, 0, 0x18); memset(nd + 0x7c, 0, 0x10);
        {
            float (__thiscall *axis)(void *, int) = (float (__thiscall *)(void *, int))0x564300;
            char (__cdecl *held)(int) = (char (__cdecl *)(int))0x622310;
            int *bind = *(int **)(p + 0x30), *cam = *(int **)(p + 0x64);
            float f, r, v, l, to[3];
            const float *m;
            if (!bind || IsBadReadPtr(bind, 0x20) || !cam || IsBadReadPtr(cam, 4) || *cam < 0 || *cam > 7) continue;
            m = (const float *)(0x7716f8 + 0x74 * *cam + 0xc);
            f = axis(p, 2); r = axis(p, 3);
            if (f == 0.f) f = (float)((held(bind[4]) != 0) - (held(bind[5]) != 0));
            if (r == 0.f) r = (float)((held(bind[7]) != 0) - (held(bind[6]) != 0));
            l = sqrtf(f * f + r * r);
            if (!(l > 0.05f)) continue;
            if (l > 1.f) { f /= l; r /= l; }
            v = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 30.f : 10.f) * dt;
            memcpy(to, nd + 8, 12);
            to[0] += (m[2] * f + m[0] * r) * v;
            to[1] += (m[5] * f + m[3] * r) * v;
            to[2] += (m[8] * f + m[6] * r) * v;
            ((void (__thiscall *)(void *, float *))0x40dae0)(nd, to);
        }
    }
}
/* ---- Asomarse (Ctrl+A / Ctrl+D) ----
 * Todos los niveles traen las animaciones con las que los NPC se asoman para disparar (human_stand/crouch_mach_covertofire_
 * out / rest / in, izquierda y derecha: indices 0x74-0x79 de pie y 0xe4-0xe9 agachado). El cuerpo del jugador (0x718840) es
 * de la misma familia que el de los NPC (0x710a28), pero 0x52fc10, que elige la animacion, sale si es el jugador. Aqui se
 * hace lo mismo para el. El paso hacia el lado no va en el dibujo: cada animacion trae aparte su recorrido (0x433f40 = donde
 * esta la raiz en el instante t) y el motor mueve con el a los NPC, asi que tambien se mueve con el al jugador. La camara y
 * las balas le siguen solas */
static int g_leanOn = 1;
/* off = lo que ya se ha movido desde el sitio de partida; r, f = derecha y delante al empezar; cap = tope hacia cada lado */
static struct { BYTE *b; DWORD tick; int want, moving; float off[2], cap[2], r[2], f[2]; } g_lean;
/* ---- Apuntar con el arma al hombro (Espacio) ----
 * Con automaticas el jugador dispara siempre desde la cadera, pero el juego tiene la pose de apuntar a la altura de los ojos
 * (human_2nd_stand_mach_highaim / highfire, 0x36 y 0x3f): sale con el bit 0x10 de cuerpo +0x2ee, que tambien quita la pose de
 * cadera propia del jugador (0x531130). De pie cambia 0x2f y 0x38 por ellas (0x530ea1); agachado queda la de los NPC. Arma en
 * alto = jugador +0xd4 (tiempo) distinto de 0 y +0xcd = 1 (0x561be0). La tecla la pone el trainer ([Trucos]
 * TeclaHombro, codigo VK; 32 = Espacio) y no la de la mira del juego: esa puede ser tambien el boton derecho */
static int g_aimOn = 1, g_aimNow, g_aimBit, g_aimKey = VK_SPACE;
static int aim_weapon(int t) { return (t >= 24 && t <= 27) || t == 31 || t == 32; }
static BYTE *aim_body(BYTE *p)
{
    BYTE *b;
    if (!g_aimOn || !p || local_at(0) != p || ((PFN_CHEAT)0x60d650)()) return NULL;
    b = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a390, *(DWORD *)(p + 4), 1);
    return b && !IsBadReadPtr(b, 0x3f0) && *(DWORD *)b == 0x718840 && aim_weapon(*(int *)(b + 0xf8)) ? b : NULL;
}
/* pulsada, con el juego delante y sin menus ni consola (las mismas dos banderas que mira 0x622310) */
static int aim_held(void)
{
    DWORD pid = 0;
    HWND fg;
    if (!(GetAsyncKeyState(g_aimKey) & 0x8000) || *(BYTE *)0x78a8e0 || *(BYTE *)0x7adb1e) return 0;
    fg = GetForegroundWindow();
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}
/* la tecla de la mira del juego (accion 0x10) es la misma que la del trainer? */
static int aim_same_key(BYTE *p)
{
    int *bind = *(int **)(p + 0x30), k = g_aimKey;
    k = k >= 'A' && k <= 'Z' ? k + 32 : k == VK_SPACE || (k >= '0' && k <= '9') ? k : 0x100 + k;
    return bind && !IsBadReadPtr(bind, 0x44) && bind[0x10] == k;
}
static void aim_tick(BYTE *p)
{
    BYTE *b;
    if (local_at(0) != p) return;
    b = aim_body(p);
    g_aimNow = b && aim_held()
            && *(int *)(b + 0xfc) < 2 && *(int *)(b + 0x180) == 999 && *(int *)(b + 0x188) == 999 && *(int *)(p + 0x1ac) == 0
            && !b[0x3d4];
    if (g_aimNow) ((void (__thiscall *)(void *, int))0x561be0)(p, 1);   /* 1 = el arma; 0 = lo de la otra mano, y no dispararia */
}
/* si las dos teclas coinciden, la de la mira no cambia de arma ni saca los prismaticos con estas armas (llamadas de 0x5694a7 y 0x5694bf) */
static char __thiscall hkAimKeyA(BYTE *p, int k) { return aim_same_key(p) && aim_body(p) ? 0 : ((char (__thiscall *)(void *, int))0x5642c0)(p, k); }
static char __thiscall hkAimKeyB(BYTE *p, int k) { return aim_same_key(p) && aim_body(p) ? 0 : ((char (__thiscall *)(void *, int))0x5642a0)(p, k); }
static int lean_ctrl(void)
{
    return g_leanOn && !g_ncOn[0] && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && !((PFN_CHEAT)0x60d650)();
}
/* A y D no andan de lado mientras se pulsa Ctrl (llamadas de 0x59daf6 y 0x59db05) */
static char __cdecl hkSide(int code)
{
    if (lean_ctrl()) return 0;
    return ((char (__cdecl *)(int))0x622310)(code);
}
/* fase de la animacion: 1 saliendo, 2 fuera, 3 volviendo; *side = -1 izquierda, 1 derecha. 0 = no es de asomarse */
static int lean_phase(int id, int *side)
{
    int k = id >= 0x74 && id <= 0x79 ? id - 0x74 : id >= 0xe4 && id <= 0xe9 ? id - 0xe4 : -1;
    if (k < 0) return 0;
    *side = k < 3 ? -1 : 1;
    return k % 3 + 1;
}
static int lean_anim_ok(int id)
{
    DWORD i = 0, h = ((DWORD (__cdecl *)(int))0x5e0480)(id);
    return h && ((char (__thiscall *)(void *, DWORD, int, DWORD *))0x404090)(*(void **)0x77bde0, h, 0, &i) != 0;
}
/* recorrido de la animacion hasta el instante t (0 a 1): out[0] hacia la derecha, out[1] hacia delante */
static void lean_root(int id, float t, float *out)
{
    DWORD i = 0, h = ((DWORD (__cdecl *)(int))0x5e0480)(id);
    float v[3] = {0, 0, 0};
    void *a;
    out[0] = out[1] = 0.f;
    if (!((char (__thiscall *)(void *, DWORD, int, DWORD *))0x404090)(*(void **)0x77bde0, h, 0, &i) || i >= 1024) return;
    a = ((void **)0x77add8)[i];
    if (!a || !((char (__thiscall *)(void *, float, float *))0x433f40)(a, t, v)) return;
    if (v[0] > -2.f && v[0] < 2.f && v[2] > -2.f && v[2] < 2.f) { out[0] = v[0]; out[1] = v[2]; }
}
/* cuanto se puede mover hacia ese lado (dx, dz) desde q: sin pared (con el radio del cuerpo) y con suelo debajo */
static float lean_room(const float *q, float dx, float dz, int crouch)
{
    static const float hs[3] = {0.45f, 0.9f, 1.45f};
    float d = 1.3f, e;
    int i;
    for (i = 0; i < (crouch ? 2 : 3); i++) {
        e = ray_dist(q[0], q[1] - hs[i], q[2], dx, 0.f, dz, 1.3f, 1);
        if (e < d) d = e;
    }
    d -= 0.35f;
    if (d > 0.75f) d = 0.75f;
    while (d > 0.05f && ray_dist(q[0] + dx * d, q[1] - 0.5f, q[2] + dz * d, 0.f, 1.f, 0.f, 1.f, 1) > 0.99f) d -= 0.15f;
    return d > 0.05f ? d : 0.f;
}
static void lean_tick(BYTE *p)
{
    static LARGE_INTEGER last, hz;
    LARGE_INTEGER now;
    BYTE *b, *vb, *q, *nd, *inst;
    int *bind = *(int **)(p + 0x30), left, right, want = 0, side = 0, ph, st;
    char (__cdecl *held)(int) = (char (__cdecl *)(int))0x622310;
    float (__thiscall *axis)(void *, int) = (float (__thiscall *)(void *, int))0x564300;
    const float *m;
    float dt, t, R[2], F[2], n[2] = {0, 0}, v[2], l;
    if (local_at(0) != p) return;
    if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&now);
    dt = (float)(now.QuadPart - last.QuadPart) / (float)hz.QuadPart;
    last = now;
    if (!(dt < 0.1f)) dt = 0.1f;
    b = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a390, *(DWORD *)(p + 4), 1);
    nd = body_of_player(0);
    if (!b || IsBadReadPtr(b, 0x3f0) || *(DWORD *)b != 0x718840 || !nd || !bind || IsBadReadPtr(bind, 0x20)) { g_lean.b = NULL; return; }
    if (g_lean.b != b) { memset(&g_lean, 0, sizeof g_lean); g_lean.b = b; }
    g_lean.tick = GetTickCount();
    vb = *(BYTE **)(b + 4);
    q = b + *(int *)(vb + 4) + 4;
    m = ((const float *(__thiscall *)(void *, int))(*(DWORD **)q)[4])(q, 1);
    l = sqrtf(m[0] * m[0] + m[6] * m[6]);
    if (!(l > 0.1f)) return;
    R[0] = m[0] / l; R[1] = m[6] / l;
    F[0] = m[2] * l; F[1] = m[8] * l;
    left = right = 0;
    st = *(int *)(b + 0xfc);
    /* de pie o agachado, sin nada montado (ametralladora fija, vehiculo) */
    if (lean_ctrl() && (st == 0 || st == 1) && *(int *)(b + 0x180) == 999 && *(int *)(b + 0x188) == 999) {
        left = held(bind[6]) != 0; right = held(bind[7]) != 0;
    }
    if (left != right) want = left ? 0x10 : 0x20;
    g_lean.moving = held(bind[4]) || held(bind[5]) || fabsf(axis(p, 2)) > 0.2f || fabsf(axis(p, 3)) > 0.2f
                 || (!lean_ctrl() && (held(bind[6]) || held(bind[7])));
    if (g_lean.moving) want = 0;
    ph = lean_phase(*(int *)(b + 0x38), &side);
    if (!ph && g_lean.off[0] == 0.f && g_lean.off[1] == 0.f) { memcpy(g_lean.r, R, sizeof R); memcpy(g_lean.f, F, sizeof F); }
    if (want && (!ph || side != (want == 0x10 ? -1 : 1))) {   /* sitio a ese lado, contando desde el punto de partida */
        const float *q = (const float *)(nd + 8);
        float o[3] = {q[0] - g_lean.off[0], q[1], q[2] - g_lean.off[1]}, k = want == 0x10 ? -1.f : 1.f;
        float c = lean_room(o, g_lean.r[0] * k, g_lean.r[1] * k, st == 1);
        g_lean.cap[want == 0x20] = c;
        if (c < 0.2f) want = 0;   /* pared pegada o vacio */
    }
    if (want && !ph) {
        int id = (st == 1 ? 0xe4 : 0x74) + (want == 0x10 ? 0 : 3);
        if (!lean_anim_ok(id) || !lean_anim_ok(id + 1) || !lean_anim_ok(id + 2)) want = 0;
    }
    if (want && !g_lean.want) logr(want == 0x10 ? "asomarse: izquierda, sitio %d cm" : "asomarse: derecha, sitio %d cm", (int)(g_lean.cap[want == 0x20] * 100.f));
    g_lean.want = want;
    /* donde deberia estar segun la animacion; la de volver acaba siempre en el punto de partida */
    inst = *(BYTE **)(b + 0x34);
    if (ph && inst && !IsBadReadPtr(inst, 0x40)) {
        int id = *(int *)(b + 0x38);
        float x[2], k;
        t = *(float *)(inst + 0x1c);
        if (!(t > 0.f)) t = 0.f; else if (t > 1.f) t = 1.f;
        if (ph == 1) lean_root(id, t, x);
        else if (ph == 2) lean_root(id - 1, 1.f, x);
        else { lean_root(id, t, x); lean_root(id, 1.f, v); x[0] -= v[0]; x[1] -= v[1]; }
        lean_root((st == 1 ? 0xe4 : 0x74) + (side < 0 ? 0 : 3), 1.f, v);
        k = fabsf(v[0]) > g_lean.cap[side > 0] ? g_lean.cap[side > 0] / fabsf(v[0]) : 1.f;
        n[0] = (g_lean.r[0] * x[0] + g_lean.f[0] * x[1]) * k;
        n[1] = (g_lean.r[1] * x[0] + g_lean.f[1] * x[1]) * k;
    } else if (g_lean.moving || fabsf(g_lean.off[0]) + fabsf(g_lean.off[1]) > 0.15f) {   /* echo a andar asomado: se queda donde esta */
        g_lean.off[0] = g_lean.off[1] = 0.f;
        return;
    }
    v[0] = n[0] - g_lean.off[0]; v[1] = n[1] - g_lean.off[1];
    l = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (l > 1e-5f) {
        float k = l > 4.f * dt ? 4.f * dt / l : 1.f, to[3];
        memcpy(to, nd + 8, 12);
        to[0] += v[0] * k; to[2] += v[1] * k;
        g_lean.off[0] += v[0] * k; g_lean.off[1] += v[1] * k;
        ((void (__thiscall *)(void *, float *))0x40dae0)(nd, to);
    }
}
/* antes de elegir la animacion de los brazos (0x534880, llamada de 0x536031) */
static void __thiscall hkUpper(BYTE *b, DWORD x, DWORD y)
{
    if (b == g_lean.b) {
        if (g_aimNow && GetTickCount() - g_lean.tick < 500) { b[0x2ee] |= 0x10; g_aimBit = 1; }
        else if (g_aimBit) { b[0x2ee] &= ~0x10; g_aimBit = 0; }
    }
    ((void (__thiscall *)(void *, DWORD, DWORD))0x534880)(b, x, y);
}
/* en lugar de 0x52fc10 (llamada de 0x5362d4): 1 = la animacion la lleva el asomarse */
static char g_leanBusy;
static char __thiscall hkLeanBody(BYTE *b)
{
    BYTE *inst;
    int cur, side = 0, ph, done, rev, id, dir;
    DWORD f;
    float t;
    void (__thiscall *play)(void *, int, int, int, int, float, float, int) =
        (void (__thiscall *)(void *, int, int, int, int, float, float, int))0x52e840;
    if (b != g_lean.b || GetTickCount() - g_lean.tick > 500) return ((char (__thiscall *)(void *))0x52fc10)(b);
    g_leanBusy = 0;
    inst = *(BYTE **)(b + 0x34);
    cur = *(int *)(b + 0x38);
    ph = lean_phase(cur, &side);
    /* quieto con la pose de cadera: a la postura normal, que es la que casa con el arma al hombro */
    if (inst && g_aimBit && (cur == 0x1ae || cur == 0x1af) && !g_lean.want) play(b, cur == 0x1ae ? 0 : 0x89, 1, 0, 1, 0.2f, -1.f, 0);
    if (!inst || (!ph && !g_lean.want) || g_lean.moving || *(int *)(b + 0xfc) > 1) return 0;   /* andar o tumbarse lo corta */
    done = *(DWORD *)(inst + 0x3c) >> 9 & 1;
    rev = ph && *(BYTE *)(b + 0x3c);
    dir = side < 0 ? 0x10 : 0x20;
    t = *(float *)(inst + 0x1c);
    /* se suelta a medio salir: vuelve marcha atras desde donde esta. El juego no sabe empezar ahi, se le pone el punto */
    if (ph == 1 && !rev && !done && g_lean.want != dir && t > 0.f && t < 1.f) {
        play(b, cur, 0, 1, 1, 0.2f, -1.f, 0);
        *(float *)(inst + 0x1c) = *(float *)(inst + 0x24) = t;
        return g_leanBusy = 1;
    }
    if (rev) {
        if (g_lean.want == dir) { play(b, cur, 0, 0, 1, 0.2f, t > 0.f && t < 1.f ? t : 0.f, 0); return g_leanBusy = 1; }   /* se arrepiente */
        if (!done && t > 0.02f) return g_leanBusy = 1;
        if (!g_lean.want) return 0;
        ph = 0;   /* ya en su sitio: al otro lado */
    }
    f = ((DWORD (__cdecl *)(int, int, int, int))0x5e0f40)(ph ? cur : -1, 0, done, g_lean.want);
    if (!f) return 0;
    id = ((int (__cdecl *)(int, int, int, int, DWORD))0x5e1a50)(0xe, *(int *)(b + 0xfc), *(int *)(b + 0xf8), *(int *)(b + 0xf4), f);
    if (id < 0 || !lean_anim_ok(id)) return 0;
    play(b, id, ((char (__cdecl *)(int))0x5e0cf0)(id), ((char (__cdecl *)(int, DWORD))0x5e0bd0)(id, f), 1, 0.2f, -1.f, 0);
    return g_leanBusy = 1;
}
/* en lugar del metodo +0x44 (0x5362dd): 0 = no elegir otra animacion este fotograma */
static char __thiscall hkLeanSkip(BYTE *b)
{
    if (b == g_lean.b && g_leanBusy) return 0;
    return ((char (__thiscall *)(void *))(*(DWORD **)b)[0x44 / 4])(b);
}
/* ---- Fallo del juego: cuerpos sin fisica tras borrar muchos NPC ----
 * El motor guarda los cuerpos fisicos en cajones de 64 (0x75ead0: elementos, indices, capacidad, siguiente; ocupados en
 * indices +0xc) y los mueve uno a uno (0x634af0). La funcion que pasa al siguiente (0x635250) solo salta UN cajon: si esta
 * vacio, da el recorrido por acabado, y el jugador y los NPC de los cajones de detras se quedan clavados. La campana nunca
 * vacia un cajon intermedio; borrar cientos de NPC, si. Se cambian las tres copias (cuerpos de 0xb0, 0x64 y 0x58 bytes) */
static void pool_next(int *it, int size)
{
    if (--it[3] < 0)
        do {
            int *c = (int *)((int *)it[1])[3];
            it[1] = (int)c;
            if (!c) return;   /* it[3] < 0: fin */
            it[2] = c[1];
            it[3] = ((int *)c[1])[3] - 1;
        } while (it[3] < 0);
    it[4] = ((int *)((int *)it[2])[1])[it[3]];
    it[5] = *(int *)it[1] + it[4] * size;
}
static void __thiscall pool_next_b0(int *it) { pool_next(it, 0xb0); }
static void __thiscall pool_next_64(int *it) { pool_next(it, 0x64); }
static void __thiscall pool_next_58(int *it) { pool_next(it, 0x58); }
static void pool_init(void)
{
    static const BYTE e[0x20] = {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x0c, 0x49, 0x8b, 0xc1, 0x85, 0xc0, 0x89, 0x4e, 0x0c, 0x7d, 0x28,
                                 0x8b, 0x46, 0x04, 0x8b, 0x40, 0x0c, 0x85, 0xc0, 0x89, 0x46, 0x04, 0x74, 0x14, 0x8b, 0x40, 0x04};
    static const struct { DWORD at; void *fn; } h[] = {
        {0x635250, (void *)pool_next_b0}, {0x635340, (void *)pool_next_64}, {0x635430, (void *)pool_next_58}};
    DWORD old;
    int i;
    for (i = 0; i < 3; i++) {
        BYTE *a = (BYTE *)h[i].at;
        if (IsBadReadPtr(a, sizeof e) || memcmp(a, e, sizeof e)) { logr("cuerpos: no coincide %x", (int)h[i].at); continue; }
        VirtualProtect(a, 5, PAGE_EXECUTE_READWRITE, &old);
        a[0] = 0xe9; *(DWORD *)(a + 1) = (DWORD)h[i].fn - (DWORD)(a + 5);
        VirtualProtect(a, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), a, 5);
    }
}
static void lean_init(const char *ini)
{
    static const struct { DWORD at, to; void *fn; } h[] = {
        {0x5362d4, 0x52fc10, (void *)hkLeanBody},
        {0x59daf6, 0x622310, (void *)hkSide}, {0x59db05, 0x622310, (void *)hkSide},
        {0x536031, 0x534880, (void *)hkUpper}, {0x5694a7, 0x5642c0, (void *)hkAimKeyA}, {0x5694bf, 0x5642a0, (void *)hkAimKeyB}};
    static const BYTE e[7] = {0x8b, 0x06, 0x8b, 0xce, 0xff, 0x50, 0x44};
    BYTE *c = (BYTE *)0x5362dd;
    DWORD old;
    int i, ok = !IsBadReadPtr(c, 7) && !memcmp(c, e, 7);
    for (i = 0; i < 6; i++) {
        BYTE *a = (BYTE *)h[i].at;
        if (IsBadReadPtr(a, 5) || a[0] != 0xe8 || (DWORD)(a + 5) + *(DWORD *)(a + 1) != h[i].to) ok = 0;
    }
    if (!ok) { g_leanOn = g_aimOn = 0; logr("asomarse: el exe no coincide (%d)", 0); return; }
    g_leanOn = GetPrivateProfileIntA("Trucos", "Asomarse", 1, ini) != 0;
    g_aimOn = GetPrivateProfileIntA("Trucos", "ApuntarAlHombro", 1, ini) != 0;
    g_aimKey = GetPrivateProfileIntA("Trucos", "TeclaHombro", VK_SPACE, ini);
    if (g_aimKey < 1 || g_aimKey > 254) g_aimKey = VK_SPACE;
    for (i = 0; i < 6; i++) {
        BYTE *a = (BYTE *)h[i].at;
        VirtualProtect(a, 5, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(a + 1) = (DWORD)h[i].fn - (DWORD)(a + 5);
        VirtualProtect(a, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), a, 5);
    }
    VirtualProtect(c, 7, PAGE_EXECUTE_READWRITE, &old);
    c[0] = 0x8b; c[1] = 0xce; c[2] = 0xe8;   /* mov ecx, esi; call hkLeanSkip */
    *(DWORD *)(c + 3) = (DWORD)hkLeanSkip - (DWORD)(c + 7);
    VirtualProtect(c, 7, old, &old);
    FlushInstructionCache(GetCurrentProcess(), c, 7);
}
/* sitio para un aliado: anillos cada 1,2 m desde 2 m, primero a los lados, luego atras y delante; libre, a la vista del
 * jugador (sin pared en medio) y donde quepa entero. "rx, rz": la derecha del jugador. 0 = no hay sitio */
static int ra_place(const float *me, float rx, float rz, float *out)
{
    int ring;
    occ_scan();
    g_rays = 0;
    for (ring = 0; ring < 24; ring++) {
        float rad = 2.f + 1.2f * ring;
        int n = (int)(6.2832f * rad / 1.2f), k;
        for (k = 0; k < n; k++) {
            /* 0 y 1 = los lados; despues se van abriendo hacia atras y hacia delante */
            float ang = (float)(k / 4) * (6.2832f / n), c = cosf(ang) * rad, sn = sinf(ang) * rad, x, z, dx, dz;
            if (k / 4 > n / 4) break;
            if (k & 1) c = -c;
            if (!(k & 2)) sn = -sn;   /* detras primero */
            dx = rx * c - rz * sn; dz = rz * c + rx * sn;
            x = me[0] + dx; z = me[2] + dz;
            if (!occ_free(x, me[1], z)) continue;
            if (g_rays > 4000) return 0;
            if (ray_dist(me[0], me[1] - 1.4f, me[2], dx, 0.f, dz, rad, 1) < rad - 0.01f) continue;
            if (ray_dist(me[0], me[1] - 0.6f, me[2], dx, 0.f, dz, rad, 1) < rad - 0.01f) continue;
            if (!body_fits(x, me[1], z, &out[1])) continue;
            out[0] = x; out[2] = z;
            return 1;
        }
    }
    return 0;
}
/* los que quedan metidos unos en otros (menos de 0,56 m entre centros; cada uno mide 0,3 de radio) no se pueden mover: se
 * separan poco a poco, sin meterlos en una pared. Tambien se apartan del jugador */
static void ra_unstick(BYTE **nd, int n, int np)   /* los "np" primeros son jugadores: no se mueven */
{
    int i, j, moved = 0;
    for (i = np; i < n && moved < 60; i++)
        for (j = 0; j < i; j++) {
            float *a = (float *)(nd[j] + 8), *b = (float *)(nd[i] + 8), dx = b[0] - a[0], dz = b[2] - a[2], d, st, to[3];
            if (dx > 0.56f || dx < -0.56f || dz > 0.56f || dz < -0.56f || b[1] - a[1] > 1.2f || a[1] - b[1] > 1.2f) continue;
            d = sqrtf(dx * dx + dz * dz);
            if (d >= 0.56f) continue;
            if (d < 0.02f) { dx = cosf(i * 2.4f); dz = sinf(i * 2.4f); } else { dx /= d; dz /= d; }
            st = 0.64f - d; if (st > 0.2f) st = 0.2f;
            if (ray_dist(b[0], b[1] - 0.8f, b[2], dx, 0.f, dz, 0.8f, 1) < st + 0.4f) {   /* pared: por el lado */
                float t = dx; dx = -dz; dz = t;
                if (ray_dist(b[0], b[1] - 0.8f, b[2], dx, 0.f, dz, 0.8f, 1) < st + 0.4f) continue;
            }
            to[0] = b[0] + dx * st; to[1] = b[1]; to[2] = b[2] + dz * st;
            ((void (__thiscall *)(void *, float *))0x40dae0)(nd[i], to);
            moved++;
            break;
        }
}
/* a un inmortal un canonazo lo puede meter bajo el suelo, y entonces cae para siempre (la Y crece hacia abajo; velocidad
 * vertical en +0x68 del cuerpo fisico): se le devuelve junto al jugador, quieto */
static void ra_land(BYTE *o, int i)
{
    BYTE *vb = *(BYTE **)(o + 4), *nd, *me = body_of_player(sel_player());
    float to[3], p[3];
    if (!me || !vb || IsBadReadPtr(vb, 12)) return;
    nd = *(BYTE **)(o + *(int *)(vb + 8) + 0x10);
    if (!nd || IsBadWritePtr(nd, 0x70) || *(DWORD *)nd != 0x738318) return;
    if (!(*(float *)(nd + 0xc) > *(float *)(me + 0xc) + 8.f) || !(*(float *)(nd + 0x68) > 12.f)) return;
    memcpy(p, me + 8, 12);
    if (!ra_place(p, 1.f, 0.f, to)) return;   /* ya habra sitio en la siguiente vuelta */
    memset(nd + 0x54, 0, 0x1c);
    ((void (__thiscall *)(void *, float *))0x40dae0)(nd, to);
    logr("aliado: caia al vacio y se le devuelve, guid %d", g_raGuid[i]);
}
/* todos los creados nacen con granadas de fragmentacion (tipo 10), lleven el arma que lleven: metodo +0x10 de su sistema
 * de armas (0x519e60: tipo, cantidad, -1, 0). La IA las lanza sola (0x5c95f0) de 18 a 41 m, si no hay companeros cerca del
 * blanco y su IA +0x158 pasa de 3 (la plantilla lleva 50) */
#define N_GREN 5
static BYTE g_raGren[N_SLOT];
static void ra_grenades(BYTE *o, int i)
{
    BYTE *ws = *(BYTE **)(o + 0x1e8);
    if (g_raGren[i] || !ws || IsBadWritePtr(ws, 0xc0) || *(DWORD *)ws != 0x70e028) return;
    if (*(WORD *)(ws + 0xc + 10 * 2) < N_GREN)
        ((void (__thiscall *)(void *, int, int, int, int))(*(void ***)ws)[0x10 / 4])(ws, 10, N_GREN - *(WORD *)(ws + 0xc + 10 * 2), -1, 0);
    g_raGren[i] = *(WORD *)(ws + 0xc + 10 * 2) >= N_GREN;
    if (g_raGren[i]) logr("aliado: con granadas, guid %d", g_raGuid[i]);
}
static BYTE *body_of(BYTE *ai);
static void hunt_tick(BYTE *o, int i, DWORD now);
static void ra_tick(void)
{
    static DWORD last;
    DWORD now = GetTickCount();
    static BYTE *nd[N_SLOT + 2];
    int i, any = 0, nn = 0, np;
    if (now - last < 200) return;
    last = now;
    fol_tick();
    for (i = 0; i < 2; i++) { BYTE *b = body_of_player(i); if (b && !IsBadWritePtr(b, 0x70)) nd[nn++] = b; }
    np = nn;
    for (i = 0; i < N_SLOT; i++) {
        BYTE *o = ra_mine(i);
        float *hp;
        if (!o || !(hp = npc_hp(o)) || *hp <= 0.f) continue;
        any = 1;
        ra_land(o, i);
        {
            BYTE *vb = *(BYTE **)(o + 4), *b = *(BYTE **)(o + *(int *)(vb + 8) + 0x10);
            if (b && !IsBadWritePtr(b, 0x70) && *(DWORD *)b == 0x738318) nd[nn++] = b;
        }
        /* equipo 1 en la IA (+8) y en el cuerpo (+0x10): los civiles nacen neutrales */
        if (*(int *)(o + 8) != 1) { logr("aliado: del equipo %d al 1", *(int *)(o + 8)); *(int *)(o + 8) = 1; }
        if (now - g_raBorn[i] < 5000 || g_raSide[i] != g_raGuid[i]) {
            BYTE *bd = body_of(o);
            if (bd) { *(int *)(bd + 0x10) = 1; if (now - g_raBorn[i] >= 1000) g_raSide[i] = g_raGuid[i]; }
        }
        {
            int aim = g_raAim;
            BYTE *w = *(BYTE **)(o + 0x1e8);
            int rocket = w && !IsBadReadPtr(w, 0xc0) && *(DWORD *)w == 0x70e028 && *(WORD *)(w + 0xc + 29 * 2);
            *(int *)(o + 0xd4) = aim > 3 ? 3 : aim;   /* el juego solo conoce 0..3; la 4 la completa hkSpread */
            memcpy(o + 0xc0, g_aimMiss[aim], sizeof g_aimMiss[aim]);
            *(int *)(o + 0xd8) = aim >= 3 ? 130 : 100;
            /* vista: 90 m * raiz(+0xdc / 100) (0x5b51c3); con 1600 ven a 360 m */
            *(int *)(o + 0xdc) = aim >= 3 || rocket ? 1600 : 100;
        }
        if (g_raImmortal) *hp = 100000.f;
        else if (*hp > 100.f) *hp = 100.f;
        /* Panzerschreck: la IA (0x5d1330) solo lo elige con cohetes (tipo 38, 0x511720(29)) y a mas de 40 m, o 25 si es un
         * vehiculo; mas cerca se queda con las manos vacias. Se le repone municion y, si no tiene nada en la mano, se le
         * hace empunarlo con lo mismo que usa la IA: 0x519730(sistema de armas, tipo, 0) */
        {
            BYTE *ws = *(BYTE **)(o + 0x1e8);
            if (ws && !IsBadWritePtr(ws, 0xc0) && *(DWORD *)ws == 0x70e028 && *(WORD *)(ws + 0xc + 29 * 2)
                && GetTickCount() - g_raBorn[i] > 1500) {
                if (*(WORD *)(ws + 0xc + 38 * 2) < 20) *(WORD *)(ws + 0xc + 38 * 2) = 99;
                /* el arma se recarga sola en unos 3 s (0x5162a0). Esto es solo un respaldo: si a los 4 s sigue
                 * vacia, se le pone otro cohete: +0x18 cargados, +0x14 estado (5 vacia, 0 lista) */
                {
                    int h, empty = 0;
                    for (h = 0; h < 2; h++) {
                        BYTE *q = *(BYTE **)(ws + 0x60 + 4 * h);
                        if (!q || IsBadWritePtr(q, 0x20) || *(DWORD *)q != 0x70baa0 || *(int *)(q + 0xc) != 29 || *(int *)(q + 0x18) > 0) continue;
                        empty = 1;
                        if (!g_raEmpty[i]) { g_raEmpty[i] = now | 1; break; }
                        if (now - g_raEmpty[i] < 4000) break;
                        *(int *)(q + 0x18) = 1;
                        if (*(int *)(q + 0x14) == 5) { *(int *)(q + 0x14) = 0; *(float *)(q + 0x1c) = 0.f; }
                        if (*(WORD *)(ws + 0xc + 38 * 2)) --*(WORD *)(ws + 0xc + 38 * 2);
                        logr("aliado: Panzerschreck recargado, guid %d", g_raGuid[i]);
                        empty = 0;
                        break;
                    }
                    if (!empty) g_raEmpty[i] = 0;
                }
                if (((int (__thiscall *)(void *, int))0x513f90)(ws + 0x5c, 2) == 35 && now - g_raDraw[i] > 1500) {
                    g_raDraw[i] = now;
                    ((void (__thiscall *)(void *, int, int))0x519730)(ws, 29, 0);
                }
            }
        }
        if (now - g_raBorn[i] >= 1000) ra_grenades(o, i);
        npc_follow(o, g_raLead[i], g_raBorn[i]);
        if (g_raStay[i] && now - g_raBorn[i] >= 1000 && __sync_lock_test_and_set(&g_raStay[i], 0) && g_raLead[i] == LEAD_STAY) npc_stay(o);
        if (g_raHunt && g_raLead[i] == LEAD_FREE && now - g_raBorn[i] >= 3000) hunt_tick(o, i, now);
    }
    ra_unstick(nd, nn, np);
    g_vehNear = any ? 12.f : 20.f; g_vehFar = any ? 12.f : 25.f;
}
static void ra_init(void)
{
    char p[MAX_PATH];
    FILE *f;
    snprintf(p, sizeof p, "%sresearch\\modelos\\aliado.ent", g_dir);
    f = fopen(p, "rb");
    if (!f) return;
    g_raTplOk = fread(g_raTpl, 1, sizeof g_raTpl, f) == sizeof g_raTpl && !memcmp(g_raTpl, "ENTI", 4)
             && *(DWORD *)(g_raTpl + 4) == 804 && *(WORD *)(g_raTpl + 20) == 0x8001 && *(DWORD *)(g_raTpl + 24) == 3;
    fclose(f);
}
/* ---- Generar enemigos ----
 * Alemanes (bando 2) y rusos/NKVD (3) como los del juego: mismo tipo de soldado, accesorios y puntos de aparicion.
 * enemigos.dat (de extraer_modelos.exe @enemigos) lleva una ficha ENTI de ejemplo de cada bando y, por cada soldado y cada
 * punto de reaparicion del juego, su nivel, uniforme, posicion y giro. */
#pragma pack(push, 1)
typedef struct { char lv[12]; BYTE side, respawn; WORD type; DWORD acc[5]; float pos[3], rot[4]; } SOLD;
#pragma pack(pop)
static SOLD *g_sold;
static int g_soldN;
static BYTE g_enTpl[2][804];
static DWORD g_enGuid[N_EN], g_enBorn[N_EN];
static BYTE g_enWant[N_EN];   /* accesorios por comprobar en su cuerpo: 1 gorro, 2 mochila, 4 y 8 bolsas */
static int g_enType[N_EN], g_enSide[N_EN];
static volatile LONG g_enReq[2], g_enDel;   /* pedidos de alemanes y de rusos; borrar todos */
static volatile int g_enSel, g_enBatch = 5, g_enAim = 1, g_enHunt = 1;   /* bando: 0 alemanes, 1 rusos, 2 los dos */
static volatile int g_enGone = 5;   /* segundos hasta retirar a un caido creado aqui, aliado o enemigo (made_tick); 0 = nunca */
static int en_index(int guid)
{
    int i;
    if (guid) for (i = 0; i < N_EN; i++) if (g_enGuid[i] == (DWORD)guid) return i;
    return -1;
}
static BYTE *en_mine(int i)
{
    BYTE *o = g_enGuid[i] ? npc_by_guid(g_enGuid[i]) : NULL;
    return o && *(int *)(o + 0x178) == g_enType[i] && *(int *)(o + 8) == g_enSide[i] ? o : NULL;
}
static int en_alive(void)
{
    int i, n = 0;
    for (i = 0; i < N_EN; i++) {
        BYTE *o = en_mine(i);
        float *hp = o ? npc_hp(o) : NULL;
        if (hp && *hp > 0.f) n++;
    }
    return n;
}
static void en_init(const char *ini)
{
    char p[MAX_PATH];
    DWORD h[4];
    FILE *f;
    g_enGone = GetPrivateProfileIntA("Enemigos", "RetirarCaidos", 5, ini);
    if (g_enGone < 0 || g_enGone > 600) g_enGone = 5;
    if (!GetPrivateProfileIntA("Enemigos", "Activado", 1, ini)) return;
    snprintf(p, sizeof p, "%sresearch\\modelos\\enemigos.dat", g_dir);
    f = fopen(p, "rb");
    if (!f) return;
    if (fread(h, 1, sizeof h, f) == sizeof h && h[0] == 0x4e454553 && h[1] == 1 && h[2] == sizeof(SOLD) && h[3] > 0 && h[3] <= 8000
        && fread(g_enTpl, 1, sizeof g_enTpl, f) == sizeof g_enTpl && (g_sold = calloc(h[3], sizeof(SOLD)))
        && fread(g_sold, sizeof(SOLD), h[3], f) == h[3]) g_soldN = (int)h[3];
    fclose(f);
}
/* Punteria "imposible" y Panzerschreck de los aliados creados:
 * - 0x51ae60 (tabla 0x70e028 +0x50) da la dispersion de cada disparo de un NPC; a los nuestros con la 4 se les da casi 0.
 * - 0x5ca9b4: solo para lanzacohetes, antes de disparar pide turno (0x5b5990) para comprobar que nada tapa el tiro. A los
 *   nuestros no les hace falta turno, pero no disparan si el blanco esta a menos de 20 m (12 si es un vehiculo).
 * - 0x51a549: el juego compensa la caida del cohete, pero solo hasta unos 170 m; se sube a unos 465 */
static int ra_index(int guid)
{
    int i;
    if (guid) for (i = 0; i < N_SLOT; i++) if (g_raGuid[i] == guid) return i;
    return -1;
}
static float __thiscall hkSpread(BYTE *ws, float a)
{
    if ((g_raAim == 4 && ra_index(*(int *)(ws + 4)) >= 0) || (g_enAim == 4 && en_index(*(int *)(ws + 4)) >= 0)) return 0.0002f;
    return ((float (__thiscall *)(BYTE *, float))0x51ae60)(ws, a);
}
static int __cdecl hkRocketGate(int guid)
{
    int i = ra_index(guid);
    BYTE *o = i >= 0 ? ra_mine(i) : NULL;
    if (o) {
        BYTE *vb = *(BYTE **)(o + 4), *b = *(BYTE **)(o + *(int *)(vb + 8) + 0x10), *dir = *(BYTE **)(o + 0x1ec), *m, *t;
        if (b && !IsBadReadPtr(b, 0x20) && dir && !IsBadReadPtr(dir, 0x300) && (m = *(BYTE **)(dir + 0x2f8)) && !IsBadReadPtr(m, 0x24)) {
            float *p = (float *)(b + 8), *q = (float *)(m + 0xc), dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2], min = 20.f;
            t = ((BYTE *(__thiscall *)(void *, int, int))0x464d00)((void *)0x75a354, *(int *)m, 1);
            if (t && ((char (__thiscall *)(void *))(*(void ***)t)[0x2c / 4])(t)) min = 12.f;
            return dx * dx + dy * dy + dz * dz >= min * min;
        }
    }
    return ((char (__cdecl *)(int))0x5b5990)(guid) != 0;
}
static float g_rocketSin = 0.95f;
/* ---- Los aliados libres salen a cazar ----
 * El juego tiene "rastreadores expertos" (IA +0xe8; Reichstag, Exfiltrate the Square, Nordsig): 0x5cfe20 les da como blanco
 * a un jugador aunque no lo vean, con un candidato de tipo 8 (0x5cfca0). Solo busca gente del equipo 1, asi que a los
 * aliados no les vale; aqui se les da el mismo candidato con el enemigo vivo mas cercano. Va detras de la eleccion normal
 * (llamada de 0x5d0a81) y solo si no ven (9) ni recuerdan (7) a nadie.
 * Selector: +0 tipo, +4 guid, +8 candidato, +0x2c su dueno, +0x30 puntos. Candidato (0x24 bytes): +0 guid, +4 hora,
 * +0xc posicion, +0x1c tipo, +0x20 bit 0 valido */
static DWORD g_huGuid[N_ALL], g_huSince[N_ALL], g_huBad[N_ALL], g_huStill[N_ALL];
static float g_huPos[N_ALL][3];
/* un jugador como blanco de los enemigos: vivo y sin el truco de invisible (0x5cffda mira los mismos dos bits) */
static BYTE *hunt_player(DWORD guid)
{
    BYTE *e = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, guid, 1);
    float *hp;
    if (!e || IsBadReadPtr(e, 0x240) || *(DWORD *)e != 0x7197f8 || (e[0x238] & 6) == 6) return NULL;
    return (hp = npc_hp(e)) && *hp > 0.f ? e : NULL;
}
static BYTE *hunt_ok(DWORD guid, int team)
{
    BYTE *e = guid ? npc_by_guid(guid) : NULL;
    float *hp;
    if (!e) {
        e = guid && team != 1 ? hunt_player(guid) : NULL;
        if (!e) return NULL;
    } else if ((*(DWORD *)(e + 0xc) & 1) || e[0x190] || !(hp = npc_hp(e)) || *hp <= 0.f) return NULL;
    return ((char (__thiscall *)(void *, int))0x57bad0)(e, team) ? e : NULL;
}
static BYTE *hunt_pick(BYTE *o, int i)
{
    DWORD *list = (DWORD *)0x75a35c, **bk = (DWORD **)list[0], now = GetTickCount();
    int team = *(int *)(o + 8), b, n = (int)list[1];
    DWORD got = 0;
    float me[3], p[3], d, best = 1e18f;
    BYTE *r = hunt_ok(g_huGuid[i], team);
    /* si en 60 s no ha dado con el, quiza no se puede llegar: a por otro */
    if (r && now - g_huSince[i] < 60000) return r;
    g_huBad[i] = r ? g_huGuid[i] : 0;
    g_huGuid[i] = 0; r = NULL;
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4) || !ent_pos(o, me)) return NULL;
    for (b = 0; b < n; b++) {
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *e = (BYTE *)node[0];
            if (!e || e == o || IsBadReadPtr(e, 0x328) || *(DWORD *)e != 0x714b98 || *(int *)(e + 8) == team) continue;
            if (*(DWORD *)(e + 0x324) == g_huBad[i] || !hunt_ok(*(DWORD *)(e + 0x324), team) || !ent_pos(e, p)) continue;
            d = (p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) + (p[2] - me[2]) * (p[2] - me[2]);
            if (d < best) { best = d; r = e; got = *(DWORD *)(e + 0x324); }
        }
    }
    for (b = 0; b < 2 && team != 1; b++) {   /* para los enemigos, tambien los jugadores */
        void *ws = wsys_of(b);
        DWORD guid = ws ? ((DWORD *)ws)[1] : 0;
        BYTE *e = guid && guid != g_huBad[i] ? hunt_ok(guid, team) : NULL;
        if (!e || !ent_pos(e, p)) continue;
        d = (p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) + (p[2] - me[2]) * (p[2] - me[2]);
        if (d < best) { best = d; r = e; got = guid; }
    }
    if (r) { g_huGuid[i] = got; g_huSince[i] = now; }
    return r;
}
static void __thiscall hkSelect(BYTE *sel)
{
    int i, t, guid = *(int *)(sel + 0x2c);
    BYTE *o, *e;
    ((void (__thiscall *)(void *))0x5d0310)(sel);
    if ((i = ra_index(guid)) >= 0) {
        if (!g_raHunt || g_raLead[i] != LEAD_FREE || GetTickCount() - g_raBorn[i] < 3000 || !(o = ra_mine(i))) return;
    } else if ((i = en_index(guid)) >= 0) {
        if (!g_enHunt || GetTickCount() - g_enBorn[i] < 3000 || !(o = en_mine(i))) return;
        i += N_SLOT;
    } else return;
    t = *(int *)sel;
    if (t == 9) g_huSince[i] = GetTickCount();   /* esta peleando: no cuenta como blanco imposible */
    if (t >= 7) return;
    if ((e = hunt_pick(o, i))) {
        union { DWORD u[9]; float f[9]; } c;
        memset(&c, 0, sizeof c);
        c.u[0] = g_huGuid[i];
        c.f[1] = *(float *)0x76833c - 1.f;
        if (!ent_pos(e, c.f + 3)) return;
        c.u[8] = 1;
        ((void (__thiscall *)(void *, int, void *))0x5cfca0)(sel, 8, &c);
    }
}
/* que no se quede parado con un enemigo por buscar: a alerta (tabla +0x14c) y a perseguirlo (0x5b9f20) */
static void hunt_tick(BYTE *o, int i, DWORD now)
{
    BYTE *dir = *(BYTE **)(o + 0x1ec), *t;
    int st = *(int *)(o + 0x2f8), sub;
    float p[3], dx, dz;
    if (!ent_pos(o, p)) return;
    dx = p[0] - g_huPos[i][0]; dz = p[2] - g_huPos[i][2];
    if (dx * dx + dz * dz > 1.f) { memcpy(g_huPos[i], p, 12); g_huStill[i] = now; return; }
    if (now - g_huStill[i] < 5000 || st < 0 || st > 2 || *(int *)(o + 0xf0) != 999) return;
    if (!dir || IsBadReadPtr(dir, 0x300) || !(t = *(BYTE **)(dir + 0x2f8)) || IsBadReadPtr(t, 0x24)) return;
    if (!(t[0x20] & 1) || *(int *)(t + 0x1c) != 8) return;
    if (((char (__thiscall *)(void *))(*(void ***)o)[0x148 / 4])(o)) return;   /* desarmado: el juego lo trata como civil */
    g_huStill[i] = now;
    if (st != 2) ((void (__thiscall *)(void *))(*(void ***)o)[0x14c / 4])(o);
    sub = *(int *)(o + 0x2fc);
    if (*(int *)(o + 0x2f8) == 2 && (sub <= 2 || sub == 0xa || sub == 0xb || sub == 0x10)) ((void (__thiscall *)(void *))0x5b9f20)(o);
}
static void hunt_init(void)
{
    BYTE *c = (BYTE *)0x5d0a81;
    DWORD old;
    if (IsBadReadPtr(c, 5) || c[0] != 0xe8 || (DWORD)(c + 5) + *(DWORD *)(c + 1) != 0x5d0310) { logr("cazar: no coincide %x", 0x5d0a81); return; }
    VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
    *(DWORD *)(c + 1) = (DWORD)hkSelect - (DWORD)(c + 5);
    VirtualProtect(c, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), c, 5);
}
static void rocket_init(void)
{
    BYTE *c = (BYTE *)0x5ca9b4, *f = (BYTE *)0x51a549, *k = (BYTE *)0x51a556;
    DWORD *v = (DWORD *)(0x70e028 + 0x50), old;
    if (!IsBadReadPtr(c, 5) && c[0] == 0xe8 && (DWORD)(c + 5) + *(DWORD *)(c + 1) == 0x5b5990) {
        VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(c + 1) = (DWORD)hkRocketGate - (DWORD)(c + 5);
        VirtualProtect(c, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 5);
    } else logr("cohetes: no coincide %x", 0x5ca9b4);
    if (!IsBadReadPtr(f, 0x20) && f[0] == 0xd8 && f[1] == 0x1d && *(DWORD *)(f + 2) == 0x70dc74 && *(DWORD *)(k + 4) == 0x3eaf1aa0) {
        VirtualProtect(f, 0x20, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(f + 2) = (DWORD)&g_rocketSin;
        *(float *)(k + 4) = g_rocketSin;
        VirtualProtect(f, 0x20, old, &old);
        FlushInstructionCache(GetCurrentProcess(), f, 0x20);
    } else logr("cohetes: no coincide %x", 0x51a549);
    if (!IsBadReadPtr(v, 4) && *v == 0x51ae60) {
        VirtualProtect(v, 4, PAGE_READWRITE, &old);
        *v = (DWORD)hkSpread;
        VirtualProtect(v, 4, old, &old);
    } else logr("punteria: no coincide %x", 0x70e078);
}
/* Los que siguen al jugador (0x5cc740, tambien los que se escoltan por mision) piden siempre la marcha 2 (trote) y copian
 * su postura. Velocidades en 0x75a97c[marcha * 3 + postura], en m/s de pie / agachado / tumbado: 2 = 3,6 / 3 / 1, 3 = 4 / 3,4 / 1,
 * 4 = 5,9 / 4,5 / 1. Aqui: a mas de 6 m corren de pie; mas cerca van a la 3 y, si el jugador se agacha, se agachan.
 * Peticion de camino (0x5d6160): +0 marcha, +4 postura, +0xc destino. [Seguir] Correr=0 lo deja como el original */
static int g_followRun = 1;
static int __thiscall hkFollowPath(BYTE *dir, int *req)
{
    BYTE *o = *(BYTE **)(dir + 0x3c), *b = o ? *(BYTE **)(o + *(int *)(*(BYTE **)(o + 4) + 8) + 0x10) : NULL;
    if (g_followRun && b) {
        float *p = (float *)(b + 8), *q = (float *)(req + 3), dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
        if (dx * dx + dy * dy + dz * dz > 36.f) { req[0] = 4; req[1] = 0; }
        else { req[0] = 3; if (req[1] > 1) req[1] = 1; }
    }
    return ((int (__thiscall *)(BYTE *, int *))0x5d6160)(dir, req);
}
/* 0x5d712e: con menos de 100 de vida el juego los mueve a la mitad de velocidad; a los que siguen a alguien (+0x2f0 distinto de
 * 999) no. Entra con eax = IA y ecx = desplazamiento del cuerpo; hay que dejar hecha la comparacion de la FPU */
static int g_noLimp __attribute__((used)) = 0;
static const float g_full __attribute__((used)) = 100.f;
/* Velocidad (director +0x90, ya calculada y con el tope de 5 m/s del juego; se rehace cada fotograma en 0x5d7010). A los
 * creados con el trainer y a los que siguen a alguien se les sube: a la carrera (marcha 4, de pie) hasta g_runMax, y un
 * 25 % mas si su lider esta a mas de 20 m; en las marchas 2 y 3, un 25 % mas. Si el juego ya los frenaba (girar, disparar
 * andando), se respeta. Ini: [Seguir] Velocidad, en m/s */
static float g_runMax = 7.f;
static float *body_pos(BYTE *o)
{
    BYTE *vb = *(BYTE **)(o + 4), *b = *(BYTE **)(o + *(int *)(vb + 8) + 0x10);
    return b ? (float *)(b + 8) : NULL;
}
void __cdecl __attribute__((used)) speed_fix(BYTE *dir, BYTE *o)
{
    float *v = (float *)(dir + 0x90), t;
    int gait = *(int *)(dir + 0x54), post = *(int *)(o + 0x180), lead = *(int *)(o + 0x2f0);
    if (!g_followRun || g_runMax <= 5.f || gait < 2 || gait > 4 || post > 1 || (lead == 999 && ra_index(*(int *)(o + 0x324)) < 0)) return;
    if (gait == 4 && !post) {
        if (*v < 4.f) return;
        t = g_runMax;
        if (lead != 999) {
            BYTE *l = ((BYTE *(__thiscall *)(void *, int, int))0x464d00)((void *)0x75a4e4, lead, 1);
            float *p = body_pos(o), *q = l ? body_pos(l) : NULL;
            if (p && q && (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]) > 400.f) t *= 1.25f;
        }
        *v = t;
    } else {
        t = *v * 1.25f;
        if (t > g_runMax) t = g_runMax;
        if (t > *v) *v = t;
    }
}
void hkLimp(void);
__asm__(".globl _hkLimp\n_hkLimp:\n"
        "pushl %edx\n pushl %ecx\n pushl %eax\n pushl %eax\n pushl %esi\n call _speed_fix\n addl $8, %esp\n popl %eax\n popl %ecx\n popl %edx\n"
        "cmpl $999, 0x2f0(%eax)\n je 1f\n cmpl $0, _g_noLimp\n je 1f\n"
        "flds _g_full\n jmp 2f\n"
        "1: flds 0x30(%ecx,%eax)\n"
        "2: fcomps 0x702120\n ret\n");
static void follow_init(void)
{
    static const BYTE limp[10] = {0xd9, 0x44, 0x01, 0x30, 0xd8, 0x1d, 0x20, 0x21, 0x70, 0x00};
    BYTE *l = (BYTE *)0x5d712e;
    static const DWORD at[2] = {0x5cc97f, 0x5cc9ee};
    int i;
    for (i = 0; i < 2; i++) {
        BYTE *c = (BYTE *)at[i];
        DWORD old;
        if (IsBadReadPtr(c, 5) || c[0] != 0xe8 || (DWORD)(c + 5) + *(DWORD *)(c + 1) != 0x5d6160) { logr("seguir: no coincide %x", at[i]); continue; }
        VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
        *(DWORD *)(c + 1) = (DWORD)hkFollowPath - (DWORD)(c + 5);
        VirtualProtect(c, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 5);
    }
    g_noLimp = g_followRun;
    if (IsBadReadPtr(l, 10) || memcmp(l, limp, 10)) logr("seguir: no coincide %x", 0x5d712e);
    else {
        DWORD old;
        VirtualProtect(l, 10, PAGE_EXECUTE_READWRITE, &old);
        l[0] = 0xe8;
        *(DWORD *)(l + 1) = (DWORD)hkLimp - (DWORD)(l + 5);
        memset(l + 5, 0x90, 5);
        VirtualProtect(l, 10, old, &old);
        FlushInstructionCache(GetCurrentProcess(), l, 10);
    }
}
/* prueba local en el coop en red (modo 4 en 0x7e33b0): [Red] Aliados=1 en el ini. Solo crea el anfitrion (0x804a14 =
 * servidor activo): los NPC son del servidor y a los demas les llega el cuerpo por la red. Los otros jugadores necesitan
 * los mismos modelos cargados */
static int g_netAllies;
static int net_coop(void) { return g_netAllies && *(DWORD *)0x7e33b0 == 4; }
/* aliados por el mapa: personaje (RA u OSS) y arma al azar, en los puntos de aparicion del nivel, libres. En la cola llevan el
 * bit 0x80 del arma */
#define RA_MAP 0x80
#define N_RAMAP 11   /* los civiles, que van detras, no entran */
/* de g_raw; el resto (PPSh, DP-28, pistolas, Panzerschreck), solo a mano (gusto del usuario) */
static const BYTE g_rawAuto[] = {0, 2}, g_rawRifle[] = {4, 5, 6, 6};   /* MP-40 y MG-42; Kar98k, M91 y SVT (doble) */
#define RA_RIFLE 40   /* cada hueco de g_rawRifle sale 1 de cada tantos: Kar98k y M91 1 de 40, SVT 1 de 20 */
static DWORD en_rand(DWORD n);
static int raw_random(void)
{
    DWORD k = en_rand(RA_RIFLE);
    return k < sizeof g_rawRifle ? g_rawRifle[k] : g_rawAuto[en_rand(sizeof g_rawAuto)];
}
static void level_base(char *out, int n);
static const SOLD *en_point_of(const char *lv, int side, int any, int p0, int p1, float *to);
static void ra_action(int what)
{
    int map = what == 18, ok[N_RAMAP], nok = 0;
    int i = sel_player(), k, n = 0, five = what >= 13 && what <= 15;   /* un grupo entero, con la misma arma */
    int g0 = what == 14 ? N_FIVE : 0, gn = what == 15 ? N_RA : what == 14 ? N_OSS : N_FIVE;   /* 15 = todos */
    void *ws = cur_wsys();
    if (five || map) what = 0;
    if (what == 1 || what == 2) { snprintf(g_msg, sizeof g_msg, "Cambia con izquierda / derecha"); return; }
    if (what == 3) { g_raFollow = !g_raFollow; snprintf(g_msg, sizeof g_msg, g_raFollow ? "Te seguiran al aparecer" : "Apareceran libres"); return; }
    if (what == 17) { g_raHunt = !g_raHunt; snprintf(g_msg, sizeof g_msg, g_raHunt ? "Los libres buscaran enemigos" : "Los libres esperaran a ver enemigos"); return; }
    if (what >= 10 && what != 16) { snprintf(g_msg, sizeof g_msg, "Cambia con izquierda / derecha"); return; }
    if (what == 6) { g_raImmortal = !g_raImmortal; snprintf(g_msg, sizeof g_msg, g_raImmortal ? "Aliados inmortales" : "Los aliados pueden morir"); return; }
    if (!ws || !local_at(i) || !body_of_player(i)) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    if (what >= 7 && what != 16) {
        __sync_lock_test_and_set(&g_raDel, what == 7 ? 1 + i : what - 5);
        snprintf(g_msg, sizeof g_msg, "Borrando..."); return;
    }
    if (what >= 4) {
        for (k = 0; k < N_SLOT; k++) {
            BYTE *o = ra_mine(k);
            if (!o) continue;
            g_raLead[k] = what == 4 ? ((DWORD *)ws)[1] : what == 5 ? LEAD_STAY : LEAD_FREE;
            __sync_lock_test_and_set(&g_raStay[k], what == 5);
            n++;
        }
        snprintf(g_msg, sizeof g_msg, what == 4 ? "%d aliados te siguen" : what == 5 ? "%d aliados se quedan donde estan" : "%d aliados van libres", n);
        return;
    }
    if (((PFN_CHEAT)0x60d650)()) {
        if (!net_coop()) { snprintf(g_msg, sizeof g_msg, "En red solo en el coop ([Red] Aliados=1)"); return; }
        if (!*(BYTE *)0x804a14) { snprintf(g_msg, sizeof g_msg, "En red solo los crea el anfitrion"); return; }
    }
    if (!g_raTplOk || !g_oPlayerUpd) { snprintf(g_msg, sizeof g_msg, "Falta aliado.ent (extraer_modelos.exe @aliado)"); return; }
    if (map) {
        if (!g_soldN) { snprintf(g_msg, sizeof g_msg, "Falta enemigos.dat: ejecuta PrepararAliados.bat"); return; }
        for (k = 0; k < N_RAMAP; k++) if (((void *(__cdecl *)(const char *))0x42fb50)(g_ra[k].skin)) ok[nok++] = k;
        if (!nok) { snprintf(g_msg, sizeof g_msg, "Faltan los modelos de los aliados (Extra= en el ini)"); return; }
    } else for (k = 0; k < N_RA; k++)
        if ((five ? k >= g0 && k < g0 + gn : g_raSel == k) && !((void *(__cdecl *)(const char *))0x42fb50)(g_ra[k].skin)) {
            snprintf(g_msg, sizeof g_msg, "Falta el modelo %s (Extra= en el ini)", g_ra[k].skin); return;
        }
    if (ra_alive() >= g_raMax) { snprintf(g_msg, sizeof g_msg, "Ya hay %d aliados creados", g_raMax); return; }
    n = map ? g_raMapBatch : five ? gn * g_raBatch : g_raBatch;   /* los 5 distintos: tantos grupos como "Cuantos de golpe" */
    for (k = 0; k < n && g_raQin[i] - g_raQout[i] < N_REQ; k++) {
        if (map) g_raQ[i][g_raQin[i] % N_REQ] = (WORD)(ok[en_rand(nok)] | (raw_random() | RA_MAP) << 8);
        else g_raQ[i][g_raQin[i] % N_REQ] = (WORD)((five ? g0 + k % gn : g_raSel) | g_rawSel << 8);
        __sync_fetch_and_add(&g_raQin[i], 1);
    }
    logr(five ? "menu: pedidos %d aliados (grupo)" : "menu: pedidos %d aliados", n);
    if (map) { snprintf(g_msg, sizeof g_msg, "%d aliados por el mapa (habia %d)", n, ra_alive()); return; }
    snprintf(g_msg, sizeof g_msg, "%d x %s con %s (habia %d)", n, five ? (gn == N_RA ? "aliados" : g0 ? "agentes OSS" : "RA distintos") : g_ra[g_raSel].label, g_raw[g_rawSel].label, ra_alive());
}
/* ---- Huecos de impacto ----
 * Todo lo que una bala o una mirada puede tocar ocupa una casilla de 768 (0x8052f8, 12 bytes: +0 siguiente libre, +4 guid, +8
 * celdas; +0x2400 cuantas en uso, +0x2404 lista de libres). 0x61fb60 las reparte cada fotograma recorriendo 0x75a4fc
 * (componente +0x28 = su casilla), pero el juego NUNCA las devuelve al destruir algo: con muchos soldados y armas sueltas se
 * acaban y lo que aparece despues es intocable (dispara, pero nadie le acierta). Aqui se sueltan las que no son de nadie con
 * 0x620290(casilla), que solo usa el numero; a quien no tenia, el juego se la da en el siguiente fotograma */
#define LOS_MAX 768
#define LOS_KEEP 40   /* reserva para lo que cree el propio nivel */
static int los_used(void) { return *(int *)0x8076f8; }
static int los_gc(void)
{
    static BYTE own[LOS_MAX];   /* 1 = tiene dueno, 2 = libre */
    BYTE *m = (BYTE *)0x8052f8, *f;
    DWORD *list = (DWORD *)0x75a4fc, **bk = (DWORD **)list[0], *node;
    int used = los_used(), nf = 0, n = (int)list[1], b, i, seen = 0, freed = 0;
    if (!*(BYTE *)0x75e540 || used <= 0 || used > LOS_MAX || !bk || n <= 0 || n > 4096 || IsBadReadPtr(bk, n * 4)) return 0;
    memset(own, 0, sizeof own);
    for (f = *(BYTE **)(m + 0x2404); f; f = *(BYTE **)f) {
        i = (int)(f - m);
        if (f < m || i >= LOS_MAX * 12 || i % 12 || own[i / 12] || ++nf > LOS_MAX) return 0;   /* no es lo esperado: no tocar */
        own[i / 12] = 2;
    }
    if (used + nf > LOS_MAX) return 0;
    for (b = 0; b < n; b++)
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *c = (BYTE *)node[0];
            if (!c || IsBadReadPtr(c, 0x2c)) continue;
            seen++;
            i = *(int *)(c + 0x28);
            if (i >= 0 && i < LOS_MAX && !own[i]) own[i] = 1;
        }
    if (!seen) return 0;   /* nivel a medio cargar */
    for (i = 0; i < used + nf; i++)
        if (!own[i]) { int k = i; ((void (__thiscall *)(void *, int *))0x620290)(m, &k); freed++; }
    return freed;
}
static void los_tick(void)
{
    static DWORD last;
    static int told;
    int was, n;
    if (GetTickCount() - last < 1000 || net_block() || IsBadReadPtr((void *)0x8052f8, 0x2408)) return;
    last = GetTickCount();
    was = los_used();
    n = los_gc();
    if (n && (n >= 20 || told < 40)) { char m[120]; told++; snprintf(m, sizeof m, "huecos de impacto: %%d devueltos (%d en uso de %d)", was, LOS_MAX); logr(m, n); }
}
/* 1 si no queda sitio para otro soldado */
static int los_full(void)
{
    if (los_used() < LOS_MAX - LOS_KEEP) return 0;
    los_gc();
    return los_used() >= LOS_MAX - LOS_KEEP;
}
/* lo lleva a cuestas algun jugador (personaje del servidor +0x184) */
static int is_carried(DWORD guid)
{
    DWORD *list = (DWORD *)0x75a378, **bk = (DWORD **)list[0], *node;
    int b, n = (int)list[1];
    if (!bk || n <= 0 || n > 4096 || IsBadReadPtr(bk, n * 4)) return 0;
    for (b = 0; b < n; b++)
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0];
            if (o && !IsBadReadPtr(o, 0x188) && *(DWORD *)o == 0x7197f8 && *(DWORD *)(o + 0x184) == guid) return 1;
        }
    return 0;
}
/* ---- Repaso de los caidos ----
 * Todo soldado creado aqui, aliado o enemigo, queda apuntado hasta que no quede de el ni la IA ni el cuerpo. No depende de los
 * huecos de g_raGuid y g_enGuid, que se olvidan de uno si se cambia de bando, si otro ocupa su sitio o si se carga un punto de
 * control. A los g_enGone segundos de caer se le retira (salvo que lo lleven a cuestas) y, si el cuerpo no se va con el, se
 * vuelve a pedir. Los soldados del propio nivel no se tocan nunca: puede necesitarlos un objetivo */
#define N_MADE 2048
static struct { DWORD guid, fell; BYTE *obj; int type, tries; } g_made[N_MADE];
static void made_add(DWORD guid, int type)
{
    int i;
    for (i = 0; i < N_MADE && g_made[i].guid; i++) ;
    if (i == N_MADE) { logr("caidos: lista llena, guid %d sin apuntar", guid); return; }
    memset(&g_made[i], 0, sizeof g_made[i]);
    g_made[i].type = type; g_made[i].obj = npc_by_guid(guid); g_made[i].guid = guid;
}
/* sitio en la cola de cuerpos por quitar; -1 si ese ya esta en ella o no cabe */
static int dead_slot(DWORD guid)
{
    int i, k = -1;
    for (i = 0; i < N_ALL; i++) {
        if (g_raDead[i].guid == guid) return -1;
        if (k < 0 && !g_raDead[i].guid) k = i;
    }
    return k;
}
static void made_tick(void)
{
    static DWORD last, told;
    static int gone;
    DWORD now = GetTickCount();
    int i, k, room;
    if (now - last < 200) return;
    last = now;
    room = del_room();
    for (i = 0; i < N_MADE; i++) {
        DWORD guid = g_made[i].guid;
        BYTE *o;
        float *hp;
        if (!guid) continue;
        if (!(o = npc_by_guid(guid))) {   /* la IA ya no esta: que tampoco quede el cuerpo */
            BYTE *b = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a340, guid, 1);
            if (!b || IsBadReadPtr(b, 0x420) || *(DWORD *)b != 0x710a28 || *(DWORD *)(b + 0xcc) != guid) { g_made[i].guid = 0; continue; }
            if ((k = dead_slot(guid)) < 0) continue;
            if (++g_made[i].tries > 5) { logr("caidos: el cuerpo de %d no se deja quitar", guid); g_made[i].guid = 0; continue; }
            logr("caidos: cuerpo suelto, guid %d", guid);
            g_raDead[k].t = now; g_raDead[k].guid = guid;
            continue;
        }
        if (*(int *)(o + 0x178) != g_made[i].type && g_made[i].obj != o) { g_made[i].guid = 0; continue; }   /* guid reutilizado: no es nuestro */
        g_made[i].obj = o;
        if (!(hp = npc_hp(o)) || *hp > 0.f) { g_made[i].fell = 0; continue; }
        if (!g_made[i].fell) { g_made[i].fell = now ? now : 1; continue; }
        if (!g_enGone || now - g_made[i].fell < (DWORD)g_enGone * 1000 || room <= 0 || is_carried(guid)) continue;
        if ((k = dead_slot(guid)) >= 0 && npc_remove(o, guid, k)) { gone++; room--; }
        g_made[i].fell = now ? now : 1;   /* si aun sigue, otro intento dentro de g_enGone segundos */
    }
    if (gone && now - told > 10000) { logr("caidos: %d retirados", gone); gone = 0; told = now; }
}
static void ra_apply(BYTE *p)
{
    static BYTE buf[804 + 64];
    int i;
    for (i = 0; i < 2; i++) {
        BYTE *nd, *ptr, *o;
        const float *m;
        int who, raw, map;
        float x, y, z, l, a;
        DWORD guid;
        void *ws;
        char msg[256];
        if (g_raQout[i] == g_raQin[i] || local_at(i) != p) continue;
        if (ra_alive() >= g_raMax) { __sync_lock_test_and_set(&g_raQout[i], g_raQin[i]); continue; }
        if (los_full()) {
            __sync_lock_test_and_set(&g_raQout[i], g_raQin[i]);
            logr("aliado: el mapa esta lleno (%d huecos en uso)", los_used()); snprintf(g_msg, sizeof g_msg, "El mapa esta lleno: no caben mas soldados"); continue;
        }
        who = g_raQ[i][g_raQout[i] % N_REQ]; raw = who >> 8 & 0x7f; map = who >> 15; who &= 0xff;
        __sync_fetch_and_add(&g_raQout[i], 1);   /* uno por fotograma */
        nd = body_of_player(i); ws = wsys_of(i);
        if (!nd || !ws || IsBadReadPtr(nd, 0x38) || !*(void **)0x78150c) continue;
        /* matriz de giro en +0x14, por columnas: derecha (0,3,6), arriba (1,4,7), delante (2,5,8) */
        m = (const float *)(nd + 0x14);
        l = sqrtf(m[0] * m[0] + m[6] * m[6]);
        if (!(l > 0.1f)) continue;
        {
            float me[3], to[3];
            memcpy(me, nd + 8, 12);
            if (map) {
                char lv[12];
                level_base(lv, sizeof lv);
                if (!en_point_of(lv, 1, 1, 0, 2, to)) {
                    __sync_lock_test_and_set(&g_raQout[i], g_raQin[i]);
                    logr("aliado: sin puntos libres en el mapa (%d creados)", g_raCount); snprintf(g_msg, sizeof g_msg, "No hay puntos libres lejos de ti y del rival"); continue;
                }
            } else if (!ra_place(me, m[0] / l, m[6] / l, to)) { logr("aliado: no hay sitio libre cerca (%d creados)", g_raCount); snprintf(g_msg, sizeof g_msg, "No hay sitio libre cerca"); continue; }
            x = to[0]; y = to[1]; z = to[2];
            memcpy(g_new[g_newN % 64].p, to, 12); g_new[g_newN++ % 64].t = GetTickCount();
        }
        a = map ? en_rand(6283) * 0.0005f : atan2f(m[2], m[8]) * 0.5f;
        guid = ((DWORD (__cdecl *)(void))0x456330)();
        memcpy(buf, g_raTpl, 804); memset(buf + 804, 0, 64);
        *(DWORD *)(buf + 16) = *(DWORD *)(buf + 168) = *(DWORD *)(buf + 612) = guid;
        *(WORD *)(buf + 196) = (WORD)g_ra[who].t;
        memset(buf + 216, 0, 44);   /* accesorios: gorro, espalda, bolsas... (los de la resistencia no llevan gorro) */
        *(DWORD *)(buf + g_raw[raw].at) = g_raw[raw].show;
        buf[384] = (BYTE)g_raw[raw].t;
        *(DWORD *)(buf + 408) = (DWORD)g_raw[raw].t << 16 | 1;
        *(DWORD *)(buf + 420) = (DWORD)g_raw[raw].ammo << 16 | g_raw[raw].n;
        *(WORD *)(buf + 456) = (WORD)(5000 + g_raCount % 50000);
        *(DWORD *)(buf + 700) = 0;
        *(DWORD *)(buf + 716) = 999;
        *(float *)(buf + 728) = x; *(float *)(buf + 732) = y; *(float *)(buf + 736) = z;
        *(float *)(buf + 740) = 0.f; *(float *)(buf + 744) = sinf(a); *(float *)(buf + 748) = 0.f; *(float *)(buf + 752) = cosf(a);
        snprintf(msg, sizeof msg, "aliado: creando guid %%d tipo %d arma %d en (%.1f %.1f %.1f)", g_ra[who].t, g_raw[raw].t, x, y, z);
        logr(msg, guid);
        if (net_coop()) logr("aliado: en red, anfitrion %d", *(BYTE *)0x804a14);
        ptr = buf + 24;
        ((void (__cdecl *)(DWORD, BYTE **))0x5a3660)(guid, &ptr);
        {
            int k, slot = -1;
            for (k = 0; k < N_SLOT && slot < 0; k++) if (!ra_mine(k)) slot = k;
            if (slot >= 0) {
                g_raBorn[slot] = GetTickCount(); g_raDraw[slot] = 0;
                g_raType[slot] = g_ra[who].t; g_raObj[slot] = npc_by_guid(guid);
                g_raLead[slot] = g_raFollow && !map ? ((DWORD *)ws)[1] : LEAD_FREE;
                g_raGren[slot] = 0;
                g_raStay[slot] = 0; g_huGuid[slot] = g_huBad[slot] = 0; g_huStill[slot] = GetTickCount();
                g_raSeq[slot] = g_raCount;
                g_raGuid[slot] = guid;
                made_add(guid, g_raType[slot]);
            }
            g_raCount++;
        }
        o = npc_by_guid(guid);
        snprintf(msg, sizeof msg, "aliado: NPC %p, leidos %%d de 804 bytes, van %d vivos", o, ra_alive());
        logr(msg, (int)(ptr - buf));
        if (!o) snprintf(g_msg, sizeof g_msg, "El juego no creo al aliado (ver el registro)");
    }
}
static void ra_value(int sub, char *out, int n)
{
    if (sub == -61) snprintf(out, n, "< %s >", g_ra[g_raSel].label);
    else if (sub == -62) snprintf(out, n, "< %s >", g_raw[g_rawSel].label);
    else if (sub == -63) snprintf(out, n, "%s", g_raFollow ? "SI" : "NO");
    else if (sub == -70) { if (g_raMax >= 1000) snprintf(out, n, "< sin limite >"); else snprintf(out, n, "< %d >", g_raMax); }
    else if (sub == -71) snprintf(out, n, "< %d >", g_raBatch);
    else if (sub == -79) snprintf(out, n, "< %d >", g_raMapBatch);
    else if (sub == -73) snprintf(out, n, "%d", N_FIVE * g_raBatch);
    else if (sub == -75) snprintf(out, n, "%d", N_RA * g_raBatch);
    else if (sub == -74) snprintf(out, n, "%d", N_OSS * g_raBatch);
    else if (sub == -72) snprintf(out, n, "< %s >", g_aimName[g_raAim]);
    else if (sub == -77) snprintf(out, n, "%s", g_raHunt ? "SI" : "NO");
    else if (sub == -66) snprintf(out, n, "%s", g_raImmortal ? "SI" : "NO");
    else out[0] = 0;
}
/* modelos que se anaden: los accesorios, en todas las misiones; los soldados, donde ese bando no sale o trae menos de 5 distintos */
#define EN_FEW 5
static const char *const g_enMod[2][12] = {
    {"german_soldier1", "german_soldier2", "german_soldier3", "german_soldier4", "german_soldier5",
     "ss_elite1", "ss_elite2", "ss_elite3", "ss_elite4", "ss_elite5"},
    {"russian_soldier1", "russian_soldier2", "russian_soldier3", "russian_soldier4", "russian_soldier5",
     "NKVD6", "NKVD8", "NKVD9", "NKVD10"}};
/* los uniformes que solo salen en Karlshorst (level01a), en todas las misiones: tipo, modelo */
static const struct { int t; const char *skin; } g_enKar[] = {{124, "GTankCrew"}, {125, "RTankCrew"}, {123, "1aNKVD"}};
static const char *const g_enAcc[] = {
    "ghelm", "gcap", "ghat", "sshelm", "gback1", "gback2", "gback3", "gback4", "backpack",
    "rhelm1", "rhelm2", "rhat1", "rhat4", "rcap", "rcap2", "rback1", "rback8", "rback9", "rback10",
    "rfpack1", "rfpack2", "rfpack4", "rfpack5"};
/* arma, municion (tipo y cantidad), cargador puesto y donde se ve si va colgada. Igual que los de fabrica: los subfusiles van en
 * la mano y cargados; el resto, a la espalda y con las manos vacias (35) hasta que ven a alguien */
static const struct { int t, ammo, n, mag, at; DWORD show; } g_enW[] = {
    {25, 4, 64, 32, 240, 0x33375f}, {26, 5, 150, 0, 256, 0x331598}, {32, 2, 55, 0, 252, 0xbf8e0f5f},     /* MP-40, MG-42, Kar98k */
    {24, 3, 142, 71, 240, 0x31313da7}, {27, 6, 141, 0, 256, 0x2f1fd2}, {31, 2, 45, 0, 252, 0x63bc041}};   /* PPSh-41, DP-28, M91 */
static const BYTE g_enAuto[2][3] = {{0, 1}, {3, 1, 4}}, g_enRifle[2] = {2, 5};   /* por bando: automaticas (a partes iguales) y su rifle */
static const int g_enAutoN[2] = {2, 3};
#define EN_RIFLE 20   /* % que lleva rifle */
static DWORD en_rand(DWORD n)
{
    static DWORD x;
    if (!x) { LARGE_INTEGER q; QueryPerformanceCounter(&q); x = q.LowPart | 1; }
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return n ? (x >> 3) % n : 0;
}
static int en_weapon(int side)
{
    return en_rand(100) < EN_RIFLE ? g_enRifle[side] : g_enAuto[side][en_rand(g_enAutoN[side])];
}
static int skin_loaded(DWORD hash)
{
    DWORD i;   /* como 0x42fb50, pero con el hash del nombre ya hecho */
    return ((char (__thiscall *)(void *, DWORD, int, DWORD *))0x404090)(*(void **)0x77bdd8, hash, 0, &i) != 0;
}
static const char *type_skin(int t) { return ((const char **)0x726014)[t]; }
static int type_loaded(int t) { return t > 0 && t < 127 && ((void *(__cdecl *)(const char *))0x42fb50)(type_skin(t)) != NULL; }
static void level_base(char *out, int n)
{
    const char *l = level_name(), *a = strrchr(l, 92), *b = strrchr(l, '/');
    int i;
    if (b > a) a = b;
    if (a) l = a + 1;
    for (i = 0; i < n - 1 && l[i] && l[i] != '.'; i++) out[i] = (char)(l[i] >= 'A' && l[i] <= 'Z' ? l[i] + 32 : l[i]);
    out[i] = 0;
}
static int en_native(const char *lv, int side)   /* side 0 = cualquiera */
{
    int i;
    for (i = 0; i < g_soldN; i++) if ((!side || g_sold[i].side == side) && !strcmp(g_sold[i].lv, lv)) return 1;
    return 0;
}
static int type_side(int t) { return ((const int *)0x72620c)[t]; }
/* tipos de soldado de un bando: los del nivel (lv) o todos (NULL). Se mira el bando del tipo: level01a tiene dos tanquistas
 * rusos puestos en el bando aleman */
static int en_types(const char *lv, int side, BYTE *out)
{
    BYTE seen[127];
    int i, n = 0;
    memset(seen, 0, sizeof seen);
    for (i = 0; i < g_soldN; i++) {
        int t = g_sold[i].type;
        if (g_sold[i].side != side || t < 1 || t > 126 || seen[t] || type_side(t) != side || (lv && strcmp(g_sold[i].lv, lv))) continue;
        seen[t] = 1; out[n++] = (BYTE)t;
    }
    return n;
}
static DWORD name_hash(const char *n)
{
    DWORD h = 0;
    for (; *n; n++) h = h * 31 + (BYTE)(*n >= 'A' && *n <= 'Z' ? *n + 32 : *n);
    return h;
}
/* anclaje de un modelo por su hash: modelo +0x38 cuantos, +0x3c lista de 0x44 bytes, hash en +0x34. NULL = no lo tiene */
static DWORD *model_mount(const char *skin, DWORD hash)
{
    BYTE *m = skin && *skin ? ((BYTE *(__cdecl *)(const char *))0x42fb50)(skin) : NULL, *l;
    int i, n;
    if (!m || IsBadReadPtr(m, 0x40)) return NULL;
    n = *(int *)(m + 0x38); l = *(BYTE **)(m + 0x3c);
    if (n <= 0 || n > 200 || !l || IsBadReadPtr(l, n * 0x44)) return NULL;
    for (i = 0; i < n; i++) if (*(DWORD *)(l + i * 0x44 + 0x34) == hash) return (DWORD *)(l + i * 0x44 + 0x34);
    return NULL;
}
static const char *type_skin(int t);
static int type_side(int t);
/* Errata del juego: el gorro se cuelga del anclaje "hel" (0x7599c0), pero los cinco russian_soldier lo llevan con el nombre
 * "helmet" (mismo hueso y mismo sitio), asi que nunca se les ve, tampoco en la campana. Se corrige en memoria */
static void mounts_fix(void)
{
    DWORD good = name_hash("hel"), bad = name_hash("helmet"), *p, old;
    int t, n = 0;
    if (((PFN_CHEAT)0x60d650)() && !net_coop()) return;
    for (t = 1; t < 127; t++) {
        if (type_side(t) != 2 && type_side(t) != 3) continue;
        if (model_mount(type_skin(t), good) || !(p = model_mount(type_skin(t), bad))) continue;
        if (!VirtualProtect(p, 4, PAGE_READWRITE, &old)) continue;
        *p = good; n++;
        VirtualProtect(p, 4, old, &old);
    }
    if (n) logr("enemigos: anclaje del gorro corregido en %d modelos", n);
}
static int en_load(const char *name)   /* 1 anadido, 0 ya estaba, -1 falta */
{
    char full[MAX_PATH], rel[96];
    if (((void *(__cdecl *)(const char *))0x42fb50)(name)) return 0;
    snprintf(full, sizeof full, "%sresearch\\modelos\\%s.asr", g_dir, name);
    snprintf(rel, sizeof rel, "scripts\\research\\modelos\\%s.asr", name);
    if (GetFileAttributesA(full) == INVALID_FILE_ATTRIBUTES) return -1;
    ((char (__cdecl *)(const char *, int))0x43ffa0)(rel, 0);
    return ((void *(__cdecl *)(const char *))0x42fb50)(name) ? 1 : -1;
}
/* al cargar un nivel (hkLevelLoaded) */
static void en_models(void)
{
    char lv[12];
    BYTE ty[127];
    int s, i, r, n = 0, bad = 0;
    memset(g_enGuid, 0, sizeof g_enGuid);
    memset(g_enWant, 0, sizeof g_enWant);
    __sync_lock_test_and_set(&g_enReq[0], 0); __sync_lock_test_and_set(&g_enReq[1], 0);
    if (!g_soldN || (((PFN_CHEAT)0x60d650)() && !net_coop())) return;
    level_base(lv, sizeof lv);
    if (!en_native(lv, 0)) return;   /* no es una mision */
    for (s = 0; s < 2; s++)
        if (en_types(lv, s + 2, ty) < EN_FEW)
            for (i = 0; i < 12 && g_enMod[s][i]; i++) { r = en_load(g_enMod[s][i]); n += r > 0; bad += r < 0; }
    for (i = 0; i < 3; i++) { r = en_load(g_enKar[i].skin); n += r > 0; bad += r < 0; }
    for (i = 0; i < (int)(sizeof g_enAcc / sizeof g_enAcc[0]); i++) { r = en_load(g_enAcc[i]); n += r > 0; bad += r < 0; }
    logr("enemigos: %d modelos anadidos al nivel", n);
    if (bad) logr("enemigos: %d modelos sin cargar (PrepararAliados.bat)", bad);
}
/* distancia al jugador mas cercano y si alguno ve el punto (nada del escenario entre su camara y la cabeza) */
static float en_far(const float *p, int *seen)
{
    float best = 1e9f;
    int i;
    *seen = 0;
    for (i = 0; i < 2; i++) {
        BYTE *l = local_at(i), *nd = l ? body_of_player(i) : NULL;
        int *cam = l ? *(int **)(l + 0x64) : NULL;
        float dx, dy, dz, d;
        if (!nd) continue;
        dx = p[0] - *(float *)(nd + 8); dy = p[1] - *(float *)(nd + 0xc); dz = p[2] - *(float *)(nd + 0x10);
        d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < best) best = d;
        if (cam && !IsBadReadPtr(cam, 4) && *cam >= 0 && *cam <= 7) {
            const float *c = (const float *)(0x7716f8 + 0x74 * *cam);
            dx = p[0] - c[0]; dy = p[1] - 1.6f - c[1]; dz = p[2] - c[2];
            d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (ray_dist(c[0], c[1], c[2], dx, dy, dz, d, 1) > d - 0.3f) *seen = 1;
        }
    }
    if (net_coop()) {   /* los jugadores de otros PC: personajes del servidor (vtabla 0x7197f8 en 0x75a378); vista, desde su cabeza */
        DWORD *list = (DWORD *)0x75a378, **bk = (DWORD **)list[0], *node;
        int b, n = (int)list[1];
        if (bk && n > 0 && n <= 100000 && !IsBadReadPtr(bk, n * 4))
            for (b = 0; b < n; b++)
                for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
                    BYTE *o = (BYTE *)node[0];
                    float q[3], dx, dy, dz, d;
                    if (!o || IsBadReadPtr(o, 0x1ec) || *(DWORD *)o != 0x7197f8 || !ent_pos(o, q)) continue;
                    dx = p[0] - q[0]; dy = p[1] - q[1]; dz = p[2] - q[2];
                    d = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (d < best) best = d;
                    if (d > 1.f && ray_dist(q[0], q[1] - 1.6f, q[2], dx, dy, dz, d, 1) > d - 0.3f) *seen = 1;
                }
    }
    return best;
}
/* donde quepa de pie: el punto exacto o, si esta ocupado o muy justo, hasta 2,7 m alrededor sin cruzar paredes */
static int en_fit(const float *p, float *to)
{
    int r, k;
    for (r = 0; r < 4; r++)
        for (k = 0; k < (r ? 8 : 1); k++) {
            float dx = cosf(k * 0.7854f) * r * 0.9f, dz = sinf(k * 0.7854f) * r * 0.9f;
            if (!occ_free(p[0] + dx, p[1], p[2] + dz)) continue;
            if (r && ray_dist(p[0], p[1] - 1.f, p[2], dx, 0.f, dz, r * 0.9f, 1) < r * 0.9f - 0.01f) continue;
            if (!body_fits(p[0] + dx, p[1], p[2] + dz, &to[1])) continue;
            to[0] = p[0] + dx; to[2] = p[2] + dz;
            return 1;
        }
    return 0;
}
/* un punto de aparicion del nivel para ese bando (o de cualquiera, si no tiene): lejos y sin que se vea; si no puede ser, solo lejos */
/* soldados vivos y despiertos de otro bando (los neutrales no cuentan): nadie aparece cerca de ellos */
static float g_rival[1024][3];
static int g_rivalN;
static void rivals_scan(int team)
{
    DWORD *list = (DWORD *)0x75a35c, **bk = (DWORD **)list[0];
    int b, n = (int)list[1];
    g_rivalN = 0;
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) return;
    for (b = 0; b < n; b++) {
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0];
            float *hp;
            if (g_rivalN >= 1024 || !o || IsBadReadPtr(o, 0x328) || *(DWORD *)o != 0x714b98) continue;
            if (!*(int *)(o + 8) || *(int *)(o + 8) == team || (*(DWORD *)(o + 0xc) & 1) || !(hp = npc_hp(o)) || *hp <= 0.f) continue;
            if (ent_pos(o, g_rival[g_rivalN])) g_rivalN++;
        }
    }
}
static int rival_near(const float *p, float r)
{
    int i;
    for (i = 0; i < g_rivalN; i++) {
        float dx = p[0] - g_rival[i][0], dy = p[1] - g_rival[i][1], dz = p[2] - g_rival[i][2];
        if (dx * dx + dy * dy + dz * dz < r * r) return 1;
    }
    return 0;
}
static const SOLD *en_point_of(const char *lv, int side, int any, int p0, int p1, float *to)
{
    static const float apart[3] = {40.f, 30.f, 20.f};   /* metros al rival mas cercano en cada vuelta; nunca menos de 20 */
    static short idx[8000];
    int n = 0, i, k, pass;
    for (i = 0; i < g_soldN; i++) if ((any || g_sold[i].side == side) && !strcmp(g_sold[i].lv, lv)) idx[n++] = (short)i;
    for (i = n - 1; i > 0; i--) { short t = idx[i]; k = (int)en_rand(i + 1); idx[i] = idx[k]; idx[k] = t; }
    occ_scan();
    rivals_scan(side);
    for (pass = p0; pass <= p1; pass++) {
        g_rays = 0;
        for (i = 0; i < n && g_rays < 4000; i++) {
            int seen;
            float d;
            if (rival_near(g_sold[idx[i]].pos, apart[pass] + 2.7f)) continue;   /* 2,7 = lo que puede moverse en en_fit */
            d = en_far(g_sold[idx[i]].pos, &seen);
            if (d < (pass < 2 ? 30.f : 12.f) || (!pass && seen)) continue;
            if (en_fit(g_sold[idx[i]].pos, to)) return &g_sold[idx[i]];
        }
    }
    return NULL;
}
static const SOLD *en_point(const char *lv, int side, float *to)
{
    const SOLD *r = en_native(lv, side) ? en_point_of(lv, side, 0, 0, 1, to) : NULL;
    if (!r) r = en_point_of(lv, side, 1, 0, 2, to);   /* los suyos estan ocupados o cerca del jugador: los del otro bando */
    return r;
}
/* soldado al azar: su tipo, de los del nivel (o de todos los cargados, si trae pocos), y gorro, mochila y bolsas cada uno por
 * su lado, de los que llevan los soldados de ese bando y tengan el modelo cargado. "respawn" se aprovecha para la cara (0 a 3) */
#define EN_SHINY 4096   /* 1 de cada tantos sale con la cabeza descubierta, como un shiny */
static int g_enHood;   /* el ultimo uniforme no tiene donde llevar gorro (ss_elite2 y 3: capucha) */
static int en_uniform(const char *lv, int side, SOLD *u)
{
    static const BYTE pct[3] = {100, 75, 65};   /* mochila y bolsas; gorro o casco, siempre salvo EN_SHINY */
    BYTE ty[127];
    int n = en_types(lv, side, ty), i, k, part;
    if (n < EN_FEW) n = en_types(NULL, side, ty);   /* ya incluye los de Karlshorst */
    else for (i = 0; i < 3; i++) if (type_side(g_enKar[i].t) == side && !memchr(ty, g_enKar[i].t, n)) ty[n++] = (BYTE)g_enKar[i].t;
    for (i = k = 0; i < n; i++) if (type_loaded(ty[i])) ty[k++] = ty[i];
    if (!k) return 0;
    memset(u, 0, sizeof *u);
    u->side = (BYTE)side; u->type = ty[en_rand(k)]; u->respawn = (BYTE)en_rand(4);
    g_enHood = !model_mount(type_skin(u->type), name_hash("hel"));
    for (part = g_enHood; part < 3; part++) {
        if (part ? en_rand(100) >= pct[part] : en_rand(EN_SHINY) == 0) continue;
        for (i = 0; i < 3000; i++) {
            const SOLD *q = &g_sold[en_rand(g_soldN)];
            DWORD a = q->acc[part], b = part == 2 ? q->acc[3] : 0;
            if (q->side != side || type_side(q->type) != side || (!a && !b) || (a && !skin_loaded(a)) || (b && !skin_loaded(b))) continue;
            u->acc[part] = a;
            if (part == 2) { u->acc[3] = b; u->acc[4] = q->acc[4]; }
            break;
        }
    }
    return 1;
}
static BYTE *put32(BYTE *q, DWORD v) { memcpy(q, &v, 4); return q + 4; }
static BYTE *put_item(BYTE *q, DWORD st, DWORD v) { return put32(put32(put32(q, 0), st), v); }
/* Ficha ENTI 0x8001: +380 marca 0x3036 y cuantos objetos lleva (u16), +384 manos (arma, casco, y dos veces lo que empuna),
 * +388 objetos de 12 bytes {0, estado, cargadas << 24 | tipo << 16 | cantidad} y el resto. La de ejemplo lleva 3 objetos
 * (acaban en +424); con casco (tipo 16) o granadas se alarga. Devuelve cuanto mide */
static int en_build(BYTE *out, int s, const SOLD *u, int w, DWORD guid, const float *pos, const float *rot)
{
    const BYTE *tpl = g_enTpl[s];
    int hat = u->acc[0] && skin_loaded(u->acc[0]), gren = 0, n, d, i, h = g_enW[w].mag ? g_enW[w].t : 35;
    BYTE *q = out + 388;
    DWORD gun = (DWORD)g_enW[w].mag << 24 | (DWORD)g_enW[w].t << 16 | 1;
    memcpy(out, tpl, 388);
    memset(out + 216, 0, 44);
    /* +212: cara de 0 a 3 en los bits 1-2 y 5-6, siempre iguales. OJO con los bits 0 (gorro) y 20, 21 y 22 (mochila y bolsas):
     * encendidos, el juego tira los accesorios de la ficha y los sortea el, segun el papel (0x510c10). Las dos fichas de
     * ejemplo los traen encendidos: con ellas los alemanes salian siempre sin nada y los rusos, con boina o nada */
    memcpy(&i, tpl + 212, 4);
    put32(out + 212, ((DWORD)i & ~0x700067u) | (DWORD)(u->respawn & 3) * 0x22);
    if (hat) put32(out + 216, u->acc[0]);
    for (i = 1; i < 5; i++) if (u->acc[i] && skin_loaded(u->acc[i])) put32(out + 216 + 4 * i, u->acc[i]);
    if (u->acc[2] == 0xf10f6abe || u->acc[3] == 0xf10f6abe) gren = 9;        /* si se le ven granadas, las lleva */
    else if (u->acc[2] == 0xe61e67ea || u->acc[3] == 0xe61e67ea) gren = 10;
    if (!g_enW[w].mag) put32(out + g_enW[w].at, g_enW[w].show);
    out[384] = (BYTE)g_enW[w].t; out[385] = hat ? 16 : 0; out[386] = out[387] = (BYTE)h;
    if (g_enW[w].mag) { q = put_item(q, 6, gun); q = put_item(q, 1, 0x230001); }
    else { q = put_item(q, 1, 0x230001); q = put_item(q, 6, gun); }
    if (gren) q = put_item(q, 4, (DWORD)gren << 16 | 2);
    if (hat) q = put_item(q, 0, 0x100001);
    q = put_item(q, 0, (DWORD)g_enW[w].ammo << 16 | (DWORD)g_enW[w].n);
    n = (int)(q - out - 388) / 12; d = (n - 3) * 12;
    put32(out + 380, 0x3036 | (DWORD)n << 16);
    memcpy(q, tpl + 424, 804 - 424);
    put32(out + 4, 804 + d);
    put32(out + 16, guid); put32(out + 168, guid); put32(out + 612 + d, guid);
    out[196] = (BYTE)u->type; out[197] = (BYTE)(u->type >> 8);
    i = 7000 + (int)(guid % 50000);   /* puntos de paso: un id que no use el nivel */
    out[456 + d] = (BYTE)i; out[457 + d] = (BYTE)(i >> 8);
    put32(out + 700 + d, 0); put32(out + 704 + d, 999); put32(out + 716 + d, 999);
    memcpy(out + 728 + d, pos, 12); memcpy(out + 740 + d, rot, 16);
    return 804 + d;
}
static void en_spawn(int s)
{
    static BYTE buf[804 + 256];
    char lv[12], m[200];
    const SOLD *at;
    SOLD u;
    float to[3];
    DWORD guid;
    BYTE *ptr;
    int w, k, slot = -1, size;
    level_base(lv, sizeof lv);
    if (los_full()) {
        __sync_lock_test_and_set(&g_enReq[0], 0); __sync_lock_test_and_set(&g_enReq[1], 0);
        snprintf(g_msg, sizeof g_msg, "El mapa esta lleno: no caben mas soldados"); logr("enemigos: el mapa esta lleno (%d huecos en uso)", los_used()); return;
    }
    if (!*(void **)0x78150c || !en_uniform(lv, s + 2, &u)) {
        __sync_lock_test_and_set(&g_enReq[s], 0);
        snprintf(g_msg, sizeof g_msg, "Faltan sus modelos en este nivel"); logr("enemigos: sin uniformes para el bando %d", s + 2); return;
    }
    if (!(at = en_point(lv, s + 2, to))) {
        __sync_lock_test_and_set(&g_enReq[s], 0);
        snprintf(g_msg, sizeof g_msg, "No hay puntos libres lejos de ti y del rival"); logr("enemigos: sin punto libre para el bando %d", s + 2); return;
    }
    for (k = 0; k < N_EN && slot < 0; k++) if (!en_mine(k)) slot = k;
    for (k = 0; k < N_EN && slot < 0; k++) { float *hp = npc_hp(en_mine(k)); if (hp && *hp <= 0.f) slot = k; }   /* el sitio de un muerto */
    if (slot < 0) { __sync_lock_test_and_set(&g_enReq[s], 0); snprintf(g_msg, sizeof g_msg, "Ya hay %d enemigos creados", N_EN); return; }
    for (k = 0; k < 20; k++) { w = en_weapon(s); if (skin_loaded(g_enW[w].show)) break; }
    if (k == 20) w = s ? 3 : 0;
    guid = ((DWORD (__cdecl *)(void))0x456330)();
    memset(buf, 0, sizeof buf);
    size = en_build(buf, s, &u, w, guid, to, at->rot);
    memcpy(g_new[g_newN % 64].p, to, 12); g_new[g_newN++ % 64].t = GetTickCount();
    ptr = buf + 24;
    ((void (__cdecl *)(DWORD, BYTE **))0x5a3660)(guid, &ptr);
    g_enGuid[slot] = guid; g_enBorn[slot] = GetTickCount(); g_enType[slot] = u.type; g_enSide[slot] = s + 2;
    g_enWant[slot] = (BYTE)(0x80 | (u.acc[0] != 0) | (u.acc[1] != 0) << 1 | (u.acc[2] != 0) << 2 | (u.acc[3] != 0) << 3);
    made_add(guid, u.type);
    k = N_SLOT + slot;
    g_huGuid[k] = g_huBad[k] = 0; g_huStill[k] = g_enBorn[slot];
    snprintf(m, sizeof m, "enemigo%s: guid %%d %s cara %d arma %d%s%s en (%.1f %.1f %.1f), leidos %d de %d bytes%s", net_coop() ? " (en red)" : "", type_skin(u.type), u.respawn, g_enW[w].t,
             u.acc[0] ? " gorro" : g_enHood ? " capucha" : "", u.acc[1] ? " mochila" : "",
             to[0], to[1], to[2], (int)(ptr - buf), size, en_mine(slot) ? "" : ": NO se creo");
    logr(m, guid);
    if (!u.acc[0] && !g_enHood && en_mine(slot)) {
        snprintf(g_msg, sizeof g_msg, "SHINY! Un enemigo sin casco (1 de %d)", EN_SHINY);
        logr("enemigos: SHINY, guid %d sin casco", guid); MessageBeep(MB_ICONASTERISK); menu_refresh();
    }
}
/* mira en el cuerpo de cada enemigo nuevo si los accesorios estan colgados de verdad: cuerpo +0x17c, hashes en +4 y modelos
 * en +0x44 (gorro, mochila, bolsas). Al acabar cada tanda deja el recuento en el registro */
static void en_check(void)
{
    static int n, bare, want[4], got[4];
    int i, k, left = 0;
    for (i = 0; i < N_EN; i++) {
        BYTE *b, *c;
        DWORD age;
        if (!g_enWant[i]) continue;
        if (!en_mine(i)) { g_enWant[i] = 0; continue; }
        age = GetTickCount() - g_enBorn[i];
        if (age < 700) { left = 1; continue; }
        b = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a340, g_enGuid[i], 1);
        c = b && !IsBadReadPtr(b, 0x180) && *(BYTE **)(b + 0x34) ? *(BYTE **)(b + 0x17c) : NULL;
        if (!c || IsBadReadPtr(c, 0x70)) { if (age < 10000) left = 1; else { g_enWant[i] = 0; bare++; } continue; }
        for (k = 0; k < 4; k++) if (g_enWant[i] >> k & 1) { want[k]++; got[k] += *(DWORD *)(c + 0x44 + 4 * k) != 0; }
        if ((g_enWant[i] & 1) && !*(DWORD *)(c + 0x44)) {
            char m[160];
            snprintf(m, sizeof m, "enemigos: guid %%d (%s) SIN el gorro que le tocaba, hash en su cuerpo %lx", type_skin(g_enType[i]), *(DWORD *)(c + 4));
            logr(m, g_enGuid[i]);
        }
        g_enWant[i] = 0; n++;
    }
    if (!left && (n || bare)) {
        char m[200];
        snprintf(m, sizeof m, "enemigos: comprobados %%d cuerpos: gorro %d de %d, mochila %d de %d, bolsas %d de %d (%d sin cuerpo)",
                 got[0], want[0], got[1], want[1], got[2] + got[3], want[2] + want[3], bare);
        logr(m, n);
        n = bare = 0; memset(want, 0, sizeof want); memset(got, 0, sizeof got);
    }
}
static void en_tick(void)
{
    static DWORD last;
    DWORD now = GetTickCount();
    int i, s;
    for (s = 0; s < 2; s++) if (g_enReq[s] > 0) { __sync_fetch_and_sub(&g_enReq[s], 1); en_spawn(s); break; }   /* uno por fotograma */
    if (g_enDel) {   /* por tandas, y los que estuvieran en camino ya no salen */
        static int total;
        int room = del_room(), left = 0;
        g_enReq[0] = g_enReq[1] = 0;
        for (i = 0; i < N_EN; i++) {
            BYTE *o = en_mine(i);
            if (!o) continue;
            if (room <= 0) left = 1;
            else if (npc_remove(o, g_enGuid[i], N_SLOT + i)) { g_enGuid[i] = 0; room--; total++; }
        }
        if (!left) {
            g_enDel = 0;
            snprintf(g_msg, sizeof g_msg, total ? "Enemigos borrados: %d" : "No hay enemigos creados por ti", total);
            logr("borrados %d enemigos", total);
            total = 0; menu_refresh();
        }
    }
    if (now - last < 200) return;
    last = now;
    en_check();
    for (i = 0; i < N_EN; i++) {
        BYTE *o = en_mine(i);
        float *hp = o ? npc_hp(o) : NULL;
        int aim = g_enAim;
        if (!hp || *hp <= 0.f) continue;   /* a los caidos los retira made_tick */
        *(int *)(o + 0xd4) = aim > 3 ? 3 : aim;   /* lo mismo que en los aliados (ra_tick) */
        memcpy(o + 0xc0, g_aimMiss[aim], sizeof g_aimMiss[aim]);
        *(int *)(o + 0xd8) = aim >= 3 ? 130 : 100;
        *(int *)(o + 0xdc) = aim >= 3 ? 1600 : 100;
        if (g_enHunt && now - g_enBorn[i] >= 3000) hunt_tick(o, N_SLOT + i, now);
    }
}
static void en_action(int what)
{
    static const char *const nm[] = {"alemanes", "rusos", "alemanes y rusos"};
    if (what == 4) { g_enHunt = !g_enHunt; snprintf(g_msg, sizeof g_msg, g_enHunt ? "Los enemigos saldran a cazar" : "Los enemigos se quedaran en su sitio"); return; }
    if ((what >= 1 && what <= 3) || what == 6) { snprintf(g_msg, sizeof g_msg, "Cambia con izquierda / derecha"); return; }
    if (((PFN_CHEAT)0x60d650)()) {   /* como los aliados: en el coop en red, solo el anfitrion */
        if (!net_coop()) { snprintf(g_msg, sizeof g_msg, "En red solo en el coop ([Red] Aliados=1)"); return; }
        if (!*(BYTE *)0x804a14) { snprintf(g_msg, sizeof g_msg, "En red solo los crea el anfitrion"); return; }
    }
    if (!local_at(0) || !g_oPlayerUpd) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    if (what == 5) { __sync_lock_test_and_set(&g_enDel, 1); snprintf(g_msg, sizeof g_msg, "Borrando..."); return; }
    if (!g_soldN) { snprintf(g_msg, sizeof g_msg, "Falta enemigos.dat: ejecuta PrepararAliados.bat"); return; }
    if (g_enSel < 2) __sync_fetch_and_add(&g_enReq[g_enSel], g_enBatch);
    else {   /* mitad y mitad; el que sobra, una vez de cada bando */
        static int odd;
        int a = g_enBatch / 2 + (g_enBatch & 1 & (odd ^= g_enBatch & 1));
        __sync_fetch_and_add(&g_enReq[0], a); __sync_fetch_and_add(&g_enReq[1], g_enBatch - a);
    }
    snprintf(g_msg, sizeof g_msg, "%d %s en camino (habia %d)", g_enBatch, nm[g_enSel], en_alive());
}
static void en_value(int sub, char *out, int n)
{
    static const char *const nm[] = {"alemanes", "rusos", "los dos"};
    if (sub == -81) snprintf(out, n, "< %s >", nm[g_enSel]);
    else if (sub == -82) snprintf(out, n, "< %d >", g_enBatch);
    else if (sub == -83) snprintf(out, n, "< %s >", g_aimName[g_enAim]);
    else if (sub == -84) snprintf(out, n, "%s", g_enHunt ? "SI" : "NO");
    else if (sub == -86) { if (g_enGone) snprintf(out, n, "< a los %d s >", g_enGone); else snprintf(out, n, "< NO >"); }
    else out[0] = 0;
}
__attribute__((used)) static void __cdecl player_upd(BYTE *p)
{
    if (!local_ok(p)) return;
    ra_apply(p);
    ra_delete_tick();
    ra_bodies_tick();
    ra_tick();
    en_tick();
    made_tick();
    los_tick();
    tp_apply(p);
    nc_apply(p);
    lean_tick(p);
    aim_tick(p);
    bits_apply(p);
    god_tick();
    if (g_local != p) {
        char m[160];
        snprintf(m, sizeof m, "jugador local %p, su sistema de armas %p (el guardado %p) (%%d)", p, *(void **)(p + 0x34), g_wsys);
        logr(m, 0);
    }
    g_local = p;
    g_localWs = *(void **)(p + 0x34);
    g_localTick = GetTickCount();
    if (!g_dropReq || (g_dropTarget && g_dropTarget != p)) return;
    g_dropReq = 0;
    drop_now(p, "hilo del juego");
}
void hkPlayerUpd(void);
__asm__(".text\n_hkPlayerUpd:\n\tpushl %ecx\n\tpushl %ecx\n\tcall _player_upd\n\taddl $4, %esp\n"
        "\tpopl %ecx\n\tjmp *_g_oPlayerUpd\n");
static void drop_game(void)
{
    BYTE *hands, *item, *p, *ws;
    int t, live;
    live = g_oPlayerUpd && g_local && GetTickCount() - g_localTick < 500;
    if (local_count() >= 2) { p = local_at(sel_player()); g_dropTarget = p; }
    else { p = live ? (BYTE *)g_local : local_of_wsys(); g_dropTarget = NULL; }
    if (!p) {
        snprintf(g_msg, sizeof g_msg, give_ok() ? "No encuentro al jugador local" : "Aun no hay jugador: entra en una mision");
        logr("soltar: sin jugador local (%d)", live);
        return;
    }
    ws = *(BYTE **)(p + 0x34);
    hands = *(BYTE **)(ws + 0x68);
    if (!hands || IsBadReadPtr(hands, 4)) { snprintf(g_msg, sizeof g_msg, "No tienes nada en las manos"); return; }
    item = ((BYTE *(__thiscall *)(void *))(*(DWORD **)hands)[3])(hands);
    if (!item || IsBadReadPtr(item, 0x10)) { snprintf(g_msg, sizeof g_msg, "No tienes nada en las manos"); return; }
    t = *(int *)(item + 0xc);
    if (!drop_allow(t) || drop_block(t)) {
        snprintf(g_msg, sizeof g_msg, t >= 19 && t <= 23 ? "Activa \"Permitir soltar fusiles y pistolas\""
                                                       : "Esto no se puede soltar (tipo %d)", t);
        logr("soltar: el tipo %d no se puede soltar", t);
        return;
    }
    logr(live ? "soltar: pedido para el tipo %d (hilo del juego)" : "soltar: pedido para el tipo %d (menu)", t);
    if (live) g_dropReq = 1; /* lo hace la actualizacion del jugador local, en el hilo del juego */
    else drop_now(p, "menu");
    snprintf(g_msg, sizeof g_msg, "Soltando: %s", t >= 1 && t <= 39 ? g_items[t] : "?");
}
static void menu_select(void)
{
    MENTRY *e = &g_menus[g_cur].e[g_sel[g_cur]];
    if (e->sub <= 0 && net_block()) { snprintf(g_msg, sizeof g_msg, "El trainer no funciona en partidas online"); return; }
    if (e->sub > 0) { if (g_depth < 8) g_back[g_depth++] = g_cur; g_cur = e->sub; }
    else if (e->sub == -1) {
        static const int w[] = {7, 8, 9, 10, 11, 12, 15, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
        int k;
        for (k = 0; k < (int)(sizeof w / sizeof w[0]); k++) give(w[k], 1, "menu arsenal");
        if (give_ok()) snprintf(g_msg, sizeof g_msg, "Dado todo el arsenal");
    } else if (e->sub == -2) {
        int t;
        for (t = 1; t <= 6; t++) give(t, 200, "menu municion");
        give(38, 20, "menu municion");
        if (give_ok()) snprintf(g_msg, sizeof g_msg, "Municion llena (200 de cada tipo)");
    } else if (e->sub == -3) drop_held(1);
    else if (e->sub == -4) drop_game();
    else if (e->sub == -21) {
        g_dropRifles = !g_dropRifles; e->qty = g_dropRifles;
        snprintf(g_msg, sizeof g_msg, g_dropRifles ? "Fusiles y pistolas: se pueden soltar" : "Fusiles y pistolas: como en el juego");
    }
    else if (e->sub == -22) god_toggle();
    else if (e->sub == -25) nc_toggle();
    else if (e->sub == -28) ff_toggle();
    else if (e->sub == -27) {
        g_aimOn = !g_aimOn;
        snprintf(g_msg, sizeof g_msg, g_aimOn ? "Apuntar al hombro: manten la tecla (Espacio)" : "Apuntar al hombro desactivado");
    }
    else if (e->sub == -26) {
        g_leanOn = !g_leanOn;
        snprintf(g_msg, sizeof g_msg, g_leanOn ? "Asomarse: Ctrl+A izquierda, Ctrl+D derecha (parado)" : "Asomarse desactivado");
    }
    else if (e->sub == -23) player_toggle();
    else if (e->sub == -24) {
        g_names = !g_names;
        snprintf(g_msg, sizeof g_msg, g_names ? "Nombre al apuntar: siempre" : "Nombre al apuntar: como en el juego");
    }
    else if (e->sub <= -80) { en_action(-80 - e->sub); logr(g_msg, 0); }
    else if (e->sub <= -60) { ra_action(-60 - e->sub); logr(g_msg, 0); }
    else if (e->sub <= -50) tp_action(-50 - e->sub);
    else if (e->sub <= -40) bit_toggle(-40 - e->sub, e->label);
    else if (e->sub <= -30) name_toggle(-30 - e->sub);
    else if (e->sub == -20) snprintf(g_msg, sizeof g_msg, "Cambia el tipo con izquierda / derecha");
    else if (e->sub <= -10) ally_action(-10 - e->sub);
    else give(e->type, e->qty, "menu");
}
static void fill(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    RECT r = {x, y, x + w, y + h};
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}
static void text(HDC dc, int x, int y, int w, int h, const char *s, COLORREF c, UINT fl)
{
    RECT r = {x, y, x + w, y + h};
    SetTextColor(dc, c);
    DrawTextA(dc, s, -1, &r, fl | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}
static int menu_height(void) { return HEADH + 26 + g_menus[g_cur].n * ROWH + 30; }
static void menu_paint(HWND h)
{
    PAINTSTRUCT ps;
    HDC wdc = BeginPaint(h, &ps), dc = CreateCompatibleDC(wdc);
    int n = g_menus[g_cur].n, H = menu_height(), i;
    HBITMAP bm = CreateCompatibleBitmap(wdc, MW, H);
    HGDIOBJ obm = SelectObject(dc, bm);
    HFONT big = CreateFontA(30, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Georgia");
    HFONT fnt = CreateFontA(18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    HFONT sm = CreateFontA(15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
    HGDIOBJ of = SelectObject(dc, big);
    char buf[64];
    SetBkMode(dc, TRANSPARENT);
    fill(dc, 0, 0, MW, HEADH, RGB(120, 18, 18));
    fill(dc, 0, HEADH - 4, MW, 4, RGB(200, 160, 60));
    text(dc, 0, 0, MW, HEADH - 4, "SNIPER ELITE", RGB(245, 235, 210), DT_CENTER);
    SelectObject(dc, sm);
    fill(dc, 0, HEADH, MW, 26, RGB(10, 10, 10));
    if (local_count() >= 2) snprintf(buf, sizeof buf, "%s - JUGADOR %d", g_menus[g_cur].title, sel_player() + 1);
    else snprintf(buf, sizeof buf, "%s", g_menus[g_cur].title);
    text(dc, 10, HEADH, MW - 20, 26, buf, RGB(200, 160, 60), DT_LEFT);
    snprintf(buf, sizeof buf, "%d / %d", g_sel[g_cur] + 1, n);
    text(dc, 10, HEADH, MW - 20, 26, buf, RGB(200, 200, 200), DT_RIGHT);
    SelectObject(dc, fnt);
    for (i = 0; i < n; i++) {
        MENTRY *e = &g_menus[g_cur].e[i];
        int y = HEADH + 26 + i * ROWH, on = i == g_sel[g_cur];
        COLORREF fg = on ? RGB(15, 15, 15) : RGB(235, 235, 235);
        fill(dc, 0, y, MW, ROWH, on ? RGB(235, 235, 235) : RGB(22, 22, 22));
        text(dc, 12, y, MW - 24, ROWH, e->label, fg, DT_LEFT);
        if (e->sub > 0) text(dc, 12, y, MW - 24, ROWH, ">", fg, DT_RIGHT);
        else if (e->sub == -21) text(dc, 12, y, MW - 24, ROWH, e->qty ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -22) text(dc, 12, y, MW - 24, ROWH, g_godOn[sel_player()] ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -28) text(dc, 12, y, MW - 24, ROWH, ff_on() ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -25) text(dc, 12, y, MW - 24, ROWH, g_ncOn[sel_player()] ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -26) text(dc, 12, y, MW - 24, ROWH, g_leanOn ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -27) text(dc, 12, y, MW - 24, ROWH, g_aimOn ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -24) text(dc, 12, y, MW - 24, ROWH, g_names ? "SI" : "NO", on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub <= -60) {
            if (e->sub <= -80) en_value(e->sub, buf, sizeof buf); else ra_value(e->sub, buf, sizeof buf);
            text(dc, 12, y, MW - 24, ROWH, buf, on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        }
        else if (e->sub <= -50) ;
        else if (e->sub <= -30) text(dc, 12, y, MW - 24, ROWH, (e->sub <= -40 ? bit_on(-40 - e->sub) : g_nameOn[-30 - e->sub]) ? "SI" : "NO",
                                     on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        else if (e->sub == -23) {
            snprintf(buf, sizeof buf, local_count() >= 2 ? "< %d >" : "%d (solo)", sel_player() + 1);
            text(dc, 12, y, MW - 24, ROWH, buf, on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        }
        else if (e->sub == 0 || e->sub == -20) {
            snprintf(buf, sizeof buf, "< %d >", e->qty);
            text(dc, 12, y, MW - 24, ROWH, buf, on ? RGB(120, 18, 18) : RGB(200, 160, 60), DT_RIGHT);
        }
    }
    SelectObject(dc, sm);
    fill(dc, 0, H - 30, MW, 30, RGB(10, 10, 10));
    text(dc, 10, H - 30, MW - 20, 30, g_msg, RGB(200, 200, 200), DT_LEFT | DT_END_ELLIPSIS);
    BitBlt(wdc, 0, 0, MW, H, dc, 0, 0, SRCCOPY);
    SelectObject(dc, of); DeleteObject(big); DeleteObject(fnt); DeleteObject(sm);
    SelectObject(dc, obm); DeleteObject(bm); DeleteDC(dc);
    EndPaint(h, &ps);
}
static LRESULT CALLBACK menu_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_PAINT) { menu_paint(h); return 0; }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcA(h, msg, wp, lp);
}
static BOOL CALLBACK find_game(HWND h, LPARAM lp)
{
    DWORD pid;
    (void)lp;
    GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && h != g_ov && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) { g_game = h; return FALSE; }
    return TRUE;
}
static void menu_place(void)
{
    POINT p = {30, 70};
    if (!g_game || !IsWindow(g_game)) { g_game = NULL; EnumWindows(find_game, 0); }
    if (g_game) ClientToScreen(g_game, &p);
    SetWindowPos(g_ov, HWND_TOPMOST, p.x, p.y, MW, menu_height(), SWP_NOACTIVATE);
    InvalidateRect(g_ov, NULL, FALSE);
}
static void menu_refresh(void)
{
    if (g_ov && IsWindowVisible(g_ov)) InvalidateRect(g_ov, NULL, FALSE);
}
static int key_rep(int down, int *was, int *held)
{
    /* pulsacion nueva, o repeticion si se mantiene */
    int r = 0;
    if (down && !*was) { r = 1; *held = 0; }
    else if (down && ++*held > 12) { r = 1; *held = 9; }
    *was = down;
    return r;
}
static DWORD WINAPI menu_thread(LPVOID p)
{
    WNDCLASSA wc;
    MSG m;
    int wIns = 0, w8 = 0, w2 = 0, w5 = 0, w0 = 0, w4 = 0, w6 = 0, h8 = 0, h2 = 0, h4 = 0, h6 = 0;
    (void)p;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = menu_proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "SEResearchTrainer";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_ov = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
                           "SEResearchTrainer", "Trainer", WS_POPUP, 0, 0, MW, 200, NULL, NULL, wc.hInstance, NULL);
    SetLayeredWindowAttributes(g_ov, 0, 235, LWA_ALPHA);
    for (;;) {
        HWND fg = GetForegroundWindow();
        DWORD pid = 0;
        int focus, vis = IsWindowVisible(g_ov), redraw = 0, ins;
        if (fg) GetWindowThreadProcessId(fg, &pid);
        focus = pid == GetCurrentProcessId();
        /* abrir/cerrar: Insert, la tecla del signo "¿" (la que sea en la distribucion del teclado) o Ctrl+M */
        {
            static int vkq = -2;
            if (vkq == -2) { SHORT r = VkKeyScanA((CHAR)0xBF); vkq = r == -1 ? -1 : (r & 0xff); }
            ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0
               || (vkq > 0 && (GetAsyncKeyState(vkq) & 0x8000) != 0)
               || ((GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('M') & 0x8000));
        }
        if (focus && ins && !wIns) {
            if (vis) ShowWindow(g_ov, SW_HIDE);
            else { menu_place(); ShowWindow(g_ov, SW_SHOWNOACTIVATE); }
            vis = !vis;
        }
        wIns = ins;
        if (vis && !focus) { ShowWindow(g_ov, SW_HIDE); vis = 0; }
        if (vis) {
            int n = g_menus[g_cur].n, *s = &g_sel[g_cur];
            MENTRY *e = &g_menus[g_cur].e[*s];
#define DOWN2(a, b) (((GetAsyncKeyState(a) | GetAsyncKeyState(b)) & 0x8000) != 0)
            int up = key_rep(DOWN2(VK_UP, VK_NUMPAD8), &w8, &h8);
            int dn = key_rep(DOWN2(VK_DOWN, VK_NUMPAD2), &w2, &h2);
            int lf = key_rep(DOWN2(VK_LEFT, VK_NUMPAD4), &w4, &h4);
            int rt = key_rep(DOWN2(VK_RIGHT, VK_NUMPAD6), &w6, &h6);
            int k5 = DOWN2(VK_RETURN, VK_NUMPAD5), k0 = DOWN2(VK_BACK, VK_NUMPAD0);
            if (up) { *s = (*s + n - 1) % n; redraw = 1; }
            if (dn) { *s = (*s + 1) % n; redraw = 1; }
            if ((lf || rt) && e->sub == 0) {
                int step = e->qty >= 20 ? 10 : 1;
                e->qty += rt ? step : -step;
                if (e->qty < 1) e->qty = 1;
                if (e->qty > 999) e->qty = 999;
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -20) {   /* tipo de aliado: 74-77 (resistencia GR) */
                e->qty += rt ? 1 : -1;
                if (e->qty < 74) e->qty = 77;
                if (e->qty > 77) e->qty = 74;
                snprintf(g_msg, sizeof g_msg, "Los aliados seran de tipo %d", e->qty);
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -61) { g_raSel = (g_raSel + (rt ? 1 : N_RA - 1)) % N_RA; redraw = 1; }
            if ((lf || rt) && e->sub == -62) { g_rawSel = (g_rawSel + (rt ? 1 : N_RAW - 1)) % N_RAW; redraw = 1; }
            if ((lf || rt) && e->sub == -81) { g_enSel = (g_enSel + (rt ? 1 : 2)) % 3; redraw = 1; }
            if ((lf || rt) && e->sub == -83) { g_enAim = (g_enAim + (rt ? 1 : 4)) % 5; redraw = 1; }
            if ((lf || rt) && e->sub == -82) { g_enBatch = map_batch(g_enBatch, rt); redraw = 1; }
            if ((lf || rt) && e->sub == -86) {
                static const int v[] = {0, 3, 5, 10, 20, 30, 60};
                int k = 0;
                while (k < 6 && v[k] != g_enGone) k++;
                g_enGone = v[(k + (rt ? 1 : 6)) % 7];
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -79) { g_raMapBatch = map_batch(g_raMapBatch, rt); redraw = 1; }
            if ((lf || rt) && e->sub == -72) {
                g_raAim = (g_raAim + (rt ? 1 : 4)) % 5;
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -71) {
                static const int v[] = {1, 2, 5, 10, 20};
                int k = 0;
                while (k < 4 && v[k] != g_raBatch) k++;
                g_raBatch = v[(k + (rt ? 1 : 4)) % 5];
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -70) {
                static const int v[] = {16, 32, 64, 128, 256, 1000};
                int k = 0;
                while (k < 5 && v[k] != g_raMax) k++;
                g_raMax = v[(k + (rt ? 1 : 5)) % 6];
                redraw = 1;
            }
            if ((lf || rt) && e->sub == -23) { player_toggle(); redraw = 1; }
            {
                /* mantener Enter repite en las dos opciones de aparecer aliados */
                static DWORD t5;
                int again = k5 && w5 && (e->sub == -60 || e->sub == -73 || e->sub == -74 || e->sub == -75 || e->sub == -78 || e->sub == -80) && GetTickCount() - t5 > 400;
                if ((k5 && !w5) || again) { t5 = GetTickCount(); menu_select(); redraw = 1; }
            }
            if (k0 && !w0 && g_depth > 0) { g_cur = g_back[--g_depth]; redraw = 1; }
            w5 = k5; w0 = k0;
            if (redraw) menu_place();
        }
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        Sleep(16);
    }
    return 0;
}

/* ---- NPC (Fin): volcado de la lista de NPC del nivel ----
 * 0x75a35c = tabla de NPC (la que recorre la musica, 0x4a72c0): +0 cubetas, +4 cuantas; cada nodo +0 objeto,
 * +8 siguiente. Por cada NPC se guarda su vtabla, su posicion, los textos a los que apunta y los primeros
 * 0x800 bytes, para encontrar el campo del bando comparando rusos y alemanes. */
static int str_at(DWORD p, char *out, int n)
{
    const char *c = (const char *)p;
    int i;
    if (p < 0x10000 || IsBadReadPtr(c, 4)) return 0;
    for (i = 0; i < n - 1 && !IsBadReadPtr(c + i, 1) && c[i]; i++) {
        if (c[i] < 32 || c[i] > 126) return 0;
        out[i] = c[i];
    }
    out[i] = 0;
    return i >= 3 && i < n - 1 && !IsBadReadPtr(c + i, 1) && !c[i];
}
static void dump_npcs(void)
{
    /* cuatro tablas de entidades por clase: 0x75a340 (cuerpos que el HUD nombra al apuntar: tipo en +0xf4),
     * 0x75a35c (NPC con IA en +0x280), 0x75a378 y 0x75a390 (la del juego en red) */
    static const DWORD lists[4] = {0x75a340, 0x75a35c, 0x75a378, 0x75a390};
    char p[MAX_PATH];
    FILE *f;
    int li, cnt = 0;
    snprintf(p, sizeof p, "%sSniperElite.Research.npc.txt", g_dir);
    f = fopen(p, "w");
    if (!f) return;
    for (li = 0; li < 4; li++) {
        DWORD *list = (DWORD *)lists[li], **bk;
        int b, n;
        if (IsBadReadPtr(list, 8)) continue;
        bk = (DWORD **)list[0]; n = (int)list[1];
        fprintf(f, "=== lista %08lx (%d cubetas)", lists[li], n); fputc(10, f);
        if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) continue;
        for (b = 0; b < n; b++) {
            DWORD *node;
            for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
                BYTE *o = (BYTE *)node[0];
                int k, ns = 0;
                if (!o || IsBadReadPtr(o, 0x800)) continue;
                cnt++;
                fprintf(f, "NPC %p lista %08lx vtabla %08lx clave %08lx", o, lists[li], *(DWORD *)o, node[1]);
                {
                    BYTE *vb = *(BYTE **)(o + 4), *nd;
                    if (vb && !IsBadReadPtr(vb, 12) && !IsBadReadPtr(o + 4 + *(int *)(vb + 8) + 0xc, 4)) {
                        nd = *(BYTE **)(o + 4 + *(int *)(vb + 8) + 0xc);
                        if (nd && !IsBadReadPtr(nd + 8, 12)) fprintf(f, " pos (%.1f, %.1f, %.1f)", *(float *)(nd + 8), *(float *)(nd + 0xc), *(float *)(nd + 0x10));
                    }
                }
                for (k = 0; k < 0x800 && ns < 6; k += 4) {
                    char t[40];
                    if (str_at(*(DWORD *)(o + k), t, sizeof t)) { fprintf(f, " [+%x \"%s\"]", k, t); ns++; }
                }
                fputc(10, f);
                for (k = 0; k < 0x800; k += 4) {
                    if (k % 64 == 0) fprintf(f, "  %03x:", k);
                    fprintf(f, " %08lx", *(DWORD *)(o + k));
                    if (k % 64 == 60) fputc(10, f);
                }
            }
        }
    }
    fclose(f);
    logr("volcadas %d entidades en SniperElite.Research.npc.txt", cnt);
}

/* ---- Aliados (experimental) ----
 * Comparando al piloto de Extract the Pilot (tipo 75 "GR") y al civil (19 "Mechanic") con los NKVD (IA, clase 0x714b98,
 * tabla 0x75a35c): +0xec actitud (amigos 1, enemigos -1), +0x1f8 (civil 0, piloto 1, enemigos 2), +0x178 tipo de
 * soldado, +0x2f0 a quien sigue (1000 = jugador 1, 999 = nadie), +0x324 id de su cuerpo. El cuerpo (clase 0x710a28,
 * tabla 0x75a340, el que nombra el HUD) tiene el id en +0xcc y el tipo en +0xf4 (nombre y color al apuntar). */
static BYTE *body_of(BYTE *ai)
{
    DWORD *list = (DWORD *)0x75a340, **bk, id = *(DWORD *)(ai + 0x324);
    int b, n;
    if (IsBadReadPtr(list, 8)) return NULL;
    bk = (DWORD **)list[0]; n = (int)list[1];
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) return NULL;
    for (b = 0; b < n; b++) {
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0];
            if (o && !IsBadReadPtr(o, 0x100) && *(DWORD *)o == 0x710a28 && *(DWORD *)(o + 0xcc) == id) return o;
        }
    }
    return NULL;
}
/* el bando sale del tipo de soldado: 0x72620c[tipo] (0x5dd0b0) = 0 neutral (19 Mechanic), 1 resistencia GR
 * (74-77, el piloto es el 75), 3 rusos/NKVD; 0x726014[tipo] = su nombre. Hacer aliado = vestirlo de GR (en la IA
 * +0x178 y en el cuerpo +0xf4) y copiar la actitud del piloto (+0xec 1, +0x1f8 1). */
static void make_ally(BYTE *o)
{
    char m[200];
    BYTE *bd = body_of(o);
    snprintf(m, sizeof m, "aliado: NPC %p cuerpo %p tipo %ld (bando %ld) actitud %ld, +1f8 %ld -> tipo %d (GR), actitud 1, +1f8 1",
             o, bd, *(long *)(o + 0x178), *(long *)(o + 0x178) > 0 && *(long *)(o + 0x178) < 0x7f ? (long)((DWORD *)0x72620c)[*(long *)(o + 0x178)] : -1L,
             *(long *)(o + 0xec), *(long *)(o + 0x1f8), g_m6[0].qty);
    logr(m, 0);
    *(int *)(o + 0x178) = g_m6[0].qty;
    if (bd) *(int *)(bd + 0xf4) = g_m6[0].qty;
    *(int *)(o + 0xec) = 1;
    *(int *)(o + 0x1f8) = 1;
    /* equipo (1 resistencia, 2 alemanes, 3 rusos): sin esto solo parece aliado y sigue siendo de los suyos */
    *(int *)(o + 8) = 1;
    if (bd) *(int *)(bd + 0x10) = 1;
}
static int ent_pos(BYTE *o, float *p)
{
    BYTE *vb, *nd;
    if (!o || IsBadReadPtr(o, 8)) return 0;
    vb = *(BYTE **)(o + 4);
    if (!vb || IsBadReadPtr(vb, 12) || IsBadReadPtr(o + 4 + *(int *)(vb + 8) + 0xc, 4)) return 0;
    nd = *(BYTE **)(o + 4 + *(int *)(vb + 8) + 0xc);
    if (!nd || IsBadReadPtr(nd + 8, 12)) return 0;
    memcpy(p, nd + 8, 12);
    return 1;
}
static int player_pos(float *p)
{
    /* el sistema de armas guarda en +4 el id de su dueno (0x51b9b0); 0x464d00 lo busca en la lista de entidades */
    BYTE *pl;
    void *ws = cur_wsys();
    if (!ws) return 0;
    pl = ((BYTE *(__thiscall *)(void *, DWORD, int))0x464d00)((void *)0x75a4e4, ((DWORD *)ws)[1], 1);
    return ent_pos(pl, p);
}
/* despierto: bit 0 de IA+0xc apagado (encendido = espera a que un evento lo active, ni se ve ni actua) */
static int npc_awake(BYTE *o) { return !(*(DWORD *)(o + 0xc) & 1); }
static void ally_action(int what)
{
    DWORD *list = (DWORD *)0x75a35c, **bk;
    float me[3], best = 1e9f;
    BYTE *nr = NULL;
    DWORD mine;
    int b, n, cnt = 0;
    char m[160];
    if (what == 4) { dump_npcs(); snprintf(g_msg, sizeof g_msg, "NPC guardados en SniperElite.Research.npc.txt"); return; }
    if (!player_pos(me)) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    { void *ws = cur_wsys(); mine = ws ? ((DWORD *)ws)[1] : 1000; }
    if (IsBadReadPtr(list, 8)) return;
    bk = (DWORD **)list[0]; n = (int)list[1];
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) return;
    for (b = 0; b < n; b++) {
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0];
            float p[3], d;
            if (!o || IsBadReadPtr(o, 0x300) || *(DWORD *)o != 0x714b98 || !ent_pos(o, p) || !npc_awake(o)) continue;
            if (what == 2 && (*(DWORD *)(o + 0x2f0) != mine || *(int *)(o + 0x2f8) != 5)) continue;   /* solo los que me siguen */
            d = (p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) + (p[2] - me[2]) * (p[2] - me[2]);
            if (what == 3) {
                if (d < 15.f * 15.f) {
                    make_ally(o); cnt++;
                }
            } else if (d < best && npc_hp(o) && *npc_hp(o) > 0.f) { best = d; nr = o; }
        }
    }
    if (what == 3) { snprintf(g_msg, sizeof g_msg, "%d NPC hechos aliados (a menos de 15 m)", cnt); return; }
    if (!nr) { snprintf(g_msg, sizeof g_msg, what == 2 ? "Ninguno te esta siguiendo" : "No hay NPC cerca"); return; }
    snprintf(m, sizeof m, "NPC %p a %.1f m: bando %%d, sigue a %ld, +2f8 %ld", nr, sqrtf(best), *(long *)(nr + 0x2f0), *(long *)(nr + 0x2f8));
    logr(m, *(int *)(nr + 0x1f8));
    if (what == 0) { make_ally(nr); snprintf(g_msg, sizeof g_msg, "NPC a %.0f m: ahora aliado", sqrtf(best)); }
    else if (what == 5) {
        BYTE *bd = body_of(nr);
        snprintf(m, sizeof m, "vestir como GR: NPC %p tipo %%d, cuerpo %p", nr, bd);
        logr(m, *(int *)(nr + 0x178));
        *(int *)(nr + 0x178) = g_m6[0].qty;
        if (bd) *(int *)(bd + 0xf4) = g_m6[0].qty;
        snprintf(g_msg, sizeof g_msg, bd ? "NPC a %.0f m: ahora es GR" : "NPC a %.0f m: tipo cambiado (sin cuerpo)", sqrtf(best));
    }
    else if (what == 1 || what == 2) {
        void *ws = cur_wsys();
        if (!g_oPlayerUpd || !ws || ((PFN_CHEAT)0x60d650)()) { snprintf(g_msg, sizeof g_msg, "Solo en campana y coop local"); return; }
        if (!fol_set(nr, what == 1 ? ((DWORD *)ws)[1] : LEAD_FREE)) { snprintf(g_msg, sizeof g_msg, "Ya te siguen %d NPC del mapa", N_FOL); return; }
        snprintf(g_msg, sizeof g_msg, what == 1 ? "NPC a %.0f m: te sigue" : "NPC a %.0f m: va libre", sqrtf(best));
    }
}

/* ---- Modelos que el nivel no trae ----
 * 0x4aefd0 carga el nivel (nombre en *(char **)0x7b7308) y, si es coop en red (0x60d6a0), anade Misc\\MPChars\\CoChars.asr
 * con 0x43ffa0(archivo, 0). Se cambia esa llamada a 0x60d6a0 (0x4af044) para anadir en el mismo punto los modelos de
 * [Modelos] Extra, sacados de los niveles del usuario con extraer_modelos.exe (scripts\\research\\modelos\\<modelo>.asr).
 * 0x42fb50(nombre) busca un modelo cargado: si el nivel ya lo trae no se anade. Solo fuera de la red (0x60d650). */
static char g_extra[32][32];
static int g_extraN;
static char __cdecl hkLevelLoaded(void)
{
    const char *lv = *(const char **)0x7b7308;
    int i;
    memset(g_fol, 0, sizeof g_fol);
    memset(g_raDead, 0, sizeof g_raDead);
    memset(g_raGuid, 0, sizeof g_raGuid);   /* nivel nuevo: los creados ya no existen y su guid se reutiliza */
    memset(g_enGuid, 0, sizeof g_enGuid);
    memset(g_made, 0, sizeof g_made);
    if (g_extraN && (!((PFN_CHEAT)0x60d650)() || net_coop()) && !(lv && !IsBadReadPtr(lv, 1) && (strstr(lv, "frontend") || strstr(lv, "Frontend"))))
        for (i = 0; i < g_extraN; i++) {
            char rel[96], full[MAX_PATH], m[200];
            const char *r;
            snprintf(full, sizeof full, "%sresearch\\modelos\\%s.asr", g_dir, g_extra[i]);
            snprintf(rel, sizeof rel, "scripts\\research\\modelos\\%s.asr", g_extra[i]);
            if (((void *(__cdecl *)(const char *))0x42fb50)(g_extra[i])) r = "ya lo trae el nivel";
            else if (GetFileAttributesA(full) == INVALID_FILE_ATTRIBUTES) r = "falta su archivo (extraer_modelos.exe)";
            else {
                ((char (__cdecl *)(const char *, int))0x43ffa0)(rel, 0);
                r = ((void *(__cdecl *)(const char *))0x42fb50)(g_extra[i]) ? "anadido" : "NO se pudo cargar";
            }
            snprintf(m, sizeof m, "modelos: %s en %.60s: %s (%%d)", g_extra[i], lv ? lv : "?", r);
            logr(m, i);
        }
    en_models();
    mounts_fix();
    return ((PFN_CHEAT)0x60d6a0)();
}
static void models_init(const char *ini)
{
    BYTE *c = (BYTE *)0x4af044;
    char v[512], *q;
    DWORD old;
    GetPrivateProfileStringA("Modelos", "Extra", "", v, sizeof v, ini);
    g_netAllies = GetPrivateProfileIntA("Red", "Aliados", 0, ini) != 0;
    g_followRun = GetPrivateProfileIntA("Seguir", "Correr", 1, ini) != 0;
    {
        char w[32];
        GetPrivateProfileStringA("Seguir", "Velocidad", "7", w, sizeof w, ini);
        g_runMax = (float)atof(w);
        if (g_runMax < 5.f) g_runMax = 5.f;
        if (g_runMax > 12.f) g_runMax = 12.f;
    }
    for (q = strtok(v, " ,\t"); q && *q != ';' && g_extraN < 32; q = strtok(NULL, " ,\t"))
        if (strlen(q) < sizeof g_extra[0] && !strpbrk(q, "%\\/:.")) strcpy(g_extra[g_extraN++], q);
    if (!g_extraN && !g_soldN) return;
    if (IsBadReadPtr(c, 5) || c[0] != 0xE8 || (DWORD)(c + 5) + *(DWORD *)(c + 1) != 0x60d6a0) {
        logr("modelos: no se pudo enganchar la carga del nivel (%d)", 0); return;
    }
    VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
    *(DWORD *)(c + 1) = (DWORD)hkLevelLoaded - (DWORD)(c + 5);
    VirtualProtect(c, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), c, 5);
}

static const char *const g_rifles[7] = {"springfield", "nagan_scope", "mauser_scope", "nagan", "mauser", "machgun", "Knife"};
static void swap_rifles(const char *ini)
{
    static const char *const key[3] = {"G43", "Mosin", "SVT"};
    DWORD *tab = (DWORD *)0x726448, orig[7], old;
    int k, j;
    if (IsBadReadPtr(tab, 28)) return;
    memcpy(orig, tab, sizeof orig);
    for (k = 0; k < 7; k++) if (IsBadReadPtr((void *)orig[k], 4) || strcmp((const char *)orig[k], g_rifles[k])) return;   /* exe distinto */
    for (k = 0; k < 3; k++) {
        char v[32];
        GetPrivateProfileStringA("Rifles", key[k], g_rifles[k], v, sizeof v, ini);
        for (j = 0; j < 7; j++) if (!_stricmp(v, g_rifles[j]) && j != k) {
            VirtualProtect(&tab[k], 4, PAGE_READWRITE, &old);
            tab[k] = orig[j];
            VirtualProtect(&tab[k], 4, old, &old);
        }
    }
}
static void write_ini(const char *ini)
{
    FILE *f = fopen(ini, "w");
    if (!f) return;
    fprintf(f, "; Sniper Elite - Research (trainer experimental)\n"
               "; Modelo que se ve en cada rifle del jugador (y de los NPC que lo lleven):\n"
               "; springfield, nagan_scope, mauser_scope, nagan (Mosin sin mira), mauser (Kar98k sin mira).\n"
               "; El modelo tiene que estar cargado en el nivel (mauser: U-Bahn); si no, puede no verse o colgarse.\n\n"
               "[Volcado]\nActivado=0   ; 1 = guardar cada nivel descomprimido en scripts\\research (unos 80 MB por nivel)\n\n"
               "[Rifles]\nG43=springfield\nMosin=nagan_scope\nSVT=mauser_scope\n\n"
               "[Trucos]\n; 1 = activado al empezar. Tambien desde el menu (Insert)\nGodmode=0\nReb00=0\nPanzer=0\nStealth=0\nRatbomb=0\n"
               "; 1 = asomarse a los lados con Ctrl+A y Ctrl+D (estando parado, de pie o agachado)\nAsomarse=1\n"
               "; 1 = con automaticas y rifles sin mira, apuntar al hombro manteniendo una tecla (codigo VK: 32 = Espacio)\nApuntarAlHombro=1\nTeclaHombro=32\n\n"
               "[Modelos]\n; Modelos para los aliados y algunas armas. Los prepara PrepararAliados.bat con tu copia del juego\n"
               "Extra=%s\n\n"
               "[Seguir]\n; 1 = los que te siguen corren de verdad (0 = como el juego original)\nCorrer=1\n"
               "; Velocidad maxima de los aliados, en metros por segundo (el juego no pasa de 5; de 5 a 12)\nVelocidad=7\n\n"
               "[Enemigos]\n; 1 = se pueden generar alemanes y rusos (0 = no cargar sus modelos)\nActivado=1\n; segundos que tardan en desaparecer los caidos que generaste, aliados o enemigos (0 = se quedan)\nRetirarCaidos=5\n\n"
               "[Red]\n; EXPERIMENTAL: 1 = generar aliados y enemigos tambien en el coop en red (solo el anfitrion; sin probar con otros PC)\nAliados=0\n\n"
               "[HUD]\n; 1 = nombre del personaje al apuntar en todos los niveles\nNombreAlApuntar=1\n",
               "mauser,nagan,bucket,resistance1,resistance2,resistance3,resistance4,resistance5,agent1,agent4,agent5,agent8,1aresistance4,1aresistance5,scientist1,scientist2,scientist5,pilot,mechanic1,mechanic2");
    fclose(f);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        static const BYTE eC[] = {0xa0, 0xe8, 0x99, 0x78, 0x00};
        static const BYTE eR[] = {0xa0, 0xe0, 0x99, 0x78, 0x00};
        char *s, d[MAX_PATH];
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_dir, sizeof g_dir);
        s = strrchr(g_dir, 92);
        if (!s) return TRUE;
        s[1] = 0;
        snprintf(d, sizeof d, "%sresearch", g_dir);
        CreateDirectoryA(d, NULL);
        {
            char ini[MAX_PATH];
            snprintf(ini, sizeof ini, "%sSniperElite.Research.ini", g_dir);
            if (GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES) write_ini(ini);
            swap_rifles(ini);
            g_dump = GetPrivateProfileIntA("Volcado", "Activado", 0, ini);
            names_init(ini);
            ff_init();
            en_init(ini);
            models_init(ini);
            ra_init();
            veh_init();
            rocket_init();
            hunt_init();
            lean_init(ini);
            pool_init();
            follow_init();
            show_names_init(ini);
            g_godOn[0] = g_godOn[1] = GetPrivateProfileIntA("Trucos", "Godmode", 0, ini) != 0;
            {
                char v[256], *q = v;
                GetPrivateProfileStringA("Objetos", "Dar", "", v, sizeof v, ini);
                while (*q && *q != ';' && g_giveN < 40) {
                    char *e; long t = strtol(q, &e, 10);
                    if (e == q) { q++; continue; }
                    if (t >= 1 && t <= 39) g_give[g_giveN++] = (int)t;
                    q = e;
                }
            }
        }
        {   /* metodo +0x10 del sistema de armas: se cambia la entrada de la vtabla */
            DWORD *vt = (DWORD *)0x70db68, old;
            if (!IsBadReadPtr(vt, 8) && vt[0] == 0x519c90 && vt[1] == 0x518790) {
                oAddItem = (PFN_ADDITEM)vt[0];
                oRemItem = (PFN_REMITEM)vt[1];
                VirtualProtect(vt, 8, PAGE_READWRITE, &old);
                vt[0] = (DWORD)hkAddItem;
                vt[1] = (DWORD)hkRemItem;
                VirtualProtect(vt, 8, old, &old);
                CreateThread(NULL, 0, key_thread, NULL, 0, NULL);
                CreateThread(NULL, 0, menu_thread, NULL, 0, NULL);
                {   /* llamadas a 0x5117d0 (fusiles bloqueados) y 0x511810 (se puede soltar) del soltado */
                    /* 0x519d70 = soltado al terminar la animacion: vuelve a mirar las dos listas (0x519d92, 0x519da3) */
                    static const struct { DWORD at, to; void *fn; } pc[8] = {
                        {0x5e5c7b, 0x5117d0, (void *)drop_block}, {0x5e73b0, 0x5117d0, (void *)drop_block},
                        {0x51922e, 0x511810, (void *)drop_allow}, {0x56aeec, 0x511810, (void *)drop_allow},
                        {0x519d92, 0x511810, (void *)drop_allow}, {0x519da3, 0x5117d0, (void *)drop_block},
                        {0x56ae8d, 0x511810, (void *)drop_allow},
                        /* 0x5e6250: si no tienes fusil (19-21), recoge solo el mas cercano a menos de 6 m */
                        {0x5e637b, 0x5117d0, (void *)drop_block}};
                    int q;
                    for (q = 0; q < 8; q++) {
                        BYTE *c = (BYTE *)pc[q].at;
                        if (!IsBadReadPtr(c, 5) && c[0] == 0xE8 && (DWORD)(c + 5) + *(DWORD *)(c + 1) == pc[q].to) {
                            DWORD o2;
                            VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &o2);
                            *(DWORD *)(c + 1) = (DWORD)pc[q].fn - (DWORD)(c + 5);
                            VirtualProtect(c, 5, o2, &o2);
                        }
                    }
                }
                {   /* actualizacion del jugador local (hilo del juego): ahi se pide el soltado del trainer */
                    static const BYTE eP[] = {0x81, 0xec, 0xa8, 0x00, 0x00, 0x00};
                    g_oPlayerUpd = detour(0x568a90, (void *)hkPlayerUpd, 6, eP);
                    logr(g_oPlayerUpd ? "actualizacion del jugador local enganchada (%d)" : "actualizacion del jugador local NO enganchada (%d)", 0);
                }
            }
        }
        oCmp = (PFN_CMP)detour(0x46b720, (void *)hkCmp, 5, eC);
        oRead = (PFN_READ)detour(0x46b270, (void *)hkRead, 5, eR);
    }
    return TRUE;
}
