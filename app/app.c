/* SPDX-License-Identifier: MPL-2.0
 * Puda on the FM-1: the instrument (core/, no hardware in it) wired to fm1-base's screen, panel, sound and flash.
 * Part of the unity build, after the platform: gfx.c is in scope. */
#include "core/puda.h"

/* the core's panel names are in plat.h's order */
typedef char same_buttons[(int)K_NB == (int)NB && (int)K_PLAY == (int)B_PLAY && (int)K_OCTUP == (int)B_OCTUP ? 1 : -1];
typedef char same_encoders[(int)E_N == (int)NE && (int)E_K4 == (int)EN_K4 ? 1 : -1];
typedef char store_fits[sizeof(pd_store_t) <= 3900u ? 1 : -1];   /* one 4 KiB sector with its header */

/* ------------------------------------------------------------- samples --- */
static uint8_t smp_head[32];                 /* written last: until it is there the slot is empty */
static int smp_empty(uint32_t i) { pd_smp[i].len = 0; return plat_data_erase(SMP_FLASH + i * PD_SMPB); }
static int smp_put(uint32_t i, uint32_t off, const uint8_t *p, uint32_t n)   /* in order, from 0; the first sector is erased already */
{
    static uint8_t b[256];
    while (n) {
        uint32_t m = 256u - (off & 255u), k, at = SMP_FLASH + i * PD_SMPB + off;
        if (m > n) m = n;
        if (off && !(off & 4095u) && plat_data_erase(at)) return -1;
        for (k = 0; k < m; k++) { b[k] = p[k]; if (off + k < 32u) { smp_head[off + k] = p[k]; b[k] = 0xFF; } }
        if (plat_data_write(at, b, m)) return -1;
        off += m; p += m; n -= m;
    }
    return 0;
}
static int smp_done(uint32_t i)
{
    const uint8_t *at = plat_data(SMP_FLASH + i * PD_SMPB);
    if (plat_data_write(SMP_FLASH + i * PD_SMPB, smp_head, 32)) return -1;
    return pd_smp_set((int)i, at);
}
uint32_t app_file_count(void) { return PD_NSMP; }
int app_file(uint32_t i, plat_file_info_t *f)
{
    static char name[8] = "sampl1";
    if (i >= PD_NSMP) return -1;
    name[5] = (char)('1' + i);
    f->name = name; f->kind = PLAT_FK_SAMPLE; f->flags = PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE;
    f->size = pd_smp[i].len ? pd_smp[i].len + 32u : 0; f->room = PD_SMPB;
    return 0;
}
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n) { const uint8_t *q = plat_data(SMP_FLASH + i * PD_SMPB + off); if (!q) return -1; memcpy(dst, q, n); return 0; }
int app_file_begin(uint32_t i, uint32_t size) { return size < 96u || size > PD_SMPB ? -1 : smp_empty(i); }
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n) { return smp_put(i, off, src, n); }
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc) { (void)size; (void)crc; return smp_done(i); }
int app_file_delete(uint32_t i) { return smp_empty(i); }
int app_file_busy(void) { return pv.on || pv.srec; }

void app_init(void)
{
    int i;
    if (plat_store_load(OBJ_OSC, &pd_osc, sizeof pd_osc) != (int)sizeof pd_osc)
        memset(&pd_osc, 0, sizeof pd_osc);
    if (plat_store_load(OBJ_MOT, &pd_mot, sizeof pd_mot) != (int)sizeof pd_mot)
        memset(&pd_mot, 0, sizeof pd_mot);
    for (i = 0; i < PD_NSMP; i++)
        pd_smp_set(i, plat_data(SMP_FLASH + (uint32_t)i * PD_SMPB));
    pd_store_loaded(plat_store_load(OBJ_SETTINGS, &pd_store, sizeof pd_store));
    pd_init(&pd_store);
    pu_init();
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float buf[2u * APP_BLOCK];
    static float gain;                       /* glides to MASTER, so turning it does not click */
    float want = (float)master_q12 * (8300000.0f / 4096.0f);
    uint32_t i, pkt;
    int port;
    while (plat_midi_in(&pkt, &port))        /* nothing listens to MIDI yet: the queue is kept empty */
        ;
    while (n) {
        uint32_t m = n < APP_BLOCK ? n : APP_BLOCK;
        pd_render(buf, m);
        for (i = 0; i < m; i++) {
            gain += (want - gain) * 0.004f;
            lr[2u * i] = (int32_t)(buf[2u * i] * gain);
            lr[2u * i + 1u] = (int32_t)(buf[2u * i + 1u] * gain);
        }
        lr += 2u * m;
        n -= m;
    }
}
void app_panic(void) { pd_hush(); }
void app_say(const char *a, const char *b) { pu_say(a && *a ? a : b ? b : ""); }

