/* extraer_modelos.exe - herramienta local de investigacion (no se distribuye; lo que genera son archivos del juego
 * del propio usuario y se queda en scripts\research\modelos, fuera del git).
 * Uso (desde la carpeta del juego): extraer_modelos.exe modelo [modelo...]     (p. ej. mauser nagan bucket)
 * Busca cada modelo en Environments\*.pc y guarda scripts\research\modelos\<modelo>.asr, con el mismo formato que
 * Misc\MPChars\CoChars.asr: "Asura   " + texturas (RSCF) + TEXT/TXFL/MTRL + HSKN/HMPT/HSBB + malla (RSCF) + animaciones
 * (HCAN, las de Characters\<modelo>\anims de la lista RSFL) + 4 bytes a cero.
 * Niveles "AsuraCmp": +8 tamano, +0xc tamano descomprimido, +0x10 11 contadores de Huffman, +0x3c 256 simbolos (del
 * ultimo al primero), +0x13c datos (bits de menor a mayor).
 * Compilar: gcc -O2 -Wall -s -o extraer_modelos.exe extraer_modelos.c */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned int u32;
#define U32(p) (*(const u32 *)(p))

static u8 *load(const char *path, u32 *size)
{
    FILE *f = fopen(path, "rb");
    u8 *d, *o, *p, *end, L[2048] = {0}, S[2048] = {0};
    u32 n, out, k, code = 0;
    const u8 *sym;
    unsigned long long buf = 0;
    int l, nb = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
    d = calloc(1, n + 32);
    if (!d || fread(d, 1, n, f) != n || n < 0x140) { fclose(f); free(d); return NULL; }
    fclose(f);
    if (memcmp(d, "AsuraCmp", 8)) { *size = n; return d; }
    out = U32(d + 0xc); sym = d + 0x3c + 255;
    for (l = 1; l <= 11; l++)
        for (u32 i = 0; i < U32(d + 0x10 + (l - 1) * 4); i++) {
            u8 s = sym >= d + 0x3c ? *sym-- : 0;
            for (k = code; k < 2048; k += 1u << l) { L[k] = l; S[k] = s; }
            for (k = 1u << (l - 1); k; k >>= 1) { code ^= k; if (code & k) break; }
        }
    o = malloc(out + 16);
    if (!o) { free(d); return NULL; }
    memset(o + out, 0, 16);
    p = d + 0x13c; end = d + n + 16;
    for (k = 0; k < out; k++) {
        while (nb <= 48 && p < end) { buf |= (unsigned long long)*p++ << nb; nb += 8; }
        l = L[buf & 2047];
        if (!l || nb < l) { free(d); free(o); return NULL; }
        o[k] = S[buf & 2047]; buf >>= l; nb -= l;
    }
    free(d); *size = out;
    return o;
}
static int is(const u8 *c, const char *t) { return !memcmp(c, t, 4); }

