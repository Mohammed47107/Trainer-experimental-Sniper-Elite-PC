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
 * el del jugador (llamada que vuelve a 0x56d549/0x56d558) y con Re Pag / Av Pag se le da el tipo siguiente /
 * anterior (1 unidad, municion llena); el numero queda en SniperElite.Research.log.
 * Menu (Insert): ventana propia encima del juego para elegir objetos, cantidad y municion. Llama al mismo
 * metodo desde su hilo, igual que las teclas.
 * Compilar (MinGW 32 bits): gcc -O2 -shared -s -o SniperElite.Research.asi research.c -static-libgcc -lgdi32
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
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
static void __fastcall hkAddItem(void *self, void *unused, int type, int n, int ammo, int opt)
{
    DWORD ra = (DWORD)__builtin_return_address(0);
    int mine = ra == 0x56d549 || ra == 0x56d558 || ra == 0x56d516;
    if (mine) { g_wsys = self; logr("sistema de armas del jugador guardado (rifle tipo %d)", type); }
    oAddItem(self, unused, type, n, ammo, opt);
    if (mine) give_list(self);
}
static DWORD WINAPI key_thread(LPVOID p)
{
    int t = 0, was[2] = {0, 0};
    (void)p;
    for (;;) {
        int k[2], d;
        Sleep(30);
        k[0] = GetAsyncKeyState(VK_PRIOR) & 0x8000; k[1] = GetAsyncKeyState(VK_NEXT) & 0x8000;
        for (d = 0; d < 2; d++) {
            if (k[d] && !was[d] && g_wsys && !IsBadReadPtr(g_wsys, 0x100) && *(DWORD *)g_wsys == 0x70db58) {
                t += d ? -1 : 1;
                if (t < 1) t = 39;
                if (t > 39) t = 1;
                {
                    char m[96];
                    snprintf(m, sizeof m, "dado al jugador: tipo %%d (%s)", g_items[t]);
                    logr(m, t);
                }
                oAddItem(g_wsys, NULL, t, 1, -1, 0);
                MessageBeep(MB_OK);
            }
            was[d] = k[d];
        }
    }
    return 0;
}

