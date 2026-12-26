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
static const char *const KEYN[12] = {"C moll", "C# moll", "D moll", "D# moll", "E moll", "F moll", "F# moll", "G moll", "G# moll", "A moll", "A# moll", "H moll"};
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}, BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
typedef struct { float x, y, z, a, b; } mote_t;
static struct {
    int sel, want_save, snapping;
    uint32_t ms, msg_until, rec_at, lit_until, frame_ms;
    uint8_t rec_down, rec_done, lit;
    char msg[40], title[24];
    float glow[NL], lamp[3];
    mote_t m[70];
    uint32_t rng;
    char head[64]; int head_sel; uint8_t foot[4];
} u;
static uint8_t scene[PU_SCENE][W] POOL;      /* what is where: a material, or how much light falls there */
enum { M_DARK, M_BEAM, M_FRAME, M_PANE, M_PANE2, M_GAP, M_FLOOR = 8, M_WALL = 72, M_END = 136 };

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
void pu_say(const char *a) { copy(u.msg, a, (int)sizeof u.msg); u.title[0] = 0; u.msg_until = u.ms + 1300; }
static void show(const char *t, const char *v) { pu_say(v); copy(u.title, t, (int)sizeof u.title); u.msg_until = u.ms + 1100; }
static const char *name(int i) { static char b[8]; if (i < PD_NSONG) return pd_song_name[i]; memcpy(b, "Moje ", 5); num(b + 5, i - PD_NSONG + 1); return b; }
void pu_init(void)
{
    int i;
    memset(&u, 0, sizeof u);
    u.rng = 7; u.lamp[0] = 243; u.lamp[1] = 220; u.lamp[2] = 147;
    if (pd_store.n > PD_NSLOT) pd_store.n = 0;
    for (i = 0; i < 70; i++) { u.m[i].x = r01(); u.m[i].y = r01(); u.m[i].z = .3f + .7f * r01(); }
    build_scene();
    if (pd_store.sel && pd_store.sel <= pd_store.n) { u.sel = PD_NSONG + pd_store.sel - 1; pd_send(C_SLOT, pd_store.sel - 1, 0); }
}
int pu_sel(void) { return u.sel; }
void pu_enc(int e, int d, uint32_t ms)
{
    static const struct { const char *n; uint8_t p, lo, hi; } P[E_N] = {{"Tempo", P_BPM, 60, 150}, {"Tónina", P_KEY, 0, 11}, {"Skladba", 0, 0, 0}, {"Prach", P_DUST, 0, 100}, {"Houpání", P_SWING, 50, 72}, {"Mlha", P_MIST, 0, 100}, {"Paměť", P_MEM, 0, 100}};
    char b[12]; int v;
    if (!d) return;
    u.ms = ms;
    if (e == E_PRESET) {
        v = u.sel + d; if (v < 0) v = 0; if (v >= PD_NSONG + pd_store.n) v = PD_NSONG + pd_store.n - 1;
        if (v != u.sel) { u.sel = v; if (v < PD_NSONG) pd_send(C_LOAD, v, 0); else pd_send(C_SLOT, v - PD_NSONG, 0); }
        show("Skladba", name(u.sel));
        return;
    }
    if (e >= E_K1 && (d > 2 || d < -2)) d *= 2;      /* a fast turn goes further */
    v = pv.par[P[e].p] + d; if (v < P[e].lo) v = P[e].lo; if (v > P[e].hi) v = P[e].hi;
    pd_send(C_PAR, P[e].p, d);
    if (e == E_ALGO) show(P[e].n, KEYN[v]);
    else { char *q = num(b, v); if (e == E_K2) memcpy(q, " %", 3); show(P[e].n, b); }
}
void pu_key(int k)
{
    int i;
    for (i = 0; i < 16; i++) if (WHITE[i] == k) pd_send(C_KEY, i + 1, 0);
    for (i = 0; i < 11; i++) if (BLACK[i] == k) pd_send(C_STAB, i, 0);
}
void pu_button(int b, int down, uint32_t ms)
{
    static const char *const LN[NL] = {"Kopák", "Tikání", "Basa", "Akord", "Melodie", "Prach"};
    u.ms = ms;
    if (b == K_ARP) { pd_send(C_ECHO, down, 0); return; }
    if (b == K_SEQ) { pd_send(C_BREAK, down, 0); return; }
    if (b == K_REC) {                        /* a short press records, a long one empties the melody */
        if (down) { u.rec_down = 1; u.rec_done = 0; u.rec_at = ms; }
        else { if (u.rec_down && !u.rec_done) { pd_send(C_REC, 0, 0); pu_say(pv.rec ? "Nahrávání vypnuto" : "Nahrávám melodii"); } u.rec_down = 0; }
        return;
    }
    if (!down) return;
    if (b <= K_GLO) { pd_send(C_MUTE, b, 0); show(LN[b], pv.mute[b] ? "hraje" : "ticho"); }
    else if (b == K_HOME) { pd_send(C_FRESH, (int)(ms >> 4 & 0x3FFF), (int)(ms & 0x3FFF)); pu_say("Jiný vzor"); }
    else if (b == K_SAVE) {
        if (u.sel < PD_NSONG && pd_store.n >= PD_NSLOT) show("Plno, vyber Moje", "a přepiš ji");
        else if (!u.snapping) { u.snapping = 1; pv.snap = 0; pd_send(C_SNAP, 0, 0); }
    }
    else if (b == K_PLAY) pd_send(C_PLAY, !pv.on, 0);
    else if (b == K_OCTDN) pd_send(C_OCT, -1, 0);
    else if (b == K_OCTUP) pd_send(C_OCT, 1, 0);
}
void pu_tick(uint32_t ms)
{
    int i;
    u.ms = ms;
    if (u.rec_down && !u.rec_done && ms - u.rec_at > 800u) { u.rec_done = 1; pd_send(C_CLEAR, 0, 0); pu_say("Melodie smazaná"); }
    if (u.snapping && pv.snap) {
        i = u.sel >= PD_NSONG ? u.sel - PD_NSONG : pd_store.n;
        pd_store.s[i] = pv.shot;
        if (i == pd_store.n) pd_store.n++;
        pd_store.sel = (uint8_t)(i + 1);
        u.sel = PD_NSONG + i; u.snapping = 0; u.want_save = 1;
    }
    if (pv.lit) { u.lit = pv.lit; pv.lit = 0; u.lit_until = ms + 150; }
    if ((int32_t)(ms - u.lit_until) >= 0) u.lit = 0;
}
int pu_want_save(void) { int w = u.want_save; u.want_save = 0; return w; }
void pu_saved(int ok) { if (ok) show("Uloženo", name(u.sel)); else pu_say("Uložení selhalo"); }
uint32_t pu_lit_buttons(void)
{
    uint32_t b = 0; int i;
    for (i = 0; i < NL; i++) if (!pv.mute[i]) b |= 1u << i;
    if (pv.on) b |= 1u << K_PLAY;
    if (pv.rec) b |= 1u << K_REC;
    return b;
}
uint32_t pu_lit_keys(void) { return u.lit >= 1 && u.lit <= 16 ? 1u << WHITE[u.lit - 1] : 0; }

