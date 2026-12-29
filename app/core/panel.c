/* SPDX-License-Identifier: MPL-2.0
 * Puda's panel and screen: an attic with a skylight. The boards of its floor are the six layers, what lies on them
 * are the notes of the bar, and the dust in the light is the dust in the sound. Main loop only. */
#include "puda.h"
#include "pd_font.h"
#include "fastmath.h"
#if defined(PD_FM1) && !defined(PLAT_HOST)
#define POOL __attribute__((section(".pool")))
#else
#define POOL
#endif
#define W 240
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}, BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
typedef struct { float x, y, z, a, b; } mote_t;
static struct {
    int sel, want_save, snapping, open, bank[2];     /* open: PG_*; bank: the layers', the whole's */
    uint32_t ms, msg_until, rec_at, home_at, lit_until, frame_ms;
    uint8_t map, turned, rec_down, rec_done, home_down, solo, lit, bar, slot, brush[NL];   /* bar: 0 all of them, else the only one steps go to; slot: the chord in hand */
    char msg[40], title[32];
    float glow[NL], lamp[3];
    mote_t m[70];
    uint32_t rng, skip;                      /* skip: buttons pressed on the map, whose letting go means nothing */
    int want_smp, src, quarter; uint32_t del_until; uint8_t sslot, was_rec;     /* the samples' page */
    int fz; float ice;                       /* the freeze is held; how much of its cold is left */
    int touch;                               /* the map: the encoder, or E_N + the button, asked about; -1 none */
    char head[64]; int head_id, foot_id, foot_v[4];
} u;
static uint8_t scene[PU_SCENE][W] POOL;      /* what is where: a material, or how much light falls there */
enum { M_DARK, M_BEAM, M_FRAME, M_PANE, M_PANE2, M_GAP, M_FLOOR = 8, M_WALL = 72, M_END = 136 };

static int vel(int r, int n);
static float r01(void) { u.rng = u.rng * 1664525u + 1013904223u; return (float)(u.rng >> 8) * (1.f / 16777216.f); }
static float mn(float a, float b) { return a < b ? a : b; }
static float mx(float a, float b) { return a > b ? a : b; }

/* text of at most n - 1 bytes; whole UTF-8 characters are the caller's care */
static void copy(char *d, const char *q, int n) { while (--n > 0 && *q) *d++ = *q++; *d = 0; }
static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* --------------------------------------------------------------- pixels --- */
static uint16_t pack(int r, int g, int b) { uint32_t c = (uint32_t)(r >> 3) << 11 | (uint32_t)(g >> 2) << 5 | (uint32_t)(b >> 3); return (uint16_t)(c >> 8 | c << 8); }
static void mix(uint16_t *p, const int *c, int a)   /* a 0..256 */
{
    uint32_t v = (uint32_t)(*p >> 8 | *p << 8) & 0xFFFFu;
    int r = (int)(v >> 11) << 3, g = (int)(v >> 5 & 63u) << 2, b = (int)(v & 31u) << 3;
    *p = pack(r + ((c[0] - r) * a >> 8), g + ((c[1] - g) * a >> 8), b + ((c[2] - b) * a >> 8));
}
static void rect(uint16_t *px, int h, int x, int y, int w, int hh, const int *c, int a)
{
    int i, j;
    for (j = y < 0 ? 0 : y; j < y + hh && j < h; j++) for (i = x < 0 ? 0 : x; i < x + w && i < W; i++) mix(&px[j * W + i], c, a);
}
static void blob(uint16_t *px, int h, float cx, float cy, float rx, float ry, const int *c, int a)
{
    int x, y;
    for (y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++) {
        if (y < 0 || y >= h) continue;
        for (x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) {
            float dx = ((float)x + .5f - cx) / rx, dy = ((float)y + .5f - cy) / ry, d = (1.f - dx * dx - dy * dy) * ry * .7f;
            if (x >= 0 && x < W && d > 0) mix(&px[y * W + x], c, (int)((float)a * mn(1.f, d)));
        }
    }
}
static uint32_t utf(const char **s)
{
    uint32_t c = (uint8_t)*(*s)++;
    if (c >= 0xE0u && (*s)[0] && (*s)[1]) { c = (c & 15u) << 12 | ((uint32_t)(*s)[0] & 63u) << 6 | ((uint32_t)(*s)[1] & 63u); *s += 2; }
    else if (c >= 0xC0u && (*s)[0]) { c = (c & 31u) << 6 | ((uint32_t)(*s)[0] & 63u); *s += 1; }
    return c;
}
static const pd_glyph_t *glyph(const pd_font_t *f, uint32_t cp)
{
    int a = 0, b = f->n - 1;
    while (a <= b) { int m = (a + b) / 2; if (f->g[m].cp == cp) return &f->g[m]; if (f->g[m].cp < cp) a = m + 1; else b = m - 1; }
    return &f->g[31];                        /* '?' */
}
static int width(const pd_font_t *f, const char *s) { int w = 0; while (*s) w += glyph(f, utf(&s))->adv; return w; }
static void text(uint16_t *px, int h, const pd_font_t *f, int x, int y, const char *s, const int *c, int al)   /* al -1 left, 0 centred, 1 right */
{
    if (al >= 0) x -= al ? width(f, s) : width(f, s) / 2;
    while (*s) {
        const pd_glyph_t *g = glyph(f, utf(&s));
        int i, j;
        for (j = 0; j < g->h; j++) for (i = 0; i < g->w; i++) {
            int n = j * g->w + i, a = f->bits[g->off + n / 2] >> (n & 1 ? 0 : 4) & 15, X = x + g->x + i, Y = y + g->y + j;
            if (a && X >= 0 && X < W && Y >= 0 && Y < h) mix(&px[Y * W + X], c, a * 256 / 15);
        }
        x += g->adv;
    }
}
static char *num(char *p, int v) { char t[12]; int n = 0; if (v < 0) { *p++ = '-'; v = -v; } do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *p++ = t[--n]; *p = 0; return p; }

/* ---------------------------------------------------------------- scene --- */
static void quad(const int *p, int m)            /* four corners, clockwise */
{
    int x, y, i;
    for (y = 0; y < PU_SCENE; y++) for (x = 0; x < W; x++) {
        int in = 1;
        for (i = 0; i < 4; i++) { int j = (i + 1) & 3; if ((p[2 * j] - p[2 * i]) * (2 * y + 1 - 2 * p[2 * i + 1]) - (p[2 * j + 1] - p[2 * i + 1]) * (2 * x + 1 - 2 * p[2 * i]) < 0) in = 0; }
        if (in) scene[y][x] = (uint8_t)m;
    }
}
static void build_scene(void)
{
    static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int x, y, i;
    for (y = 0; y < PU_SCENE; y++) for (x = 0; x < W; x++) scene[y][x] = y < 100 ? M_BEAM : M_DARK;
    for (i = 0; i < 6; i++) { int q[8] = {i * 48 - 8, 0, i * 48 + 2, 0, i * 50 - 22, 100, i * 50 - 34, 100}; quad(q, M_GAP); }
    { int q[8] = {74, 4, 172, 4, 162, 74, 58, 74}; quad(q, M_FRAME); }
    { int q[8] = {80, 9, 166, 9, 157, 69, 65, 69}; quad(q, M_PANE); }
    { int q[8] = {80, 9, 121, 9, 109, 69, 65, 69}; quad(q, M_PANE2); }
    { int q[8] = {121, 9, 125, 9, 113, 69, 109, 69}; quad(q, M_FRAME); }
    { int q[8] = {73, 37, 162, 37, 161, 41, 72, 41}; quad(q, M_FRAME); }
    for (y = 74; y < PU_SCENE; y++) {                 /* the light on the wall and the floor, dithered: 565 has few darks */
        float t = (float)(y - 69) / 121.f; int xa = (int)(65.f - 51.f * t), xb = (int)(157.f + 69.f * t);
        for (x = xa; x < xb; x++) { int l = (int)((1.f - (float)(y - 69) / 123.f) * 62.f + (float)BAYER[(y & 3) * 4 + (x & 3)] * .25f - 2.f); scene[y][x] = (uint8_t)((y < 100 ? M_WALL : M_FLOOR) + (l < 0 ? 0 : l > 63 ? 63 : l)); }
    }
}

/* ---------------------------------------------------------------- panel --- */
void pu_say(const char *a) { copy(u.msg, a, (int)sizeof u.msg); u.title[0] = 0; u.turned = 0; u.msg_until = u.ms + 1300; }
static void show(const char *t, const char *v) { pu_say(v); copy(u.title, t, (int)sizeof u.title); u.msg_until = u.ms + 1100; }
static const char *name(int i) { static char b[8]; if (i < PD_NSONG) return pd_song_name[i]; memcpy(b, "Moje ", 5); num(b + 5, i - PD_NSONG + 1); return b; }
void pu_init(void)
{
    static const uint8_t B[NL] = {10, 2, 0, 5, 4, 5};
    int i;
    memset(&u, 0, sizeof u);
    u.open = PG_MAIN; u.head_id = u.foot_id = -1;
    memcpy(u.brush, B, NL);
    u.rng = 7; u.lamp[0] = 243; u.lamp[1] = 220; u.lamp[2] = 147;
    if (pd_store.n > PD_NSLOT) pd_store.n = 0;
    for (i = 0; i < 70; i++) { u.m[i].x = r01(); u.m[i].y = r01(); u.m[i].z = .3f + .7f * r01(); }
    build_scene();
    if (pd_store.sel && pd_store.sel <= pd_store.n) { u.sel = PD_NSONG + pd_store.sel - 1; pd_send(C_SLOT, pd_store.sel - 1, 0); }
    u.touch = -1; show("Podrž HOME a uvidíš", "co kde je"); u.msg_until = 4000;
}
int pu_sel(void) { return u.sel; }

