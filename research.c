/* SniperElite.Research.asi - herramienta local de investigacion (no se distribuye)
 *
 * Guarda una copia descomprimida de los archivos "AsuraCmp" que lee el juego (los niveles .pc) en
 * scripts\research\<n>.bin, para buscar dentro los modelos y cinematicas. Solo uso personal.
 *   0x46b720(i): prepara el descompresor del archivo abierto en la ranura i
 *   0x46b270(i, destino, n): lee n bytes de la ranura i (descomprimidos si el archivo lo esta)
 * Compilar (MinGW 32 bits): gcc -O2 -shared -s -o SniperElite.Research.asi research.c -static-libgcc
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static char g_dir[MAX_PATH];
static FILE *g_out[16];
static int g_n;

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
    if (i >= 0 && i < 16) {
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
        oCmp = (PFN_CMP)detour(0x46b720, (void *)hkCmp, 5, eC);
        oRead = (PFN_READ)detour(0x46b270, (void *)hkRead, 5, eR);
    }
    return TRUE;
}
