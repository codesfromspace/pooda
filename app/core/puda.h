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
/* a layer's twenty knobs, five pages of four */
enum { LK_SND, LK_LEVEL = 3, LK_FILT, LK_RES, LK_DRIVE, LK_PAN, LK_RATE, LK_DEPTH, LK_DEST, LK_SHAPE, LK_ECHO, LK_REV, LK_PUMP, LK_CHANCE, LK_TURN, LK_SHIFT, LK_MORE, LK_LEN, NLK,
       LK_OSC = NLK, LK_WAVE = NLK, LK_FM, LK_RATIO, LK_NOISE, LK_ATT, LK_DEC, LK_JUMP, LK_JTIME, NLX,      /* the oscillator's two pages, kept apart (pv.os) */
       LK_ROLL = NLX, LK_WILD, LK_ROLLP, LK_HIST };                                                          /* the dice's page */
#define NOS 8
#define PD_NGEN 10                           /* made of the oscillator, in every layer, after the ones built in */
#define PD_NSMP 8
#define PD_SMPB 32768                        /* a sample's room, its head of 32 bytes too */
#define PD_SMPN (PD_SMPB - 32)
typedef struct { uint8_t magic[8]; uint32_t len; uint8_t div, rsv[3]; char name[16]; } pd_smphead_t;     /* then len bytes of mu-law at 44100 / 2 or / 4 */
extern volatile struct pd_smp { const uint8_t *d; uint32_t len; uint8_t div; char name[17]; } pd_smp[PD_NSMP];
int pd_smp_set(int i, const uint8_t *at);    /* what lies at at, if it is one; 0 there is */
extern uint8_t pd_recbuf[PD_SMPB];           /* what C_SREC took, head and all, once pv.srec is 3 */
int pd_nleg(int l);                          /* a layer's sounds: built in, PD_NGEN of the oscillator, its own, the samples */
int pd_own(int l);
int pd_type_next(int l, int d);
typedef struct { uint8_t gen, rsv[3], os[PD_NSLOT][NL][NOS]; } pd_osc_t;     /* the oscillators of the saved songs: an object of its own */
/* a knob's way, recorded: 64 points along 1, 2, 4 or 8 bars, over and over. id: a layer * 32 + its knob, or MOT_PAR + .., MOT_FX + .. */
#define PD_NMOT 8
#define PD_MPT 64
enum { MOT_PAR = 192, MOT_FX = 200 };
typedef struct { uint8_t id, bars, pt[PD_MPT]; } pd_way_t;                   /* bars 0: none */
typedef struct { uint8_t gen, rsv[3]; pd_way_t m[PD_NSLOT][PD_NMOT]; } pd_mot_t;     /* those of the saved songs: an object of its own */
int pd_mot_ok(int id);                       /* 1: that knob's way can be recorded */
/* the bar that just was, held: its four knobs. FZ_LEN 0 shortens by itself, then a bar, 1/2 .. 1/32 */
enum { FZ_LEN, FZ_ROT, FZ_SPEED, FZ_FILT, NFZ };
#define FZ_NLEN 7
#define FZ_NSPEED 6
enum { FX_ETIME, FX_EFB, FX_ETONE, FX_ELEVEL, FX_RSIZE, FX_RTONE, FX_RLEVEL, FX_RWIDTH, FX_PUMP, FX_PTIME, FX_FILT, FX_DRIVE, NFX };
enum { CH_ROOT, CH_TYPE, CH_INV, CH_LEN };   /* CH_TYPE 255: as the song wrote it, CH_INV then says which of its chords */
enum { SC_MUTE, SC_MIST, SC_FILT, SC_LEN };  /* SC_LEN: 1, 2, 4 .. 32 bars; bit 7: this scene is in use */
#define PD_NCH 8
#define PD_NSC 8
#define PD_NTYPE 13
#define PD_NSCALE 6
typedef struct {                             /* all that a song has besides its pattern; saved as it is */
    uint8_t lp[NL][NLK], type[NL], mine, autop, fx[NFX], ch[PD_NCH][4], nch, sc[PD_NSC][4], cur, chain, scale;
} pd_more_t;
typedef struct { uint8_t lp[NL][4], mine, rsv[3]; } pd_hand_t;   /* what 0.3 had in its place */
/* 0.1 and 0.2 stored this without m, 0.3 with a pd_hand_t for each: what they saved still loads (pd_store_loaded) */
typedef struct { uint8_t n, sel, rsv[2]; pd_slot_t s[PD_NSLOT]; pd_more_t m[PD_NSLOT]; } pd_store_t;
void pd_store_loaded(int bytes);             /* after reading it from the flash: what came, < 0 for nothing */

