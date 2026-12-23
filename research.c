/* SniperElite.Research.asi - herramienta local de investigacion (no se distribuye)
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
/* nombre de cada tipo de objeto: texto 830 + 2 * tipo de English.asr (el que muestra el HUD) */
static const char *const g_items[40] = {"(nada)", "municion de pistola", "municion de rifle", "municion de PPSh-41",
    "municion de MP-40", "municion de MG-42", "municion de DP-28", "proyectil de tanque", "Panzerfaust (PF-60)",
    "granada de palo", "granada de fragmentacion", "granada de humo", "cuchillo", "botiquin", "venda", "TNT", "casco",
    "prismaticos", "piedra", "G43 (fusil de francotirador)", "M91 / Mosin (fusil de francotirador)",
    "SVT (fusil de francotirador)", "Luger", "P-38", "PPSh-41", "MP-40", "MG-42", "DP-28", "bomba de tiempo",
    "Panzerschreck", "granada trampa", "M91 / Mosin sin mira", "98K / Kar98k sin mira", "cubo", "Panzerfaust usado",
    "caja de comida", "estaca", "cohete de Panzerschreck", "chapa de identificacion", "desconocido"};
static void logr(const char *fmt, int a)
{
    char p[MAX_PATH]; FILE *f;
    snprintf(p, sizeof p, "%sSniperElite.Research.log", g_dir);
    f = fopen(p, "a");
    if (!f) return;
    fprintf(f, fmt, a); fputc(10, f); fclose(f);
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
    if (mine) give_list(self);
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
    {"Trucos", 0, 0, 7},
    {"Teletransporte", 0, 0, 9}};
static MENTRY g_m1[] = {
    {"G43 (francotirador)", 19, 1, 0}, {"M91 / Mosin (francotirador)", 20, 1, 0}, {"SVT (francotirador)", 21, 1, 0},
    {"M91 / Mosin sin mira", 31, 1, 0}, {"98K / Kar98k sin mira", 32, 1, 0}, {"Luger", 22, 1, 0}, {"P-38", 23, 1, 0},
    {"PPSh-41", 24, 1, 0}, {"MP-40", 25, 1, 0}, {"MG-42", 26, 1, 0}, {"DP-28", 27, 1, 0},
    {"Panzerschreck", 29, 1, 0}, {"Panzerfaust (PF-60)", 8, 1, 0}, {"Cuchillo", 12, 1, 0}, {"Proyectil de tanque", 7, 1, 0}};
static MENTRY g_m2[] = {
    {"Municion de pistola", 1, 50, 0}, {"Municion de rifle", 2, 50, 0}, {"Municion de PPSh-41", 3, 100, 0},
    {"Municion de MP-40", 4, 100, 0}, {"Municion de MG-42", 5, 100, 0}, {"Municion de DP-28", 6, 100, 0},
    {"Cohetes de Panzerschreck", 37, 5, 0}};
static MENTRY g_m3[] = {
    {"Granada de fragmentacion", 10, 5, 0}, {"Granada de palo", 9, 5, 0}, {"Granada de humo", 11, 5, 0},
    {"Granada trampa", 30, 3, 0}, {"Bomba de tiempo", 28, 2, 0}, {"TNT", 15, 2, 0}, {"Piedra", 18, 10, 0}};
static MENTRY g_m4[] = {
    {"Botiquin", 13, 1, 0}, {"Venda", 14, 1, 0}, {"Casco", 16, 1, 0}, {"Prismaticos", 17, 1, 0}};
static MENTRY g_m5[] = {
    {"Cubo", 33, 1, 0}, {"Panzerfaust usado", 34, 1, 0}, {"Caja de comida", 35, 1, 0}, {"Estaca", 36, 1, 0},
    {"Chapa de identificacion", 38, 1, 0}, {"Desconocido", 39, 1, 0}};
static MENTRY g_m6[] = {
    {"Tipo de aliado (74-77)", 0, 75, -20},
    {"Hacer aliado al NPC mas cercano", 0, 0, -10}, {"Que el NPC mas cercano me siga", 0, 0, -11},
    {"Que el NPC mas cercano deje de seguirme", 0, 0, -12}, {"Hacer aliados a todos en 15 m", 0, 0, -13},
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
static struct { const char *title; MENTRY *e; int n; } g_menus[] = {
    {"PRINCIPAL", g_m0, 15}, {"ARMAS", g_m1, 15}, {"MUNICION", g_m2, 7}, {"GRANADAS Y EXPLOSIVOS", g_m3, 7},
    {"CURACION Y EQUIPO", g_m4, 4}, {"OBJETOS RAROS", g_m5, 6}, {"ALIADOS (EXPERIMENTAL)", g_m6, 7},
    {"TRUCOS", g_m7, 5}, {"TRUCOS DEL MENU REB00", g_m8, 5}, {"TELETRANSPORTE", g_m9, 6}};
static int g_cur, g_sel[10], g_back[8], g_depth;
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
    if (g_dropRifles) return 0;
    return ((char (__cdecl *)(int))0x5117d0)(type);
}
/* 0x511810(tipo) = se puede soltar (no: 12 cuchillo, 13-14, 16-18, 22-23 pistolas, 34-35); la usan 0x519220 (antes
 * del aviso) y 0x56aec0 (soltar). Con la opcion, tambien las pistolas. */
