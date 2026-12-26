/* SPDX-License-Identifier: MPL-2.0
 * Puda's sound and its memory: patterns that slowly change, six layers, a tape echo and a room.
 * After the browser prototype (tests/prototype/engine.js), which is the reference for the tests. */
#include "puda.h"
#include "fastmath.h"
#if defined(PD_FM1) && !defined(PLAT_HOST)
#define POOL __attribute__((section(".pool")))
#else
#define POOL
#endif
#define SR ((float)PD_SR)
#define MINF(a, b) ((a) < (b) ? (a) : (b))

const char *const pd_song_name[PD_NSONG] = {
    "Mokrý sníh", "Ranní tramvaj", "Skříň po babičce", "Lampa na chodbě", "Dlouhé pondělí", "Prázdný byt",
    "Sníh na kolejích", "Zadní dvůr", "Rozsvícený výtah", "Kino po půlnoci", "Vlhké zdivo", "Poslední metro",
    "Kaštany", "Kotelna", "Zimní čekárna", "Pavučiny", "Telefonní budka", "Cizí kabát",
    "Prádelna", "Mlha nad Vltavou", "Okno do dvora", "Vypnuté rádio", "Půlnoční linka", "Než se rozední"};
enum { KICK_FOUR, KICK_BROKEN, KICK_NONE, KICK_STEP, KICK_HEART };
enum { HATS_LOOSE, HATS_FEW, HATS_SHAKER, HATS_NONE };
typedef struct { uint8_t par[NP], bars, kick, n, hats, tone, scale; float stab, pad, cut; int32_t seed; int8_t prog[4][5]; } song_t;
/* tempo, key, dust, swing, mist, memory; prog: the bass root and four chord notes. New songs go to the end: a saved one
 * keeps the number of the song it came from */
