/* SPDX-License-Identifier: MPL-2.0
 * Puda: a dusty, swinging house machine that plays by itself. No hardware in here. */
#pragma once
#include <stdint.h>
#if __has_include(<string.h>)
#include <string.h>
#else                                        /* the FM-1 build has these two and no string.h */
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
#endif
#define PD_SR 44100
#define PD_NSONG 24
#define PD_NSLOT 6
enum { L_KICK, L_TICK, L_BASS, L_CHORD, L_MEL, L_DUST, NL };
enum { P_BPM, P_KEY, P_DUST, P_SWING, P_MIST, P_MEM, NP };

typedef struct {                             /* velocities 0..255, 0 is nothing */
    uint8_t kick[32], hat[32], clap[32], wood[32], stab[32];
    uint8_t bass[32][3];                     /* semitones from the root, length in steps, velocity */
    uint8_t mel[64][2];                      /* scale degree, velocity */
} pd_pat_t;
typedef struct {
    pd_pat_t pat;
    uint8_t par[NP], mute[NL], song;
    int8_t oct;
    uint32_t seed;
} pd_slot_t;
typedef struct { uint8_t lp[NL][4], mine, rsv[3]; } pd_hand_t;   /* each layer's four knobs, 50 is as written; the layers a hand has changed */
/* 0.1 and 0.2 stored this without h: it stays at the end, so what they saved still loads (pd_store_loaded) */
typedef struct { uint8_t n, sel, rsv[2]; pd_slot_t s[PD_NSLOT]; pd_hand_t h[PD_NSLOT]; } pd_store_t;
void pd_store_loaded(int bytes);             /* after reading it from the flash: what came, < 0 for nothing */

/* sound: commands go through a ring, so the main loop never touches what the audio interrupt works on */
enum { C_PLAY, C_PAR, C_MUTE, C_LOAD, C_SLOT, C_FRESH, C_ECHO, C_BREAK, C_REC, C_CLEAR, C_OCT, C_KEY, C_STAB, C_SNAP,
       /* one layer: a its number */
       C_KNOB,                               /* b: knob + 8 * (turn + 64) */
       C_PAD,                                /* b: brush 0..10, heard at once, and kept while recording */
       C_STEP,                               /* a + 8 * brush; b: step + 16 * the bars it goes to, a bit each */
       C_WIPE, C_AGAIN,                      /* empty; a new pattern from the machine, which may change it again */
       C_TURN, C_MORE, C_SHIFT,              /* b: steps along; notes more or fewer; notes up, or harder */
       C_SOLO };                             /* a: layer + 1, 0 off */
void pd_init(const pd_store_t *s);
void pd_render(float *lr, uint32_t n);       /* n <= 256 */
void pd_send(int cmd, int a, int b);
void pd_hush(void);
extern const char *const pd_song_name[PD_NSONG];
int pd_scale(int song);

typedef struct {                             /* what the screen reads; single bytes and words, written by the sound */
    volatile uint8_t on, rec, song, step, ci, echo, echo_l, brk, snap, solo, mine;
    volatile uint8_t lp[NL][4];
    volatile uint8_t par[NP], mute[NL], here[NL], pk[NL], lit;
    volatile uint32_t bar;
    volatile int8_t oct;
    pd_pat_t pat;
    pd_hand_t shot_h;
    pd_slot_t shot;                          /* C_SNAP's copy; whole once snap is 1 */
} pd_view_t;
extern pd_view_t pv;
extern pd_store_t pd_store;

/* panel, in plat.h's order */
enum { K_FX, K_SEL, K_ENV, K_LFO, K_EDIT, K_GLO, K_HOME, K_SAVE, K_ARP, K_SEQ, K_PLAY, K_REC, K_OCTDN, K_OCTUP, K_NB };
enum { E_SELECT, E_ALGO, E_PRESET, E_K1, E_K2, E_K3, E_K4, E_N };
void pu_init(void);
void pu_button(int b, int down, uint32_t ms);
void pu_key(int k);
void pu_enc(int e, int d, uint32_t ms);
void pu_tick(uint32_t ms);
int pu_want_save(void);                      /* 1 once: store pd_store, then pu_saved */
void pu_saved(int ok);
void pu_say(const char *a);
uint32_t pu_lit_buttons(void);
uint32_t pu_lit_keys(void);
int pu_sel(void);
int pu_page(void);                           /* the layer in hand, -1 for none */
/* the screen in three parts, 240 wide, RGB565 high byte first. head and foot answer 0 when nothing changed */
#define PU_HEAD 22
#define PU_SCENE 192
#define PU_FOOT 26
int pu_head(uint16_t *px, int all);
void pu_scene(uint16_t *px);
int pu_foot(uint16_t *px, int all);