/* ---------------------------------------------------------------- pages --- */
/* A layer's button opens it: then the white keys are its steps, the black ones its sounds, SELECT turns the pages of its
 * knobs and ALGO the kind of sound. The same button again mutes it; HOME goes back, and from there to the whole.
 * HOME held is a map: what every control does now, and touching one then only tells more of it. */
int pu_page(void) { return u.open; }
int pu_bank(void) { return u.open == PG_MAIN ? 0 : u.bank[u.open == PG_ALL]; }
static int hand(void) { return u.open >= 0 && u.open < NL ? u.open : -1; }
static int all(int bank) { return u.open == PG_ALL && u.bank[1] == bank; }
enum { B_MACHINE, B_ECHO, B_ROOM, B_ALL, B_CHORDS, B_SCENES, B_SAMPLES, NBANK };
enum { Z_SOUND, Z_OSC, Z_ENV, Z_FILT, Z_MOVE, Z_SPACE, Z_PATT, Z_DICE, NZ };
static int none(int l, int bk) { return l == L_DUST && (bk == Z_ENV || bk == Z_PATT); }     /* the dust has no notes: these pages would do nothing */
static int banks(void) { return hand() >= 0 ? NZ : NBANK; }
static int lk(int bk, int k) { static const uint8_t B[NZ] = {0, LK_OSC, LK_OSC + 4, LK_FILT, LK_RATE, LK_ECHO, LK_TURN, LK_ROLL}; return B[bk] + k; }
static const uint8_t FXK[3][4] = {{FX_ETIME, FX_EFB, FX_ETONE, FX_ELEVEL}, {FX_RSIZE, FX_RTONE, FX_RLEVEL, FX_RWIDTH}, {FX_PUMP, FX_PTIME, FX_FILT, FX_DRIVE}};
static int way_of(int k)                     /* knob k of the open page, as a way that can be recorded, or -1 */
{
    static const int8_t MK[4] = {MOT_PAR + P_DUST - 128, MOT_PAR + P_SWING - 128, MOT_PAR + P_MIST - 128, -128};
    int l = hand(), bk = pu_bank(), id = -1;
    if (l >= 0) { if (bk != Z_DICE) id = l * 32 + lk(bk, k); }
    else if (u.open == PG_MAIN) id = k < 3 ? MK[k] + 128 : -1;
    else if (bk == B_MACHINE) id = k == 3 ? MOT_PAR + P_SWING : -1;
    else if (bk < B_CHORDS) id = MOT_FX + FXK[bk - B_ECHO][k];
    else if (bk == B_SCENES) id = k == 1 ? MOT_PAR + P_MIST : k == 2 ? MOT_FX + FX_FILT : -1;
    return pd_mot_ok(id) ? id : -1;
}
static int moves(int k) { int i, id = way_of(k); if (id >= 0) for (i = 0; i < PD_NMOT; i++) if (pv.mot[i].bars && pv.mot[i].id == id) return pv.mot[i].bars; return 0; }
static int ways(void) { int i, n = 0; for (i = 0; i < PD_NMOT; i++) n += pv.mot[i].bars != 0; return n; }
static int sampled(int l) { return pv.x.type[l] > pd_own(l); }
static const char *const LN[NL] = {"Kopák", "Tikání", "Basa", "Akord", "Melodie", "Prach"};
static const char *const BN[2][NZ] = {{"Zvuk", "Oscilátor", "Obálka", "Filtr", "Pohyb", "Prostor", "Vzor", "Kostka"}, {"Autopilot", "Echo", "Sál", "Celek", "Akordy", "Scény", "Samply", ""}};
static const char *const KN[NL][4] = {{"Ladění", "Délka", "Náraz", "Síla"}, {"Barva", "Délka", "Hustota", "Síla"}, {"Barva", "Délka", "Klouzání", "Síla"},
    {"Jas", "Délka", "Rozladění", "Síla"}, {"Barva", "Délka", "Zvonek", "Síla"}, {"Praskání", "Šum", "Kolísání", "Síla"}};
static const char *const KB[NZ][4] = {{0, 0, 0, 0}, {"Vlna", "FM", "Poměr", "Šum"}, {"Náběh", "Dozněv", "Skok", "Čas skoku"}, {"Filtr", "Rezonance", "Zkreslení", "Strana"}, {"Rychlost", "Hloubka", "Cíl", "Tvar"},
    {"Echo", "Sál", "Pumpa", "Šance"}, {"Posun", "Výška", "Počet", "Smyčka"}, {"Zvuk", "Divokost", "Vzor", "Zpět"}};
static const char *const KS[4] = {"Začátek", "Délka", "Ladění", "Směr"};
static const char *const KA[NBANK][4] = {{"Autopilot", "Paměť", "Kostka", "Houpání"}, {"Čas", "Návrat", "Barva", "Síla"}, {"Velikost", "Barva", "Síla", "Šířka"}, {"Pumpa", "Dech", "Filtr", "Zkreslení"}, {"Tón", "Typ", "Obrat", "Délka"}, {"Délka", "Mlha", "Filtr", "Řetěz"}, {"Zdroj", "Délka", "Nahrát", "Smazat"}};
static const char *const KF[NFZ] = {"Délka", "Rozpad", "Rychlost", "Filtr"};
static const char *const KM[4] = {"Prach", "Houpání", "Mlha", "Paměť"};
static const uint8_t PM[4] = {P_DUST, P_SWING, P_MIST, P_MEM};
static const char *const TY[NL][8] = {{"Měkký", "Hluboký", "Tvrdý", "Dřevo", "Drť"}, {"Vzduch", "Kov", "Papír", "Šejkr", "Zrno"}, {"Sub", "Pila", "Čtverec", "FM", "Dvojitá"},
    {"Pily", "Čtverce", "Varhany", "Sklo", "Dech"}, {"Klávesy", "Sklo", "Plsť", "Jazýček", "Kalimba", "Píšťala", "Zvon", "Harmonium"}, {"Deska", "Páska", "Déšť", "Rádio", "Kotelna"}};
static const char *const TG[NL][PD_NGEN] = {{"808", "Guma", "Klub", "Krabice", "Plech", "Srdce", "Boty", "Sud", "Laser", "Hrom"},
    {"Čip", "Zvonky", "Písek", "Kapka", "Dech", "Klik", "Jiskra", "Bajt", "Papírek", "Miska"}, {"Hloubka", "Dřevo", "Elektro", "Kyselina", "Osmibit", "Guma", "Podlaha", "Motor", "Struna", "Skluz"},
    {"Rhodes", "Mlha", "Zvonky", "Osmibit", "Smyčce", "Sklo", "Vítr", "Kov", "Dub", "Sbor"}, {"Epiano", "Marimba", "Flétna", "Smyčec", "Gong", "Loutna", "Hračka", "Hrací skříň", "Duch", "Stará páska"},
    {"Trafo", "Vlak", "Stroj", "Mísa", "Modem", "Lednice", "Moře", "Chrám", "Tunel", "Dráty"}};
static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H"};
static const char *const CT[PD_NTYPE] = {"m9", "m7", "m", "m11", "maj9", "maj7", "", "7", "9", "sus4", "sus2", "dim", "5"};
static const char *const SCN[PD_NSCALE] = {"Moll", "Dórská", "Temná", "Dur", "Harmonická", "Japonská"};
static const char *const LR[9] = {"8 taktů", "4 takty", "2 takty", "1 takt", "1/2", "1/4", "3/16", "1/8", "1/16"}, *const LD[4] = {"Filtr", "Síla", "Výška", "Strany"}, *const LS[4] = {"Sinus", "Trojúhelník", "Pila", "Náhoda"};
static const char *const ET[7] = {"1/16", "1/8", "3/16", "1/4", "5/16", "3/8", "1/2"};