/* ---- Menu de objetos (Insert) ---- */
static HWND g_menu, g_list, g_qty, g_status;
static int give_ok(void)
{
    return g_wsys && !IsBadReadPtr(g_wsys, 0x100) && *(DWORD *)g_wsys == 0x70db58;
}
static void give(int t, int n, const char *why)
{
    char m[128];
    if (!give_ok()) { SetWindowTextA(g_status, "Aun no hay jugador: entra en una mision primero."); return; }
    oAddItem(g_wsys, NULL, t, n, -1, 0);
    snprintf(m, sizeof m, "%s: tipo %%d (%s) x%d", why, g_items[t], n);
    logr(m, t);
    snprintf(m, sizeof m, "Dado: %s x%d", g_items[t], n);
    SetWindowTextA(g_status, m);
}
static LRESULT CALLBACK menu_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_COMMAND) {
        int id = LOWORD(wp), n;
        char v[16];
        GetWindowTextA(g_qty, v, sizeof v);
        n = atoi(v); if (n < 1) n = 1; if (n > 999) n = 999;
        if (id == 10 || id == IDOK || (id == 3 && HIWORD(wp) == LBN_DBLCLK)) {   /* dar seleccionados */
            int sel[40], k, c = (int)SendMessageA(g_list, LB_GETSELITEMS, 40, (LPARAM)sel);
            if (c <= 0) SetWindowTextA(g_status, "Elige uno o varios objetos de la lista.");
            for (k = 0; k < c; k++) give(sel[k] + 1, n, "menu");
        } else if (id == 11) {   /* municion de todas las armas */
            int t;
            for (t = 1; t <= 6; t++) give(t, 200, "menu municion");
            SetWindowTextA(g_status, "Dada municion de todas las armas (x200).");
        } else if (id == 12) {   /* todo el arsenal */
            static const int w[] = {7, 8, 9, 10, 11, 12, 15, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
            int k;
            for (k = 0; k < (int)(sizeof w / sizeof w[0]); k++) give(w[k], 1, "menu arsenal");
            SetWindowTextA(g_status, "Dado todo el arsenal (una unidad de cada arma).");
        } else if (id == 13) {   /* curacion */
            give(13, 3, "menu"); give(14, 3, "menu");
            SetWindowTextA(g_status, "Dados 3 botiquines y 3 vendas.");
        }
        return 0;
    }
    if (msg == WM_CLOSE) { ShowWindow(h, SW_HIDE); return 0; }
    return DefWindowProcA(h, msg, wp, lp);
}
static DWORD WINAPI menu_thread(LPVOID p)
{
    WNDCLASSA wc;
    MSG m;
    HFONT f = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    int i, was = 0;
    (void)p;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = menu_proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "SEResearchMenu";
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_menu = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "SEResearchMenu", "Objetos (Insert para mostrar u ocultar)",
                             WS_CAPTION | WS_SYSMENU, 40, 80, 330, 560, NULL, NULL, wc.hInstance, NULL);
    g_list = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", NULL, WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_EXTENDEDSEL | LBS_NOTIFY,
                             10, 10, 300, 330, g_menu, (HMENU)3, wc.hInstance, NULL);
    for (i = 1; i <= 39; i++) {
        char t[64];
        snprintf(t, sizeof t, "%2d  %s", i, g_items[i]);
        SendMessageA(g_list, LB_ADDSTRING, 0, (LPARAM)t);
    }
    CreateWindowA("STATIC", "Cantidad:", WS_CHILD | WS_VISIBLE, 10, 350, 60, 20, g_menu, NULL, wc.hInstance, NULL);
    g_qty = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "1", WS_CHILD | WS_VISIBLE | ES_NUMBER, 75, 347, 60, 22, g_menu, (HMENU)2, wc.hInstance, NULL);
    CreateWindowA("BUTTON", "Dar seleccionados", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 145, 346, 165, 24, g_menu, (HMENU)10, wc.hInstance, NULL);
    CreateWindowA("BUTTON", "Municion de todas las armas", WS_CHILD | WS_VISIBLE, 10, 380, 300, 24, g_menu, (HMENU)11, wc.hInstance, NULL);
    CreateWindowA("BUTTON", "Todo el arsenal", WS_CHILD | WS_VISIBLE, 10, 410, 300, 24, g_menu, (HMENU)12, wc.hInstance, NULL);
    CreateWindowA("BUTTON", "Botiquines y vendas", WS_CHILD | WS_VISIBLE, 10, 440, 300, 24, g_menu, (HMENU)13, wc.hInstance, NULL);
    g_status = CreateWindowA("STATIC", "Doble clic en un objeto para darlo. Ctrl/Mayus para elegir varios.", WS_CHILD | WS_VISIBLE,
                             10, 472, 300, 44, g_menu, NULL, wc.hInstance, NULL);
    {
        HWND c = GetWindow(g_menu, GW_CHILD);
        for (; c; c = GetWindow(c, GW_HWNDNEXT)) SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
    }
    for (;;) {
        int k = GetAsyncKeyState(VK_INSERT) & 0x8000;
        if (k && !was) {
            if (IsWindowVisible(g_menu)) ShowWindow(g_menu, SW_HIDE);
            else { ShowWindow(g_menu, SW_SHOW); SetForegroundWindow(g_menu); }
        }
        was = k;
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (!IsDialogMessageA(g_menu, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
        }
        Sleep(20);
    }
    return 0;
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
            if (!IsBadReadPtr(vt, 4) && *vt == 0x519c90) {
                oAddItem = (PFN_ADDITEM)*vt;
                VirtualProtect(vt, 4, PAGE_READWRITE, &old);
                *vt = (DWORD)hkAddItem;
                VirtualProtect(vt, 4, old, &old);
                CreateThread(NULL, 0, key_thread, NULL, 0, NULL);
                CreateThread(NULL, 0, menu_thread, NULL, 0, NULL);
            }
        }
        oCmp = (PFN_CMP)detour(0x46b720, (void *)hkCmp, 5, eC);
        oRead = (PFN_READ)detour(0x46b270, (void *)hkRead, 5, eR);
    }
    return TRUE;
}