static int extract(const u8 *d, const u8 **c, int n, const char *model)
{
    char path[MAX_PATH], pre[128];
    int i, sk = -1, tx = -1, k, tex = 0, anims = 0;
    const u8 *q, *e;
    u32 cnt, z = 0;
    long total;
    FILE *f;
    for (i = 0; i < n; i++) if (is(c[i], "HSKN") && !_stricmp((const char *)c[i] + 24, model)) sk = i;
    if (sk < 3) return 0;
    for (i = sk - 1; i >= 0 && i >= sk - 6; i--) if (is(c[i], "TEXT")) { tx = i; break; }
    if (tx < 0) return 0;
    snprintf(path, sizeof path, "scripts\\research\\modelos\\%s.asr", model);
    f = fopen(path, "wb");
    if (!f) { printf("no puedo escribir %s\n", path); return 0; }
    fwrite("Asura   ", 1, 8, f);
    /* texturas: TEXT lleva cuantas y sus nombres (alineados a 4); en RSCF se llaman \graphics + nombre */
    cnt = U32(c[tx] + 16); q = c[tx] + 20; e = c[tx] + U32(c[tx] + 4);
    for (; cnt && q < e; cnt--) {
        char tn[300];
        int found = 0;
        snprintf(tn, sizeof tn, "\\graphics%s", (const char *)q);
        for (i = 0; i < n && !found; i++)
            if (is(c[i], "RSCF") && !_stricmp((const char *)c[i] + 28, tn)) { fwrite(c[i], 1, U32(c[i] + 4), f); found = 1; tex++; }
        if (!found) printf("  aviso: falta la textura %s\n", tn);
        q += (strlen((const char *)q) + 4) & ~3u;
    }
    for (i = tx; i <= sk; i++) fwrite(c[i], 1, U32(c[i] + 4), f);
    for (i = sk + 1; i < n && (is(c[i], "HMPT") || is(c[i], "HSBB")); i++) fwrite(c[i], 1, U32(c[i] + 4), f);
    if (i < n && is(c[i], "RSCF") && !_stricmp((const char *)c[i] + 28, model)) fwrite(c[i], 1, U32(c[i] + 4), f);
    else printf("  aviso: falta la malla\n");
    /* animaciones de Characters\<modelo>\anims */
    snprintf(pre, sizeof pre, "Characters\\%s\\anims\\", model);
    for (k = 0; k < n; k++) if (is(c[k], "RSFL")) {
        q = c[k] + 20; cnt = U32(c[k] + 16); e = c[k] + U32(c[k] + 4);
        for (; cnt && q < e; cnt--) {
            const char *nm = (const char *)q;
            size_t ln = strlen(nm), lp = strlen(pre);
            if (!_strnicmp(nm, pre, lp) && ln > lp + 4)
                for (i = 0; i < n; i++)
                    if (is(c[i], "HCAN") && strlen((const char *)c[i] + 44) == ln - lp - 4
                        && !_strnicmp((const char *)c[i] + 44, nm + lp, ln - lp - 4)) {
                        fwrite(c[i], 1, U32(c[i] + 4), f); anims++; break;
                    }
            q += ((ln + 4) & ~3u) + 12;
        }
    }
    fwrite(&z, 1, 4, f);
    total = ftell(f);
    fclose(f);
    printf("%s: %d textura(s), %d animaciones, %ld bytes\n", path, tex, anims, total);
    return 1;
}
int main(int ac, char **av)
{
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int left = ac - 1, i;
    char *done = calloc(ac, 1);
    if (ac < 2) { printf("uso: extraer_modelos modelo [modelo...]  (desde la carpeta del juego)\n"); return 1; }
    CreateDirectoryA("scripts\\research", NULL);
    CreateDirectoryA("scripts\\research\\modelos", NULL);
    h = FindFirstFileA("Environments\\level*.pc", &fd);
    if (h == INVALID_HANDLE_VALUE) { printf("no encuentro Environments\\level*.pc\n"); return 1; }
    do {
        char p[MAX_PATH];
        const u8 **c;
        u8 *d;
        u32 sz = 0, q;
        int n = 0;
        snprintf(p, sizeof p, "Environments\\%s", fd.cFileName);
        d = load(p, &sz);
        if (!d) { printf("%s: no se pudo leer\n", p); continue; }
        c = malloc(sizeof *c * 200000);
        for (q = 8; q + 16 <= sz && n < 200000 && U32(d + q) && U32(d + q + 4) >= 16 && U32(d + q + 4) <= sz - q; q += U32(d + q + 4)) c[n++] = d + q;
        for (i = 1; i < ac; i++) if (!done[i] && extract(d, c, n, av[i])) { printf("  (de %s)\n", fd.cFileName); done[i] = 1; left--; }
        free(c); free(d);
    } while (left > 0 && FindNextFileA(h, &fd));
    FindClose(h);
    for (i = 1; i < ac; i++) if (!done[i]) printf("%s: no esta en ningun nivel\n", av[i]);
    return left > 0;
}