static char *app(char *p, const char *q) { while (*q) *p++ = *q++; *p = 0; return p; }
static void barsof(char *b, int n) { app(num(b, n), n == 1 ? " takt" : n < 5 ? " takty" : " taktů"); }
static const char *tname(int l, int t)       /* a sound's name */
{
    static char b[24]; int s = t - pd_own(l) - 1, i;
    if (t < pd_nleg(l)) return TY[l][t];
    if (t < pd_own(l)) return TG[l][t - pd_nleg(l)];
    if (s < 0) return "Vlastní";
    b[0] = (char)('1' + s); b[1] = ' ';
    for (i = 0; i < 16; i++) b[2 + i] = pd_smp[s].len ? pd_smp[s].name[i] : 0;
    b[18] = 0; return b;
}
static void cut(char *b, const pd_font_t *f, int w) { int n = 0; while (b[n]) n++; while (n && width(f, b) > w) { n--; while (n && ((uint8_t)b[n] & 0xC0) == 0x80) n--; b[n] = 0; } }
static void secs(char *b, uint32_t len, int div) { int t = (int)((len * (uint32_t)div + 2205u) / 4410u); char *p = num(b, t / 10); *p++ = ','; app(num(p, t % 10), " s"); }
static const char *chord_name(int slot)
{
    static char b[12]; int8_t c[5]; int t = pd_chord(slot, c);
    app(app(b, NN[(c[0] + pv.par[P_KEY] + 24) % 12]), CT[t]); return b;
}
static int bars(int l) { return l == L_MEL ? 4 : 2; }
static void filt(char *b, int v) { if (v == 50) app(b, "Otevřený"); else num(app(b, v < 50 ? "Výšky -" : "Basy -"), v < 50 ? 100 - 2 * v : 2 * v - 100); }
/* knob k, 0..3, of the open page: its value, its range and the value in words. mid: 1 when the middle is as written */
static int value(int k, int *lo, int *hi, int *mid, char *b)
{
    int l = hand(), bk = pu_bank(), v = 0, i;
    *lo = 0; *hi = 100; *mid = 0; b[0] = 0;
    if (pv.fz) {                             /* the freeze has the four knobs while it is held */
        static const char *const FL[FZ_NLEN] = {"Krátí se", "1 takt", "1/2", "1/4", "1/8", "1/16", "1/32"}, *const FS[FZ_NSPEED] = {"Pozpátku", "Půl", "3/4", "Normální", "3/2", "Dvakrát"};
        v = pv.fzk[k];
        if (k == FZ_LEN) { *hi = FZ_NLEN - 1; app(b, FL[v]); }
        else if (k == FZ_SPEED) { *hi = FZ_NSPEED - 1; app(b, FS[v]); }
        else if (k == FZ_FILT) { *mid = 1; filt(b, v); }
        else num(b, v);
        return v;
    }
    if (l >= 0) {
        i = lk(bk, k); v = i < NLK ? pv.x.lp[l][i] : i < NLX ? pv.os[l][i - LK_OSC] : i == LK_WILD ? pv.wild : 50;
        if (bk == Z_OSC && sampled(l)) {
            if (k < 2) app(num(b, v), " %");
            else if (k == 2) { *mid = 1; num(app(b, v > 50 ? "+" : ""), (v - 50) / 2); }
            else app(b, v < 34 ? "Dopředu" : v < 68 ? "Pozpátku" : "Dokola");
        } else if (bk == Z_OSC) {
            static const char *const V[4] = {"Sinus", "Trojúhelník", "Pila", "Čtverec"};
            if (k == 0) app(b, V[(v * 3 + 50) / 100]);
        } else if (bk == Z_ENV) { if (k == 1 && v >= 100) app(b, "Napořád"); if (k == 2) { *mid = 1; if (v != 50) num(app(b, v > 50 ? "+" : ""), v - 50); else app(b, "Žádný"); } }
        else if (bk == Z_DICE) { if (k != 1) { *mid = 1; app(b, k == 3 ? "Zpět/vpřed" : k == 2 && l == L_DUST ? "-" : "Otoč"); } }
        else if (i < 8 || (i >= LK_ECHO && i < LK_CHANCE)) *mid = i != LK_RES && i != LK_DRIVE;
        if (bk == Z_OSC || bk == Z_ENV || bk == Z_DICE) ;
        else if (i == LK_RATE) { *hi = 8; app(b, LR[v]); }
        else if (i == LK_DEST) { *hi = 3; app(b, LD[v]); }
        else if (i == LK_SHAPE) { *hi = 3; app(b, LS[v]); }
        else if (i == LK_CHANCE) app(num(b, v), " %");
        else if (i == LK_LEN) { *lo = 1; *hi = pd_max(l, i); app(num(b, v), v == 1 ? " krok" : v < 5 ? " kroky" : " kroků"); }
        else if (i >= LK_TURN && i < NLK) { *mid = 1; v = 50; app(b, "+/-"); }
        else if (i == LK_FILT) filt(b, v);
        else if (i == LK_PAN) { if (v == 50) app(b, "Střed"); else num(app(b, v < 50 ? "Vlevo " : "Vpravo "), v < 50 ? 100 - 2 * v : 2 * v - 100); }
    } else if (all(B_MACHINE)) {
        if (k == 0) { v = pv.x.autop; *hi = 1; app(b, v ? "Zapnutý" : "Vypnutý"); }
        else if (k == 1) v = pv.par[P_MEM];
        else if (k == 2) { v = 50; *mid = 1; app(b, "Otoč"); }
        else { v = pv.par[P_SWING]; *lo = 50; *hi = 72; app(num(b, v), " %"); }
    } else if (u.open == PG_ALL && bk < B_CHORDS) {
        i = FXK[bk - B_ECHO][k]; v = pv.x.fx[i]; *mid = i != FX_ETIME && i != FX_DRIVE;
        if (i == FX_ETIME) { *hi = 6; app(b, ET[v]); }
        if (i == FX_FILT) filt(b, v);
    } else if (all(B_CHORDS)) {
        const volatile uint8_t *q = pv.x.ch[u.slot]; int8_t c[5]; int t = pd_chord(u.slot, c);
        if (k == 0) { v = (c[0] + 24) % 12; *hi = 11; app(b, NN[(v + pv.par[P_KEY]) % 12]); }
        else if (k == 1) { v = t; *hi = PD_NTYPE - 1; app(b, CT[t][0] ? CT[t] : "dur"); }
        else if (k == 2) { v = q[CH_TYPE] == 255 ? 0 : q[CH_INV] & 3; *hi = 3; num(b, v); }
        else { v = q[CH_LEN]; *lo = 1; *hi = 16; barsof(b, v); }
    } else if (all(B_SCENES)) {
        if (k == 0) { v = pv.x.sc[pv.x.cur & 7][SC_LEN] & 7; *hi = 5; barsof(b, 1 << v); }
        else if (k == 1) v = pv.par[P_MIST];
        else if (k == 2) { v = pv.x.fx[FX_FILT]; *mid = 1; filt(b, v); }
        else { v = pv.x.chain; *hi = 1; app(b, v ? "Zapnutý" : "Vypnutý"); }
    } else if (all(B_SAMPLES)) {
        if (k == 0) { v = u.src; *hi = NL; app(b, v ? LN[v - 1] : "Všechno"); }
        else if (k == 1) { v = u.quarter; *hi = 1; app(b, v ? "3 s, tmavší" : "1,5 s"); }
        else { v = 50; *mid = 1; app(b, k == 3 ? "Otoč 2x" : pv.srec == 1 ? "Čekám" : pv.srec ? "Nahrávám" : "Otoč"); }
    } else {
        v = pv.par[PM[k]];
        if (k == 1) { *lo = 50; *hi = 72; app(num(b, v), " %"); }
    }
    if (!b[0]) num(b, v);
    return v;
}
static const char *kname(int k)
{
    int l = hand(), bk = pu_bank();
    if (pv.fz) return KF[k];
    if (l >= 0) return bk == 0 ? KN[l][k] : bk == Z_PATT && k == 1 && l != L_BASS && l != L_MEL ? "Důraz" : bk == Z_OSC && sampled(l) ? KS[k] : KB[bk][k];
    return u.open == PG_ALL ? KA[bk][k] : KM[k];
}
const char *pu_enc_label(int e)
{
    if (e >= E_K1) return kname(e - E_K1);
    if (e == E_SELECT) return u.open == PG_MAIN ? "Tempo" : "Stránka";
    if (e == E_ALGO) return hand() >= 0 ? "Typ zvuku" : all(B_CHORDS) ? "Počet akordů" : "Tónina";
    return hand() >= 0 ? "Počet not" : all(B_CHORDS) ? "Stupnice" : "Skladba";
}
const char *pu_enc_value(int e)
{
    static char b[32]; int lo, hi, mid, l = hand(), i, n;
    if (e >= E_K1) { value(e - E_K1, &lo, &hi, &mid, b); return b; }
    if (e == E_SELECT) { if (u.open == PG_MAIN) { num(b, pv.par[P_BPM]); return b; } return BN[l < 0][pu_bank()]; }
    if (e == E_ALGO) { if (l >= 0) return tname(l, pv.x.type[l]); if (all(B_CHORDS)) { num(b, pv.x.nch); return b; } app(app(b, NN[pv.par[P_KEY]]), pv.x.scale == 3 ? " dur" : " moll"); return b; }
    if (l == L_DUST) return "-";
    if (l >= 0) { for (n = i = 0; i < bars(l) * 16; i++) n += vel(l, i) != 0; app(num(b, n), " not"); return b; }
    return all(B_CHORDS) ? SCN[pv.x.scale % PD_NSCALE] : name(u.sel);
}
const char *pu_btn_label(int b)
{
    static const char *const T[K_NB] = {0, 0, 0, 0, 0, 0, "Celek", "Uložit", "Echo", "Nádech", "Hrát", "Nahrát", "Oktáva", "Zmrazit"};
    if (b < NL) return LN[b];
    if (b == K_HOME && u.open != PG_MAIN) return "Zpět";
    if (b == K_SEQ && hand() >= 0) return "Sólo";
    if (b == K_PLAY && pv.on) return "Stop";
    if (hand() >= 0 && b == K_OCTDN) return "Do taktu";
    return T[b];
}
static const char *brush(int l, int b)
{
    static char t[24]; char *p = t;
    const int8_t *sc = PD_SCALE[pv.x.scale % PD_NSCALE];
    if (l == L_TICK) return b < 5 ? b < 2 ? "Činel tiše" : b < 4 ? "Činel" : "Činel silně" : b < 8 ? b < 7 ? "Tlesk" : "Tlesk silně" : b < 10 ? "Dřívko" : "Dřívko silně";
    if (l == L_BASS) {                       /* it follows the chords: so many semitones over their root */
        int n = sc[b % 5] + 12 * (b / 5);
        if (!n) return "Základ";
        *p++ = '+'; num(p, n); return t;
    }
    if (l == L_MEL) {
        int d = b + 1, k = pv.par[P_KEY], n = 60 + k - (k > 6 ? 12 : 0) + sc[d % 5] + 12 * (d / 5) + 12 * pv.oct;
        num(app(t, NN[n % 12]), n / 12 - 1); return t;
    }
    num(app(t, l == L_DUST ? "Lupnutí " : "Síla "), b + 1); return t;
}