static const song_t SONG[PD_NSONG] = {
    {{120, 5, 45, 57, 50, 70}, 4, KICK_FOUR, 4, 0, 0, 0, 1.f, 0.7f, 1.f, 11, {{0, 3, 7, 10, 14}, {-4, 3, 7, 10, 12}, {0, 3, 7, 10, 14}, {-2, 2, 5, 8, 12}}},
    {{123, 9, 35, 60, 30, 60}, 2, KICK_FOUR, 4, 0, 0, 0, 1.f, 0.35f, 1.f, 29, {{0, 3, 7, 10, 14}, {5, 3, 7, 9, 12}, {0, 2, 3, 7, 10}, {-2, 2, 5, 9, 12}}},
    {{112, 2, 70, 62, 60, 75}, 2, KICK_BROKEN, 4, 0, 0, 0, 0.5f, 1.f, 1.f, 47, {{-4, 0, 3, 7, 10}, {-2, 2, 5, 8, 12}, {0, 3, 7, 10, 14}, {0, 2, 3, 7, 10}}},
    {{118, 0, 50, 55, 72, 85}, 8, KICK_FOUR, 2, 0, 0, 0, 1.f, 0.15f, 1.f, 63, {{0, 3, 7, 10, 14}, {0, 3, 5, 10, 14}}},
    {{98, 7, 60, 64, 55, 65}, 2, KICK_BROKEN, 4, 0, 0, 0, 0.4f, 0.9f, 1.f, 88, {{0, 3, 7, 10, 14}, {-5, 2, 5, 10, 14}, {-4, 3, 7, 10, 12}, {5, 3, 7, 8, 12}}},
    {{116, 3, 55, 56, 65, 50}, 4, KICK_NONE, 4, 0, 0, 0, 0.3f, 1.f, 1.f, 105, {{-4, 3, 7, 10, 14}, {0, 3, 7, 10, 14}, {-2, 2, 5, 10, 14}, {5, 3, 7, 8, 12}}},
    {{121, 1, 50, 58, 58, 72}, 4, KICK_FOUR, 4, 1, 2, 0, 0.9f, 0.6f, 0.9f, 131, {{-4, 3, 7, 10, 12}, {3, 2, 5, 7, 10}, {0, 3, 7, 10, 14}, {-2, 3, 5, 8, 12}}},
    {{124, 10, 30, 63, 25, 55}, 2, KICK_STEP, 2, 2, 0, 1, 1.f, 0.3f, 1.3f, 158, {{0, 3, 7, 10, 14}, {5, 3, 7, 9, 12}}},
    {{119, 4, 40, 57, 40, 65}, 2, KICK_FOUR, 4, 0, 1, 0, 0.8f, 0.8f, 1.1f, 173, {{3, 2, 5, 7, 10}, {-2, 2, 5, 8, 12}, {0, 3, 7, 10, 14}, {-4, 3, 7, 10, 12}}},
    {{110, 8, 75, 61, 62, 78}, 4, KICK_HEART, 4, 1, 2, 0, 0.6f, 0.9f, 0.8f, 196, {{0, 3, 7, 10, 14}, {5, 3, 7, 8, 12}, {-4, 3, 7, 10, 12}, {-5, 2, 5, 10, 14}}},
    {{122, 2, 55, 54, 80, 88}, 8, KICK_FOUR, 2, 1, 3, 2, 1.f, 0.25f, 0.7f, 211, {{0, 3, 7, 10, 12}, {1, 3, 5, 8, 12}}},
    {{125, 6, 40, 56, 45, 60}, 4, KICK_FOUR, 2, 2, 1, 0, 1.f, 0.45f, 1.f, 239, {{0, 3, 5, 10, 14}, {-4, 3, 7, 10, 12}}},
    {{104, 5, 65, 65, 48, 62}, 2, KICK_BROKEN, 4, 0, 2, 1, 0.6f, 0.85f, 1.f, 257, {{0, 3, 7, 10, 14}, {2, 5, 9, 12, 14}, {5, 3, 7, 9, 12}, {-2, 2, 5, 9, 12}}},
    {{127, 0, 60, 53, 85, 82}, 8, KICK_FOUR, 2, 2, 3, 2, 0.8f, 0.1f, 0.55f, 274, {{0, 3, 7, 10, 12}, {0, 0, 5, 7, 10}}},
    {{90, 9, 70, 58, 70, 70}, 4, KICK_HEART, 4, 3, 1, 0, 0.2f, 1.f, 0.8f, 293, {{-4, 3, 7, 10, 12}, {-5, 2, 5, 10, 14}, {0, 3, 7, 10, 14}, {3, 2, 5, 7, 10}}},
    {{117, 3, 55, 59, 60, 40}, 2, KICK_BROKEN, 4, 2, 1, 1, 0.7f, 0.7f, 0.9f, 318, {{0, 2, 3, 7, 10}, {-2, 2, 5, 9, 12}, {0, 3, 7, 10, 14}, {2, 5, 9, 12, 14}}},
    {{122, 7, 45, 62, 35, 58}, 2, KICK_STEP, 4, 0, 2, 0, 0.9f, 0.5f, 1.2f, 337, {{5, 3, 7, 8, 12}, {0, 3, 7, 10, 14}, {-2, 2, 5, 8, 12}, {3, 2, 5, 7, 10}}},
    {{114, 1, 50, 60, 52, 74}, 4, KICK_FOUR, 2, 1, 0, 1, 0.7f, 0.9f, 1.f, 352, {{5, 3, 7, 9, 12}, {0, 3, 7, 10, 14}}},
    {{126, 11, 35, 57, 42, 55}, 1, KICK_FOUR, 4, 2, 2, 0, 1.f, 0.2f, 1.2f, 379, {{0, 3, 7, 10, 14}, {0, 3, 7, 10, 14}, {-4, 3, 7, 10, 12}, {-2, 2, 5, 8, 12}}},
    {{84, 2, 60, 50, 88, 80}, 8, KICK_NONE, 4, 3, 3, 0, 0.f, 1.f, 0.7f, 398, {{0, 3, 5, 10, 14}, {-4, 3, 7, 10, 12}, {5, 3, 7, 8, 12}, {0, 2, 5, 7, 10}}},
    {{108, 10, 55, 63, 46, 66}, 2, KICK_STEP, 4, 1, 0, 0, 0.5f, 0.9f, 1.f, 421, {{-4, 3, 7, 10, 12}, {-2, 3, 5, 8, 12}, {0, 3, 7, 10, 14}, {0, 3, 5, 10, 14}}},
    {{100, 6, 95, 61, 66, 60}, 4, KICK_HEART, 4, 1, 1, 2, 0.5f, 0.7f, 0.8f, 443, {{0, 3, 7, 10, 12}, {1, 3, 5, 8, 12}, {0, 3, 7, 10, 12}, {-2, 3, 5, 8, 12}}},
    {{123, 8, 45, 56, 68, 84}, 4, KICK_FOUR, 2, 0, 3, 0, 1.f, 0.5f, 0.8f, 467, {{0, 3, 7, 10, 14}, {-5, 2, 5, 10, 14}}},
    {{76, 4, 50, 50, 75, 45}, 8, KICK_NONE, 4, 3, 1, 1, 0.f, 1.f, 1.1f, 489, {{0, 3, 7, 10, 14}, {5, 3, 7, 9, 12}, {-2, 2, 5, 9, 12}, {2, 5, 9, 12, 14}}},
};
static const int8_t SCALE[3][5] = {{0, 2, 3, 7, 10}, {0, 2, 3, 7, 9}, {0, 1, 3, 7, 10}};
/* melody: keys, glass, felt, reed: brightness (in turns) and its decay, bell level (in turns), ratio and decay, length, level, attack */
static const float TONE[4][8] = {{.143239f, .35f, .044563f, 3.003f, .06f, 1.1f, .285f, 220.f}, {.055704f, .5f, .087535f, 7.013f, .3f, 1.7f, .24f, 220.f},
    {.079577f, .09f, .022282f, 2.002f, .03f, .5f, .36f, 160.f}, {.254648f, 1.2f, .019099f, 1.004f, .8f, 2.2f, .18f, 14.f}};
static const uint8_t PMIN[NP] = {60, 0, 0, 50, 0, 0}, PMAX[NP] = {150, 11, 100, 72, 100, 100};

pd_view_t pv;
pd_store_t pd_store POOL;

/* ---------------------------------------------------------------- state --- */
enum { EV_KICK, EV_HAT, EV_CLAP, EV_WOOD, EV_BASS, EV_STAB, EV_MEL };
typedef struct { float f[4], p[8], e, fe, v, l[2], b[2]; int hold; } group_t;
typedef struct { float p, q, inc, env, mod, bell, att, v, pan; } mel_t;
#define NEV 32
#define ECHO 16640                           /* half rate: three sixteenths at 60 BPM and some wow */
#define LEN0 (4447 + 48)
static struct {
    const song_t *g;
    uint32_t seed, now, bar;
    int32_t nz, step;
    float next, frac;                        /* samples left to the next step */
    uint8_t intro, since, live_on;
    int32_t live;
    float sd;
    struct { uint32_t at; uint8_t t, a, b, c, use; } ev[NEV];
    struct { float p, e, e1, e2, click, att, v, lp; } k;
    struct { float e, d, x1, y1, x2, y2, v; } h;
    struct { float t, e, b1, v, b, l; } c;
    struct { float p, e, m, v, inc; } w;
    struct { float f, tf, e, v, p; int g; } b;
    group_t st, pd;
    mel_t m[6]; int mi;
    struct { float b, l, b2, l2, pink, hum; } d;
    float duck, dka, brk, gain, wp, fp, wow, dt, sc;
    float df[2], dh[2], eo[2], ei[2], en[2], ml[2], sh[2], hp[2], lp[4];
    int di, api[4], fdi[4], half;
} s;
static int16_t echo[2][ECHO] POOL;
static float apb[4][557], fdb[4][LEN0] POOL;
static const int APN[4] = {241, 557, 379, 443}, FDN[4] = {2473, 3119, 3673, 4447};
static volatile struct { uint8_t t; int16_t a, b; } ring[64];
static volatile uint32_t rw, rr;

