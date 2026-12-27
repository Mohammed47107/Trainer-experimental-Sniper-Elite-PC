/* extraer_modelos.exe - prepara los modelos que usa el trainer a partir de TU copia del juego.
 * Lo que genera son archivos del juego y tienen sus derechos: son solo para tu PC. No los compartas ni los subas.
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
#include <ctype.h>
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
/* "@aliado": guarda en aliado.ent la entidad (ENTI 0x8001, 804 bytes) de un NPC de la resistencia, como plantilla para
 * que el trainer cree otros: bando 1 en tamano-108, dormido al empezar en -104, tipo de soldado en +196, MP-40 en la mano en +384. */
static int extract_ally(const u8 **c, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        u32 t;
        FILE *f;
        if (!is(c[i], "ENTI") || U32(c[i] + 4) != 804 || (U32(c[i] + 20) & 0xffff) != 0x8001) continue;
        t = U32(c[i] + 196) & 0xffff;
        if (t < 74 || t > 77 || U32(c[i] + 24) != 3 || U32(c[i] + 696) != 1 || U32(c[i] + 700) != 1 || U32(c[i] + 780)
            || U32(c[i] + 384) != 0x23230019 || U32(c[i] + 408) != 0x190001 || U32(c[i] + 452) != 0x108
            || U32(c[i] + 168) != U32(c[i] + 16) || U32(c[i] + 612) != U32(c[i] + 16)) continue;
        f = fopen("scripts\\research\\modelos\\aliado.ent", "wb");
        if (!f) return 0;
        fwrite(c[i], 1, 804, f); fclose(f);
        printf("aliado.ent: NPC %u, tipo %u\n", U32(c[i] + 16), t);
        return 1;
    }
    return 0;
}
/* "@enemigos": guarda en enemigos.dat lo que necesita el trainer para crear alemanes y rusos como los del juego:
 * - "SEEN", version y dos fichas ENTI 0x8001 de 804 bytes de ejemplo (alemana y rusa);
 * - un registro por soldado colocado en cada nivel y por cada punto de reaparicion (ENTI 0x8042: posicion en +36 y el
 *   soldado al que pertenece en +272): nivel, bando, tipo, accesorios (+216 gorro ... +232), posicion y giro. */
#pragma pack(push, 1)
typedef struct { char lv[12]; u8 side, respawn; unsigned short type; u32 acc[5]; float pos[3], rot[4]; } SOLD;
#pragma pack(pop)
#define N_SOLD 8000
static SOLD *g_sold;
static int g_soldN, g_tplOk[2];
static u8 g_tpl[2][804];
static int soldier(const u8 *e, const char *lv, SOLD *o)
{
    u32 sz = U32(e + 4), side = U32(e + sz - 108), k;
    float hp;
    memcpy(&hp, e + sz - 48, 4);
    if (sz < 804 || (side != 2 && side != 3) || !(hp > 0.f)) return 0;
    memset(o, 0, sizeof *o);
    o->type = (unsigned short)(U32(e + 196) & 0xffff);
    if (!o->type || o->type > 126 || o->type == 12) return 0;   /* 12 = Bormann: es un personaje, no un soldado */
    for (k = 0; k < sizeof o->lv - 1 && lv[k] && lv[k] != '.'; k++) o->lv[k] = (char)tolower((u8)lv[k]);
    o->side = (u8)side;
    memcpy(o->acc, e + 216, sizeof o->acc);
    memcpy(o->pos, e + sz - 76, 12); memcpy(o->rot, e + sz - 64, 16);
    return 1;
}
static void collect(const u8 **c, int n, const char *lv)
{
    int i, k;
    for (i = 0; i < n; i++) {
        const u8 *e = c[i];
        u32 sz = U32(e + 4);
        SOLD o;
        if (!is(e, "ENTI") || sz < 292) continue;
        if ((U32(e + 20) & 0xffff) == 0x8001 && soldier(e, lv, &o)) {
            if (g_soldN < N_SOLD) g_sold[g_soldN++] = o;
            k = o.side - 2;
            /* de ejemplo, uno sin nada especial: ni metas, ni grupo, ni accesorios que alarguen la ficha */
            if (!g_tplOk[k] && sz == 804 && U32(e + 24) == 3 && U32(e + 380) == 0x33036 && U32(e + 452) == 0x108 && !U32(e + 780)
                && !U32(e + 788) && U32(e + 184) == 0x3e703e7 && U32(e + 292) == 0x3e703e7 && U32(e + 296) == 999
                && U32(e + 304) == 100 && U32(e + 704) == 999 && !U32(e + 276) && !U32(e + 280) && !U32(e + 284) && !U32(e + 100)
                && !U32(e + 268) && !U32(e + 592) && !U32(e + 512) && !U32(e + 348) && U32(e + 300) == 0x5a0000
                && U32(e + 344) == 0x7f0300 && U32(e + 168) == U32(e + 16) && U32(e + 612) == U32(e + 16)) {
                memcpy(g_tpl[k], e, 804); g_tplOk[k] = 1;
            }
        } else if ((U32(e + 20) & 0xffff) == 0x8042 && sz == 292) {
            for (k = 0; k < n; k++)
                if (is(c[k], "ENTI") && U32(c[k] + 16) == U32(e + 272) && (U32(c[k] + 20) & 0xffff) == 0x8001) {
                    if (soldier(c[k], lv, &o) && g_soldN < N_SOLD) {
                        o.respawn = 1; memcpy(o.pos, e + 36, 12);
                        g_sold[g_soldN++] = o;
                    }
                    break;
                }
        }
    }
}
static int save_enemies(void)
{
    u32 h[4] = {0x4e454553, 1, sizeof(SOLD), (u32)g_soldN};
    FILE *f;
    if (!g_tplOk[0] || !g_tplOk[1] || !g_soldN) return 0;
    f = fopen("scripts\\research\\modelos\\enemigos.dat", "wb");
    if (!f) return 0;
    fwrite(h, 1, sizeof h, f); fwrite(g_tpl, 1, sizeof g_tpl, f); fwrite(g_sold, sizeof(SOLD), g_soldN, f);
    fclose(f);
    printf("scripts\\research\\modelos\\enemigos.dat: %d puntos y uniformes\n", g_soldN);
    return 1;
}
int main(int ac, char **av)
{
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int left = ac - 1, i, en = 0;
    char *done = calloc(ac, 1);
    if (ac < 2) { printf("uso: extraer_modelos modelo [modelo...]  (desde la carpeta del juego)\n"); return 1; }
    for (i = 1; i < ac; i++) if (!strcmp(av[i], "@enemigos")) { en = i; left--; }   /* necesita todos los niveles */
    if (en) g_sold = calloc(N_SOLD, sizeof(SOLD));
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
        if (en && g_sold) collect(c, n, fd.cFileName);
        for (i = 1; i < ac; i++) if (!done[i] && i != en && (av[i][0] == '@' ? extract_ally(c, n) : extract(d, c, n, av[i]))) { printf("  (de %s)\n", fd.cFileName); done[i] = 1; left--; }
        free(c); free(d);
    } while ((left > 0 || en) && FindNextFileA(h, &fd));
    FindClose(h);
    if (en) { done[en] = (char)(g_sold && save_enemies()); left += !done[en]; }
    for (i = 1; i < ac; i++) if (!done[i]) printf("%s: no esta en ningun nivel\n", av[i]);
    return left > 0;
}