/* ---------------------------------------------------------------- hands --- */
void pu_enc(int e, int d, uint32_t ms)
{
    int l = hand(), k = e - E_K1, bk = pu_bank(), v, lo, hi, mid, f; char b[32];
    if (!d) return;
    u.ms = ms;
    if (u.map) { u.touch = e; return; }
    if (u.rec_down) u.rec_done = 1;
    if (e == E_SELECT && u.open != PG_MAIN) {
        v = bk; do v = (v + (d > 0 ? 1 : -1) + banks()) % banks(); while (l >= 0 && none(l, v)); u.bank[l < 0] = v; u.title[0] = 0; u.turned = 9; u.msg_until = ms + 1100;
        return;
    }
    if (e == E_PRESET && l < 0 && !all(B_CHORDS)) {
        v = u.sel + d; if (v < 0) v = 0; if (v >= PD_NSONG + pd_store.n) v = PD_NSONG + pd_store.n - 1;
        if (v != u.sel) { u.sel = v; u.slot = 0; if (v < PD_NSONG) pd_send(C_LOAD, v, 0); else pd_send(C_SLOT, v - PD_NSONG, 0); }
        show("Skladba", name(u.sel));
        return;
    }
    if (e < E_K1) {
        if (e == E_SELECT) { v = pv.par[P_BPM] + d; num(b, v < 60 ? 60 : v > 150 ? 150 : v); pd_send(C_PAR, P_BPM, d); show("Tempo", b); }
        else if (l >= 0 && e == E_ALGO) { pd_send(C_TYPE, l, d); show("Typ zvuku", tname(l, pd_type_next(l, d))); }
        else if (l >= 0) { if (l != L_DUST) { pd_send(C_MORE, l, d < -8 ? -8 : d > 8 ? 8 : d); show(LN[l], d > 0 ? "víc not" : "míň not"); } }
        else if (all(B_CHORDS) && e == E_ALGO) { v = pv.x.nch + d; v = v < 1 ? 1 : v > PD_NCH ? PD_NCH : v; pd_send(C_NCH, 0, d); if (u.slot >= v) u.slot = (uint8_t)(v - 1); num(b, v); show("Počet akordů", b); }
        else if (all(B_CHORDS)) { v = pv.x.scale + d; pd_send(C_SCALE, 0, d); show("Stupnice melodie", SCN[v < 0 ? 0 : v >= PD_NSCALE ? PD_NSCALE - 1 : v]); }
        else { v = pv.par[P_KEY] + d; pd_send(C_PAR, P_KEY, d); show("Tónina", NN[v < 0 ? 0 : v > 11 ? 11 : v]); }
        return;
    }
    if (pv.fz) { pd_send(C_FZK, k, k == FZ_ROT || k == FZ_FILT ? d * (d > 1 || d < -1 ? 4 : 2) : d); u.title[0] = 0; u.turned = (uint8_t)(k + 1); u.msg_until = ms + 1100; return; }
    if (u.rec_down && way_of(k) < 0) { show("Tohle kolečko", "nahrát nejde"); return; }
    if (u.rec_down && !pv.on) { show("Nejdřív pusť skladbu", "PLAY"); return; }
    v = value(k, &lo, &hi, &mid, b); f = hi - lo;
    if (f >= 100 || (l >= 0 && bk == Z_PATT && k == 3 && (d > 1 || d < -1))) d *= d > 1 || d < -1 ? 4 : 2;    /* a hundred is a long way: two at a time, a fast turn eight or more */
    if (d > 100) d = 100;
    if (d < -100) d = -100;
    if (l >= 0) {
        f = lk(bk, k);
        if (bk == Z_DICE && k != 1) {
            if (k == 2 && l == L_DUST) return;
            pd_send(C_KNOB, l, f + 32 * (d + 128)); show(LN[l], k == 0 ? "nový zvuk" : k == 2 ? "jiný vzor" : d > 0 ? "o hod dál" : "o hod zpátky");
            return;
        }
        if (f >= LK_TURN && f < LK_LEN) {
            if (l == L_DUST) return;
            d = d > 0 ? (d + 1) / 2 : -((1 - d) / 2);
            pd_send(C_KNOB, l, f + 32 * (d + 128));
            show(LN[l], f == LK_TURN ? d > 0 ? "později" : "dřív" : f == LK_MORE ? d > 0 ? "víc not" : "míň not" : l == L_BASS || l == L_MEL ? d > 0 ? "výš" : "níž" : d > 0 ? "silněji" : "slaběji");
            return;
        }
        pd_send(C_KNOB, l, f + 32 * (d + 128));
    } else if (all(B_MACHINE)) {
        if (k == 0) { if ((d > 0) != pv.x.autop) pd_send(C_AUTO, 0, 0); }
        else if (k == 2) { pd_send(C_FRESH, (int)(ms >> 4 & 0x3FFF), (int)(ms & 0x3FFF)); show("Kostka", "jiný vzor"); return; }
        else pd_send(C_PAR, k == 1 ? P_MEM : P_SWING, d);
    } else if (u.open == PG_ALL && bk < B_CHORDS) {
        pd_send(C_FX, FXK[bk - B_ECHO][k], d);
    } else if (all(B_CHORDS)) pd_send(C_CHORD, u.slot * 4 + k, d);
    else if (all(B_SCENES)) { if (k == 0) pd_send(C_SCLEN, 0, d); else if (k == 1) pd_send(C_PAR, P_MIST, d); else if (k == 2) pd_send(C_FX, FX_FILT, d); else pd_send(C_CHAIN, 0, d); }
    else if (all(B_SAMPLES)) {
        if (k == 0) u.src = u.src + d < 0 ? 0 : u.src + d > NL ? NL : u.src + d;
        else if (k == 1) u.quarter = d > 0;
        else if (k == 2) {
            if (d < 0 || pv.srec == 3 || u.want_smp) { if (pv.srec && pv.srec < 3) { pd_send(C_SREC, -1, 0); show("Nahrávání", "zrušeno"); } }
            else if (!pv.srec) { if (!pv.on) show("Nejdřív pusť skladbu", "PLAY"); else { pd_send(C_SREC, u.sslot, u.src + 8 * u.quarter); show("Od dalšího taktu", "nahrávám"); } }
            return;
        } else {
            if (!pd_smp[u.sslot].len) return;
            if ((int32_t)(u.del_until - ms) > 0) { u.want_smp = -(u.sslot + 1); u.del_until = ms; }
            else { u.del_until = ms + 1500; show("Smazat sampl?", "otoč znovu"); }
            return;
        }
    }
    else pd_send(C_PAR, PM[k], d);
    u.title[0] = 0; u.turned = (uint8_t)(k + 1); u.msg_until = ms + 1100;       /* the screen reads the value as it comes to be */
}
void pu_key(int k)
{
    int i, l = hand();
    if (u.map) return;
    for (i = 0; i < 16; i++) if (WHITE[i] == k) {
        if (l == L_DUST) pd_send(C_PAD, l, i * 10 / 15);
        else if (l >= 0) pd_send(C_STEP, l + 8 * u.brush[l], i + 16 * (u.bar && u.bar <= bars(l) ? 1 << (u.bar - 1) : 15));
        else if (all(B_CHORDS) && i < PD_NCH) { if (i >= pv.x.nch) pd_send(C_NCH, 0, i + 1 - pv.x.nch); u.slot = (uint8_t)i; pd_send(C_HEAR, i, 0); }
        else if (all(B_SAMPLES) && i < PD_NSMP) { u.sslot = (uint8_t)i; pd_send(C_TRY, i, 0); }
        else if (all(B_SCENES) && i < PD_NSC) pd_send(C_SCENE, i, 0);
        else pd_send(C_KEY, i + 1, 0);
    }
    for (i = 0; i < 11; i++) if (BLACK[i] == k) {
        if (l < 0) pd_send(C_STAB, i, 0);
        else { u.brush[l] = (uint8_t)i; pd_send(C_PAD, l, i); }
    }
}
void pu_button(int b, int down, uint32_t ms)
{
    int l = hand();
    u.ms = ms;
    if (!down && (u.skip >> b & 1u)) { u.skip &= ~(1u << b); return; }
    if (down && u.map && b != K_HOME) { u.touch = E_N + b; u.skip |= 1u << b; return; }
    if (b <= K_GLO) {                        /* opens the layer; the open one, or any among the scenes: mutes it */
        if (!down) return;
        if (u.rec_down) { u.rec_done = 1; if (b != L_DUST) { pd_send(C_WIPE, b, 0); show(LN[b], "smazáno"); } return; }
        if (l == b || all(B_SCENES)) { pd_send(C_MUTE, b, 0); show(LN[b], pv.mute[b] ? "hraje" : "ticho"); }
        else { u.open = b; u.bar = 0; u.msg_until = ms; if (none(b, u.bank[0])) u.bank[0] = Z_SOUND; }
        return;
    }
    if (b == K_HOME) {                       /* a tap: back, or the whole; held: the map */
        if (down && u.rec_down) { u.rec_done = 1; u.skip |= 1u << b; pd_send(C_MCLR, 0, 0); show("Pohyby koleček", "zrušené"); return; }
        if (down) { u.home_down = 1; u.home_at = ms; }
        else { if (u.home_down && !u.map) { u.open = u.open == PG_MAIN ? PG_ALL : PG_MAIN; u.msg_until = ms; } u.home_down = u.map = 0; }
        return;
    }
    if (b == K_ARP) { pd_send(C_ECHO, down, l < 0 ? L_CHORD : l); return; }
    if (b == K_SEQ) {                        /* a breath; with a layer open, that layer alone */
        if (down) { if (l >= 0) { pd_send(C_SOLO, l + 1, 0); show(LN[l], "sólo"); u.solo = 1; } else pd_send(C_BREAK, 1, 0); }
        else if (u.solo) { u.solo = 0; pd_send(C_SOLO, 0, 0); }
        else pd_send(C_BREAK, 0, 0);
        return;
    }
    if (b == K_REC) {                        /* a short press records keys; held, what the knobs do is taken, a layer's button empties it and HOME ends every way */
        if (down) { u.rec_down = 1; u.rec_done = 0; u.rec_at = ms; pd_send(C_MREC, 1, 0); }
        else { pd_send(C_MREC, 0, 0); if (u.rec_down && !u.rec_done) { pd_send(C_REC, 0, 0); pu_say(pv.rec ? "Nahrávání vypnuto" : "Nahrávám"); } u.rec_down = 0; }
        return;
    }
    if (b == K_OCTUP) {                      /* held: the last bar stands still */
        if (!down) { pd_send(C_FREEZE, 0, 0); if (u.fz) { u.fz = 0; u.msg_until = ms; } }
        else if (!pv.on) show("Nejdřív pusť skladbu", "PLAY");
        else if (pv.srec) show("Nahrávám sampl", "počkej");
        else { u.fz = 1; pd_send(C_FREEZE, 1, 0); show("Zmrazeno", "Toč kolečky"); }
        return;
    }
    if (!down) return;
    if (b == K_SAVE) {
        if (u.sel < PD_NSONG && pd_store.n >= PD_NSLOT) show("Plno, vyber Moje", "a přepiš ji");
        else if (!u.snapping) { u.snapping = 1; pv.snap = 0; pd_send(C_SNAP, 0, 0); }
    }
    else if (b == K_PLAY) pd_send(C_PLAY, !pv.on, 0);
    else if (l >= 0) {                       /* OCT with a layer open: which bar the white keys write to */
        int n = u.bar + 1; char t[8];
        if (l == L_DUST) return;
        u.bar = (uint8_t)(n > bars(l) ? 0 : n);
        num(t, u.bar); show(u.bar ? "Píšu jen do taktu" : "Píšu do", u.bar ? t : "všech taktů");
    }
    else {                                   /* the melody an octave up, and round to the lowest */
        int n = pv.oct >= 1 ? -2 : pv.oct + 1; char t[8];
        pd_send(C_OCT, n - pv.oct, 0); num(app(t, n > 0 ? "+" : ""), n); show("Oktáva melodie", t);
    }
}
void pu_tick(uint32_t ms)
{
    int i; char b[16];
    u.ms = ms;
    if (u.rec_down && !u.rec_done && ms - u.rec_at > 350u) { u.rec_done = 1; show("Vrstvu smaže její tlačítko", "Toč kolečkem"); u.msg_until = ms + 2500; }
    if ((i = pv.mdone) != 0) {
        pv.mdone = 0;
        if (i == 254) show("Pohyb kolečka", "zrušený");
        else if (i == 255) show("Víc než 8 pohybů", "se nevejde");
        else { barsof(b, i); show("Pohyb se opakuje po", b); }
    }
    if (u.home_down && !u.map && ms - u.home_at > 300u) { u.map = 1; u.touch = -1; }
    if (u.snapping && pv.snap) {
        i = u.sel >= PD_NSONG ? u.sel - PD_NSONG : pd_store.n;
        pd_store.s[i] = pv.shot; pd_store.m[i] = pv.shot_m;
        memcpy(pd_osc.os[i], pv.shot_o, sizeof pv.shot_o); memcpy(pd_mot.m[i], pd_shot_mot, sizeof pd_shot_mot); pd_osc.gen = pd_mot.gen = ++pd_store.rsv[0];
        if (i == pd_store.n) pd_store.n++;
        pd_store.sel = (uint8_t)(i + 1);
        u.sel = PD_NSONG + i; u.snapping = 0; u.want_save = 1;
    }
    if (pv.lit) { u.lit = pv.lit; pv.lit = 0; u.lit_until = ms + 150; }
    if ((int32_t)(ms - u.lit_until) >= 0) u.lit = 0;
}
int pu_want_smp(void)
{
    int w = u.want_smp;
    u.want_smp = 0;
    if (!w && pv.srec == 3) { w = pv.sslot + 1; show("Sampl", "ukládám"); }
    return w;
}
void pu_smp_done(int ok) { if (pv.srec == 3) pv.srec = 0; if (ok) show("Sampl", pd_smp[u.sslot].len ? "uložený" : "smazaný"); else show("Sampl", "nejde uložit"); }
int pu_want_save(void) { int w = u.want_save; u.want_save = 0; return w; }
void pu_saved(int ok) { if (ok) show("Uloženo", name(u.sel)); else pu_say("Uložení selhalo"); }
uint32_t pu_lit_buttons(void)
{
    uint32_t b = 0; int i, l = hand();
    if (u.map) return u.touch >= E_N ? 1u << (u.touch - E_N) : (1u << K_NB) - 1u;
    if (l >= 0) b |= 1u << l;                /* the open layer alone; else those that play */
    else for (i = 0; i < NL; i++) if (!pv.mute[i]) b |= 1u << i;
    if (u.open == PG_ALL) b |= 1u << K_HOME;
    if (pv.on) b |= 1u << K_PLAY;
    if (pv.rec || (pv.mrec && (u.ms >> 7 & 1))) b |= 1u << K_REC;
    if (pv.fz) b |= 1u << K_OCTUP;
    return b;
}
static int here_bar(int l) { return u.bar && u.bar <= bars(l) ? u.bar - 1 : pv.pos[l] >> 4; }
uint32_t pu_lit_keys(void)
{
    uint32_t k = 0; int i, l = hand(), b;
    if (all(B_CHORDS)) return 1u << WHITE[pv.on && (u.ms >> 7 & 1) ? pv.ci & 7 : u.slot];
    if (all(B_SAMPLES)) { for (i = 0; i < PD_NSMP; i++) if (i == u.sslot ? 1 : pd_smp[i].len && !(u.ms >> 7 & 3)) k |= 1u << WHITE[i]; return k; }
    if (all(B_SCENES)) { for (i = 0; i < PD_NSC; i++) if (i == pv.x.cur ? 1 : (pv.x.sc[i][SC_LEN] & 128) && !(u.ms >> 7 & 3)) k |= 1u << WHITE[i]; return k; }
    if (l < 0) return u.lit >= 1 && u.lit <= 16 ? 1u << WHITE[u.lit - 1] : 0;
    if (l == L_DUST) return 0;
    b = here_bar(l);
    for (i = 0; i < 16; i++) {               /* the bar's steps; the one that plays blinks the other way */
        int on = vel(l, b * 16 + i) != 0;
        if (pv.on && pv.pos[l] == b * 16 + i) on = !on;
        if (on) k |= 1u << WHITE[i];
    }
    return k | 1u << BLACK[u.brush[l]];
}