/* sound: commands go through a ring, so the main loop never touches what the audio interrupt works on */
enum { C_PLAY, C_PAR, C_MUTE, C_LOAD, C_SLOT, C_FRESH, C_ECHO, C_BREAK, C_REC, C_CLEAR, C_OCT, C_KEY, C_STAB, C_SNAP,
       /* one layer: a its number */
       C_KNOB,                               /* b: knob + 32 * (turn + 128) */
       C_TYPE,                               /* b: turn */
       C_PAD,                                /* b: brush 0..10, heard at once, and kept while recording */
       C_STEP,                               /* a + 8 * brush; b: step + 16 * the bars it goes to, a bit each */
       C_WIPE, C_AGAIN,                      /* empty; a new pattern from the machine, which may change it again */
       C_TURN, C_MORE, C_SHIFT,              /* b: steps along; notes more or fewer; notes up, or harder */
       C_SOLO,                               /* a: layer + 1, 0 off */
       /* the whole */
       C_FX, C_CHORD, C_NCH, C_HEAR, C_SCALE,   /* a: which, b: turn; a chord's field: slot * 4 + field; heard: a slot */
       C_SCENE, C_SCLEN, C_CHAIN, C_AUTO,
       C_TRY,                                /* a: a sample, heard */
       C_MREC, C_MCLR,                       /* a: 1 what the knobs do from now on is taken, 0 it goes round; none of it any more */
       C_FREEZE, C_FZK,                      /* a: 1 hold, 0 let go; a: one of its knobs, b: turn */
       C_SREC, C_NCMD };                     /* a: slot, -1 stops; b: what (0 all, 1.. a layer) + 8 where at a quarter of the rate */
void pd_init(const pd_store_t *s);
void pd_render(float *lr, uint32_t n);       /* n <= 256 */
void pd_send(int cmd, int a, int b);
void pd_hush(void);
extern const char *const pd_song_name[PD_NSONG];
int pd_max(int l, int k);                    /* a layer's knob: the most, and where it starts */
int pd_def(int l, int k);
int pd_types(int l);                         /* how many kinds of sound it has */
int pd_chord(int slot, int8_t *out);         /* the bass root and four notes, from the key; answers which type it is */
extern const int8_t PD_SCALE[PD_NSCALE][5];
extern const uint8_t PD_LFO[9], PD_ECHO[7]; /* steps */

typedef struct {                             /* what the screen reads; single bytes and words, written by the sound */
    volatile uint8_t on, rec, song, step, ci, echo, echo_l, brk, snap, solo, next_sc, pos[NL];
    pd_more_t x;
    uint8_t os[NL][NOS];
    volatile uint8_t srec, sslot, wild;      /* srec: 0 nothing, 1 waits for the bar, 2 takes, 3 there it is */
    volatile uint8_t par[NP], mute[NL], here[NL], pk[NL], lit;
    volatile uint32_t bar;
    volatile int8_t oct;
    pd_pat_t pat;
    pd_more_t shot_m;
    uint8_t shot_o[NL][NOS];
    pd_way_t mot[PD_NMOT];
    volatile uint8_t mrec, mdone, fz, fzk[NFZ];      /* mdone: the bars of what was just taken, 255 there was no room */
    pd_slot_t shot;                          /* C_SNAP's copy; whole once snap is 1 */
} pd_view_t;
extern pd_view_t pv;
extern pd_store_t pd_store;
extern pd_osc_t pd_osc;
extern pd_mot_t pd_mot;
extern pd_way_t pd_shot_mot[PD_NMOT];        /* C_SNAP's */

/* panel, in plat.h's order */
enum { K_FX, K_SEL, K_ENV, K_LFO, K_EDIT, K_GLO, K_HOME, K_SAVE, K_ARP, K_SEQ, K_PLAY, K_REC, K_OCTDN, K_OCTUP, K_NB };
enum { E_SELECT, E_ALGO, E_PRESET, E_K1, E_K2, E_K3, E_K4, E_N };
void pu_init(void);
void pu_button(int b, int down, uint32_t ms);
void pu_key(int k);
void pu_enc(int e, int d, uint32_t ms);
void pu_tick(uint32_t ms);
int pu_want_smp(void);                       /* s + 1 once: store pd_recbuf as sample s; -(s + 1): empty it; 0 nothing. Then pu_smp_done */
void pu_smp_done(int ok);
int pu_want_save(void);                      /* 1 once: store pd_store, then pu_saved */
void pu_saved(int ok);
void pu_say(const char *a);
uint32_t pu_lit_buttons(void);
uint32_t pu_lit_keys(void);
int pu_sel(void);
enum { PG_MAIN = -1, PG_ALL = NL };
int pu_page(void);                           /* the layer in hand, PG_ALL the whole, PG_MAIN */
int pu_bank(void);
const char *pu_enc_label(int e);             /* what an encoder does now, and its value; the last answer only */
const char *pu_enc_value(int e);
const char *pu_btn_label(int b);
/* the screen in three parts, 240 wide, RGB565 high byte first. head and foot answer 0 when nothing changed */
#define PU_HEAD 22
#define PU_SCENE 192
#define PU_FOOT 26
int pu_head(uint16_t *px, int all);
void pu_scene(uint16_t *px);
int pu_foot(uint16_t *px, int all);
