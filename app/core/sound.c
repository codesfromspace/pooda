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
const int8_t PD_SCALE[PD_NSCALE][5] = {{0, 2, 3, 7, 10}, {0, 2, 3, 7, 9}, {0, 1, 3, 7, 10}, {0, 2, 4, 7, 9}, {0, 3, 5, 7, 11}, {0, 1, 5, 7, 8}};
#define SCALE PD_SCALE
const uint8_t PD_LFO[9] = {128, 64, 32, 16, 8, 4, 3, 2, 1}, PD_ECHO[7] = {1, 2, 3, 4, 5, 6, 8};
static const uint8_t DEF[NLK] = {50, 50, 50, 50, 50, 0, 0, 50, 4, 0, 0, 0, 50, 50, 50, 100, 0, 0, 0, 32}, MAX[NLK] = {100, 100, 100, 100, 100, 100, 100, 100, 8, 100, 3, 3, 100, 100, 100, 100, 0, 0, 0, 32};
static const uint8_t FDEF[NFX] = {2, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 0};
int pd_max(int l, int k) { return k >= NLK ? 100 : k == LK_LEN && l == L_MEL ? 64 : MAX[k]; }
int pd_def(int l, int k) { return k == LK_LEN && l == L_MEL ? 64 : DEF[k]; }
int pd_nleg(int l) { return l == L_MEL ? 8 : 5; }
int pd_own(int l) { return pd_nleg(l) + PD_NGEN; }
int pd_types(int l) { return pd_own(l) + 1 + PD_NSMP; }
/* the oscillator's sounds: wave (sine, triangle, saw, square), FM, its ratio, noise; attack, decay, jump of the pitch (50 none), its time */
static const uint8_t GEN[NL][PD_NGEN][NOS] = {
    {{0, 0, 10, 0, 0, 62, 66, 42}, {4, 6, 10, 0, 0, 44, 84, 46}, {10, 12, 16, 3, 0, 40, 90, 28}, {30, 0, 10, 14, 0, 26, 76, 24}, {0, 46, 70, 4, 0, 34, 70, 30},
     {0, 0, 10, 0, 34, 42, 60, 50}, {8, 20, 22, 42, 0, 22, 72, 20}, {0, 26, 28, 2, 0, 50, 62, 60}, {0, 0, 10, 0, 0, 46, 100, 60}, {62, 18, 6, 26, 0, 56, 70, 40}},
    {{100, 60, 58, 30, 0, 14, 50, 0}, {60, 82, 82, 10, 0, 20, 50, 0}, {0, 0, 10, 100, 0, 8, 50, 0}, {0, 44, 46, 12, 0, 24, 62, 20}, {34, 0, 10, 60, 36, 24, 50, 0},
     {0, 70, 34, 0, 0, 12, 76, 14}, {100, 30, 94, 55, 0, 30, 50, 0}, {0, 100, 100, 0, 0, 17, 50, 0}, {70, 20, 12, 40, 0, 16, 36, 30}, {0, 16, 64, 0, 0, 34, 50, 0}},
    {{0, 18, 16, 0, 0, 66, 50, 0}, {34, 0, 10, 0, 6, 74, 50, 0}, {0, 52, 10, 0, 0, 44, 50, 0}, {66, 10, 10, 0, 0, 40, 50, 0}, {100, 0, 10, 2, 0, 52, 50, 0},
     {0, 40, 28, 0, 0, 36, 62, 30}, {20, 0, 10, 0, 30, 86, 50, 0}, {60, 46, 16, 6, 0, 56, 50, 0}, {0, 66, 34, 0, 0, 32, 50, 0}, {0, 8, 10, 0, 0, 58, 36, 70}},
    {{0, 30, 16, 0, 0, 60, 50, 0}, {34, 0, 10, 4, 20, 76, 50, 0}, {0, 58, 46, 0, 0, 52, 50, 0}, {100, 0, 10, 0, 0, 40, 50, 0}, {60, 30, 10, 0, 34, 78, 50, 0},
     {0, 16, 58, 0, 0, 70, 50, 0}, {40, 0, 10, 34, 44, 80, 50, 0}, {0, 78, 22, 0, 0, 46, 50, 0}, {70, 0, 10, 6, 0, 36, 58, 20}, {0, 40, 5, 0, 26, 74, 50, 0}},
    {{0, 34, 28, 0, 0, 66, 50, 0}, {0, 20, 46, 0, 0, 52, 50, 0}, {34, 0, 10, 8, 30, 72, 50, 0}, {66, 0, 10, 0, 24, 62, 50, 0}, {0, 62, 58, 0, 0, 74, 50, 0},
     {0, 48, 10, 0, 0, 46, 50, 0}, {100, 8, 16, 0, 0, 42, 50, 0}, {0, 26, 82, 0, 0, 36, 50, 0}, {20, 10, 5, 0, 44, 84, 50, 0}, {0, 70, 40, 6, 0, 60, 46, 40}},
    {{0, 20, 6, 10, 0, 100, 50, 0}, {34, 0, 10, 40, 0, 100, 50, 0}, {60, 30, 5, 20, 0, 100, 50, 0}, {0, 60, 22, 4, 0, 100, 50, 0}, {0, 100, 94, 30, 0, 100, 50, 0},
     {100, 12, 3, 50, 0, 100, 50, 0}, {0, 0, 10, 80, 0, 100, 50, 0}, {0, 38, 34, 0, 0, 100, 50, 0}, {20, 50, 2, 30, 0, 100, 50, 0}, {66, 70, 52, 10, 0, 100, 50, 0}},
};
/* a sample's: where it starts, how much of it, tune (50 its own), way (0 to the end, 1 backwards, 2 round and round; 3 both: the dust's); then as above */
static const uint8_t SDEF[NOS] = {0, 100, 50, 0, 0, 100, 50, 50};
static const float RATIO[17] = {.25f, .5f, 1.f, 1.f, 1.5f, 2.f, 2.5f, 3.f, 3.5f, 4.f, 5.f, 5.41f, 6.27f, 7.f, 8.6f, 11.3f, 14.1f};
volatile struct pd_smp pd_smp[PD_NSMP];
uint8_t pd_recbuf[PD_SMPB] POOL;
pd_mot_t pd_mot POOL;
pd_way_t pd_shot_mot[PD_NMOT] POOL;
pd_osc_t pd_osc;
static float mulaw[256];
int pd_smp_set(int i, const uint8_t *at)
{
    static const char M[9] = "PudaSmp1";
    pd_smphead_t h; int k;
    pd_smp[i].len = 0;
    if (!at) return -1;
    memcpy(&h, at, sizeof h);
    for (k = 0; k < 8; k++) if (h.magic[k] != (uint8_t)M[k]) return -1;
    if (h.len < 64 || h.len > PD_SMPN || (h.div != 2 && h.div != 4)) return -1;
    for (k = 0; k < 16; k++) pd_smp[i].name[k] = h.name[k];
    pd_smp[i].name[16] = 0; pd_smp[i].d = at + 32; pd_smp[i].div = h.div; pd_smp[i].len = h.len;
    return 0;
}
static uint8_t enc(float x)                  /* G.711 mu-law */
{
    int v = (int)(x * 32000.f), sg = 0, e = 7, m;
    if (v < 0) { v = -v; sg = 128; }
    if (v > 32635) v = 32635;
    v += 132;
    for (m = 0x4000; e > 0 && !(v & m); m >>= 1) e--;
    return (uint8_t)~(sg | e << 4 | (v >> (e + 3) & 15));
}
static const int8_t CTYPE[PD_NTYPE][4] = {{3, 7, 10, 14}, {0, 3, 7, 10}, {0, 3, 7, 12}, {3, 5, 10, 14}, {4, 7, 11, 14}, {0, 4, 7, 11}, {0, 4, 7, 12}, {0, 4, 7, 10}, {4, 7, 10, 14}, {0, 5, 7, 10}, {0, 2, 7, 12}, {0, 3, 6, 9}, {0, 7, 12, 19}};
/* kick: pitch, sweep, length, drive, click */
static const float KTY[5][5] = {{1.f, 1.f, 1.f, 1.f, 1.f}, {.85f, .7f, 2.6f, .8f, .5f}, {1.1f, 1.4f, .8f, 2.4f, 2.5f}, {1.9f, .8f, .45f, 1.2f, 1.5f}, {1.f, 2.2f, 1.2f, 5.f, .3f}};
/* dust: how often it cracks and how loud, hiss, bump, mains hum, a station somewhere */
static const float DTY[6][6] = {{1.f, 1.f, 1.f, 1.f, 0, 0}, {.05f, .6f, 3.f, .6f, 0, 0}, {14.f, .4f, .9f, 0, 0, 0}, {.5f, .8f, .5f, 0, 0, 1.f}, {.2f, .7f, .4f, 5.f, 1.f, 0}, {.25f, .8f, .4f, 0, 0, 0}};
/* melody: keys, glass, felt, reed: brightness (in turns) and its decay, bell level (in turns), ratio and decay, length, level, attack */
static const float TONE[8][8] = {{.143239f, .35f, .044563f, 3.003f, .06f, 1.1f, .285f, 220.f}, {.055704f, .5f, .087535f, 7.013f, .3f, 1.7f, .24f, 220.f},
    {.079577f, .09f, .022282f, 2.002f, .03f, .5f, .36f, 160.f}, {.254648f, 1.2f, .019099f, 1.004f, .8f, 2.2f, .18f, 14.f},
    {.05f, .05f, .12f, 5.41f, .04f, .55f, .34f, 220.f}, {.015f, .5f, .02f, 2.f, .3f, 1.8f, .24f, 25.f}, {.08f, 1.5f, .12f, 3.51f, 1.2f, 2.4f, .2f, 220.f}, {.11f, 3.f, .05f, 2.f, 3.f, 3.f, .16f, 8.f}};
static const uint8_t PMIN[NP] = {60, 0, 0, 50, 0, 0}, PMAX[NP] = {150, 11, 100, 72, 100, 100};

pd_view_t pv;
pd_store_t pd_store POOL;