/* --------------------------------------------------------------- screen --- */
static const int INK[3] = {240, 223, 214}, SOFT[3] = {184, 159, 160}, BACK[3] = {18, 12, 15}, RAIL[3] = {70, 53, 59}, HOT[3] = {255, 154, 130};
static const int COLD[3] = {150, 200, 236};
int pu_head(uint16_t *px, int again)
{
    char b[64], *p = b; int lamp[3] = {243, 220, 147}, i, l = hand(), id = u.sel | (u.open + 1) << 8 | (pv.rec << 16) | (u.map << 20) | (l >= 0 ? pv.mute[l] << 17 : 0) | pv.fz << 18;
    const char *n = u.open == PG_MAIN ? name(u.sel) : l < 0 ? "Celek" : LN[l];
    if (pv.fz) { n = "Zmrazeno"; for (i = 0; i < 3; i++) lamp[i] = COLD[i]; }
    if (u.map) n = "Co teď dělá co";
    if (pv.rec) p = app(p, "REC  ");
    if (pv.on) p = app(num(p, (int)pv.bar + 1), " · ");
    num(p, pv.par[P_BPM]);
    if (!again && u.head_id == id && same(b, u.head)) return 0;
    copy(u.head, b, (int)sizeof u.head); u.head_id = id;
    for (i = 0; i < W * PU_HEAD; i++) px[i] = pack(BACK[0], BACK[1], BACK[2]);
    if (u.open != PG_MAIN) rect(px, PU_HEAD, 0, 0, W, PU_HEAD, lamp, 256);
    text(px, PU_HEAD, &F_head, 7, 16, n, u.open == PG_MAIN ? INK : BACK, -1);
    if (l >= 0 && pv.mute[l] && !pv.fz) text(px, PU_HEAD, &F_small, 14 + width(&F_head, n), 15, "ztlumeno", BACK, -1);
    text(px, PU_HEAD, &F_head, 233, 16, b, u.open != PG_MAIN ? BACK : pv.rec ? HOT : lamp, 1);
    return 1;
}
int pu_foot(uint16_t *px, int again)
{
    int lamp[3] = {243, 220, 147}, i, lo, hi, mid, v, ch = again, id = (u.open + 1) * 8 + pu_bank() + pv.fz * 128; char b[32];
    for (i = 0; i < 4; i++) if (!pv.fz && moves(i)) id |= 256 << i;
    if (id != u.foot_id) ch = 1;
    u.foot_id = id;
    for (i = 0; i < 4; i++) { v = value(i, &lo, &hi, &mid, b); if (v != u.foot_v[i]) ch = 1; u.foot_v[i] = v; }
    if (!ch) return 0;
    for (i = 0; i < W * PU_FOOT; i++) px[i] = pack(BACK[0], BACK[1], BACK[2]);
    for (i = 0; i < 4; i++) {
        int x = 6 + i * 60, w;
        v = value(i, &lo, &hi, &mid, b); w = (v - lo) * 48 / (hi - lo);
        const int *c = pv.fz ? COLD : moves(i) ? HOT : lamp;      /* one that goes its own way is another colour */
        text(px, PU_FOOT, &F_small, x + 24, 13, kname(i), u.open == PG_MAIN ? SOFT : INK, 0);
        rect(px, PU_FOOT, x, 18, 48, 3, RAIL, 256);
        if (!mid) rect(px, PU_FOOT, x, 18, w, 3, c, 256);
        else { rect(px, PU_FOOT, x + (w < 24 ? w : 24), 18, w < 24 ? 24 - w : w - 24, 3, c, 256); rect(px, PU_FOOT, x + 23, 16, 2, 7, INK, 256); }   /* from the middle: as written */
    }
    return 1;
}
static int vel(int r, int n)                 /* what lies on board r at a step of the pattern */
{
    int a, b;
    if (r == L_KICK) return pv.pat.kick[n];
    if (r == L_TICK) { a = pv.pat.hat[n]; b = pv.pat.clap[n]; if (b > a) a = b; b = pv.pat.wood[n]; return a > b ? a : b; }
    if (r == L_BASS) return pv.pat.bass[n][2];
    if (r == L_CHORD) return pv.pat.stab[n];
    return r == L_MEL ? pv.pat.mel[n][1] : 0;
}
static const int BRIGHT[3] = {255, 250, 240};
static void cell(uint16_t *px, int x, int y, int w, const char *cap, const char *v, const int *ink)
{
    text(px, PU_SCENE, &F_small, x, y + 11, cap, SOFT, -1);
    char b[32]; const pd_font_t *f = width(&F_head, v) > w - 4 ? &F_small : &F_head;
    copy(b, v, (int)sizeof b); cut(b, f, w - 2);
    text(px, PU_SCENE, f, x, y + 27, b, ink, -1);
}
static void left(uint16_t *px, const int *c)          /* which page this is, and the three encoders by the screen's left side */
{
    int i, n = banks(), w = W / n;
    rect(px, PU_SCENE, 0, 0, W, 44, BACK, 214);
    for (i = 0; i < n; i++) rect(px, PU_SCENE, i * w + 2, 2, w - 4, 3, i == pu_bank() ? c : RAIL, 256);
    cell(px, 6, 9, 80, "SELECT", pu_enc_value(E_SELECT), c);
    cell(px, 88, 9, 74, "PRESET", pu_enc_value(E_PRESET), INK);
    cell(px, 164, 9, 76, "ALGO", pu_enc_value(E_ALGO), INK);
}
static const char *about(int q)              /* one control, in a line */
{
    static const char *const L[NZ][4] = {{0, 0, 0, "Hlasitost vrstvy"}, {"Od sinusu po čtverec", "Jak moc druhá vlna ohýbá první", "Kolikrát rychleji kmitá druhá vlna", "Kolik je ve zvuku šumu"},
        {"Jak pomalu zvuk nastoupí", "Jak dlouho doznívá", "O kolik výška na začátku ujede", "Jak rychle se výška vrátí"}, {"Vlevo tlumí výšky, vpravo basy", "Zdůrazní místo, kde filtr řeže", "Od tepla až po rozpad", "Vlevo nebo vpravo ve sluchátkách"},
        {"Jak rychle se zvuk vlní", "Jak moc. Na nule se neděje nic", "Co se vlní: filtr, síla, výška, strany", "Tvar vlny, Náhoda skáče"},
        {"Kolik vrstvy jde do ozvěny", "Kolik vrstvy jde do dozvuku", "Jak moc ji stlačí kopák", "S jakou šancí krok zazní"}, {"Posune celý vzor o krok", "O tón výš nebo níž, u bicích síla", "Přidá nebo ubere noty", "Po kolika krocích se vrstva opakuje"},
        {"Každé otočení vymyslí nový zvuk", "Málo: ohne tenhle. Hodně: úplně jiný", "Každé otočení hodí jiný vzor", "Vrátí předchozí zvuky, i ručně upravené"}};
    static const char *const LS2[4] = {"Odkud sampl začne", "Jak velký kus z něj hraje", "O kolik půltónů výš nebo níž", "Dopředu, pozpátku, dokola"};
    static const char *const A[NBANK][4] = {{"Zapnutý: skladba se mění sama", "Na 100 se vzor nemění", "Každé otočení hodí jiný vzor", "Swing a drobné opožďování"},
        {"Za jak dlouho se ozvěna vrátí", "Kolikrát se zopakuje", "Tmavá nebo jasná ozvěna", "Jak je hlasitá"}, {"Od pokoje po katedrálu", "Tmavý nebo jasný dozvuk", "Jak je hlasitý", "Úzký nebo široký"},
        {"Jak moc kopák stlačí ostatní", "Jak dlouho to trvá", "Filtr přes celou skladbu", "Zkreslení přes celou skladbu"}, {"Základní tón akordu", "Moll, dur, septakordy...", "Který tón je dole", "Kolik taktů akord zní"},
        {"Kolik taktů scéna trvá v řetězu", "Mlha v téhle scéně", "Filtr v téhle scéně", "Scény se střídají samy"},
        {"Co nahrát: všechno, nebo jednu vrstvu", "Kratší a jasnější, nebo delší a tmavší", "Nahraje Půdu do vybraného slotu", "Dvakrát otoč a slot je prázdný"}};
    static const char *const M[4] = {"Praskání, šum a zrno", "Swing a drobné opožďování", "Zavře zvuk a přidá prostor", "Nízká pořád něco mění"};
    int l = hand(), bk = pu_bank(), b = q - E_N;
    static const char *const Z[NFZ] = {"Sama se krátí, nebo pevně 1 takt až 1/32", "Jak rychle zmrazený kus tmavne a drolí se", "Zpomalí, zrychlí nebo otočí pozpátku", "Vlevo tlumí výšky, vpravo basy"};
    if (pv.fz && q >= E_K1 && q < E_N) return Z[q - E_K1];
    if (q >= E_K1 && q < E_N) { const char *s = l >= 0 ? bk == Z_OSC && sampled(l) ? LS2[q - E_K1] : L[bk][q - E_K1] : u.open == PG_ALL ? A[bk][q - E_K1] : M[q - E_K1]; return s ? s : "Zvuk téhle vrstvy"; }
    if (q == E_SELECT) return u.open == PG_MAIN ? "Rychlost skladby" : "Listuje stránkami čtyř koleček vpravo";
    if (q == E_ALGO) return l >= 0 ? "Vybírá druh zvuku" : all(B_CHORDS) ? "Kolik akordů se střídá" : "Posune celou skladbu";
    if (q == E_PRESET) return l >= 0 ? "Přidá nebo ubere noty" : all(B_CHORDS) ? "Tóny melodie na bílých klávesách" : "24 hotových a tvoje uložené";
    if (b < NL) return l == b ? "Ztlumí nebo pustí tuhle vrstvu" : all(B_SCENES) ? "Ztlumí nebo pustí vrstvu ve scéně" : "Otevře tuhle vrstvu";
    switch (b) {
    case K_HOME: return u.open == PG_MAIN ? "Autopilot, efekty, akordy, scény" : "Zpátky na hlavní obrazovku";
    case K_SAVE: return "Uloží skladbu jako Moje 1 až 6";
    case K_ARP: return l >= 0 ? "Drž: vrstva odletí do ozvěny" : "Drž: akord odletí do ozvěny";
    case K_SEQ: return l >= 0 ? "Drž: hraje jen tahle vrstva" : "Drž: zmizí kopák a basa";
    case K_PLAY: return "Spustí od začátku, nebo zastaví";
    case K_REC: return "Zapíše klávesy. Drž a toč: pohyb kolečka";
    case K_OCTUP: return "Drž: poslední takt stojí a drolí se";
    default: return l >= 0 ? "Do kterého taktu píšou bílé klávesy" : "O kolik oktáv je melodie posunutá";
    }
}
static void map(uint16_t *px, const int *c)           /* the FM-1 as it lies there: by the screen's left the encoders, on the right the buttons */
{
    static const char *const HB[12] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"}, *const HE[E_N] = {"SELECT", "ALGO", "PRESET", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
    static const int8_t P[4] = {-1, E_SELECT, E_PRESET, E_ALGO};
    int i, l = hand();
    rect(px, PU_SCENE, 0, 0, W, PU_SCENE, BACK, 256);
    for (i = 0; i < 4; i++) {
        int x = i % 2 * 120, y = i / 2 * 32, on = u.touch >= 0 && P[i] == u.touch;
        if (on) rect(px, PU_SCENE, x + 1, y + 1, 118, 30, c, 90);
        cell(px, x + 7, y + 1, 112, i ? HE[(int)P[i]] : "MASTER", i ? pu_enc_label(P[i]) : "Hlasitost", INK);
    }
    for (i = 0; i < 12; i++) {
        int x = i % 6 * 40, y = 67 + i / 6 * 33, on = u.touch == E_N + i;
        rect(px, PU_SCENE, x + 1, y, 38, 31, on ? c : RAIL, on ? 256 : 170);
        text(px, PU_SCENE, &F_small, x + 20, y + 13, HB[i], on ? BACK : SOFT, 0);
        text(px, PU_SCENE, &F_small, x + 20, y + 26, pu_btn_label(i), on ? BACK : INK, 0);
    }
    if (u.touch >= 0) {
        const char *n = u.touch < E_N ? pu_enc_label(u.touch) : pu_btn_label(u.touch - E_N), *h = u.touch < E_N ? HE[u.touch] : u.touch - E_N < 12 ? HB[u.touch - E_N] : u.touch - E_N == K_OCTDN ? "OCT-" : "OCT+";
        text(px, PU_SCENE, &F_small, 233, 153, h, SOFT, 1);
        text(px, PU_SCENE, &F_head, 7, 154, n, c, -1); text(px, PU_SCENE, &F_small, 7, 174, about(u.touch), INK, -1);
        return;
    }
    text(px, PU_SCENE, &F_small, 7, 145, l >= 0 ? l == L_DUST ? "Všechny klávesy: lupnutí" : "Bílé klávesy: kroky taktu" : all(B_CHORDS) ? "Bílé 1 až 8: vybrat akord" : all(B_SCENES) ? "Bílé 1 až 8: přepnout scénu" : all(B_SAMPLES) ? "Bílé 1 až 8: vybrat a pustit sampl" : "Bílé klávesy: melodie", INK, -1);
    text(px, PU_SCENE, &F_small, 7, 159, l == L_DUST ? "" : l >= 0 ? "Černé klávesy: čím se kreslí" : "Černé klávesy: akord, co právě zní", INK, -1);
    text(px, PU_SCENE, &F_small, 7, 173, l == L_DUST ? "OCT+: zmrazit" : l >= 0 ? "OCT-: do kterého taktu, OCT+: zmrazit" : "OCT-: oktáva melodie, OCT+: zmrazit", INK, -1);
    text(px, PU_SCENE, &F_small, 7, 188, "Dotkni se ovladače, řekne víc", c, -1);
}
static void grid(uint16_t *px, int l, const int *c)   /* the open layer: every step of it, bar under bar, and the brush */
{
    int nb = bars(l), h = nb == 4 ? 23 : 46, b, i, len = pv.x.lp[l][LK_LEN];
    char t[8];
    rect(px, PU_SCENE, 0, 72, W, PU_SCENE - 72, BACK, 214);
    text(px, PU_SCENE, &F_small, 8, 86, l == L_DUST ? "Hraj na klávesy" : "Černé klávesy", SOFT, -1);
    text(px, PU_SCENE, &F_head, 232, 87, brush(l, u.brush[l]), c, 1);
    if (l == L_DUST) {
        for (i = 0; i < 90; i++) { uint32_t z = (uint32_t)i * 2654435761u; rect(px, PU_SCENE, (int)(z >> 8 & 0xFFu) * 232 / 255, 98 + (int)(z >> 20) % 88, 1 + (i & 1), 1 + (i & 1), c, 30 + (int)(170.f * u.glow[L_DUST] * (float)(i % 5) * .25f)); }
        return;
    }
    for (b = 0; b < nb; b++) {
        int y = 95 + b * (h + 1), sel = !u.bar || u.bar == b + 1;
        num(t, b + 1); text(px, PU_SCENE, &F_small, 8, y + h / 2 + 4, t, sel ? c : RAIL, 0);
        for (i = 0; i < 16; i++) {
            int x = 16 + i * 13 + i / 4 * 4, n = b * 16 + i, v = vel(l, n), on = pv.on && n == pv.pos[l], out = n >= len, hh, yy;
            rect(px, PU_SCENE, x, y, 12, h - 2, RAIL, out ? 25 : on ? 256 : i % 4 ? 90 : 150);
            if (!v) continue;
            if (l == L_BASS || l == L_MEL) { int p = l == L_BASS ? pv.pat.bass[n][0] * 100 / 24 : pv.pat.mel[n][0] * 100 / 16; hh = 5; yy = y + (h - 7) - (h - 7) * (p > 100 ? 100 : p) / 100; }
            else { hh = 3 + (h - 5) * v / 255; yy = y + h - 2 - hh; }
            rect(px, PU_SCENE, x, yy, 12, hh, on ? BRIGHT : c, out ? 40 : sel ? 256 : 110);
        }
    }
}
static void whole(uint16_t *px, const int *c)
{
    int i, k, lo, hi, mid, v; char b[32];
    rect(px, PU_SCENE, 0, 44, W, PU_SCENE - 44, BACK, 200);
    if (all(B_CHORDS) || all(B_SCENES) || all(B_SAMPLES)) for (i = 0; i < 8; i++) {      /* eight boxes, as the first eight white keys */
        int x = 6 + i % 4 * 58, y = 62 + i / 4 * 64, on, there, hot; const int *ink;
        if (all(B_CHORDS)) { there = i < pv.x.nch; hot = i == u.slot; on = pv.on && i == pv.ci; }
        else if (all(B_SAMPLES)) { there = pd_smp[i].len != 0; hot = i == u.sslot; on = pv.srec && i == pv.sslot && (pv.srec == 2 || (u.ms >> 7 & 1)); }
        else { there = pv.x.sc[i][SC_LEN] >> 7; hot = i == pv.x.cur; on = i == pv.next_sc - 1 && (u.ms >> 7 & 1); }
        rect(px, PU_SCENE, x, y, 54, 60, hot ? c : RAIL, hot ? 256 : there ? 200 : 60);
        ink = hot ? BACK : there ? INK : SOFT;
        num(b, i + 1); text(px, PU_SCENE, &F_small, x + 4, y + 13, b, ink, -1);
        if (on) rect(px, PU_SCENE, x, y + 56, 54, 4, BRIGHT, 256);
        if (!there) continue;
        if (all(B_SAMPLES)) {
            for (k = 0; k < 17; k++) b[k] = pd_smp[i].name[k];
            cut(b, &F_small, 50); text(px, PU_SCENE, &F_small, x + 27, y + 33, b, ink, 0);
            secs(b, pd_smp[i].len, pd_smp[i].div); text(px, PU_SCENE, &F_small, x + 27, y + 51, b, ink, 0);
        } else if (all(B_CHORDS)) {
            const char *n = chord_name(i);
            text(px, PU_SCENE, width(&F_head, n) > 50 ? &F_small : &F_head, x + 27, y + 36, n, ink, 0);
            barsof(b, pv.x.ch[i][CH_LEN]); text(px, PU_SCENE, &F_small, x + 27, y + 51, b, ink, 0);
        } else {
            for (k = 0; k < NL; k++) { int m = hot ? pv.mute[k] : pv.x.sc[i][SC_MUTE] >> k & 1; rect(px, PU_SCENE, x + 8 + k % 3 * 14, y + 20 + k / 3 * 12, 10, 9, ink, m ? 50 : 256); }
            barsof(b, 1 << (pv.x.sc[i][SC_LEN] & 7)); text(px, PU_SCENE, &F_small, x + 27, y + 53, b, ink, 0);
        }
    }
    if (all(B_CHORDS)) text(px, PU_SCENE, &F_small, 120, 57, "Bílé klávesy 1 až 8 vybírají akord", SOFT, 0);
    else if (all(B_SAMPLES)) text(px, PU_SCENE, &F_small, 120, 57, "Pak ho vybereš přes ALGO v každé vrstvě", SOFT, 0);
    else if (all(B_SCENES)) text(px, PU_SCENE, &F_small, 120, 57, "Bílé klávesy přepínají, vrstvy tlumí", SOFT, 0);
    else for (i = 0; i < 4; i++) {
        int x = 30 + i * 60, h;
        v = value(i, &lo, &hi, &mid, b); h = (v - lo) * 100 / (hi - lo);
        rect(px, PU_SCENE, x - 16, 82, 32, 100, RAIL, 110);
        if (mid) { rect(px, PU_SCENE, x - 16, h > 50 ? 182 - h : 132, 32, h > 50 ? h - 50 : 50 - h, c, 256); rect(px, PU_SCENE, x - 16, 131, 32, 2, INK, 256); }
        else rect(px, PU_SCENE, x - 16, 182 - h, 32, h, c, 256);
        text(px, PU_SCENE, width(&F_head, b) > 54 ? &F_small : &F_head, x, 73, b, INK, 0);
    }
}
void pu_scene(uint16_t *px)
{
    static const uint8_t LT[4][3] = {{243, 220, 147}, {226, 190, 160}, {205, 196, 190}, {236, 206, 132}};
    static const int WHITE_[3] = {255, 250, 240}, FOG[3] = {190, 165, 160};
    static const uint8_t MAT[M_FLOOR][3] = {{20, 13, 16}, {43, 29, 34}, {74, 52, 58}, {0, 0, 0}, {0, 0, 0}, {33, 22, 26}, {0, 0, 0}, {0, 0, 0}};
    uint16_t pal[M_END]; int pg = u.open;
    int c[3], y, x, i, r, k, n = 0, cnt; float mist = pv.par[P_MIST] * .01f, dust = pv.par[P_DUST] * .01f, dt;
    dt = (float)(u.ms - u.frame_ms) * .06f; if (dt > 4.f) dt = 4.f; u.frame_ms = u.ms;     /* 1 at 60 frames a second */
    if (pv.fz) u.ice = 1.f; else u.ice *= 1.f - .2f * mn(dt, 3.f);
    for (i = 0; i < 3; i++) { u.lamp[i] += ((pv.fz ? (float)COLD[i] : (float)LT[pv.ci & 3][i]) - u.lamp[i]) * (pv.fz || u.ice > .01f ? .16f : .02f) * dt; c[i] = (int)u.lamp[i]; }
    for (i = 0; i < NL; i++) if (pv.pk[i]) { pv.pk[i] = 0; u.glow[i] = 1.f; }
    for (y = 0; y < PU_SCENE; y++) {
        if ((y & 3) == 0) {                  /* the colours of these four rows: the light, and the fog in the middle */
            float f = mist * .2f * (y < 128 ? mx(0, (float)(y - 8) / 120.f) : (float)(PU_SCENE - y) / 64.f), a0 = .05f, a1 = (.29f - .12f * mist) / 63.f;
            for (i = 0; i < M_END; i++) {
                int q[3];
                if (i == M_FLOOR - 1 || i == 6) continue;
                for (k = 0; k < 3; k++) {
                    const uint8_t *b = MAT[i >= M_WALL ? M_BEAM : i >= M_FLOOR ? M_DARK : i];
                    float v = b[k], a = i >= M_WALL ? a0 + a1 * (float)(i - M_WALL) : i >= M_FLOOR ? a0 + a1 * (float)(i - M_FLOOR) : 0;
                    if (i == M_PANE) v = u.lamp[k] * .95f; else if (i == M_PANE2) v = u.lamp[k] * .7f + 74.f; else v += (u.lamp[k] - v) * a;
                    q[k] = (int)mn(255.f, v + ((float)FOG[k] - v) * f);
                }
                pal[i] = pack(q[0], q[1], q[2]);
            }
        }
        for (x = 0; x < W; x++) px[n++] = pal[scene[y][x]];
    }
    if (pg == PG_ALL) whole(px, c);
    else if (pg >= 0) grid(px, pg, c);
    else for (r = 0; r < NL; r++) {          /* six boards, sixteen steps */
        float yy = 104.f + (float)r * 14.3f + (float)(r * r) * .15f, w = 128.f + (float)r * 15.f, x0 = (238.f - w) * .5f + 6.f;
        int off = pv.mute[r] || !pv.here[r], st = pv.pos[r] & 15;
        rect(px, PU_SCENE, (int)x0 - 10, (int)yy + 8, (int)w + 14, 1, BACK, 90);
        for (i = 0; i < 16; i++) {
            float X = x0 + (float)i * w / 16.f; int on = pv.on && i == st, v = r < L_DUST ? vel(r, (pv.pos[r] & 48) + i) : 0;
            if (r == L_DUST) { if ((float)((i * 7 + (int)(pv.bar % 5u) * 3) % 5) < 1.f + dust * 3.f) rect(px, PU_SCENE, (int)X + i * 5 % 4, (int)yy + 2 + i * 3 % 4, 2, 2, c, off ? 26 : (int)(64.f + 128.f * u.glow[L_DUST])); }
            else if (v) { float z = 2.f + 3.4f * (float)v / 255.f; blob(px, PU_SCENE, X + 3.f, yy + 3.f, z, z * .72f, on && !off ? WHITE_ : c, off ? 41 : on ? 256 : 115 + v / 2); }
            else rect(px, PU_SCENE, (int)X + 2, (int)yy + 2, 2, 1, c, on ? 180 : 40);
        }
    }
    if (pv.fz) dt = 0;                       /* the dust hangs still */
    cnt = (int)(dust * 75.f) + 3; if (cnt > 70) cnt = 70;
    for (i = 0; i < 70; i++) {               /* dust in the light; the kick stirs it */
        mote_t *m = &u.m[i]; float t, xa, xb, Y;
        m->a += (r01() - .5f) * .0009f * dt; m->b += ((r01() - .5f) * .0009f + .00003f - u.glow[L_KICK] * .0011f * m->z * r01()) * dt;
        m->a *= .97f; m->b *= .97f; m->x += m->a * dt; m->y += m->b * dt;
        if (m->x < 0) m->x += 1.f;
        if (m->x >= 1.f) m->x -= 1.f;
        if (m->y < 0) m->y += 1.f;
        if (m->y >= 1.f) m->y -= 1.f;
        if (i >= cnt) continue;
        Y = 8.f + m->y * 180.f; t = mx(0, (Y - 69.f) / 121.f); xa = 65.f - 51.f * t; xb = 157.f + 69.f * t;
        rect(px, PU_SCENE, (int)(xa + (xb - xa) * m->x), (int)Y, m->z > .75f ? 2 : 1, m->z > .75f ? 2 : 1, c, (int)((.25f + .6f * m->z) * 256.f));
    }
    for (i = 0; i < NL; i++) u.glow[i] *= 1.f - .14f * mn(dt, 3.f);
    if (pg == PG_MAIN) {
        char b[16];
        if (pv.x.autop) text(px, PU_SCENE, &F_small, 7, 14, "Autopilot", SOFT, -1);
        if (ways()) { num(app(b, "Pohyby "), ways()); text(px, PU_SCENE, &F_small, 7, pv.x.autop ? 28 : 14, b, HOT, -1); }
        if (pv.x.sc[pv.x.cur][SC_LEN] & 128) { num(app(b, "Scéna "), pv.x.cur + 1); text(px, PU_SCENE, &F_small, 233, 14, b, SOFT, 1); }
    } else left(px, c);
    if (u.map) { map(px, c); return; }
    if ((int32_t)(u.msg_until - u.ms) > 0) {
        char b[32]; const char *m = u.msg, *q = u.title; const pd_font_t *f;
        int y = pg == PG_MAIN ? 58 : 19, lo, hi, mid;         /* clear of the steps */
        if (u.turned == 9) { m = BN[hand() < 0][pu_bank()]; q = "Stránka"; }
        else if (u.turned) { static char vb[32]; value(u.turned - 1, &lo, &hi, &mid, vb); m = vb; q = kname(u.turned - 1); if (u.rec_down && pv.mrec) q = "Nahrávám pohyb"; }
        copy(b, m, (int)sizeof b); m = b; f = width(&F_big, m) <= 200 ? &F_big : &F_head;
        rect(px, PU_SCENE, 14, y, 212, q[0] ? 52 : 44, BACK, 236);
        if (q[0]) text(px, PU_SCENE, &F_small, 120, y + 15, q, SOFT, 0);
        text(px, PU_SCENE, f, 120, y + (q[0] ? 42 : 30) - (f == &F_big ? 0 : 3), m, c, 0);
    }
}