void pd_send(int t, int a, int b)
{
    uint32_t w = rw;
    if (w - rr >= 64u)
        return;
    ring[w & 63u].t = (uint8_t)t; ring[w & 63u].a = (int16_t)a; ring[w & 63u].b = (int16_t)b;
    rw = w + 1u;
}

/* -------------------------------------------------------------- chance --- */
static uint32_t r32(void)
{
    uint32_t t = s.seed += 0x6D2B79F5u;
    t = (t ^ t >> 15) * (1u | t);
    t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
    return t ^ t >> 14;
}
static float rnd(void) { return (float)(r32() >> 8) * (1.f / 16777216.f); }
static int rn(int n)                         /* 0 .. n-1; no 64-bit product: the FM-1's core can spoil a register there (felucca-bsp docs/CPU.md) */
{
    uint32_t r = r32(), k = (uint32_t)n;
    return (int)(((r >> 16) * k + ((r & 0xFFFFu) * k >> 16)) >> 16);
}
static float noise(void) { s.nz = (int32_t)((uint32_t)s.nz * 1664525u + 1013904223u); return (float)s.nz * (1.f / 2147483648.f); }
static uint8_t q8(float x) { int i = (int)(x * 255.f + .5f); return (uint8_t)(i < 1 ? 1 : i > 255 ? 255 : i); }
static int lim(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static float hz(int n) { return 440.f * fm_exp2f((float)(n - 69) * (1.f / 12.f)); }
static float dec(float sec) { return fm_expf(-1.f / (SR * sec)); }      /* the factor a sample of a decay */

/* ------------------------------------------------------------- patterns --- */
static void fresh(int32_t seed)
{
    static const uint8_t BS[14] = {2, 3, 6, 7, 10, 11, 14, 18, 19, 22, 23, 26, 27, 30}, HOP[5] = {3, 3, 5, 6, 8};
    static const uint8_t T[5][5] = {{4, 3, 10, 19, 26}, {4, 2, 9, 18, 27}, {3, 6, 19, 22}, {4, 3, 6, 19, 28}, {3, 10, 13, 26}};
    pd_pat_t *p = &pv.pat;
    int i, n, r, d, q;
    s.seed = (uint32_t)seed;
    memset(p, 0, sizeof *p);
    if (s.g->kick == KICK_FOUR) {
        for (i = 0; i < 32; i += 4) p->kick[i] = 255;
        if (rnd() < .6f) p->kick[31 - rn(2)] = q8(.35f);
    } else if (s.g->kick == KICK_BROKEN) {
        p->kick[0] = p->kick[16] = 255; p->kick[10] = p->kick[23] = p->kick[26] = q8(.75f);
        if (rnd() < .5f) p->kick[7] = q8(.4f);
    } else if (s.g->kick == KICK_STEP) {
        p->kick[0] = p->kick[16] = 255; p->kick[10] = p->kick[26] = q8(.85f);
        if (rnd() < .6f) p->kick[23] = q8(.4f);
    } else if (s.g->kick == KICK_HEART) { p->kick[0] = p->kick[16] = q8(.9f); p->kick[3] = p->kick[19] = q8(.55f); }
    for (i = 0; i < 32; i++)
        if (s.g->hats == HATS_NONE) break;
        else if (s.g->hats == HATS_SHAKER) p->hat[i] = q8((i % 4 == 2 ? .6f : i % 2 ? .2f : .32f) + rnd() * .15f);
        else if (s.g->hats == HATS_FEW) { if (i % 4 == 2) p->hat[i] = q8(.5f + rnd() * .2f); else if (rnd() < .12f) p->hat[i] = q8(.15f); }
        else if (i % 4 == 2) p->hat[i] = q8(.7f + rnd() * .25f);
        else if (rnd() < .5f) p->hat[i] = q8(.12f + rnd() * .25f);
    if (s.g->kick != KICK_NONE && s.g->hats != HATS_NONE) {
        for (i = 4; i < 32; i += 8) p->clap[i] = q8(.6f);
        if (rnd() < .5f) p->clap[15 + 16 * rn(2)] = q8(.25f);
    }
    n = (s.g->hats == HATS_NONE ? 2 : 5) + rn(3); r = rn(16);
    for (i = 0; i < n; i++) p->wood[(i * 32 / n + r) % 32] = q8(.25f + rnd() * .4f);
    n = 4 + rn(3);
    if (s.g->kick != KICK_FOUR) { p->bass[0][1] = 5; p->bass[0][2] = q8(.9f); }
    for (i = 0; i < n; i++) {
        uint8_t *b = p->bass[BS[rn(14)]];
        b[0] = rnd() < .7f ? 0 : rnd() < .5f ? 7 : 12; b[1] = (uint8_t)(1 + rn(3)); b[2] = q8(.6f + rnd() * .4f);
    }
    { const uint8_t *t = T[rn(5)]; for (i = 1; i <= t[0]; i++) p->stab[t[i]] = q8(.55f + rnd() * .45f); }
    d = 5 + rn(3); q = rn(5);                /* a two-bar question, repeated with its ending changed */
    while (q < 28) {
        p->mel[q][0] = (uint8_t)d; p->mel[q][1] = q8(.5f + rnd() * .4f);
        if (q < 20) { p->mel[q + 32][0] = p->mel[q][0]; p->mel[q + 32][1] = p->mel[q][1]; }
        d = lim(d + rn(5) - 2, 2, 10); q += HOP[rn(5)];
    }
    q = 54 + rn(4); p->mel[q][0] = (uint8_t)lim(d - 1, 2, 10); p->mel[q][1] = q8(.6f);
    for (i = 0; i < NL; i++) pv.here[i] = i == L_CHORD || i == L_DUST;
    s.intro = 1;
}
static void mutate(void)
{
    pd_pat_t *p = &pv.pat;
    int w = rn(6), i, n;
    if (w == 0) { i = rn(32); p->hat[i] = rnd() < .5f ? 0 : q8(.15f + rnd() * .3f); }
    else if (w == 1) { uint8_t t = p->wood[31]; for (i = 31; i; i--) p->wood[i] = p->wood[i - 1]; p->wood[0] = t; }
    else if (w == 2) {
        static const uint8_t W[8] = {3, 6, 11, 14, 19, 22, 27, 30};
        uint8_t *b = p->bass[W[rn(8)]];
        if (b[2]) b[2] = 0; else { b[0] = rnd() < .7f ? 0 : 7; b[1] = (uint8_t)(1 + rn(2)); b[2] = q8(.7f); }
    } else if (w == 3) {
        int first = -1;
        for (n = i = 0; i < 32; i++) if (p->stab[i]) { n++; if (first < 0) first = i; }
        i = rn(32);
        if (first >= 0 && (n > 4 || (p->stab[i] && n > 2))) p->stab[first] = 0; else p->stab[i] = q8(.4f + rnd() * .4f);
    } else {
        for (n = i = 0; i < 64; i++) n += p->mel[i][1] != 0;
        if (!n) return;
        n = rn(n);
        for (i = 0; i < 64; i++) if (p->mel[i][1] && n-- == 0) break;
        if (rnd() < .6f) p->mel[i][0] = (uint8_t)lim(p->mel[i][0] + (rnd() < .5f ? -1 : 1), 2, 11);
        else {
            uint8_t a = p->mel[i][0], v = p->mel[i][1];
            p->mel[i][1] = 0; i = (i + (rnd() < .5f ? 1 : 63)) % 64; p->mel[i][0] = a; p->mel[i][1] = v;
        }
    }
}
static void arrange(void)                    /* every four bars */
{
    static const uint8_t AIR[3] = {L_TICK, L_CHORD, L_MEL};
    uint32_t b = s.bar / 4u;
    int i, n;
    if (pv.par[P_MEM] >= 100) return;        /* full memory: nothing changes any more */
    if (s.intro) {
        if (b == 1) pv.here[L_KICK] = pv.here[L_TICK] = 1;
        if (b == 2) pv.here[L_BASS] = 1;
        if (b >= 3) { pv.here[L_MEL] = 1; s.intro = 0; }
    } else {
        if (s.since < 255) s.since++;
        if (!pv.here[L_KICK]) { pv.here[L_KICK] = pv.here[L_BASS] = 1; s.since = 0; }
        else if (s.since > 6 && rnd() < .4f) { pv.here[L_KICK] = 0; pv.here[L_BASS] = rnd() < .5f; pv.here[L_CHORD] = 1; }
        for (n = 0; n < 3; n++) { i = AIR[n]; pv.here[i] = pv.here[i] ? !(rnd() < (i == L_MEL ? .3f : .1f)) : rnd() < .65f; }
        if (!pv.here[L_CHORD] && !pv.here[L_MEL]) pv.here[L_CHORD] = 1;
    }
    n = (int)((float)(100 - pv.par[P_MEM]) * .06f + rnd() * .6f + .5f);
    while (n-- > 0) mutate();
}

/* ------------------------------------------------------------ sequencer --- */
static int act(int i) { return pv.here[i] && !pv.mute[i]; }
static void at(float ms, int t, int a, int b, int c)
{
    int i;
    for (i = 0; i < NEV; i++)
        if (!s.ev[i].use) {
            s.ev[i].at = s.now + (uint32_t)(ms * (SR * .001f)); s.ev[i].t = (uint8_t)t;
            s.ev[i].a = (uint8_t)a; s.ev[i].b = (uint8_t)b; s.ev[i].c = (uint8_t)c; s.ev[i].use = 1;
            return;
        }
}
static void tune(group_t *G) { int i, k = pv.par[P_KEY]; for (i = 0; i < 4; i++) G->f[i] = hz(48 + k + s.g->prog[pv.ci][i + 1] - (k > 6 ? 12 : 0)) / SR; }
static void note(int d, float v)
{
    mel_t *m = &s.m[s.mi = (s.mi + 1) % 6];
    int k = pv.par[P_KEY];
    m->p = m->q = m->att = 0; m->env = m->mod = m->bell = 1.f; m->v = v;
    m->inc = hz(60 + k - (k > 6 ? 12 : 0) + SCALE[s.g->scale][d % 5] + 12 * (d / 5) + 12 * pv.oct) / SR;
    m->pan = .3f + .1f * (float)((d * 7) % 5);
    pv.pk[L_MEL] = 1; pv.lit = (uint8_t)d;
}
static void tick(void)
{
    const pd_pat_t *p = &pv.pat;
    int st = s.step, i = st % 32, key = pv.par[P_KEY], span;
    float lo = (float)(pv.par[P_SWING] - 50) * .04f;
#define J (noise() * .5f + .5f)
    if (st % 16 == 0) { if (st) s.bar++; if (s.bar && s.bar % 4 == 0) arrange(); }
    pv.ci = (uint8_t)(s.bar / s.g->bars % s.g->n);
    if (act(L_KICK) && p->kick[i] && !pv.brk) at(0, EV_KICK, p->kick[i], 0, 0);
    if (act(L_TICK)) {
        if (p->hat[i]) at(2.f + lo * 9.f * J, EV_HAT, p->hat[i], i % 16 == 14, 0);
        if (p->clap[i]) at(6.f + lo * 8.f * J, EV_CLAP, p->clap[i], 0, 0);
        if (p->wood[i]) at(lo * 12.f * J, EV_WOOD, p->wood[i], i % 3 != 0, 0);
    }
    if (p->bass[i][2] && act(L_BASS) && !pv.brk) {
        int n = key + s.g->prog[pv.ci][0] + p->bass[i][0];
        at(4.f, EV_BASS, 36 + n - (n > 9 ? 12 : 0), p->bass[i][1], p->bass[i][2]);
    }
    if (act(L_CHORD)) {
        if (p->stab[i]) at(3.f + lo * 10.f * J, EV_STAB, p->stab[i], 0, 0);
        span = 16 * (s.g->bars < 2 ? s.g->bars : 2);
        if (st % span == 0) { tune(&s.pd); s.pd.hold = (int)(s.sd * (float)(span - 5)); s.pd.v = s.g->pad; s.pd.fe = 1.f; pv.pk[L_CHORD] = 1; }
    }
    if (p->mel[st % 64][1] && act(L_MEL)) at(8.f + lo * 22.f * J, EV_MEL, p->mel[st % 64][0], p->mel[st % 64][1], 0);
    pv.step = (uint8_t)(st % 64); pv.bar = s.bar;
    s.step = st + 1;
    if (s.step >= 64 * 4096) s.step -= 64 * 4096;
}
static void fire(int t, int a, int b, int c)
{
    float v = (float)a * (1.f / 255.f);
    if (t == EV_KICK) { s.k.p = s.k.att = 0; s.k.e = s.k.e1 = s.k.e2 = s.k.click = 1.f; s.k.v = v; if (v > .5f) { s.duck = 1.f; s.dka = 0; } pv.pk[L_KICK] = 1; }
    else if (t == EV_HAT) { s.h.v = v * (.8f + .2f * J); s.h.e = 1.f; s.h.d = dec(b ? .09f : .012f + .03f * s.h.v); pv.pk[L_TICK] = 1; }
    else if (t == EV_CLAP) { s.c.t = 0; s.c.e = s.c.b1 = 1.f; s.c.v = v; pv.pk[L_TICK] = 1; }
    else if (t == EV_WOOD) { s.w.p = 0; s.w.e = s.w.m = 1.f; s.w.v = v; s.w.inc = (b ? 610.f : 455.f) / SR; pv.pk[L_TICK] = 1; }
    else if (t == EV_BASS) { s.b.tf = hz(a) / SR; if (s.b.e < .05f) s.b.f = s.b.tf; s.b.g = (int)((float)b * s.sd * .85f); s.b.v = (float)c * (1.f / 255.f); pv.pk[L_BASS] = 1; }
    else if (t == EV_STAB) { tune(&s.st); s.st.hold = PD_SR / 20; s.st.v = v * s.g->stab; s.st.fe = 1.f; pv.pk[L_CHORD] = 1; }
    else note(a, (float)b * (1.f / 255.f));
}
static void rewind_(void)
{
    int i;
    s.step = 0; s.bar = 0; s.next = 200.f; s.since = 0; pv.step = 0; pv.bar = 0; pv.ci = 0;
    for (i = 0; i < NEV; i++) s.ev[i].use = 0;
}
static void load(int i)
{
    int k;
    s.g = &SONG[i]; pv.song = (uint8_t)i; pv.oct = 0; pv.rec = 0;
    for (k = 0; k < NP; k++) pv.par[k] = s.g->par[k];
    for (k = 0; k < NL; k++) pv.mute[k] = 0;
    fresh(s.g->seed);
    rewind_();
}
static void command(int t, int a, int b)
{
    int i;
    switch (t) {
    case C_PLAY: pv.on = (uint8_t)a; rewind_(); s.next = 200.f; break;
    case C_PAR: if (a == P_KEY) pv.par[a] = (uint8_t)lim(pv.par[a] + b, 0, 11); else pv.par[a] = (uint8_t)lim(pv.par[a] + b, PMIN[a], PMAX[a]); break;
    case C_MUTE: pv.mute[a] ^= 1; if (!pv.mute[a]) pv.here[a] = 1; break;
    case C_LOAD: load(a); break;
    case C_SLOT: {
        const pd_slot_t *q = &pd_store.s[a];
        load(q->song % PD_NSONG); pv.pat = q->pat; s.seed = q->seed; pv.oct = (int8_t)lim(q->oct, -2, 1);
        for (i = 0; i < NP; i++) pv.par[i] = (uint8_t)lim(q->par[i], PMIN[i], PMAX[i]);   /* whatever the flash held */
        for (i = 0; i < NL; i++) { pv.mute[i] = q->mute[i] & 1; pv.here[i] = 1; }
        for (i = 0; i < 32; i++) { pv.pat.bass[i][0] %= 13; pv.pat.bass[i][1] %= 9; }
        for (i = 0; i < 64; i++) pv.pat.mel[i][0] %= 17;
        s.intro = 0;
        break; }
    case C_FRESH: { uint8_t h[NL]; for (i = 0; i < NL; i++) h[i] = pv.here[i]; fresh(a * 65536 + b); for (i = 0; i < NL; i++) pv.here[i] = h[i]; s.intro = s.bar < 12u; break; }
    case C_ECHO: pv.echo = (uint8_t)a; if (a) s.st.fe = 1.f; break;
    case C_BREAK: pv.brk = (uint8_t)a; if (!a) pv.here[L_KICK] = pv.here[L_BASS] = 1; break;
    case C_REC: pv.rec ^= 1; break;
    case C_CLEAR: memset(pv.pat.mel, 0, sizeof pv.pat.mel); break;
    case C_OCT: pv.oct = (int8_t)lim(pv.oct + a, -2, 1); break;
    case C_KEY:
        s.live = PD_SR * 5; note(a, .8f);
        if (pv.rec && pv.on) { i = (s.step - 1 + (s.next < s.sd * .5f) + 64) % 64; pv.pat.mel[i][0] = (uint8_t)a; pv.pat.mel[i][1] = q8(.8f); pv.here[L_MEL] = 1; }
        break;
    case C_STAB: s.live = PD_SR * 5; tune(&s.st); s.st.hold = (int)(SR * .06f); s.st.v = .8f; s.st.fe = .3f + (float)a * .14f; pv.pk[L_CHORD] = 1; break;
    case C_SNAP: {
        pd_slot_t *q = &pv.shot;
        q->pat = pv.pat; q->seed = s.seed; q->oct = pv.oct; q->song = pv.song;
        for (i = 0; i < NP; i++) q->par[i] = pv.par[i];
        for (i = 0; i < NL; i++) q->mute[i] = pv.mute[i];
        pv.snap = 1;
        break; }
    }
}
void pd_init(const pd_store_t *st)
{
    memset(&s, 0, sizeof s);
    if (st && st != &pd_store) pd_store = *st;
    s.nz = 22222; s.dt = SR * .37f; s.wow = 1.f; s.sd = SR * .125f;
    load(0);
}
void pd_hush(void) { pv.on = 0; s.gain = 0; s.live = 0; }

/* ---------------------------------------------------------------- voices --- */
static inline float sn(float p)              /* sin(2 pi p), p >= 0 or a little below */
{
    float x, z;
    p -= (float)(int)p;
    if (p < 0) p += 1.f;
    x = p > .75f ? p - 1.f : p > .25f ? .5f - p : p;
    z = x * x;
    return x * (6.2831850f + z * (-41.341677f + z * (81.602449f + z * -74.57f)));
}
static inline float sat(float x) { if (x < -3.f) return -1.f; if (x > 3.f) return 1.f; { float z = x * x; return x * (27.f + z) / (27.f + 9.f * z); } }
static inline float ab(float x) { return x < 0 ? -x : x; }

static void chord(group_t *G, int soft, float cut, float att, float rel, float wow, float *o0, float *o1)
{
    float w = 6.2831853f * cut / SR, f, dm[2], *out[2];
    int c, i;
    *o0 = *o1 = 0;
    if (G->hold > 0) { G->hold--; G->e += (1.f - G->e) * att; }
    else { G->e *= rel; if (G->e < 1e-4f) { G->e = 0; return; } }
    G->fe *= soft ? .999985f : .99985f;
    f = w * (soft ? .7f + .5f * G->fe : .35f + 1.5f * G->fe);
    if (f > .9f) f = .9f;
    dm[0] = wow * .9965f; dm[1] = wow * 1.0035f; out[0] = o0; out[1] = o1;
    for (c = 0; c < 2; c++) {
        float x = 0, h;
        for (i = 0; i < 4; i++) {            /* band-limited saws, one detuned to each side */
            float d = G->f[i] * dm[c], p = G->p[i * 2 + c] + d, y;
            if (p >= 1.f) p -= 1.f;
            G->p[i * 2 + c] = p;
            y = 2.f * p - 1.f;
            if (p < d) { float t = p / d; y -= t + t - t * t - 1.f; }
            else if (p > 1.f - d) { float t = (p - 1.f) / d; y -= t * t + t + t + 1.f; }
            x += y;
        }
        G->l[c] += f * G->b[c];
        h = x * .25f - G->l[c] - (soft ? 1.2f : .75f) * G->b[c];
        G->b[c] += f * h;
        *out[c] = G->l[c] * G->e * G->v;
    }
}

void pd_render(float *lr, uint32_t N)
{
    float dust, mist, sd, cut, fb, ds, rs, mlp, klp, d1, d2, sw, kE, kP1, kP2, kC, mE, mM, mB, wE, wM, cE, cB, dE, crk, g, dm, sr1 = 1.f / SR, qn, iq;
    uint32_t n;
    int i;
    const float *T;
    while (rr != rw) { uint32_t r = rr & 63u; command(ring[r].t, ring[r].a, ring[r].b); rr++; }
    dust = pv.par[P_DUST] * .01f; mist = pv.par[P_MIST] * .01f; sw = pv.par[P_SWING] * .02f;
    s.sd = sd = SR * 15.f / (float)pv.par[P_BPM];
    T = TONE[s.g->tone];
    cut = 2600.f * s.g->cut * fm_powf(.17f, mist + 1e-6f); fb = pv.echo ? .86f : .34f + .28f * mist; ds = pv.echo ? 1.f : .22f + .25f * mist; rs = .12f + .4f * mist;
    mlp = 1.f - fm_expf(-6.2831853f * 17000.f * fm_powf(.3f, mist * .6f + dust * .5f + 1e-6f) / SR);
    klp = 1.f - fm_expf(-6.2831853f * 5000.f * fm_powf(.05f, mist + 1e-6f) / SR);
    d1 = 1.f - fm_expf(-6.2831853f * 2300.f / (SR * .5f)); d2 = 1.f - fm_expf(-6.2831853f * 260.f / (SR * .5f));
    kE = dec(.16f); kP1 = dec(.016f); kP2 = dec(.07f); kC = dec(.003f); mE = dec(T[5]); mM = dec(T[1]); mB = dec(T[4]);
    wE = dec(.022f); wM = dec(.01f); cE = dec(.055f); cB = dec(.003f); dE = dec(.13f);
    crk = (3.f + 42.f * dust * dust) / SR; g = .8f + .13f * mist; dm = .45f - .22f * mist;
    qn = 2048.f * fm_powf(.06f, dust + 1e-6f); iq = 1.f / qn;

    for (n = 0; n < N; n++) {
        float nz, duck, kick = 0, hat, clap = 0, wood = 0, bass, a0, a1, b0, b1, cl, cr, ml = 0, mr = 0, dl = 0, dr = 0, el, er, x, y, vl, vr, l, r, o[4], sum = 0, wow, gn;
        s.now++;
        if (pv.on && (s.next -= 1.f) <= 0) { tick(); s.next += (s.step & 1) ? sd * sw : sd * (2.f - sw); }
        for (i = 0; i < NEV; i++) if (s.ev[i].use && (int32_t)(s.now - s.ev[i].at) >= 0) { s.ev[i].use = 0; fire(s.ev[i].t, s.ev[i].a, s.ev[i].b, s.ev[i].c); }
        if (s.live > 0) s.live--;
        s.gain += ((pv.on || s.live > 0 ? 1.f : 0.f) - s.gain) * .0004f;
        gn = s.gain;
        if ((n & 15u) == 0) {
            s.wp += 16.f * .55f * sr1; if (s.wp > 1.f) s.wp -= 1.f;
            s.fp += 16.f * 5.3f * sr1; if (s.fp > 1.f) s.fp -= 1.f;
            s.wow = 1.f + dust * (.0045f * sn(s.wp) + .0007f * sn(s.fp));
        }
        wow = s.wow; nz = noise();
        s.duck *= dE; s.dka += 250.f * sr1; duck = 1.f - .62f * MINF(1.f, s.dka) * s.duck;
        s.brk += ((pv.brk ? 1.f : 0.f) - s.brk) * .00006f;

        if (s.k.e > 1e-4f) {
            s.k.e1 *= kP1; s.k.e2 *= kP2; s.k.e *= kE; s.k.click *= kC; s.k.att += 1500.f * sr1;
            s.k.p += (47.f + 125.f * s.k.e1 + 24.f * s.k.e2) * sr1; if (s.k.p > 1.f) s.k.p -= 1.f;
            kick = (sat(sn(s.k.p) * 1.5f) * s.k.e * MINF(1.f, s.k.att) + nz * .12f * s.k.click) * s.k.v;
        }
        s.k.lp += klp * (kick - s.k.lp); kick = s.k.lp * .64f;
        s.h.e *= s.h.d; if (s.h.e < 1e-6f) s.h.e = 0;
        y = nz - s.h.x1 + .62f * s.h.y1; s.h.x1 = nz; s.h.y1 = y; x = y - s.h.x2 + .62f * s.h.y2; s.h.x2 = y; s.h.y2 = x;
        hat = x * s.h.e * s.h.v * .15f * (1.f - mist * .55f);
        if (s.c.e > 1e-4f) {
            s.c.t += sr1; s.c.l += .16385f * s.c.b; s.c.b += .16385f * (nz - s.c.l - .7f * s.c.b);
            if (s.c.t < .021f) { s.c.b1 *= cB; if (s.c.t - sr1 < .0105f && s.c.t >= .0105f) s.c.b1 = 1.f; clap = s.c.b1; } else { s.c.e *= cE; clap = s.c.e; }
            clap *= s.c.b * s.c.v * .6f;
        }
        if (s.w.e > 1e-4f) { s.w.e *= wE; s.w.m *= wM; s.w.p += s.w.inc; wood = sn(s.w.p + .17507f * sn(s.w.p * 1.52f) * s.w.m + 1.f) * s.w.e * s.w.v * .2f; }
        s.b.f += (s.b.tf - s.b.f) * .002f;
        if (s.b.g > 0) { s.b.g--; s.b.e += (1.f - s.b.e) * .006f; } else { s.b.e *= .9992f; if (s.b.e < 1e-6f) s.b.e = 0; }
        s.b.p += s.b.f; if (s.b.p > 1.f) s.b.p -= 1.f;
        bass = s.b.e > 0 ? sat((sn(s.b.p) + .22f * sn(2.f * s.b.p) + .06f * sn(3.f * s.b.p)) * 1.2f) * s.b.e * s.b.v * .4f * duck : 0;
        chord(&s.st, 0, cut, .02f, .99975f, wow, &a0, &a1); chord(&s.pd, 1, cut * .75f, .00006f, .99995f, 2.f - wow, &b0, &b1);
        cl = (a0 * .8f + b0 * .52f) * duck; cr = (a1 * .8f + b1 * .52f) * duck;
        for (i = 0; i < 6; i++) {            /* soft two-operator keys */
            mel_t *m = &s.m[i];
            if (m->env > 1e-3f) {
                float in = m->inc * wow, q;
                m->env *= mE; m->mod *= mM; m->bell *= mB; m->att += T[7] * sr1;
                m->p += in; if (m->p > 1.f) m->p -= 1.f; m->q += in * T[3]; if (m->q > 1.f) m->q -= 1.f;
                q = T[0] * m->v * m->mod * sn(m->p);
                if (m->bell > 1e-3f) q += T[2] * m->v * m->bell * sn(m->q);
                q = sn(m->p + q + 1.f) * m->env * MINF(1.f, m->att) * m->v * T[6];
                ml += q * (1.f - m->pan); mr += q * m->pan;
            }
        }
        if (pv.on && act(L_DUST)) {          /* crackle, hiss, the bump of a record going round */
            float i1 = 0, i2 = 0, his, bmp;
            if (noise() * .5f + .5f < crk) { float z = noise() * .5f + .5f, z2 = z * z; z = z2 * z2 * z; if (s.nz & 64) i1 = z; else i2 = z; if (z > .3f) pv.pk[L_DUST] = 1; }
            s.d.l += .34f * s.d.b; s.d.b += .34f * (i1 * 5.f - s.d.l - .5f * s.d.b); s.d.l2 += .22f * s.d.b2; s.d.b2 += .22f * (i2 * 6.f - s.d.l2 - .4f * s.d.b2);
            s.d.pink += .09f * (nz - s.d.pink); s.d.hum += .0018f * (noise() - s.d.hum);
            his = (s.d.pink * .035f + nz * .0035f) * dust; bmp = s.d.hum * .25f * dust * (.6f + .4f * (1.f - 2.f * ab(2.f * s.wp - 1.f)));
            dl = ((s.d.b * .7f + s.d.b2 * .25f) * dust + his * 1.6f + bmp) * (.55f + .45f * duck);
            dr = ((s.d.b2 * .7f + s.d.b * .25f) * dust + his * 1.3f + bmp) * (.55f + .45f * duck);
        }
        /* tape echo, a dotted eighth, at half the rate: its loop has nothing above 2.3 kHz */
        s.ei[0] += cl * ds + ml * (.25f + mist * .3f) + wood * .5f; s.ei[1] += cr * ds * .7f + mr * (.25f + mist * .3f) + clap * .15f;
        s.half ^= 1;
        if (s.half) {
            float rp, fr; int ri, rj;
            s.dt += (sd * 3.f - s.dt) * .0004f;
            rp = (float)s.di - s.dt * .5f * wow; if (rp < 0) rp += (float)ECHO;
            ri = (int)rp; fr = rp - (float)ri; if (ri >= ECHO) ri -= ECHO; rj = ri + 1 < ECHO ? ri + 1 : 0;
            for (i = 0; i < 2; i++) {
                float e = ((float)echo[i][ri] * (1.f - fr) + (float)echo[i][rj] * fr) * (1.f / 32000.f);
                s.df[i] += d1 * (e - s.df[i]); s.dh[i] += d2 * (s.df[i] - s.dh[i]);
                s.eo[i] = s.en[i]; s.en[i] = s.df[i] - s.dh[i];
            }
            echo[0][s.di] = (int16_t)(sat(s.ei[0] * .5f + s.en[1] * fb) * 32000.f); echo[1][s.di] = (int16_t)(sat(s.ei[1] * .5f + s.en[0] * fb) * 32000.f);
            s.ei[0] = s.ei[1] = 0;
            if (++s.di >= ECHO) s.di = 0;
            el = (s.eo[0] + s.en[0]) * .5f; er = (s.eo[1] + s.en[1]) * .5f;
        } else { el = s.en[0]; er = s.en[1]; }
        /* the room: four allpasses into a four-line network */
        x = ((cl + cr) * .4f + (ml + mr) * .9f + hat * .4f + wood + (el + er) * .35f) * rs + clap * (.35f + rs) + 1e-15f;
        for (i = 0; i < 4; i++) { float *q = &apb[i][s.api[i]], z = *q, v = x + z * .6f; *q = v; x = z - v * .6f; if (++s.api[i] >= APN[i]) s.api[i] = 0; }
        for (i = 0; i < 4; i++) { s.lp[i] += dm * (fdb[i][s.fdi[i]] - s.lp[i]); o[i] = s.lp[i] * g; sum += o[i]; }
        sum *= .5f; x *= .5f;
        for (i = 0; i < 4; i++) { fdb[i][s.fdi[i]] = x + o[i] - sum; if (++s.fdi[i] >= FDN[i]) s.fdi[i] = 0; }
        vl = (o[0] - o[2]) * 1.1f * duck; vr = (o[1] - o[3]) * 1.1f * duck;
        /* master: thinner in the break, an old sampler's grain, a soft limit */
        l = cl + ml + dl + el * .8f * duck + vl + hat * .9f + clap * .6f + wood * .7f + bass; r = cr + mr + dr + er * .8f * duck + vr + hat * 1.1f + clap * .6f + wood * .5f + bass;
        s.hp[0] += .035f * (l - s.hp[0]); s.hp[1] += .035f * (r - s.hp[1]); l += kick - s.hp[0] * s.brk; r += kick - s.hp[1] * s.brk;
        s.sc += 1.f - .348f * dust;
        if (s.sc >= 1.f) { s.sc -= 1.f; s.sh[0] = (float)(int)(l * qn + (l < 0 ? -.5f : .5f)) * iq; s.sh[1] = (float)(int)(r * qn + (r < 0 ? -.5f : .5f)) * iq; }
        l += (s.sh[0] - l) * dust * .7f; r += (s.sh[1] - r) * dust * .7f;
        s.ml[0] += mlp * (l - s.ml[0]); s.ml[1] += mlp * (r - s.ml[1]);
        lr[2 * n] = sat(s.ml[0] * 1.25f) * .9f * gn; lr[2 * n + 1] = sat(s.ml[1] * 1.25f) * .9f * gn;
    }
}