static char __cdecl drop_allow(int type)
{
    if (g_dropRifles && type >= 19 && type <= 23) return 1;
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
/* ---- Trucos del juego ----
 * Nombres de jugador: 0x611850 compara el nombre del perfil y guarda un bit por truco en perfil+0xe28: 1 panzer,
 * 2 stealth, 4 ratbomb, 8 reb00 (no hay mas). El juego los consulta con cuatro funciones sin parametros: 0x60d8b0
 * (panzer), 0x60d990 (stealth), 0x60d920 (ratbomb) y 0x60da00 (reb00: anade la pagina "Trucos" al menu de pausa).
 * El trainer contesta que si en ellas, sin tocar el perfil; tampoco toca 0x60da70 ("algun truco"), que marca el perfil
 * como tramposo (+0xfbf). Con 0x60d650 (partida en red) el juego no los permite y el trainer tampoco.
 * Casillas del menu Reb00: bits de jugador local+0x74 (0 dios, 1 silencio, 2 invisible, 3 municion, 4 proyectiles),
 * que alternan 0x563ec0 + 0x10 * bit (y avisan al personaje con el mensaje 0x800d); se llaman en el hilo del juego. */
typedef char (__cdecl *PFN_CHEAT)(void);
static const char *const g_nameKey[4] = {"Panzer", "Stealth", "Ratbomb", "Reb00"};
static volatile int g_nameOn[4];
static PFN_CHEAT g_oName[4];
static char name_query(int i)
{
    if (g_nameOn[i] && !((PFN_CHEAT)0x60d650)()) return 1;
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
    if (i == 3 && g_nameOn[i]) snprintf(g_msg, sizeof g_msg, "Reb00: vuelve a abrir la pausa para verlo");
    else snprintf(g_msg, sizeof g_msg, "%s: %s", g_nameKey[i], g_nameOn[i] ? "activado" : "desactivado");
    logr(g_nameOn[i] ? "trucos: nombre %d activado" : "trucos: nombre %d desactivado", i);
}
static volatile LONG g_bitReq[2]; /* casillas pendientes de alternar, por jugador */
static int bit_on(int b)
{
    int i = sel_player();
    BYTE *p = local_at(i);
    return p ? ((*(DWORD *)(p + 0x74) ^ (DWORD)g_bitReq[i]) >> b) & 1 : 0;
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
    if (((PFN_CHEAT)0x60d650)()) { snprintf(g_msg, sizeof g_msg, "El juego no permite trucos en red"); return; }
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
__attribute__((used)) static void __cdecl player_upd(BYTE *p)
{
    if (!local_ok(p)) return;
    tp_apply(p);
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
    if (e->sub > 0) { if (g_depth < 8) g_back[g_depth++] = g_cur; g_cur = e->sub; }
    else if (e->sub == -1) {
        static const int w[] = {7, 8, 9, 10, 11, 12, 15, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
        int k;
        for (k = 0; k < (int)(sizeof w / sizeof w[0]); k++) give(w[k], 1, "menu arsenal");
        if (give_ok()) snprintf(g_msg, sizeof g_msg, "Dado todo el arsenal");
    } else if (e->sub == -2) {
        int t;
        for (t = 1; t <= 6; t++) give(t, 200, "menu municion");
        if (give_ok()) snprintf(g_msg, sizeof g_msg, "Municion llena (200 de cada tipo)");
    } else if (e->sub == -3) drop_held(1);
    else if (e->sub == -4) drop_game();
    else if (e->sub == -21) {
        g_dropRifles = !g_dropRifles; e->qty = g_dropRifles;
        snprintf(g_msg, sizeof g_msg, g_dropRifles ? "Fusiles y pistolas: se pueden soltar" : "Fusiles y pistolas: como en el juego");
    }
    else if (e->sub == -22) god_toggle();
    else if (e->sub == -23) player_toggle();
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
            if ((lf || rt) && e->sub == -23) { player_toggle(); redraw = 1; }
            if (k5 && !w5) { menu_select(); redraw = 1; }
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
static void ally_action(int what)
{
    DWORD *list = (DWORD *)0x75a35c, **bk;
    float me[3], best = 1e9f;
    BYTE *nr = NULL;
    int b, n, cnt = 0;
    char m[160];
    if (what == 4) { dump_npcs(); snprintf(g_msg, sizeof g_msg, "NPC guardados en SniperElite.Research.npc.txt"); return; }
    if (!player_pos(me)) { snprintf(g_msg, sizeof g_msg, "Aun no hay jugador: entra en una mision"); return; }
    if (IsBadReadPtr(list, 8)) return;
    bk = (DWORD **)list[0]; n = (int)list[1];
    if (!bk || n <= 0 || n > 100000 || IsBadReadPtr(bk, n * 4)) return;
    for (b = 0; b < n; b++) {
        DWORD *node;
        for (node = bk[b]; node && !IsBadReadPtr(node, 12); node = (DWORD *)node[2]) {
            BYTE *o = (BYTE *)node[0];
            float p[3], d;
            if (!o || IsBadReadPtr(o, 0x300) || *(DWORD *)o != 0x714b98 || !ent_pos(o, p)) continue;
            d = (p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) + (p[2] - me[2]) * (p[2] - me[2]);
            if (what == 3) {
                if (d < 15.f * 15.f) {
                    make_ally(o); cnt++;
                }
            } else if (d < best) { best = d; nr = o; }
        }
    }
    if (what == 3) { snprintf(g_msg, sizeof g_msg, "%d NPC hechos aliados (a menos de 15 m)", cnt); return; }
    if (!nr) { snprintf(g_msg, sizeof g_msg, "No hay NPC cerca"); return; }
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
    else if (what == 1) { void *ws = cur_wsys(); *(DWORD *)(nr + 0x2f0) = ws ? ((DWORD *)ws)[1] : 0x3e8; snprintf(g_msg, sizeof g_msg, "NPC a %.0f m: te sigue", sqrtf(best)); }
    else if (what == 2) { *(DWORD *)(nr + 0x2f0) = 0x3e7; snprintf(g_msg, sizeof g_msg, "NPC a %.0f m: deja de seguirte", sqrtf(best)); }
}

/* ---- Modelos que el nivel no trae ----
 * 0x4aefd0 carga el nivel (nombre en *(char **)0x7b7308) y, si es coop en red (0x60d6a0), anade Misc\\MPChars\\CoChars.asr
 * con 0x43ffa0(archivo, 0). Se cambia esa llamada a 0x60d6a0 (0x4af044) para anadir en el mismo punto los modelos de
 * [Modelos] Extra, sacados de los niveles del usuario con extraer_modelos.exe (scripts\\research\\modelos\\<modelo>.asr).
 * 0x42fb50(nombre) busca un modelo cargado: si el nivel ya lo trae no se anade. Solo fuera de la red (0x60d650). */
static char g_extra[16][32];
static int g_extraN;
static char __cdecl hkLevelLoaded(void)
{
    const char *lv = *(const char **)0x7b7308;
    int i;
    if (g_extraN && !((PFN_CHEAT)0x60d650)() && !(lv && !IsBadReadPtr(lv, 1) && (strstr(lv, "frontend") || strstr(lv, "Frontend"))))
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
    return ((PFN_CHEAT)0x60d6a0)();
}
static void models_init(const char *ini)
{
    BYTE *c = (BYTE *)0x4af044;
    char v[256], *q;
    DWORD old;
    GetPrivateProfileStringA("Modelos", "Extra", "", v, sizeof v, ini);
    for (q = strtok(v, " ,\t"); q && *q != ';' && g_extraN < 16; q = strtok(NULL, " ,\t"))
        if (strlen(q) < sizeof g_extra[0] && !strpbrk(q, "%\\/:.")) strcpy(g_extra[g_extraN++], q);
    if (!g_extraN) return;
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
    fprintf(f, "; Sniper Elite - Research (herramienta local)\n"
               "; Modelo que se ve en cada rifle del jugador (y de los NPC que lo lleven):\n"
               "; springfield, nagan_scope, mauser_scope, nagan (Mosin sin mira), mauser (Kar98k sin mira).\n"
               "; El modelo tiene que estar cargado en el nivel (mauser: U-Bahn); si no, puede no verse o colgarse.\n\n"
               "[Volcado]\nActivado=0   ; 1 = guardar cada nivel descomprimido en scripts\\research (unos 80 MB por nivel)\n\n"
               "[Rifles]\nG43=springfield\nMosin=nagan_scope\nSVT=mauser_scope\n");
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
            models_init(ini);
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