/* --------------------------------------------------------------- screen --- */
static const int INK[3] = {240, 223, 214}, SOFT[3] = {184, 159, 160}, BACK[3] = {18, 12, 15}, RAIL[3] = {70, 53, 59}, HOT[3] = {255, 154, 130};
int pu_head(uint16_t *px, int all)
{
    char b[64], *p = b; int lamp[3] = {243, 220, 147}, i;
    const char *n = name(u.sel);
    p[0] = (char)('0' + pv.rec); p[1] = (char)(pv.on ? '1' : '0'); p += 2;
    if (pv.rec) { memcpy(p, "REC  ", 5); p += 5; }
    if (pv.on) { p = num(p, (int)pv.bar + 1); memcpy(p, " · ", 4); p += 4; }
    p = num(p, pv.par[P_BPM]);
    if (!all && u.head_sel == u.sel && same(b, u.head)) return 0;
    copy(u.head, b, (int)sizeof u.head); u.head_sel = u.sel;
    for (i = 0; i < W * PU_HEAD; i++) px[i] = pack(BACK[0], BACK[1], BACK[2]);
    text(px, PU_HEAD, &F_head, 7, 16, n, INK, -1);
    text(px, PU_HEAD, &F_head, 233, 16, b + 2, pv.rec ? HOT : lamp, 1);
    return 1;
}
int pu_foot(uint16_t *px, int all)
{
    static const char *const T[4] = {"Prach", "Houpání", "Mlha", "Paměť"};
    static const uint8_t K[4] = {P_DUST, P_SWING, P_MIST, P_MEM};
    int lamp[3] = {243, 220, 147}, i, ch = all;
    for (i = 0; i < 4; i++) { if (u.foot[i] != pv.par[K[i]]) ch = 1; u.foot[i] = pv.par[K[i]]; }
    if (!ch) return 0;
    for (i = 0; i < W * PU_FOOT; i++) px[i] = pack(BACK[0], BACK[1], BACK[2]);
    for (i = 0; i < 4; i++) {
        int v = i == 1 ? (u.foot[1] - 50) * 44 / 22 : u.foot[i] * 44 / 100;
        text(px, PU_FOOT, &F_small, 30 + i * 60, 13, T[i], SOFT, 0);
        rect(px, PU_FOOT, 8 + i * 60, 18, 44, 3, RAIL, 256); rect(px, PU_FOOT, 8 + i * 60, 18, v, 3, lamp, 256);
    }
    return 1;
}
static int vel(int r, int i)                 /* what lies on board r at step i of the bar on screen */
{
    int n = (pv.step & 16) + i, a, b;
    if (r == L_KICK) return pv.pat.kick[n];
    if (r == L_TICK) { a = pv.pat.hat[n]; b = pv.pat.clap[n]; if (b > a) a = b; b = pv.pat.wood[n]; return a > b ? a : b; }
    if (r == L_BASS) return pv.pat.bass[n][2];
    if (r == L_CHORD) return pv.pat.stab[n];
    return pv.pat.mel[(pv.step & 48) + i][1];
}
void pu_scene(uint16_t *px)
{
    static const uint8_t LT[4][3] = {{243, 220, 147}, {226, 190, 160}, {205, 196, 190}, {236, 206, 132}};
    static const int WHITE_[3] = {255, 250, 240}, FOG[3] = {190, 165, 160};
    static const uint8_t MAT[M_FLOOR][3] = {{20, 13, 16}, {43, 29, 34}, {74, 52, 58}, {0, 0, 0}, {0, 0, 0}, {33, 22, 26}, {0, 0, 0}, {0, 0, 0}};
    uint16_t pal[M_END];
    int c[3], y, x, i, r, k, n = 0, cnt; float mist = pv.par[P_MIST] * .01f, dust = pv.par[P_DUST] * .01f, dt;
    dt = (float)(u.ms - u.frame_ms) * .06f; if (dt > 4.f) dt = 4.f; u.frame_ms = u.ms;     /* 1 at 60 frames a second */
    for (i = 0; i < 3; i++) { u.lamp[i] += ((float)LT[pv.ci & 3][i] - u.lamp[i]) * .02f * dt; c[i] = (int)u.lamp[i]; }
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
    for (r = 0; r < NL; r++) {               /* six boards, sixteen steps */
        float yy = 104.f + (float)r * 14.3f + (float)(r * r) * .15f, w = 128.f + (float)r * 15.f, x0 = (238.f - w) * .5f + 6.f;
        int off = pv.mute[r] || !pv.here[r], st = pv.step & 15;
        rect(px, PU_SCENE, (int)x0 - 10, (int)yy + 8, (int)w + 14, 1, BACK, 90);
        for (i = 0; i < 16; i++) {
            float X = x0 + (float)i * w / 16.f; int on = pv.on && i == st, v = r < L_DUST ? vel(r, i) : 0;
            if (r == L_DUST) { if ((float)((i * 7 + (int)(pv.bar % 5u) * 3) % 5) < 1.f + dust * 3.f) rect(px, PU_SCENE, (int)X + i * 5 % 4, (int)yy + 2 + i * 3 % 4, 2, 2, c, off ? 26 : (int)(64.f + 128.f * u.glow[L_DUST])); }
            else if (v) { float z = 2.f + 3.4f * (float)v / 255.f; blob(px, PU_SCENE, X + 3.f, yy + 3.f, z, z * .72f, on && !off ? WHITE_ : c, off ? 41 : on ? 256 : 115 + v / 2); }
            else rect(px, PU_SCENE, (int)X + 2, (int)yy + 2, 2, 1, c, on ? 180 : 40);
        }
    }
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
    if ((int32_t)(u.msg_until - u.ms) > 0) {
        const pd_font_t *f = width(&F_big, u.msg) <= 200 ? &F_big : &F_head;
        rect(px, PU_SCENE, 14, 58, 212, u.title[0] ? 58 : 44, BACK, 226);
        if (u.title[0]) text(px, PU_SCENE, &F_small, 120, 74, u.title, SOFT, 0);
        text(px, PU_SCENE, f, 120, (u.title[0] ? 103 : 88) - (f == &F_big ? 0 : 3), u.msg, c, 0);
    }
}