static struct { uint32_t keys, buttons; } held;
static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), ms = plat_ms(), i;
    for (i = 0; i < NB; i++)
        if ((btn ^ held.buttons) & 1u << i)
            pu_button((int)i, (int)(btn >> i & 1u), ms);
    for (i = 0; i < NKEYS; i++)
        if (keys & ~held.keys & 1u << i)
            pu_key((int)i);
    for (i = 0; i < NE; i++)
        pu_enc((int)i, (int)plat_enc((int)i), ms);
    held.keys = keys;
    held.buttons = btn;
    pu_tick(ms);
    if (pu_want_save())
        pu_saved(plat_store_save(OBJ_OSC, &pd_osc, sizeof pd_osc) == 0 && plat_store_save(OBJ_MOT, &pd_mot, sizeof pd_mot) == 0 && plat_store_save(OBJ_SETTINGS, &pd_store, sizeof pd_store) == 0);
    {                                        /* a sample the panel asks for: a sector a pass, so the screen goes on */
        static int slot, off;
        if (!slot) { slot = pu_want_smp(); off = -1; }
        if (slot < 0) { pu_smp_done(smp_empty((uint32_t)-slot - 1u) == 0); slot = 0; }
        else if (slot > 0) {
            uint32_t i = (uint32_t)slot - 1u;
            if (off < 0) { off = 0; if (smp_empty(i)) off = -2; }
            else if (off < (int)PD_SMPB) { off = smp_put(i, (uint32_t)off, pd_recbuf + off, 4096u) ? -2 : off + 4096; }
            else { off = -2; if (!smp_done(i)) { pu_smp_done(1); slot = 0; } }
            if (off == -2 && slot) { pu_smp_done(0); slot = 0; }
        }
    }
    plat_glow(1);
    plat_leds(btn | pu_lit_buttons(), keys | pu_lit_keys());
}
void app_input_only(void) { input(); }

static void draw(int all)
{
    cv_begin(240, PU_HEAD, C_BLACK);
    if (pu_head(cv_px, all)) cv_blit(0, 0);
    cv_begin(240, PU_FOOT, C_BLACK);
    if (pu_foot(cv_px, all)) cv_blit(0, PU_HEAD + PU_SCENE);
    cv_begin(240, PU_SCENE, C_BLACK);
    pu_scene(cv_px);
    cv_blit(0, PU_HEAD);
}
void app_ui_init(void) { draw(1); }
void app_frame(void) { input(); draw(0); }

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)   /* the simulator's checks */
{
    if (!strcmp(what, "sel")) *got = pu_sel();
    else if (!strcmp(what, "playing")) *got = pv.on;
    else if (!strcmp(what, "bpm")) *got = pv.par[P_BPM];
    else if (!strcmp(what, "mist")) *got = pv.par[P_MIST];
    else if (!strcmp(what, "mutes")) *got = pv.mute[0] | pv.mute[1] << 1 | pv.mute[2] << 2 | pv.mute[3] << 3 | pv.mute[4] << 4 | pv.mute[5] << 5;
    else if (!strcmp(what, "rec")) *got = pv.rec;
    else if (!strcmp(what, "bar")) *got = (int)pv.bar;
    else if (!strcmp(what, "echo")) *got = pv.echo;
    else if (!strcmp(what, "brk")) *got = pv.brk;
    else if (!strcmp(what, "page")) *got = pu_page();
    else if (!strcmp(what, "mine")) *got = pv.x.mine;
    else if (!strcmp(what, "solo")) *got = pv.solo;
    else if (!strcmp(what, "echolayer")) *got = pv.echo ? pv.echo_l : -1;
    else if (!strcmp(what, "kickpitch")) *got = pv.x.lp[L_KICK][0];
    else if (!strcmp(what, "kicks")) { int i; for (*got = i = 0; i < 32; i++) *got += pv.pat.kick[i] != 0; }
    else if (!strcmp(what, "bank")) *got = pu_bank();
    else if (!strcmp(what, "type")) *got = pu_page() >= 0 && pu_page() < NL ? pv.x.type[pu_page()] : -1;
    else if (!strcmp(what, "auto")) *got = pv.x.autop;
    else if (!strcmp(what, "nch")) *got = pv.x.nch;
    else if (!strcmp(what, "chordtype")) { int8_t c[5]; *got = pd_chord(0, c); }
    else if (!strcmp(what, "chordroot")) { int8_t c[5]; pd_chord(0, c); *got = c[0]; }
    else if (!strcmp(what, "scene")) *got = pv.x.cur;
    else if (!strcmp(what, "chain")) *got = pv.x.chain;
    else if (!strcmp(what, "kickfilter")) *got = pv.x.lp[L_KICK][LK_FILT];
    else if (!strcmp(what, "kicklen")) *got = pv.x.lp[L_KICK][LK_LEN];
    else if (!strcmp(what, "etime")) *got = pv.x.fx[FX_ETIME];
    else if (!strcmp(what, "frozen")) *got = pv.fz;
    else if (!strcmp(what, "ways")) { int i; for (*got = i = 0; i < PD_NMOT; i++) *got += pv.mot[i].bars != 0; }
    else if (!strcmp(what, "way1")) *got = pv.mot[0].bars;
    else if (!strcmp(what, "smp1")) *got = (int)pd_smp[0].len;
    else if (!strcmp(what, "smp3")) *got = (int)pd_smp[2].len;
    else if (!strcmp(what, "wave")) *got = pv.os[pu_page() >= 0 && pu_page() < NL ? pu_page() : 0][0];
    else if (!strcmp(what, "slots")) *got = pd_store.n;
    else if (!strcmp(what, "notes")) { int i; for (*got = i = 0; i < 64; i++) *got += pv.pat.mel[i][1] != 0; }
    else return 0;
    return 1;
}
#endif