/* ---------------------------------------------------------------- state --- */
enum { EV_KICK, EV_HAT, EV_CLAP, EV_WOOD, EV_BASS, EV_STAB, EV_MEL };
typedef struct { float f[4], p[8], q[8], pos[4], e, fe, v, l[2], b[2], at, e2, j; int hold, was; } group_t;
typedef struct { float p, q, inc, e, at, j, v, pos; } ov_t;      /* a voice of the oscillator, or of a sample */
typedef struct { float w, fm, ratio, nz, ka, kd, kj, jmp; const uint8_t *d; float a, n, step; int way, on; } oc_t;
enum { O_KICK, O_HAT, O_CLAP, O_WOOD, O_BASS, O_MEL, O_DUST = O_MEL + 6, NOV = O_DUST + 2 };
typedef struct { float p, q, inc, env, mod, bell, att, v, pan; } mel_t;
#define NEV 32
#define ECHO 20700                           /* half rate, .94 s; a longer echo is halved until it fits */
#define LEN0 (4447 + 48)
static struct {
    const song_t *g;
    uint32_t seed, now, bar;
    int32_t nz, step;
    float next, frac;                        /* samples left to the next step */
    uint8_t intro, since, live_on;
    int32_t live, pops;
    float lv[NL];                            /* each layer's level, gliding: turning it does not click */
    float sd;
    struct { uint32_t at; uint8_t t, a, b, c, use; } ev[NEV];
    struct { float p, e, e1, e2, click, att, v, lp; } k;
    struct { float e, d, x1, y1, x2, y2, v, at, mp[4], sh, lp; int sc; } h;
    struct { float t, e, b1, v, b, l; } c;
    struct { float p, e, m, v, inc; } w;
    struct { float f, tf, e, v, p, p2, fe, l, b; int g; } b;
    group_t st, pd;
    mel_t m[6]; int mi;
    struct { float b, l, b2, l2, pink, hum, hp, rl, rb, rf; } d;
    float duck, dka, brk, gain, wp, fp, wow, dt, sc;
    float df[2], dh[2], eo[2], ei[2], en[2], ml[2], sh[2], hp[2], lp[4];
    int di, api[4], fdi[4], half;
    /* what each layer goes through on its way out, set every 64 samples */
    struct { float ph, rv, g, a1, a2, a3, k, hi, dr, dg, pl, pr, vol, pit, z[2][2]; uint8_t on, filt; } bus[NL];
    struct { float a1, a2, a3, k, hi, z[2][2]; uint8_t on; } mf;
    ov_t o[NOV], tr; oc_t oc[NL], kit[2], trc;        /* kit: the clap's and the wood's, where the ticks are samples */
    struct { uint8_t type, os[NOS], lp[16]; } hist[8]; int hn, hi, hl;      /* the dice's last throws, of layer hl */
    float ra; int rk, rn, rsrc, rdiv;
    float dk[NL], echo_len;
    uint32_t bar_at;                         /* when this bar began */
    int cbar;                                /* bars since the chord began */
    int scbar;                               /* and the scene */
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
#define MINE(l) (pv.x.mine >> (l) & 1u)
static void mutate(void)
{
    pd_pat_t *p = &pv.pat;
    int w = rn(6), i, n;
    if (MINE(w < 2 ? L_TICK : w == 2 ? L_BASS : w == 3 ? L_CHORD : L_MEL)) return;   /* a hand has been there */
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
    for (i = 0; i < NL; i++) if (MINE(i)) pv.here[i] = 1;
    n = (int)((float)(100 - pv.par[P_MEM]) * .06f + rnd() * .6f + .5f);
    while (n-- > 0) mutate();
}

/* ------------------------------------------------------------ sequencer --- */
static int gen(int l) { return pv.x.type[l] >= pd_nleg(l); }
static int smp(int l) { return pv.x.type[l] > pd_own(l); }
static void go(int o, int l, int midi, float v)      /* midi: the note, a drum's own pitch at 60 */
{
    ov_t *q = &s.o[o]; float r = fm_exp2f((float)(midi - 60) * (1.f / 12.f));
    q->inc = smp(l) ? r : r * (l == L_KICK ? 47.f : l == L_TICK ? 1850.f : 261.63f) / SR;
    q->p = q->q = q->at = q->pos = 0; q->e = q->j = 1.f; q->v = v;
}
static int act(int i) { return pv.solo ? i == pv.solo - 1 : pv.here[i] && !pv.mute[i]; }
static float kn(int l, int k, float oct) { return fm_exp2f((float)(pv.x.lp[l][k] - 50) * .02f * oct); }   /* a layer's knob: 1 in the middle, oct octaves each way */
static float kv(int l, int k) { return (float)pv.x.lp[l][k] * .02f; }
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
int pd_chord(int c, int8_t *o)
{
    const uint8_t *q = pv.x.ch[c & 7];
    int i, j, k, t = q[CH_TYPE], root = (int8_t)q[CH_ROOT];
    if (t >= PD_NTYPE) {                     /* the song's own voicing, moved if its root was turned */
        const int8_t *w = SONG[pv.song].prog[q[CH_INV] % SONG[pv.song].n];
        for (i = 0; i < 5; i++) o[i] = (int8_t)(w[i] + root);
        for (t = 0; t < PD_NTYPE; t++) {     /* its name: the first type that holds all its notes */
            for (i = 1, k = 1; i < 5; i++) { int d = (w[i] - w[0] + 24) % 12, in = d == 0; for (j = 0; j < 4; j++) in |= CTYPE[t][j] % 12 == d; k &= in; }
            if (k) return t;
        }
        return 0;
    }
    o[0] = (int8_t)(root > 6 ? root - 12 : root);
    for (i = 0; i < 4; i++) { int n = root + CTYPE[t][i]; while (n > 15) n -= 12; while (n < 0) n += 12; o[i + 1] = (int8_t)n; }
    for (i = 1; i < 4; i++) for (j = i + 1; j < 5; j++) if (o[j] < o[i]) { int8_t z = o[i]; o[i] = o[j]; o[j] = z; }
    for (i = 0; i < q[CH_INV] % 4; i++) o[i + 1] = (int8_t)(o[i + 1] + 12);
    return t;
}
static int root(void) { int8_t c[5]; pd_chord(pv.ci, c); return c[0]; }
static void tune_to(group_t *G, int slot) { int8_t c[5]; int i, k = pv.par[P_KEY]; pd_chord(slot, c); for (i = 0; i < 4; i++) G->f[i] = hz(48 + k + c[i + 1] - (k > 6 ? 12 : 0)) / SR; }
static void tune(group_t *G) { tune_to(G, pv.ci); }
static int chance(int l) { return pv.x.lp[l][LK_CHANCE] >= 100 || (noise() * .5f + .5f) * 100.f < (float)pv.x.lp[l][LK_CHANCE]; }
static int at_step(int l, int st) { int n = pv.x.lp[l][LK_LEN]; return n ? st % n : 0; }
static void scene_keep(void)                 /* what plays now is the scene that is on */
{
    uint8_t *c = pv.x.sc[pv.x.cur & 7]; int i;
    for (c[SC_MUTE] = 0, i = 0; i < NL; i++) c[SC_MUTE] |= (uint8_t)(pv.mute[i] << i);
    c[SC_MIST] = pv.par[P_MIST]; c[SC_FILT] = pv.x.fx[FX_FILT]; c[SC_LEN] |= 128;
}
static void scene_go(int n)
{
    uint8_t *c = pv.x.sc[n & 7]; int i;
    scene_keep(); pv.x.cur = (uint8_t)(n & 7); s.scbar = 0;
    if (!(c[SC_LEN] & 128)) { scene_keep(); return; }        /* a new one starts as the last one was */
    for (i = 0; i < NL; i++) { pv.mute[i] = c[SC_MUTE] >> i & 1; if (!pv.mute[i]) pv.here[i] = 1; }
    pv.par[P_MIST] = c[SC_MIST]; pv.x.fx[FX_FILT] = c[SC_FILT];
}
static void note(int d, float v)
{
    mel_t *m = &s.m[s.mi = (s.mi + 1) % 6];
    int k = pv.par[P_KEY];
    m->p = m->q = m->att = 0; m->env = m->mod = m->bell = 1.f; m->v = v;
    m->inc = hz(60 + k - (k > 6 ? 12 : 0) + SCALE[pv.x.scale][d % 5] + 12 * (d / 5) + 12 * pv.oct) / SR;
    m->pan = .3f + .1f * (float)((d * 7) % 5);
    if (gen(L_MEL)) { m->env = 0; go(O_MEL + s.mi, L_MEL, 60 + k - (k > 6 ? 12 : 0) + SCALE[pv.x.scale][d % 5] + 12 * (d / 5) + 12 * pv.oct, v); }
    pv.pk[L_MEL] = 1; pv.lit = (uint8_t)d;
}
static void tick(void)
{
    const pd_pat_t *p = &pv.pat;
    int st = s.step, i, k, key = pv.par[P_KEY];
    float lo = (float)(pv.par[P_SWING] - 50) * .04f;
#define J (noise() * .5f + .5f)
    if (st % 16 == 0) s.bar_at = s.now;
    if (st % 16 == 0 && pv.srec == 1) pv.srec = 2;
    if (st % 16 == 0) {                      /* a new bar: the chord, the scene, the machine's own ideas */
        if (st) {
            s.bar++; s.scbar++;
            if (++s.cbar >= pv.x.ch[pv.ci][CH_LEN]) { s.cbar = 0; pv.ci = (uint8_t)((pv.ci + 1) % pv.x.nch); }
            if (pv.ci >= pv.x.nch) pv.ci = 0;
            if (pv.next_sc) { scene_go(pv.next_sc - 1); pv.next_sc = 0; }
            else if (pv.x.chain && s.scbar >= 1 << (pv.x.sc[pv.x.cur][SC_LEN] & 7)) { for (k = 1; k < PD_NSC && !(pv.x.sc[(pv.x.cur + k) & 7][SC_LEN] & 128); k++) ; scene_go(pv.x.cur + k); }
            if (s.bar % 4 == 0 && pv.x.autop) arrange();
        }
        if (!pv.x.autop || pv.x.chain) { for (k = 0; k < NL; k++) pv.here[k] = 1; s.intro = 0; }
    }
    for (k = 0; k < NL; k++) pv.pos[k] = (uint8_t)at_step(k, st);
    i = pv.pos[L_KICK];
    if (act(L_KICK) && p->kick[i] && !pv.brk && chance(L_KICK)) at(0, EV_KICK, p->kick[i], 0, 0);
    i = pv.pos[L_TICK];
    if (act(L_TICK) && chance(L_TICK)) {
        int few = (50 - pv.x.lp[L_TICK][2]) * 3;   /* fewer: the quiet ones go first; more: ghosts between them */
        if (few < 0 && !p->hat[i] && (int)(J * 200.f) < -few) at(2.f + lo * 9.f * J, EV_HAT, 40, 0, 0);
        if (p->hat[i] > few) at(2.f + lo * 9.f * J, EV_HAT, p->hat[i], i % 16 == 14, 0);
        if (p->clap[i] > few) at(6.f + lo * 8.f * J, EV_CLAP, p->clap[i], 0, 0);
        if (p->wood[i] > few) at(lo * 12.f * J, EV_WOOD, p->wood[i], i % 3 != 0, 0);
    }
    i = pv.pos[L_BASS];
    if (p->bass[i][2] && act(L_BASS) && !pv.brk && chance(L_BASS)) {
        int n = key + root() + p->bass[i][0];
        at(4.f, EV_BASS, 36 + n - (n > 9 ? 12 : 0), p->bass[i][1], p->bass[i][2]);
    }
    if (act(L_CHORD)) {
        i = pv.pos[L_CHORD];
        if (p->stab[i] && chance(L_CHORD)) at(3.f + lo * 10.f * J, EV_STAB, p->stab[i], 0, 0);
        k = pv.x.ch[pv.ci][CH_LEN] - s.cbar; if (k > 2) k = 2;
        if (st % 16 == 0 && s.cbar % 2 == 0) { tune(&s.pd); s.pd.hold = (int)(s.sd * (float)(16 * k - 5)); s.pd.v = s.g->pad; s.pd.fe = 1.f; pv.pk[L_CHORD] = 1; }
    }
    i = pv.pos[L_MEL];
    if (p->mel[i][1] && act(L_MEL) && chance(L_MEL)) at(8.f + lo * 22.f * J, EV_MEL, p->mel[i][0], p->mel[i][1], 0);
    pv.step = (uint8_t)(st % 64); pv.bar = s.bar;
    s.step = st + 1;
    if (s.step >= 64 * 4096) s.step -= 64 * 4096;
}
static void fire(int t, int a, int b, int c)
{
    float v = (float)a * (1.f / 255.f);
    if (t == EV_KICK && gen(L_KICK)) { go(O_KICK, L_KICK, 60, v); if (v > .5f) { s.duck = 1.f; s.dka = 0; } pv.pk[L_KICK] = 1; }
    else if (t <= EV_WOOD && gen(L_TICK)) { go(O_HAT + t - EV_HAT, L_TICK, smp(L_TICK) ? 60 : t == EV_HAT ? 60 : t == EV_CLAP ? 46 : b ? 41 : 36, v * (.85f + .15f * J)); pv.pk[L_TICK] = 1; }
    else if (t == EV_KICK) { s.k.p = s.k.att = 0; s.k.e = s.k.e1 = s.k.e2 = s.k.click = 1.f; s.k.v = v; if (v > .5f) { s.duck = 1.f; s.dka = 0; } pv.pk[L_KICK] = 1; }
    else if (t == EV_HAT) { s.h.v = v * (.8f + .2f * J); s.h.e = 1.f; s.h.at = 0; s.h.d = dec((b ? .09f : .012f + .03f * s.h.v) * kn(L_TICK, 1, 2.f)); pv.pk[L_TICK] = 1; }
    else if (t == EV_CLAP) { s.c.t = 0; s.c.e = s.c.b1 = 1.f; s.c.v = v; pv.pk[L_TICK] = 1; }
    else if (t == EV_WOOD) { s.w.p = 0; s.w.e = s.w.m = 1.f; s.w.v = v; s.w.inc = (b ? 610.f : 455.f) * kn(L_TICK, 0, 1.f) / SR; pv.pk[L_TICK] = 1; }
    else if (t == EV_BASS && gen(L_BASS)) { go(O_BASS, L_BASS, a + (smp(L_BASS) ? 12 : 0), (float)c * (1.f / 255.f)); s.b.g = (int)((float)b * s.sd * .85f * kn(L_BASS, 1, 1.5f)); pv.pk[L_BASS] = 1; }
    else if (t == EV_BASS) { s.b.tf = hz(a) / SR; if (s.b.e < .05f && pv.x.lp[L_BASS][2] <= 60) s.b.f = s.b.tf; s.b.g = (int)((float)b * s.sd * .85f * kn(L_BASS, 1, 1.5f)); s.b.v = (float)c * (1.f / 255.f); s.b.fe = 1.f; pv.pk[L_BASS] = 1; }
    else if (t == EV_STAB) { tune(&s.st); s.st.hold = (int)(SR * .05f * kn(L_CHORD, 1, 2.f)); s.st.v = v * s.g->stab; s.st.fe = 1.f; pv.pk[L_CHORD] = 1; }
    else note(a, (float)b * (1.f / 255.f));
}
static void fz_empty(void);
static void rewind_(void)
{
    int i;
    s.step = 0; s.bar = 0; s.next = 200.f; s.since = 0; pv.step = 0; pv.bar = 0; pv.ci = 0; s.cbar = s.scbar = 0; pv.next_sc = 0; for (i = 0; i < NL; i++) pv.pos[i] = 0;
    for (i = 0; i < NEV; i++) s.ev[i].use = 0;
    pv.solo = 0; s.bar_at = s.now; fz_empty();
}
static void more_default(pd_more_t *x, int song)      /* everything where the song has it */
{
    const song_t *g = &SONG[song]; int l, k;
    memset(x, 0, sizeof *x);
    for (l = 0; l < NL; l++) for (k = 0; k < NLK; k++) x->lp[l][k] = (uint8_t)pd_def(l, k);
    for (k = 0; k < NFX; k++) x->fx[k] = FDEF[k];
    for (k = 0; k < PD_NCH; k++) { x->ch[k][CH_TYPE] = 255; x->ch[k][CH_INV] = (uint8_t)(k % g->n); x->ch[k][CH_LEN] = g->bars; x->sc[k][SC_LEN] = 3; }
    x->type[L_MEL] = g->tone; x->nch = g->n; x->scale = g->scale; x->autop = 1;
}
/* ------------------------------------------------- the knobs' own ways --- */
#define MTMP 4                               /* so many at once, up to eight bars, a value each quarter of a step */
#define MLEN 512
static uint8_t mtmp[MTMP][MLEN] POOL;
static struct { int n, id[MTMP], q0, at; } mr;       /* q0: where in the song the first turn was, at: how far it is filled */
int pd_mot_ok(int id)
{
    int k = id & 31;
    if (id < 0) return 0;
    if (id < MOT_PAR) return k <= LK_CHANCE || (k >= LK_OSC && k < NLX);
    if (id < MOT_FX) { k = id - MOT_PAR; return k == P_DUST || k == P_SWING || k == P_MIST; }
    return id < MOT_FX + NFX;
}
static uint8_t *mot_at(int id) { return id >= MOT_FX ? &pv.x.fx[id - MOT_FX] : id >= MOT_PAR ? (uint8_t *)&pv.par[id - MOT_PAR] : (id & 31) >= LK_OSC ? &pv.os[id >> 5][(id & 31) - LK_OSC] : &pv.x.lp[id >> 5][id & 31]; }
static int mot_lim(int id, int v)
{
    if (id >= MOT_FX) return lim(v, 0, id == MOT_FX + FX_ETIME ? 6 : 100);
    if (id >= MOT_PAR) return lim(v, PMIN[id - MOT_PAR], PMAX[id - MOT_PAR]);
    return lim(v, 0, (id & 31) >= LK_OSC ? 100 : pd_max(id >> 5, id & 31));
}
static float mot_pos(void) { float f = 1.f - s.next / s.sd; f = f < 0 ? 0 : f > .999f ? .999f : f; return 4.f * ((float)(s.step > 0 ? (s.step - 1) & 1023 : 0) + (s.step > 0 ? f : 0)); }      /* in quarters of a step, round eight times eight bars */
static void mot_hand(int id)                 /* before a hand turns it: its way ends here, or is taken from here on */
{
    int i;
    if (!pd_mot_ok(id)) return;
    for (i = 0; i < PD_NMOT; i++) if (pv.mot[i].bars && pv.mot[i].id == id) { pv.mot[i].bars = 0; if (!pv.mrec) pv.mdone = 254; }
    if (!pv.mrec || !pv.on) return;
    for (i = 0; i < mr.n; i++) if (mr.id[i] == id) return;
    if (mr.n >= MTMP) return;
    if (!mr.n) { mr.q0 = (int)mot_pos(); mr.at = 0; }
    if (mr.at < MLEN) memset(mtmp[mr.n], *mot_at(id), (unsigned)mr.at + 1u);
    else return;
    mr.id[mr.n++] = id;
}
static void mot_end(void)
{
    int bars = 1, i, j, t, n = mr.at + 1;
    pv.mrec = 0;
    if (!mr.n) return;
    if (n > MLEN) n = MLEN;
    while (bars < 8 && n > 64 * bars + 8) bars *= 2;     /* a little over a bar is a bar */
    pv.mdone = (uint8_t)bars;
    for (t = 0; t < mr.n; t++) {
        for (i = 0; i < PD_NMOT && pv.mot[i].bars; i++) ;
        if (i == PD_NMOT) { pv.mdone = 255; break; }
        for (j = 0; j < PD_MPT; j++) { int q = (j * bars - mr.q0) & (64 * bars - 1); pv.mot[i].pt[j] = mtmp[t][q < n ? q : n - 1]; }
        pv.mot[i].id = (uint8_t)mr.id[t]; pv.mot[i].bars = (uint8_t)bars;
    }
    mr.n = 0;
}
static void mot_run(void)                    /* every block */
{
    float p = mot_pos(); int i;
    if (!pv.on) return;
    if (pv.mrec && mr.n) {
        int q = ((int)p - mr.q0) & 4095, t;
        if (q > 2048) q = mr.at;             /* never back */
        for (; mr.at < q && mr.at < MLEN - 1; ) { mr.at++; for (t = 0; t < mr.n; t++) mtmp[t][mr.at] = *mot_at(mr.id[t]); }
        for (t = 0; t < mr.n; t++) mtmp[t][mr.at] = *mot_at(mr.id[t]);
        if (q >= MLEN) mot_end();            /* eight bars are all there is room for */
    }
    for (i = 0; i < PD_NMOT; i++) if (pv.mot[i].bars) {
        const pd_way_t *m = &pv.mot[i]; float x = p / (float)m->bars; int j = (int)x; x -= (float)j;
        *mot_at(m->id) = (uint8_t)(int)((float)m->pt[j & 63] * (1.f - x) + (float)m->pt[(j + 1) & 63] * x + .5f);
    }
}
static void mot_check(void)                  /* whatever the flash held */
{
    int i, j;
    for (i = 0; i < PD_NMOT; i++) {
        pd_way_t *m = &pv.mot[i];
        if ((m->bars != 1 && m->bars != 2 && m->bars != 4 && m->bars != 8) || !pd_mot_ok(m->id)) { m->bars = 0; continue; }
        for (j = 0; j < PD_MPT; j++) m->pt[j] = (uint8_t)mot_lim(m->id, m->pt[j]);
    }
}
static void load(int i)
{
    int k;
    s.g = &SONG[i]; pv.song = (uint8_t)i; pv.oct = 0; pv.rec = 0;
    for (k = 0; k < NP; k++) pv.par[k] = s.g->par[k];
    for (k = 0; k < NL; k++) { pv.mute[k] = 0; }
    more_default(&pv.x, i);
    for (k = 0; k < NL; k++) memcpy(pv.os[k], GEN[k][0], NOS);
    pv.wild = 60; s.hn = s.hi = 0;
    for (k = 0; k < PD_NMOT; k++) pv.mot[k].bars = 0;
    mr.n = 0; pv.mrec = 0;
    fresh(s.g->seed);
    rewind_();
}
/* ------------------------------------------------------------ by hand --- */
static int nsteps(int l) { return l == L_MEL ? 64 : l == L_DUST ? 0 : 32; }
static int full(int l, int n)
{
    const pd_pat_t *p = &pv.pat;
    return l == L_KICK ? p->kick[n] : l == L_TICK ? p->hat[n] | p->clap[n] | p->wood[n] : l == L_BASS ? p->bass[n][2] : l == L_CHORD ? p->stab[n] : l == L_MEL ? p->mel[n][1] : 0;
}
static void put(int l, int n, int b)         /* what the brush, 0..10, leaves at step n; b < 0 clears it */
{
    pd_pat_t *p = &pv.pat;
    if (l == L_KICK) p->kick[n] = b < 0 ? 0 : (uint8_t)(75 + 18 * b);
    else if (l == L_TICK) {
        if (b < 0) p->hat[n] = p->clap[n] = p->wood[n] = 0;
        else if (b < 5) p->hat[n] = (uint8_t)(60 + 45 * b);
        else if (b < 8) p->clap[n] = (uint8_t)(90 + 60 * (b - 5));
        else p->wood[n] = (uint8_t)(80 + 60 * (b - 8));
    }
    else if (l == L_BASS) { if (b < 0) p->bass[n][2] = 0; else { p->bass[n][0] = (uint8_t)(SCALE[pv.x.scale][b % 5] + 12 * (b / 5)); p->bass[n][1] = 2; p->bass[n][2] = 220; } }
    else if (l == L_CHORD) p->stab[n] = b < 0 ? 0 : (uint8_t)(100 + 15 * b);
    else if (l == L_MEL) { if (b < 0) p->mel[n][1] = 0; else { p->mel[n][0] = (uint8_t)(b + 1); p->mel[n][1] = 200; } }
}
static void own(int l) { pv.x.mine |= (uint8_t)(1u << l); pv.here[l] = 1; }
static void keep(int l, int b)               /* recording: what was played, at the nearest step */
{
    if (!pv.rec || !pv.on || !nsteps(l)) return;
    put(l, at_step(l, s.step - 1 + (s.next < s.sd * .5f) + 64 * 63), b);
    own(l);
}
static void pad(int l, int b)
{
    s.live = PD_SR * 5;
    if (l == L_KICK) fire(EV_KICK, 75 + 18 * b, 0, 0);
    else if (l == L_TICK) { if (b < 5) fire(EV_HAT, 60 + 45 * b, 0, 0); else if (b < 8) fire(EV_CLAP, 90 + 60 * (b - 5), 0, 0); else fire(EV_WOOD, 80 + 60 * (b - 8), b & 1, 0); }
    else if (l == L_BASS) { int n = pv.par[P_KEY] + root() + SCALE[pv.x.scale][b % 5] + 12 * (b / 5); fire(EV_BASS, 36 + n - (n > 9 ? 12 : 0), 2, 220); }
    else if (l == L_CHORD) { tune(&s.st); s.st.hold = (int)(SR * .06f * kn(L_CHORD, 1, 2.f)); s.st.v = .4f + .06f * (float)b; s.st.fe = .3f + (float)b * .14f; pv.pk[L_CHORD] = 1; }
    else if (l == L_MEL) note(b + 1, .8f);
    else { s.d.b += .4f + .16f * (float)b; s.d.b2 += .3f + .1f * (float)(10 - b); s.pops = PD_SR / 4; pv.pk[L_DUST] = 1; }
    keep(l, b);
}
static void turn(uint8_t *p, int n, int w, int d)   /* a lane of n steps, w bytes each, one step along */
{
    uint8_t t[3]; int i, k;
    for (k = 0; k < w; k++) t[k] = p[(d > 0 ? n - 1 : 0) * w + k];
    if (d > 0) for (i = n * w - 1; i >= w; i--) p[i] = p[i - w];
    else for (i = 0; i < (n - 1) * w; i++) p[i] = p[i + w];
    for (k = 0; k < w; k++) p[(d > 0 ? 0 : n - 1) * w + k] = t[k];
}
static uint8_t harder(int v, int d) { return (uint8_t)(v ? lim(v + d * 12, 20, 255) : 0); }
static void layer(int t, int l, int b)
{
    pd_pat_t *p = &pv.pat;
    int i, n = nsteps(l), d = b < 0 ? -1 : 1, k;
    if (!n) return;
    if (t == C_WIPE) for (i = 0; i < n; i++) put(l, i, -1);
    for (k = b < 0 ? -b : b; t != C_WIPE && k > 0; k--) {
        if (t == C_TURN) {
            if (l == L_KICK) turn(p->kick, 32, 1, d);
            else if (l == L_TICK) { turn(p->hat, 32, 1, d); turn(p->clap, 32, 1, d); turn(p->wood, 32, 1, d); }
            else if (l == L_BASS) turn(p->bass[0], 32, 3, d);
            else if (l == L_CHORD) turn(p->stab, 32, 1, d);
            else turn(p->mel[0], 64, 2, d);
        } else if (t == C_MORE) {
            for (i = 0; i < 200; i++) {      /* anywhere that is empty, or one of those there */
                int q = rn(n);
                if (!full(l, q) == (d > 0)) { put(l, q, d < 0 ? -1 : l == L_KICK ? 3 : l == L_TICK ? rn(3) : l == L_BASS ? rn(4) : l == L_CHORD ? 4 : 2 + rn(8)); break; }
            }
        } else for (i = 0; i < n; i++) {
            if (l == L_KICK) p->kick[i] = harder(p->kick[i], d);
            else if (l == L_TICK) { p->hat[i] = harder(p->hat[i], d); p->clap[i] = harder(p->clap[i], d); p->wood[i] = harder(p->wood[i], d); }
            else if (l == L_CHORD) p->stab[i] = harder(p->stab[i], d);
            else if (l == L_MEL) p->mel[i][0] = (uint8_t)lim(p->mel[i][0] + d, 1, 16);
            else if (p->bass[i][2]) {        /* to the next note of the scale */
                int v = p->bass[i][0];
                do v += d; while (v >= 0 && v <= 24 && v % 12 != SCALE[pv.x.scale][0] && v % 12 != SCALE[pv.x.scale][1] && v % 12 != SCALE[pv.x.scale][2] && v % 12 != SCALE[pv.x.scale][3] && v % 12 != SCALE[pv.x.scale][4]);
                if (v >= 0 && v <= 24) p->bass[i][0] = (uint8_t)v;
            }
        }
    }
    own(l);
}
static void take(pd_pat_t *d, const pd_pat_t *q, int l)   /* one layer of q into d */
{
    if (l == L_KICK) memcpy(d->kick, q->kick, 32);
    else if (l == L_TICK) { memcpy(d->hat, q->hat, 32); memcpy(d->clap, q->clap, 32); memcpy(d->wood, q->wood, 32); }
    else if (l == L_BASS) memcpy(d->bass, q->bass, 96);
    else if (l == L_CHORD) memcpy(d->stab, q->stab, 32);
    else if (l == L_MEL) memcpy(d->mel, q->mel, 128);
}
static void again(int32_t seed, uint32_t which)   /* new patterns for these layers; nobody comes or goes */
{
    static pd_pat_t was;
    uint8_t h[NL], in = s.intro;
    int i;
    was = pv.pat;
    for (i = 0; i < NL; i++) h[i] = pv.here[i];
    fresh(seed);
    for (i = 0; i < NL; i++) { pv.here[i] = h[i]; if (!(which >> i & 1u)) take(&pv.pat, &was, i); }
    s.intro = in;
}
static void more_check(pd_more_t *x)         /* whatever the flash held, nothing out of its range */
{
    int l, k;
    for (l = 0; l < NL; l++) { for (k = 0; k < NLK; k++) x->lp[l][k] = (uint8_t)lim(x->lp[l][k], k == LK_LEN, pd_max(l, k)); x->type[l] %= (uint8_t)pd_types(l); }
    for (k = 0; k < NFX; k++) x->fx[k] = (uint8_t)lim(x->fx[k], 0, k == FX_ETIME ? 6 : 100);
    for (k = 0; k < 8; k++) { x->ch[k][CH_ROOT] = (uint8_t)lim((int8_t)x->ch[k][CH_ROOT], -11, 11); x->ch[k][CH_LEN] = (uint8_t)lim(x->ch[k][CH_LEN], 1, 16); x->sc[k][SC_MUTE] &= 63; x->sc[k][SC_MIST] = (uint8_t)lim(x->sc[k][SC_MIST], 0, 100); x->sc[k][SC_FILT] = (uint8_t)lim(x->sc[k][SC_FILT], 0, 100); x->sc[k][SC_LEN] = (uint8_t)((x->sc[k][SC_LEN] & 128) | lim(x->sc[k][SC_LEN] & 7, 0, 5)); }
    x->nch = (uint8_t)lim(x->nch, 1, PD_NCH); x->scale %= PD_NSCALE; x->cur &= 7; x->mine &= 63; x->autop &= 1; x->chain &= 1;
}
void pd_store_loaded(int bytes)
{
    static pd_hand_t old[PD_NSLOT];
    int i, k, base = (int)(sizeof pd_store - sizeof pd_store.m);
    if (bytes == (int)sizeof pd_store) return;
    if (bytes != base && bytes != base + (int)sizeof old) { memset(&pd_store, 0, sizeof pd_store); return; }
    if (bytes != base) memcpy(old, pd_store.m, sizeof old);
    for (i = 0; i < PD_NSLOT; i++) {
        pd_more_t *x = &pd_store.m[i];
        more_default(x, pd_store.s[i].song % PD_NSONG);
        if (bytes == base) continue;
        for (k = 0; k < NL * 4; k++) x->lp[k / 4][k % 4] = old[i].lp[k / 4][k % 4];
        x->lp[L_CHORD][LK_ECHO] = old[i].lp[L_CHORD][2]; x->lp[L_MEL][LK_ECHO] = old[i].lp[L_MEL][2]; x->lp[L_CHORD][2] = x->lp[L_MEL][2] = 50;   /* the echo moved to a page of its own */
        x->mine = old[i].mine;
    }
}

/* ------------------------------------------------------------- sounds --- */
int pd_type_next(int l, int d)               /* d sounds on from the one that is, past the samples that are not there */
{
    int t = pv.x.type[l], n = pd_types(l), q;
    for (; d; d += d > 0 ? -1 : 1) {
        for (q = t + (d > 0 ? 1 : -1); q >= 0 && q < n && q > pd_own(l) && !pd_smp[q - pd_own(l) - 1].len; q += d > 0 ? 1 : -1) ;
        if (q < 0 || q >= n) break;
        t = q;
    }
    return t;
}
static void hush_layer(int l)                /* a voice of the old kind makes no sense to the new one */
{
    int i;
    if (l == L_KICK) s.o[O_KICK].e = 0;
    if (l == L_TICK) for (i = O_HAT; i <= O_WOOD; i++) s.o[i].e = 0;
    if (l == L_BASS) s.o[O_BASS].e = s.b.e = 0;
    if (l == L_MEL) for (i = 0; i < 6; i++) s.o[O_MEL + i].e = s.m[i].env = 0;
}
static void set_type(int l, int t)
{
    if (t == pv.x.type[l]) return;
    if (gen(l) != (t >= pd_nleg(l)) || smp(l) != (t > pd_own(l))) hush_layer(l);
    if (t > pd_own(l)) { if (!smp(l)) memcpy(pv.os[l], SDEF, NOS); }
    else if (t >= pd_nleg(l) && t < pd_own(l)) memcpy(pv.os[l], GEN[l][t - pd_nleg(l)], NOS);
    else if (t == pd_own(l) && smp(l)) memcpy(pv.os[l], GEN[l][0], NOS);
    pv.x.type[l] = (uint8_t)t;
}
static void hist_put(int l, int i) { s.hist[i & 7].type = pv.x.type[l]; memcpy(s.hist[i & 7].os, pv.os[l], NOS); memcpy(s.hist[i & 7].lp, pv.x.lp[l], 16); }
static void roll(int l)                      /* the dice: one of the oscillator's sounds, or the one that is, bent */
{
    int k, w = pv.wild, near = w < 50 && gen(l) && !smp(l), sp = 4 + w / (near ? 3 : 4);
    uint8_t *o = pv.os[l], *q = pv.x.lp[l];
    if (s.hl != l || !s.hn) { s.hl = l; s.hn = 1; s.hi = 0; hist_put(l, 0); }
    else hist_put(l, s.hi);                  /* what was turned by hand since is kept too */
    set_type(l, near ? pd_own(l) : pd_nleg(l) + rn(PD_NGEN));
    for (k = 0; k < NOS; k++) {
        if (k == 6 && l != L_KICK && rn(100) >= w / 3) continue;       /* a pitch that jumps is a drum's, or a surprise */
        if (k == 4 && o[4] == 0 && (l == L_KICK || l == L_TICK || rn(100) >= w)) continue;
        o[k] = (uint8_t)lim(o[k] + rn(2 * sp + 1) - sp, 0, 100);
        if (rn(300) < w && (k < 2 || k == 2 || k == 3)) o[k] = (uint8_t)rn(k == 3 ? 60 : 101);
    }
    if (l == L_KICK && o[6] < 54) o[6] = 60;
    if (l == L_KICK) o[4] = (uint8_t)lim(o[4], 0, 30);
    if (l == L_DUST) o[5] = 100;
    else o[5] = (uint8_t)lim(o[5], l == L_TICK ? 6 : 20, l == L_TICK ? 48 : 92);
    if (l != L_DUST && o[4] > 20 && o[5] < 40 + o[4] / 2) o[5] = (uint8_t)(40 + o[4] / 2);      /* a slow start needs a sound that lasts */
    q[LK_FILT] = (uint8_t)(rn(100) < w / 2 ? 50 - rn(26) : 50); q[LK_RES] = (uint8_t)(rn(100) < w / 3 ? rn(55) : 0);
    q[LK_DRIVE] = (uint8_t)(rn(100) < w / 3 ? rn(50) : 0);
    q[LK_DEPTH] = 0;
    if (l != L_KICK && rn(100) < w / 3) { q[LK_DEPTH] = (uint8_t)(15 + rn(45)); q[LK_RATE] = (uint8_t)rn(8); q[LK_DEST] = (uint8_t)(rn(4) ? 0 : 3); q[LK_SHAPE] = (uint8_t)rn(4); }
    pv.x.type[l] = (uint8_t)pd_own(l);
    s.hi++; s.hn = s.hi + 1;
    hist_put(l, s.hi);
}
static void history(int l, int d)
{
    int to = s.hi + d;
    if (s.hl != l || !s.hn) return;
    if (to < 0 || to < s.hn - 8) to = s.hn > 8 ? s.hn - 8 : 0;
    if (to > s.hn - 1) to = s.hn - 1;
    if (to == s.hi) return;
    s.hi = to;
    if (gen(l) != (s.hist[to & 7].type >= pd_nleg(l)) || smp(l) != (s.hist[to & 7].type > pd_own(l))) hush_layer(l);
    pv.x.type[l] = s.hist[to & 7].type; memcpy(pv.os[l], s.hist[to & 7].os, NOS); memcpy(pv.x.lp[l], s.hist[to & 7].lp, 16);
}

/* ----------------------------------------------------------- the freeze --- */
static inline float svf(float *z, float x, float k, float a1, float a2, float a3, float hi);
static void coef(float hz_, float res, float *k, float *a1, float *a2, float *a3);
/* What was heard goes round a tape, the middle at half the rate and the sides at a quarter (slower where the tempo needs
 * more tape). Held, the tape stands: the song goes on below, unheard, and what sounds is a piece of the last bar, on
 * the song's own grid; let go, the song is where it would have been. */
#define FZN 50176
static uint8_t fzm[FZN];                     /* the sides lie in pd_recbuf: a sample and a freeze never happen at once */
typedef char fz_sides_fit[FZN / 2 <= PD_SMPB ? 1 : -1];
static struct {
    uint8_t on, div; int w, fill, k; float am, as, sa;      /* on: the tape stands, until it has faded out too */
    float bar, s0, run, t;                   /* on the tape: a bar's length, how far into its bar it stopped, how far the song is now, bars held */
    int n, c; float L, base, ph, rp, sp;     /* the piece: 1 / 2^n of a bar, from base; in it by the clock, and where it reads */
    float xp, x, g, gate, gt, sl[4], lc, z[2][2], fk, a1, a2, a3, hi; int filt; uint32_t rng;
} fz;
static const float FZS[FZ_NSPEED] = {-1.f, .5f, .75f, 1.f, 1.5f, 2.f};
static void fz_empty(void) { if (!fz.on) { fz.fill = 0; fz.k = 0; fz.am = fz.as = fz.sa = 0; } }
static void fz_in(float l, float r)
{
    float q;
    fz.am += l + r; fz.as += l - r;
    if (++fz.k < fz.div) return;
    q = .5f / (float)fz.div; fz.k = 0;
    fzm[fz.w] = enc(fz.am * q); fz.sa += fz.as * q; fz.am = fz.as = 0;
    if (fz.w & 1) { pd_recbuf[fz.w >> 1] = enc(fz.sa * .5f); fz.sa = 0; }
    if (++fz.w >= FZN) fz.w = 0;
    if (fz.fill < FZN) fz.fill++;
}
static float fmod_(float x, float m) { x -= m * (float)(int)(x / m); return x < 0 ? x + m : x; }
static void fz_rd(float p, float *m, float *d)
{
    int i, j; float f;
    while (p < 0) p += (float)FZN;
    while (p >= (float)FZN) p -= (float)FZN;
    i = (int)p; f = p - (float)i; j = i + 1 < FZN ? i + 1 : 0; *m = mulaw[fzm[i]] * (1.f - f) + mulaw[fzm[j]] * f;
    p *= .5f; i = (int)p; f = p - (float)i; j = i + 1 < FZN / 2 ? i + 1 : 0; *d = mulaw[pd_recbuf[i]] * (1.f - f) + mulaw[pd_recbuf[j]] * f;
}
static void fz_jump(void) { fz.xp = fz.base + fz.rp; fz.x = 1.f; }       /* the old place goes on for 2 ms, fading */
static void fz_piece(int n)                  /* the last whole one: shorter than a beat, the one a beat begins with */
{
    float L, d, u, pre = .002f * SR / (float)fz.div; int whole = 1;
    for (;; n++) {
        L = fz.bar / (float)(1 << n);
        if (n >= 5 || L < (float)fz.fill - 4.f) break;
    }
    d = L;
    if (n > 0) { u = n > 2 ? fz.bar * .25f : L; d = fmod_(fz.s0, u); while (d < L) d += u; d += pre; if (d < (float)fz.fill - 4.f) whole = 0; else d = L; }
    fz.n = n; fz.L = L; fz.base = (float)fz.w - d; if (fz.base < 0) fz.base += (float)FZN;
    fz.ph = fmod_(whole ? fz.run - fz.s0 + 2.f * fz.bar : fz.run, L);
    fz.rp = fz.sp < 0 ? L - 1.f - fz.ph : fmod_(fz.ph * fz.sp, L); if (fz.rp < 0) fz.rp = 0;
}
static int fz_want(void)
{
    static const float AT[4] = {1.f, 1.5f, 2.f, 1e9f};
    int k = pv.fzk[FZ_LEN];
    if (k) return k - 1;
    for (k = 0; fz.t >= AT[k]; k++) ;
    return k + 1;
}
static void fz_slow(void)                    /* every 64 samples */
{
    float a = (float)pv.fzk[FZ_ROT] * .01f, o = fz.t * 1.5f * a, f = (float)pv.fzk[FZ_FILT] - 50.f; int c = (int)(fz.t * 16.f);
    fz.sp = FZS[pv.fzk[FZ_SPEED]];
    if (fz_want() != fz.c) { fz.c = fz_want(); fz_jump(); fz_piece(fz.c); }
    o = o > 6.f ? 6.f : o; fz.lc = 1.f - fm_expf(-6.2831853f * 16000.f * fm_exp2f(-o) / SR);
    { static int was; if (c != was) { float p = a * fz.t * .12f; was = c; fz.rng = fz.rng * 1664525u + 1013904223u; fz.gt = (float)(fz.rng >> 8) * (1.f / 16777216.f) < (p > .6f ? .6f : p) ? 0 : 1.f; } }
    fz.filt = f < 0 || f > 0;
    if (fz.filt) { fz.hi = f > 0 ? 1.f : 0; coef(f > 0 ? 20.f * fm_exp2f(f * .172f) : 18000.f * fm_exp2f(f * .15f), .5f, &fz.fk, &fz.a1, &fz.a2, &fz.a3); }
    else fz.z[0][0] = fz.z[0][1] = fz.z[1][0] = fz.z[1][1] = 0;
}
static void fz_hold(int a)
{
    if (!a) { pv.fz = 0; return; }
    if (!pv.on || pv.srec || pv.fz || (!fz.on && fz.fill < 3000)) return;
    fz.run = (float)(s.now - s.bar_at) / (float)fz.div;
    if (!fz.on) { fz.bar = 16.f * s.sd / (float)fz.div; fz.s0 = fmod_(fz.run, fz.bar); fz.g = 0; fz.sl[0] = fz.sl[1] = fz.sl[2] = fz.sl[3] = 0; }
    fz.run = fmod_(fz.run, fz.bar); fz.t = 0; fz.gate = fz.gt = 1.f; fz.on = 1; fz.x = 0; fz.sp = FZS[pv.fzk[FZ_SPEED]]; fz.rng += s.now;
    fz.c = fz_want(); fz_piece(fz.c); fz_slow(); pv.fz = 1;
}
static void fz_out(float *l, float *r, int n)
{
    float st = 1.f / (float)fz.div, m, d, y[2]; int i;
    if ((n & 63) == 0) fz_slow();
    fz.t += st / fz.bar;
    if ((fz.run += st) >= fz.bar) fz.run -= fz.bar;
    fz.ph += st; fz.rp += st * fz.sp;
    if (fz.ph >= fz.L) { fz_jump(); fz.ph -= fz.L; fz.rp = fz.sp < 0 ? fz.L - 1.f : fz.ph * fz.sp; }
    else if (fz.rp >= fz.L) { fz_jump(); fz.rp -= fz.L; }
    if (fz.rp < 0) fz.rp = 0;
    fz_rd(fz.base + fz.rp, &m, &d);
    if (fz.x > 0) { float m2, d2; fz.xp += st * fz.sp; fz_rd(fz.xp, &m2, &d2); m += (m2 - m) * fz.x; d += (d2 - d) * fz.x; fz.x -= 1.f / 88.f; if (fz.x < 0) fz.x = 0; }
    y[0] = m + d; y[1] = m - d; fz.gate += (fz.gt - fz.gate) * .01f;
    for (i = 0; i < 2; i++) {
        fz.sl[2 * i] += fz.lc * (y[i] - fz.sl[2 * i]); fz.sl[2 * i + 1] += fz.lc * (fz.sl[2 * i] - fz.sl[2 * i + 1]); y[i] = fz.sl[2 * i + 1];
        if (fz.filt) y[i] = svf(fz.z[i], y[i], fz.fk, fz.a1, fz.a2, fz.a3, fz.hi);
        y[i] *= fz.gate; y[i] = y[i] > .98f ? .98f : y[i] < -.98f ? -.98f : y[i];
    }
    fz.g += pv.fz ? 1.f / 132.f : -1.f / 220.f;
    if (fz.g > 1.f) fz.g = 1.f;
    if (fz.g <= 0) { fz.g = 0; if (!pv.fz) { fz.on = 0; fz_empty(); } return; }
    *l += (y[0] - *l) * fz.g; *r += (y[1] - *r) * fz.g;
}

static void command(int t, int a, int b)
{
    int i;
    switch (t) {
    case C_PLAY: pv.on = (uint8_t)a; rewind_(); if (a && pv.x.chain) scene_go(0); s.next = 200.f; break;
    case C_PAR: mot_hand(MOT_PAR + a); if (a == P_KEY) pv.par[a] = (uint8_t)lim(pv.par[a] + b, 0, 11); else pv.par[a] = (uint8_t)lim(pv.par[a] + b, PMIN[a], PMAX[a]); break;
    case C_MUTE: pv.mute[a] ^= 1; if (!pv.mute[a]) pv.here[a] = 1; break;
    case C_LOAD: load(a); break;
    case C_SLOT: {
        const pd_slot_t *q = &pd_store.s[a];
        load(q->song % PD_NSONG); pv.pat = q->pat; s.seed = q->seed; pv.oct = (int8_t)lim(q->oct, -2, 1);
        for (i = 0; i < NP; i++) pv.par[i] = (uint8_t)lim(q->par[i], PMIN[i], PMAX[i]);   /* whatever the flash held */
        for (i = 0; i < NL; i++) { pv.mute[i] = q->mute[i] & 1; pv.here[i] = 1; }
        for (i = 0; i < 32; i++) { pv.pat.bass[i][0] %= 25; pv.pat.bass[i][1] %= 9; }
        for (i = 0; i < 64; i++) pv.pat.mel[i][0] %= 17;
        pv.x = pd_store.m[a]; more_check(&pv.x);
        if (pd_osc.gen == pd_store.rsv[0]) for (i = 0; i < NL * NOS; i++) pv.os[i / NOS][i % NOS] = (uint8_t)lim(pd_osc.os[a][i / NOS][i % NOS], 0, 100);
        else for (i = 0; i < NL; i++) if (gen(i) && !smp(i) && pv.x.type[i] < pd_own(i)) memcpy(pv.os[i], GEN[i][pv.x.type[i] - pd_nleg(i)], NOS);
        if (pd_mot.gen == pd_store.rsv[0]) memcpy(pv.mot, pd_mot.m[a], sizeof pv.mot);
        mot_check();
        s.intro = 0;
        break; }
    case C_FRESH: again(a * 65536 + b, ~(uint32_t)pv.x.mine); break;     /* what a hand has made stays */
    case C_ECHO: pv.echo = (uint8_t)a; if (a) { pv.echo_l = (uint8_t)b; if (b == L_CHORD) s.st.fe = 1.f; } break;
    case C_BREAK: pv.brk = (uint8_t)a; if (!a) pv.here[L_KICK] = pv.here[L_BASS] = 1; break;
    case C_REC: pv.rec ^= 1; break;
    case C_CLEAR: layer(C_WIPE, L_MEL, 0); break;
    case C_OCT: pv.oct = (int8_t)lim(pv.oct + a, -2, 1); break;
    case C_KEY:
        s.live = PD_SR * 5; note(a, .8f);
        keep(L_MEL, a - 1);
        break;
    case C_STAB: s.live = PD_SR * 5; tune(&s.st); s.st.hold = (int)(SR * .06f); s.st.v = .8f; s.st.fe = .3f + (float)a * .14f; pv.pk[L_CHORD] = 1; keep(L_CHORD, a); break;
    case C_KNOB:
        i = b & 31; b = (b >> 5) - 128;
        if (i >= LK_OSC && i < NLX) {
            if (!gen(a)) set_type(a, pd_nleg(a));                      /* built in: the first of the oscillator's, to turn */
            if (!smp(a)) pv.x.type[a] = (uint8_t)pd_own(a);
            mot_hand(a * 32 + i);
            pv.os[a][i - LK_OSC] = (uint8_t)lim(pv.os[a][i - LK_OSC] + b, 0, 100);
            break;
        }
        if (i == LK_ROLL) { roll(a); break; }
        if (i == LK_HIST) { history(a, b > 0 ? 1 : -1); break; }
        if (i == LK_WILD) { pv.wild = (uint8_t)lim(pv.wild + b, 0, 100); break; }
        if (i == LK_ROLLP) { if (a != L_DUST) { again(s.nz, 1u << a); pv.x.mine &= (uint8_t)~(1u << a); pv.here[a] = 1; } }
        else if (i == LK_TURN || i == LK_SHIFT || i == LK_MORE) layer(i == LK_TURN ? C_TURN : i == LK_MORE ? C_MORE : C_SHIFT, a, lim(b, -8, 8));
        else if (i < NLK) { mot_hand(a * 32 + i); pv.x.lp[a][i] = (uint8_t)lim(pv.x.lp[a][i] + b, i == LK_LEN, pd_max(a, i)); }
        break;
    case C_TYPE: set_type(a, pd_type_next(a, b)); break;
    case C_TRY: {                            /* a sample by itself, as it is */
        if (!pd_smp[a & 7].len) break;
        s.live = PD_SR * 4; s.trc.d = pd_smp[a & 7].d; s.trc.n = (float)pd_smp[a & 7].len; s.trc.step = 1.f / (float)pd_smp[a & 7].div; s.trc.way = 0;
        s.trc.ka = s.trc.kd = s.trc.kj = 1.f; s.trc.jmp = 0; s.tr.inc = 1.f; s.tr.pos = 0; s.tr.at = 0; s.tr.j = 0; s.tr.e = 1.f; s.tr.v = .6f;
        break; }
    case C_SREC: if (a < 0) { pv.srec = 0; break; } if (fz.on) break; pv.sslot = (uint8_t)(a & 7); s.rsrc = b & 7; s.rdiv = b & 8 ? 4 : 2; s.rn = s.rk = 0; s.ra = 0; pv.srec = pv.on ? 1 : 2; break;
    case C_MREC: if (a) { mr.n = 0; pv.mrec = 1; } else if (pv.mrec) mot_end(); break;
    case C_MCLR: for (i = 0; i < PD_NMOT; i++) pv.mot[i].bars = 0; mr.n = 0; pv.mrec = 0; break;
    case C_FREEZE: fz_hold(a); break;
    case C_FZK: pv.fzk[a & 3] = (uint8_t)lim(pv.fzk[a & 3] + b, 0, (a & 3) == FZ_LEN ? FZ_NLEN - 1 : (a & 3) == FZ_SPEED ? FZ_NSPEED - 1 : 100); break;
    case C_FX: mot_hand(MOT_FX + a); pv.x.fx[a] = (uint8_t)lim(pv.x.fx[a] + b, 0, a == FX_ETIME ? 6 : 100); break;
    case C_CHORD: {
        uint8_t *q = pv.x.ch[a >> 2 & 7]; int f = a & 3;
        if (f == CH_ROOT) { i = (int8_t)q[f] + b; q[f] = (uint8_t)(q[CH_TYPE] == 255 ? lim(i, -11, 11) : lim(i, 0, 11)); }
        else if (f == CH_LEN) { i = q[f]; for (; b > 0 && i < 16; b--) i = i < 4 ? i + 1 : i + 4; for (; b < 0 && i > 1; b++) i = i <= 4 ? i - 1 : i - 4; q[f] = (uint8_t)i; }
        else {
            if (q[CH_TYPE] == 255) { int8_t c[5]; int k = pd_chord(a >> 2, c); q[CH_ROOT] = (uint8_t)((c[0] + 24) % 12); q[CH_TYPE] = (uint8_t)k; q[CH_INV] = 0; if (f == CH_TYPE) b = 0; }
            q[f] = (uint8_t)lim(q[f] + b, 0, f == CH_TYPE ? PD_NTYPE - 1 : 3);
        }
        if ((a >> 2 & 7) != pv.ci || !pv.on) break;
        tune(&s.pd);                         /* the one that sounds changes at once */
        break; }
    case C_NCH: pv.x.nch = (uint8_t)lim(pv.x.nch + b, 1, PD_NCH); if (pv.ci >= pv.x.nch) { pv.ci = 0; s.cbar = 0; } break;
    case C_HEAR: s.live = PD_SR * 5; tune_to(&s.st, a); s.st.hold = (int)(SR * .3f); s.st.v = .7f; s.st.fe = .8f; pv.pk[L_CHORD] = 1; break;
    case C_SCALE: pv.x.scale = (uint8_t)lim(pv.x.scale + b, 0, PD_NSCALE - 1); break;
    case C_SCENE: if (pv.on) pv.next_sc = (uint8_t)((a & 7) + 1); else scene_go(a); break;
    case C_SCLEN: { uint8_t *q = &pv.x.sc[pv.x.cur][SC_LEN]; *q = (uint8_t)(128 | lim((*q & 7) + b, 0, 5)); break; }
    case C_CHAIN: pv.x.chain = (uint8_t)(b > 0); scene_keep(); break;
    case C_AUTO: pv.x.autop ^= 1; if (!pv.x.autop) for (i = 0; i < NL; i++) pv.here[i] = 1; break;
    case C_PAD: pad(a, lim(b, 0, 10)); break;
    case C_STEP: {
        int l = a & 7, br = lim(a >> 3, 0, 10), st = b & 15, n = nsteps(l), on = -1;
        for (i = 0; i < n / 16; i++) if (b >> (4 + i) & 1) { if (on < 0) on = !full(l, i * 16 + st); put(l, i * 16 + st, -1); if (on) put(l, i * 16 + st, br); }
        if (on >= 0) own(l);
        break; }
    case C_AGAIN: again(s.nz, 1u << a); pv.x.mine &= (uint8_t)~(1u << a); pv.here[a] = 1; break;
    case C_WIPE: case C_TURN: case C_MORE: case C_SHIFT: layer(t, a, b); break;
    case C_SOLO: pv.solo = (uint8_t)a; break;
    case C_SNAP: {
        pd_slot_t *q = &pv.shot;
        q->pat = pv.pat; q->seed = s.seed; q->oct = pv.oct; q->song = pv.song;
        for (i = 0; i < NP; i++) q->par[i] = pv.par[i];
        for (i = 0; i < NL; i++) q->mute[i] = pv.mute[i];
        scene_keep(); pv.shot_m = pv.x; memcpy(pv.shot_o, pv.os, sizeof pv.os); memcpy(pd_shot_mot, pv.mot, sizeof pv.mot);
        pv.snap = 1;
        break; }
    }
}
void pd_init(const pd_store_t *st)
{
    memset(&s, 0, sizeof s);
    if (st && st != &pd_store) pd_store = *st;
    { int i; for (i = 0; i < NL; i++) s.lv[i] = 1.f; }
    { int i; for (i = 0; i < 256; i++) { int u = ~i & 255, e = u >> 4 & 7, m = ((u & 15) << 3) + 132; m = (m << e) - 132; mulaw[i] = (float)(u & 128 ? -m : m) * (1.f / 32000.f); } }
    memset(&fz, 0, sizeof fz); fz.div = 2; pv.fz = pv.mrec = pv.mdone = 0; pv.fzk[FZ_LEN] = 0; pv.fzk[FZ_ROT] = 30; pv.fzk[FZ_SPEED] = 3; pv.fzk[FZ_FILT] = 50;
    pv.echo_l = L_CHORD; s.nz = 22222; s.dt = SR * .37f; s.wow = 1.f; s.sd = SR * .125f;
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

static inline float shape(float p, float d, float m, float w)       /* p the phase, d its step, m the FM's push; w 0 sine .. 1 triangle .. 2 saw .. 3 square */
{
    float a = 0, b, q = p + m + 4.f;
    q -= (float)(int)q;
    if (w < 1.f) { a = sn(q); if (w < .01f) return a; }
    b = q < .5f ? 4.f * q - 1.f : 3.f - 4.f * q;
    if (w < 1.f) return a + (b * 1.1f - a) * w;
    if (w < 2.f) { a = b * 1.1f; b = 1.f - 2.f * q; if (q < d) { float t = q / d; b += t + t - t * t - 1.f; } else if (q > 1.f - d) { float t = (q - 1.f) / d; b += t * t + t + t + 1.f; } return a + (b - a) * (w - 1.f); }
    a = 1.f - 2.f * q; if (q < d) { float t = q / d; a += t + t - t * t - 1.f; } else if (q > 1.f - d) { float t = (q - 1.f) / d; a += t * t + t + t + 1.f; }
    b = q < .5f ? .75f : -.75f;
    return a + (b - a) * (w - 2.f);
}
static inline float rd(const oc_t *c, float pos)     /* a sample between two of its bytes */
{
    float x = c->way & 1 ? c->n - 1.f - pos : pos; int i = (int)x, j;
    x -= (float)i; j = i + 1 < (int)c->n ? i + 1 : i;
    return mulaw[c->d[i]] * (1.f - x) + mulaw[c->d[j]] * x;
}
static float voice(ov_t *o, const oc_t *c, float pit, float nz)
{
    float f, y;
    if (o->e < 1e-4f) return 0;
    o->at += c->ka * (1.f - o->at); o->e *= c->kd; o->j *= c->kj;
    f = o->inc * pit * (1.f + c->jmp * o->j);
    if (c->d) {
        if (o->pos >= c->n - 1.f) { if (c->way < 2) { o->e = 0; return 0; } while (o->pos >= c->n - 1.f) o->pos -= c->n - 1.f; }
        y = rd(c, o->pos); o->pos += f * c->step;
    } else {
        if (f > .45f) f = .45f;
        o->q += f * c->ratio; o->q -= (float)(int)o->q; o->p += f; if (o->p >= 1.f) o->p -= 1.f;
        y = shape(o->p, f, c->fm > 0 ? c->fm * (.3f + .7f * o->e) * sn(o->q) : 0, c->w);
        y += (nz * 1.3f - y) * c->nz;
    }
    return y * o->at * o->e * o->v;
}
static void setup(oc_t *c, int l, int slot)          /* a layer's oscillator pages, or its sample, a block at a time */
{
    const uint8_t *k = pv.os[l]; float j = (float)(k[6] - 50) * .02f;
    c->on = 1; c->d = 0;
    c->ka = k[4] ? 1.f - dec(.0012f * fm_exp2f((float)k[4] * .088f)) : 1.f;
    c->kd = k[5] >= 100 ? 1.f : dec(.012f * fm_exp2f((float)k[5] * .085f) * (l == L_BASS ? 1.f : kn(l, 1, l == L_TICK ? 2.f : 1.5f)));
    c->kj = dec(.004f * fm_exp2f((float)k[7] * .065f));
    c->jmp = j > 0 ? fm_exp2f(j * 4.2f) - 1.f : fm_exp2f(j * 2.5f) - 1.f;
    if (l == L_KICK) c->jmp *= kn(l, 2, 1.2f);
    if (slot >= 0) {
        uint32_t n = pd_smp[slot].len; float a, len;
        if (!n) { c->on = 0; return; }
        a = (float)(int)((float)n * (float)k[0] * .0098f); len = ((float)n - a) * (.01f + .0099f * (float)k[1]);
        if (len < 32.f) len = 32.f;
        if (a + len > (float)n) a = (float)n - len;
        c->d = pd_smp[slot].d + (int)a; c->n = (float)(int)len; c->way = k[3] / 34;
        c->step = fm_exp2f((float)(k[2] - 50) * (1.f / 24.f)) / (float)pd_smp[slot].div;
        return;
    }
    c->w = (float)k[0] * .03f; c->fm = (float)(k[1] * k[1]) * .00011f; c->nz = (float)k[3] * .01f;
    if (l != L_KICK && l != L_DUST && l != L_TICK) c->fm *= kn(l, 0, 1.2f);
    c->ratio = RATIO[(k[2] * 16 + 50) / 100];
}

static void chord(group_t *G, const oc_t *oc, float pnz, int wave, float spread, int soft, float cut, float att, float rel, float wow, float *o0, float *o1)
{
    float w = 6.2831853f * cut / SR, f, dm[2], *out[2];
    int c, i;
    *o0 = *o1 = 0;
    if (G->hold > G->was) { G->at = 0; G->e2 = G->j = 1.f; G->pos[0] = G->pos[1] = G->pos[2] = G->pos[3] = 0; }
    G->was = G->hold;
    if (G->hold > 0) { G->hold--; G->was--; G->e += (1.f - G->e) * att; }
    else { G->e *= rel; if (G->e < 1e-4f) { G->e = 0; return; } }
    G->fe *= soft ? .999985f : .99985f;
    f = w * (soft ? .7f + .5f * G->fe : .35f + 1.5f * G->fe);
    if (f > .9f) f = .9f;
    out[0] = o0; out[1] = o1;
    if (oc) {
        if (!oc->on) return;
        G->at += oc->ka * (1.f - G->at); G->j *= oc->kj; wow *= 1.f + oc->jmp * G->j;
        if (!soft) G->e2 *= oc->kd;
        if (oc->d) {                         /* a sample: four notes of it, a little apart from side to side */
            float x[2] = {0, 0}, g = G->at * G->e2 * G->v * (G->hold > 0 ? 1.f : G->e) * .5f;
            for (i = 0; i < 4; i++) {
                if (G->pos[i] >= oc->n - 1.f) { if (oc->way < 2) continue; while (G->pos[i] >= oc->n - 1.f) G->pos[i] -= oc->n - 1.f; }
                { float y = rd(oc, G->pos[i]); x[i & 1] += y; x[~i & 1] += y * .6f; }
                G->pos[i] += G->f[i] * (SR / 261.63f) * oc->step * wow;
            }
            for (c = 0; c < 2; c++) { G->l[c] += f * G->b[c]; G->b[c] += f * (x[c] * .6f - G->l[c] - 1.2f * G->b[c]); *out[c] = G->l[c] * g; }
            return;
        }
    }
    dm[0] = wow * (1.f - spread); dm[1] = wow * (1.f + spread);
    for (c = 0; c < 2; c++) {
        float x = 0, h;
        for (i = 0; i < 4; i++) {            /* band-limited saws, one detuned to each side */
            float d = G->f[i] * dm[c], p = G->p[i * 2 + c] + d, y;
            if (p >= 1.f) p -= 1.f;
            G->p[i * 2 + c] = p;
            if (oc) {
                float z = G->q[i * 2 + c] + d * oc->ratio; z -= (float)(int)z; G->q[i * 2 + c] = z;
                y = shape(p, d, oc->fm > 0 ? oc->fm * (.3f + .7f * G->fe) * sn(z) : 0, oc->w);
                y += (pnz - y) * oc->nz; y *= 1.3f * G->at * G->e2;
            }
            else if (wave < 2) {
                y = 2.f * p - 1.f;
                if (p < d) { float t = p / d; y -= t + t - t * t - 1.f; }
                else if (p > 1.f - d) { float t = (p - 1.f) / d; y -= t * t + t + t + 1.f; }
                if (wave) {                  /* a square: less the same saw half a turn on */
                    float h2 = p < .5f ? p + .5f : p - .5f, z = 2.f * h2 - 1.f;
                    if (h2 < d) { float t = h2 / d; z -= t + t - t * t - 1.f; }
                    else if (h2 > 1.f - d) { float t = (h2 - 1.f) / d; z -= t * t + t + t + 1.f; }
                    y = (y - z) * .7f;
                }
            }
            else if (wave == 2) {            /* four drawbars out of one sine and cosine */
                float s1 = sn(p), s2 = 2.f * s1 * sn(p + .25f), q = s1 * s1;
                y = .8f * s1 + .5f * s2 + .3f * s1 * (3.f - 4.f * q) + .36f * s2 * (1.f - 2.f * q);
            }
            else if (wave == 3) y = 1.2f * sn(p + 1.f + (.06f + .22f * G->fe) * sn(3.f * p));
            else y = 1.5f * (p < .5f ? 4.f * p - 1.f : 3.f - 4.f * p) + noise() * .35f;
            x += y;
        }
        G->l[c] += f * G->b[c];
        h = x * .25f - G->l[c] - (soft ? 1.2f : .75f) * G->b[c];
        G->b[c] += f * h;
        *out[c] = G->l[c] * G->e * G->v;
    }
}

static float tan_(float x) { float z = x * x; return x * (1.f + z * (.3333f + z * (.1333f + z * .06f))); }   /* up to a radian or so */
static void coef(float hz_, float res, float *k, float *a1, float *a2, float *a3)
{
    float g = tan_(3.14159265f * (hz_ < 20.f ? 20.f : hz_ > 14000.f ? 14000.f : hz_) / SR);
    *k = 2.f - 1.9f * res; *a1 = 1.f / (1.f + g * (g + *k)); *a2 = g * *a1; *a3 = g * *a2;
}
static inline float svf(float *z, float x, float k, float a1, float a2, float a3, float hi)   /* low, or high where hi is 1 */
{
    float v3 = x - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3;
    z[0] = 2.f * v1 - z[0] + 1e-15f; z[1] = 2.f * v2 - z[1];
    return hi > 0 ? x - k * v1 - v2 : v2;
}
static void buses(void)                      /* every 64 samples: the LFOs and what they and the knobs make of each layer's way out */
{
    int l;
    for (l = 0; l < NL; l++) {
        const uint8_t *q = pv.x.lp[l];
        float o, dep = (float)q[LK_DEPTH] * .01f, f = (float)q[LK_FILT] - 50.f, p = (float)q[LK_PAN] * .02f - 1.f, ph = s.bus[l].ph + 64.f / ((float)PD_LFO[q[LK_RATE]] * s.sd);
        if (ph >= 1.f) { ph -= (float)(int)ph; s.bus[l].rv = noise(); }
        s.bus[l].ph = ph;
        o = q[LK_SHAPE] == 0 ? sn(ph) : q[LK_SHAPE] == 1 ? (ph < .5f ? 4.f * ph - 1.f : 3.f - 4.f * ph) : q[LK_SHAPE] == 2 ? 1.f - 2.f * ph : s.bus[l].rv;
        s.bus[l].pit = dep > 0 && q[LK_DEST] == 2 ? fm_exp2f(o * dep * dep) : 1.f;
        s.bus[l].vol = dep > 0 && q[LK_DEST] == 1 ? 1.f - dep * (.5f + .5f * o) : 1.f;
        if (dep > 0 && q[LK_DEST] == 3) { p += o * dep; p = p < -1.f ? -1.f : p > 1.f ? 1.f : p; }
        s.bus[l].pl = p > 0 ? 1.f - p : 1.f; s.bus[l].pr = p < 0 ? 1.f + p : 1.f;
        s.bus[l].filt = f < 0 || f > 0 || q[LK_RES] || (dep > 0 && q[LK_DEST] == 0);
        if (s.bus[l].filt) {
            float oc = dep > 0 && q[LK_DEST] == 0 ? o * dep * 3.5f : 0, h = f > 0 ? 20.f * fm_exp2f(f * .172f + oc) : (f < 0 || oc == 0 ? 18000.f * fm_exp2f(f * .15f + oc) : 1800.f * fm_exp2f(oc));
            s.bus[l].hi = f > 0 ? 1.f : 0;
            coef(h, (float)q[LK_RES] * .01f, &s.bus[l].k, &s.bus[l].a1, &s.bus[l].a2, &s.bus[l].a3);
        } else s.bus[l].z[0][0] = s.bus[l].z[0][1] = s.bus[l].z[1][0] = s.bus[l].z[1][1] = 0;
        s.bus[l].dr = q[LK_DRIVE] ? 1.f + (float)(q[LK_DRIVE] * q[LK_DRIVE]) * .0024f : 0;
        s.bus[l].dg = 1.f / (1.f + (float)q[LK_DRIVE] * .035f);
        s.bus[l].on = s.bus[l].filt || q[LK_DRIVE] || q[LK_PAN] != 50 || dep > 0;
    }
    s.mf.on = pv.x.fx[FX_FILT] != 50;
    if (s.mf.on) { float f = (float)pv.x.fx[FX_FILT] - 50.f; s.mf.hi = f > 0 ? 1.f : 0; coef(f > 0 ? 20.f * fm_exp2f(f * .172f) : 18000.f * fm_exp2f(f * .15f), .35f, &s.mf.k, &s.mf.a1, &s.mf.a2, &s.mf.a3); }
    else s.mf.z[0][0] = s.mf.z[0][1] = s.mf.z[1][0] = s.mf.z[1][1] = 0;
}
static inline void way(int l, float *x, float *y)     /* one layer, both sides, through its filter, drive, level and place */
{
    if (s.bus[l].filt) { *x = svf(s.bus[l].z[0], *x, s.bus[l].k, s.bus[l].a1, s.bus[l].a2, s.bus[l].a3, s.bus[l].hi); *y = svf(s.bus[l].z[1], *y, s.bus[l].k, s.bus[l].a1, s.bus[l].a2, s.bus[l].a3, s.bus[l].hi); }
    if (s.bus[l].dr > 0) { *x = sat(*x * 3.f * s.bus[l].dr) * s.bus[l].dg * .5f; *y = sat(*y * 3.f * s.bus[l].dr) * s.bus[l].dg * .5f; }
    *x *= s.bus[l].pl * s.bus[l].vol; *y *= s.bus[l].pr * s.bus[l].vol;
}
void pd_render(float *lr, uint32_t N)
{
    float dust, mist, sd, cut, fb, ds, rs, mlp, klp, d1, d2, sw, kE, kP1, kP2, kC, mE, mM, mB, wE, wM, cE, cB, dE, crk, g, dm, sr1 = 1.f / SR, qn, iq, kT, kS, kD, hB, cF, bH, bG, bR, sR, wD, hI, kn1, dInc, es[NL], v[NL];
    uint32_t n;
    int i;
    const float *T; float mB0, mB2, mS, eS[NL], rS[NL], pS[NL], sp, pump, rw_, eL, rL, md; const float *DT = DTY[pv.x.type[L_DUST] < 5 ? pv.x.type[L_DUST] : 5], *KY = KTY[pv.x.type[L_KICK] < 5 ? pv.x.type[L_KICK] : 0]; const oc_t *cc = gen(L_CHORD) ? &s.oc[L_CHORD] : 0; const int gK = gen(L_KICK), gT = gen(L_TICK), gB = gen(L_BASS), gM = gen(L_MEL), gD = gen(L_DUST); int tT = pv.x.type[L_TICK], tB = pv.x.type[L_BASS], tC = pv.x.type[L_CHORD];
    while (rr != rw) { uint32_t r = rr & 63u; command(ring[r].t, ring[r].a, ring[r].b); rr++; }
    mot_run();
    if (!fz.on) { int q = 2; while (240.f * SR / (float)pv.par[P_BPM] / (float)q > (float)FZN - 200.f) q++; if (q != fz.div) { fz.div = (uint8_t)q; fz_empty(); } }
    if (pv.srec) fz_empty();
    dust = pv.par[P_DUST] * .01f; mist = pv.par[P_MIST] * .01f; sw = pv.par[P_SWING] * .02f;
    s.sd = sd = SR * 15.f / (float)pv.par[P_BPM];
    T = TONE[pv.x.type[L_MEL] < 8 ? pv.x.type[L_MEL] : 0];
    for (i = 0; i < NL; i++) if (gen(i)) setup(&s.oc[i], i, smp(i) ? pv.x.type[i] - pd_own(i) - 1 : -1);
    if (gT) for (i = 0; i < 2; i++) {        /* the clap and the wood: the next samples if they are there, else the same oscillator, longer or purer */
        int q = pv.x.type[L_TICK] - pd_own(L_TICK) + i;
        s.kit[i] = s.oc[L_TICK];
        if (smp(L_TICK)) { if (q < PD_NSMP && pd_smp[q].len) setup(&s.kit[i], L_TICK, q); }
        else if (i == 0) { s.kit[0].nz = .45f + .55f * s.kit[0].nz; s.kit[0].kd = 1.f - (1.f - s.kit[0].kd) * .38f; }
        else { s.kit[1].nz *= .2f; s.kit[1].fm *= .5f; }
    }
    cut = 2600.f * s.g->cut * kn(L_CHORD, 0, 1.8f) * fm_powf(.17f, mist + 1e-6f); fb = pv.echo ? .86f : .34f + .28f * mist; ds = pv.echo && pv.echo_l == L_CHORD ? 1.f : .22f + .25f * mist;
    for (i = 0; i < NL; i++) { v[i] = kv(i, 3); es[i] = pv.echo && pv.echo_l == i ? 1.f : 0.f; }
    /* sends: a layer the song sends already gets more or less of it, the others get some above the middle */
    for (i = 0; i < NL; i++) { float e = (float)pv.x.lp[i][LK_ECHO] * .02f - 1.f, r = (float)pv.x.lp[i][LK_REV] * .02f - 1.f; eS[i] = e > 0 ? e * .8f : 0; rS[i] = r > 0 ? r * .6f : 0; pS[i] = (float)pv.x.lp[i][LK_PUMP] * .02f; }
    es[L_KICK] += eS[L_KICK]; es[L_TICK] += eS[L_TICK]; es[L_BASS] += eS[L_BASS]; es[L_DUST] += eS[L_DUST];
    ds *= kv(L_CHORD, LK_ECHO); if (es[L_CHORD] > 0) ds = 1.f;
    fb += (float)(pv.x.fx[FX_EFB] - 50) * .01f; fb = fb < 0 ? 0 : fb > .97f ? .97f : fb;
    eL = (float)pv.x.fx[FX_ELEVEL] * .02f; rL = (float)pv.x.fx[FX_RLEVEL] * .022f; rw_ = (float)pv.x.fx[FX_RWIDTH] * .02f;
    sp = .0035f * kn(L_CHORD, 2, 2.5f); pump = .62f * (float)pv.x.fx[FX_PUMP] * .02f; pump *= pS[L_KICK]; if (pump > .97f) pump = .97f;   /* the kick's own knob: how hard it pumps the rest */
    md = pv.x.fx[FX_DRIVE] ? 1.f + (float)pv.x.fx[FX_DRIVE] * .06f : 0;
    i = PD_ECHO[pv.x.fx[FX_ETIME]]; s.echo_len = sd * (float)i; while (s.echo_len > (float)(2 * ECHO) * .97f) s.echo_len *= .5f;
    kT = KY[0] * kn(L_KICK, 0, .8f); kS = KY[1] * kn(L_KICK, 2, 1.5f); kD = 1.5f * KY[3] * kn(L_KICK, 2, .7f);
    hB = .62f - (float)(pv.x.lp[L_TICK][0] - 50) * .006f; cF = .16385f * kn(L_TICK, 0, 1.f);
    bH = kn(L_BASS, 0, 2.3f); bG = .002f * kn(L_BASS, 2, -3.5f); bR = dec(.02835f * kn(L_BASS, 1, 1.5f));
    kn1 = kn(L_TICK, 0, 1.f); sR = dec(.09069f * kn(L_CHORD, 1, 2.f)); wD = dust * kv(L_DUST, 2); hI = kv(L_DUST, 1); rs = .12f + .4f * mist; dInc = hz(36 + pv.par[P_KEY]) / SR;
    mlp = 1.f - fm_expf(-6.2831853f * 17000.f * fm_powf(.3f, mist * .6f + dust * .5f + 1e-6f) / SR);
    klp = 1.f - fm_expf(-6.2831853f * 5000.f * fm_powf(.05f, mist + 1e-6f) / SR);
    d1 = 1.f - fm_expf(-6.2831853f * 2300.f * fm_exp2f((float)(pv.x.fx[FX_ETONE] - 50) * .04f) / (SR * .5f)); d2 = 1.f - fm_expf(-6.2831853f * 260.f / (SR * .5f));
    kE = dec(.16f * KY[2] * kn(L_KICK, 1, 1.4f)); kP1 = dec(.016f); kP2 = dec(.07f); kC = dec(.003f); mE = dec(T[5] * kn(L_MEL, 1, 2.f)); mM = dec(T[1] * kn(L_MEL, 0, 1.f)); mB = dec(T[4]);
    wE = dec(.022f * kn(L_TICK, 1, 1.5f)); wM = dec(.01f); cE = dec(.055f * kn(L_TICK, 1, 1.5f)); cB = dec(.003f); dE = dec(.13f * fm_exp2f((float)(pv.x.fx[FX_PTIME] - 50) * .036f));
    crk = (3.f + 42.f * dust * dust) * kn(L_DUST, 0, 2.5f) * DT[0] / SR; g = .8f + .13f * mist + (float)(pv.x.fx[FX_RSIZE] - 50) * .0035f; if (g > .985f) g = .985f;
    dm = (.45f - .22f * mist) * fm_exp2f((float)(pv.x.fx[FX_RTONE] - 50) * .03f); if (dm > .95f) dm = .95f;
    qn = 2048.f * fm_powf(.06f, dust + 1e-6f); iq = 1.f / qn;

    mB0 = T[0] * kn(L_MEL, 0, 1.6f); mB2 = T[2] * kn(L_MEL, 0, 1.6f) * kv(L_MEL, 2); mS = es[L_MEL] > 0 ? 1.f : (.25f + mist * .3f) * kv(L_MEL, LK_ECHO);
    for (n = 0; n < N; n++) {
        float kl, kr, tl, tr, bl, br, ce, cv, nz, duck, kick = 0, hat, clap = 0, wood = 0, bass, a0, a1, b0, b1, cl, cr, ml = 0, mr = 0, dl = 0, dr = 0, el, er, x, y, vl, vr, l, r, o[4], sum = 0, wow, gn;
        s.now++;
        for (i = 0; i < NL; i++) s.lv[i] += (v[i] - s.lv[i]) * .003f;
        if (pv.on && (s.next -= 1.f) <= 0) { tick(); s.next += (s.step & 1) ? sd * sw : sd * (2.f - sw); }
        for (i = 0; i < NEV; i++) if (s.ev[i].use && (int32_t)(s.now - s.ev[i].at) >= 0) { s.ev[i].use = 0; fire(s.ev[i].t, s.ev[i].a, s.ev[i].b, s.ev[i].c); }
        if (s.live > 0) s.live--;
        s.gain += ((pv.on || s.live > 0 ? 1.f : 0.f) - s.gain) * .0004f;
        gn = s.gain;
        if ((n & 63u) == 0) buses();
        if ((n & 15u) == 0) {
            s.wp += 16.f * .55f * sr1; if (s.wp > 1.f) s.wp -= 1.f;
            s.fp += 16.f * 5.3f * sr1; if (s.fp > 1.f) s.fp -= 1.f;
            s.wow = 1.f + wD * (.0045f * sn(s.wp) + .0007f * sn(s.fp));
        }
        wow = s.wow; nz = noise();
        s.duck *= dE; s.dka += 250.f * sr1; duck = pump * MINF(1.f, s.dka) * s.duck;
        for (i = 0; i < NL; i++) { x = i == L_CHORD || i == L_BASS ? pS[i] : i == L_DUST ? .45f * pS[i] : pS[i] - 1.f; s.dk[i] = 1.f - duck * (x < 0 ? 0 : x); if (s.dk[i] < 0) s.dk[i] = 0; }
        duck = 1.f - duck;
        s.brk += ((pv.brk ? 1.f : 0.f) - s.brk) * .00006f;

        if (s.k.e > 1e-4f) {
            s.k.e1 *= kP1; s.k.e2 *= kP2; s.k.e *= kE; s.k.click *= kC; s.k.att += 1500.f * sr1;
            s.k.p += (47.f * kT * s.bus[L_KICK].pit + 125.f * kS * s.k.e1 + 24.f * s.k.e2) * sr1; if (s.k.p > 1.f) s.k.p -= 1.f;
            kick = (sat(sn(s.k.p) * kD) * s.k.e * MINF(1.f, s.k.att) + nz * .12f * kS * KY[4] * s.k.click) * s.k.v;
        }
        if (gK && s.oc[L_KICK].on) kick = sat(voice(&s.o[O_KICK], &s.oc[L_KICK], kT * s.bus[L_KICK].pit, nz) * kD);
        s.k.lp += klp * (kick - s.k.lp); kick = s.k.lp * .64f * s.lv[L_KICK]; kl = kr = kick;
        if (s.bus[L_KICK].on) { way(L_KICK, &kl, &kr); kick = (kl + kr) * .5f; }
        s.h.e *= s.h.d; if (s.h.e < 1e-6f) s.h.e = 0;
        x = nz;
        if (tT == 1) { for (x = 0, i = 0; i < 4; i++) { static const float MF[4] = {.1207f, .1553f, .1837f, .2311f}; s.h.mp[i] += MF[i]; if (s.h.mp[i] > 1.f) s.h.mp[i] -= 1.f; x += s.h.mp[i] < .5f ? .45f : -.45f; } }
        else if (tT == 2) { s.h.lp += .3f * (nz - s.h.lp); x = s.h.lp * 2.2f; }
        else if (tT == 4) { if (++s.h.sc >= 5) { s.h.sc = 0; s.h.sh = nz; } x = s.h.sh; }
        y = x - s.h.x1 + hB * s.h.y1; s.h.x1 = x; s.h.y1 = y; x = y - s.h.x2 + hB * s.h.y2; s.h.x2 = y; s.h.y2 = x;
        if (tT == 3) { s.h.at += (1.f - s.h.at) * .0025f; x *= s.h.at * 2.f; }
        hat = x * s.h.e * s.h.v * .15f * (1.f - mist * .55f) * s.lv[L_TICK];
        if (s.c.e > 1e-4f) {
            s.c.t += sr1; { float cF_ = cF; cF = cF_ * s.bus[L_TICK].pit; if (cF > .5f) cF = .5f; s.c.l += cF * s.c.b; s.c.b += cF * (nz - s.c.l - .7f * s.c.b); cF = cF_; }
            if (s.c.t < .021f) { s.c.b1 *= cB; if (s.c.t - sr1 < .0105f && s.c.t >= .0105f) s.c.b1 = 1.f; clap = s.c.b1; } else { s.c.e *= cE; clap = s.c.e; }
            clap *= s.c.b * s.c.v * .6f * s.lv[L_TICK];
        }
        if (s.w.e > 1e-4f) { s.w.e *= wE; s.w.m *= wM; s.w.p += s.w.inc * s.bus[L_TICK].pit; wood = sn(s.w.p + .17507f * sn(s.w.p * 1.52f) * s.w.m + 1.f) * s.w.e * s.w.v * .2f * s.lv[L_TICK]; }
        if (gT) {
            float z = kn1 * s.bus[L_TICK].pit; if (s.oc[L_TICK].on) hat = voice(&s.o[O_HAT], &s.oc[L_TICK], z, nz) * .2f * (1.f - mist * .55f) * s.lv[L_TICK];
            if (s.kit[0].on) clap = voice(&s.o[O_CLAP], &s.kit[0], z, nz) * .34f * s.lv[L_TICK];
            if (s.kit[1].on) wood = voice(&s.o[O_WOOD], &s.kit[1], z, nz) * .3f * s.lv[L_TICK];
        }
        s.b.f += (s.b.tf - s.b.f) * bG;
        if (s.b.g > 0) { s.b.g--; s.b.e += (1.f - s.b.e) * .006f; } else { s.b.e *= bR; if (s.b.e < 1e-6f) s.b.e = 0; }
        s.b.p += s.b.f * s.bus[L_BASS].pit; if (s.b.p > 1.f) s.b.p -= 1.f;
        hat *= s.dk[L_TICK]; clap *= s.dk[L_TICK]; wood *= s.dk[L_TICK];
        tl = hat * .9f + clap * .6f + wood * .7f; tr = hat * 1.1f + clap * .6f + wood * .5f; ce = 0; cv = 0;
        if (s.bus[L_TICK].on) { way(L_TICK, &tl, &tr); ce = (tl + tr) * .5f; }
        if (tB && s.b.e > 0) {               /* a brighter bass: a wave through a filter that closes */
            float d = s.b.f * s.bus[L_BASS].pit, w, f = d * (2.5f + 14.f * s.b.fe * bH) * 6.28f;
            s.b.fe *= .99985f; s.b.p2 += d * 1.0065f; if (s.b.p2 > 1.f) s.b.p2 -= 1.f;
            w = tB == 2 ? (s.b.p < .5f ? .8f : -.8f) : tB == 3 ? sn(s.b.p + 1.f + .35f * s.b.fe * bH * sn(2.f * s.b.p)) : 1.f - 2.f * s.b.p;
            if (tB == 4) w = (w + 1.f - 2.f * s.b.p2) * .7f;
            if (tB != 3) { if (f > .8f) f = .8f; s.b.l += f * s.b.b; s.b.b += f * (w - s.b.l - .8f * s.b.b); w = s.b.l; }
            bass = sat((w * .8f + .5f * sn(s.b.p)) * 1.2f) * s.b.e * s.b.v * .36f * s.dk[L_BASS] * s.lv[L_BASS];
        } else bass = s.b.e > 0 ? sat((sn(s.b.p) + .22f * bH * sn(2.f * s.b.p) + .06f * bH * sn(3.f * s.b.p)) * 1.2f) * s.b.e * s.b.v * .4f * s.dk[L_BASS] * s.lv[L_BASS] : 0;
        if (gB && s.oc[L_BASS].on) { if (s.b.g <= 0) s.o[O_BASS].e *= bR; bass = sat(voice(&s.o[O_BASS], &s.oc[L_BASS], s.bus[L_BASS].pit, nz) * 1.3f) * .42f * s.dk[L_BASS] * s.lv[L_BASS]; }
        bl = br = bass; if (s.bus[L_BASS].on) { way(L_BASS, &bl, &br); bass = (bl + br) * .5f; }
        chord(&s.st, cc, nz, tC, sp, 0, cut, .02f, sR, wow * s.bus[L_CHORD].pit, &a0, &a1); chord(&s.pd, cc, nz, tC, sp, 1, cut * .75f, .00006f, .99995f, (2.f - wow) * s.bus[L_CHORD].pit, &b0, &b1);
        cl = (a0 * .8f + b0 * .52f) * s.dk[L_CHORD] * s.lv[L_CHORD]; cr = (a1 * .8f + b1 * .52f) * s.dk[L_CHORD] * s.lv[L_CHORD];
        if (s.bus[L_CHORD].on) way(L_CHORD, &cl, &cr);
        for (i = 0; i < 6; i++) {            /* soft two-operator keys */
            mel_t *m = &s.m[i];
            if (m->env > 1e-3f) {
                float in = m->inc * wow * s.bus[L_MEL].pit, q;
                m->env *= mE; m->mod *= mM; m->bell *= mB; m->att += T[7] * sr1;
                m->p += in; if (m->p > 1.f) m->p -= 1.f; m->q += in * T[3]; if (m->q > 1.f) m->q -= 1.f;
                q = mB0 * m->v * m->mod * sn(m->p);
                if (m->bell > 1e-3f) q += mB2 * m->v * m->bell * sn(m->q);
                q = sn(m->p + q + 1.f) * m->env * MINF(1.f, m->att) * m->v * T[6] * s.lv[L_MEL];
                ml += q * (1.f - m->pan); mr += q * m->pan;
            }
        }
        if (gM && s.oc[L_MEL].on) for (i = 0; i < 6; i++) { float q = voice(&s.o[O_MEL + i], &s.oc[L_MEL], wow * s.bus[L_MEL].pit, nz) * .4f * s.lv[L_MEL]; ml += q * (1.f - s.m[i].pan); mr += q * s.m[i].pan; }
        ml *= s.dk[L_MEL]; mr *= s.dk[L_MEL]; if (s.bus[L_MEL].on) way(L_MEL, &ml, &mr);
        if (s.pops > 0) s.pops--;
        if ((pv.on && act(L_DUST)) || s.pops > 0) {          /* crackle, hiss, the bump of a record going round */
            float i1 = 0, i2 = 0, his, bmp;
            if (noise() * .5f + .5f < crk) { float z = noise() * .5f + .5f, z2 = z * z; z = z2 * z2 * z * DT[1]; if (s.nz & 64) i1 = z; else i2 = z; if (z > .3f) pv.pk[L_DUST] = 1; }
            s.d.l += .34f * s.d.b; s.d.b += .34f * (i1 * 5.f - s.d.l - .5f * s.d.b); s.d.l2 += .22f * s.d.b2; s.d.b2 += .22f * (i2 * 6.f - s.d.l2 - .4f * s.d.b2);
            s.d.pink += .09f * (nz - s.d.pink); s.d.hum += .0018f * (noise() - s.d.hum);
            his = (s.d.pink * .035f + nz * .0035f) * dust; bmp = s.d.hum * .25f * dust * (.6f + .4f * (1.f - 2.f * ab(2.f * s.wp - 1.f)));
            his *= hI * DT[2]; bmp *= DT[3];
            if (DT[4] > 0) { s.d.hp += 50.f * sr1; if (s.d.hp > 1.f) s.d.hp -= 1.f; bmp += (sn(s.d.hp) * .02f + sn(3.f * s.d.hp) * .008f) * dust * hI; }
            if (DT[5] > 0) { float f; if ((n & 63u) == 0) s.d.rf = .06f + .05f * sn(s.wp) + .03f * sn(s.fp); f = s.d.rf; s.d.rl += f * s.d.rb; s.d.rb += f * (nz - s.d.rl - .12f * s.d.rb); his += s.d.rb * .02f * dust * hI; }
            dl = s.lv[L_DUST] * ((s.d.b * .7f + s.d.b2 * .25f) * dust + his * 1.6f + bmp) * s.dk[L_DUST];
            dr = s.lv[L_DUST] * ((s.d.b2 * .7f + s.d.b * .25f) * dust + his * 1.3f + bmp) * s.dk[L_DUST];
            if (gD && s.oc[L_DUST].on) {     /* a drone on the key, or a sample going round, the two sides apart */
                ov_t *o = &s.o[O_DUST]; float g = (s.oc[L_DUST].d ? .5f : .09f) * dust * s.dk[L_DUST] * s.lv[L_DUST], z = s.bus[L_DUST].pit * wow;
                if ((n & 63u) == 0) for (i = 0; i < 2; i++) { o[i].e = o[i].v = o[i].at = 1.f; o[i].j = 0; o[i].inc = s.oc[L_DUST].d ? 1.f : dInc * (i ? 1.004f : 1.f); if (s.oc[L_DUST].d && s.oc[L_DUST].way < 2) s.oc[L_DUST].way += 2; }
                if (s.oc[L_DUST].d && o[0].pos == 0 && o[1].pos == 0) o[1].pos = s.oc[L_DUST].n * .37f;
                dl += voice(&o[0], &s.oc[L_DUST], z, nz) * g; dr += voice(&o[1], &s.oc[L_DUST], z, noise()) * g;
            }
            if (s.bus[L_DUST].on) way(L_DUST, &dl, &dr);
        }
        if (s.tr.e > 0) { if (pd_smp[0].len + pd_smp[1].len + pd_smp[2].len + pd_smp[3].len + pd_smp[4].len + pd_smp[5].len + pd_smp[6].len + pd_smp[7].len) { x = voice(&s.tr, &s.trc, 1.f, 0); ml += x; mr += x; } else s.tr.e = 0; }
        /* tape echo, a dotted eighth, at half the rate: its loop has nothing above 2.3 kHz */
        cv = (float)pv.x.lp[L_TICK][LK_ECHO] * .02f;
        x = kick * .5f * es[L_KICK] + (s.bus[L_TICK].on ? ce : hat + clap + wood) * es[L_TICK] + bass * .5f * es[L_BASS];
        s.ei[0] += cl * ds + ml * mS + (s.bus[L_TICK].on ? ce * .3f : wood * .5f) * cv + x + dl * es[L_DUST]; s.ei[1] += cr * ds * .7f + mr * mS + (s.bus[L_TICK].on ? ce : clap) * .15f * cv + x * .7f + dr * es[L_DUST];
        s.half ^= 1;
        if (s.half) {
            float rp, fr; int ri, rj;
            s.dt += (s.echo_len - s.dt) * .0004f;
            rp = (float)s.di - s.dt * .5f * wow; if (rp < 0) rp += (float)ECHO;
            ri = (int)rp; fr = rp - (float)ri; if (ri >= ECHO) ri -= ECHO; rj = ri + 1 < ECHO ? ri + 1 : 0;
            if (rp < 0) rp += (float)ECHO;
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
        cv = (float)pv.x.lp[L_TICK][LK_REV] * .02f;
        x = ((cl + cr) * .4f * (float)pv.x.lp[L_CHORD][LK_REV] * .02f + (ml + mr) * .9f * (float)pv.x.lp[L_MEL][LK_REV] * .02f + (el + er) * .35f) * rs + (s.bus[L_TICK].on ? ce * (.25f + rs) : (hat * .4f + wood) * rs + clap * (.35f + rs)) * cv
            + kick * rS[L_KICK] * .5f + bass * rS[L_BASS] * .5f + (hat + wood) * rS[L_TICK] + (cl + cr) * rS[L_CHORD] * .3f + (ml + mr) * rS[L_MEL] * .5f + (dl + dr) * rS[L_DUST] + 1e-15f;
        for (i = 0; i < 4; i++) { float *q = &apb[i][s.api[i]], z = *q, v = x + z * .6f; *q = v; x = z - v * .6f; if (++s.api[i] >= APN[i]) s.api[i] = 0; }
        for (i = 0; i < 4; i++) { s.lp[i] += dm * (fdb[i][s.fdi[i]] - s.lp[i]); o[i] = s.lp[i] * g; sum += o[i]; }
        sum *= .5f; x *= .5f;
        for (i = 0; i < 4; i++) { fdb[i][s.fdi[i]] = x + o[i] - sum; if (++s.fdi[i] >= FDN[i]) s.fdi[i] = 0; }
        vl = (o[0] - o[2]) * rL * duck; vr = (o[1] - o[3]) * rL * duck;
        x = (vl + vr) * .5f; y = (vl - vr) * .5f * rw_; vl = x + y; vr = x - y;
        /* master: thinner in the break, an old sampler's grain, a soft limit */
        l = cl + ml + dl + el * .8f * eL * duck + vl + tl + bl; r = cr + mr + dr + er * .8f * eL * duck + vr + tr + br;
        s.hp[0] += .035f * (l - s.hp[0]); s.hp[1] += .035f * (r - s.hp[1]); l += kl - s.hp[0] * s.brk; r += kr - s.hp[1] * s.brk;
        if (s.mf.on) { l = svf(s.mf.z[0], l, s.mf.k, s.mf.a1, s.mf.a2, s.mf.a3, s.mf.hi); r = svf(s.mf.z[1], r, s.mf.k, s.mf.a1, s.mf.a2, s.mf.a3, s.mf.hi); }
        if (md > 0) { l = sat(l * md) * (1.f / (.6f + .4f * md)); r = sat(r * md) * (1.f / (.6f + .4f * md)); }
        s.sc += 1.f - .348f * dust;
        if (s.sc >= 1.f) { s.sc -= 1.f; s.sh[0] = (float)(int)(l * qn + (l < 0 ? -.5f : .5f)) * iq; s.sh[1] = (float)(int)(r * qn + (r < 0 ? -.5f : .5f)) * iq; }
        l += (s.sh[0] - l) * dust * .7f; r += (s.sh[1] - r) * dust * .7f;
        s.ml[0] += mlp * (l - s.ml[0]); s.ml[1] += mlp * (r - s.ml[1]);
        if (pv.srec == 2) {                  /* into the buffer, at a half or a quarter of the rate */
            s.ra += s.rsrc == 0 ? (s.ml[0] + s.ml[1]) * .55f : s.rsrc == 1 ? (kl + kr) * .7f : s.rsrc == 2 ? (tl + tr) * 1.2f : s.rsrc == 3 ? (bl + br) * .9f : s.rsrc == 4 ? (cl + cr) * .9f : s.rsrc == 5 ? (ml + mr) * 1.6f : (dl + dr) * 2.f;
            if (++s.rk >= s.rdiv) { pd_recbuf[32 + s.rn++] = enc(sat(s.ra / (float)s.rdiv)); s.rk = 0; s.ra = 0; if (s.rn >= PD_SMPN) { pd_smphead_t h; memset(&h, 0, sizeof h); memcpy(h.magic, "PudaSmp1", 8); h.len = PD_SMPN; h.div = (uint8_t)s.rdiv; memcpy(h.name, "Z P\xC5\xAF" "dy", 7); memcpy(pd_recbuf, &h, sizeof h); pv.srec = 3; } }
        }
        l = sat(s.ml[0] * 1.25f) * .9f; r = sat(s.ml[1] * 1.25f) * .9f;
        if (fz.on) fz_out(&l, &r, (int)n);
        else if (pv.on && !pv.srec) fz_in(l, r);
        lr[2 * n] = l * gn; lr[2 * n + 1] = r * gn;
    }
}
