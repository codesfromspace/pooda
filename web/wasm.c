/* SPDX-License-Identifier: MPL-2.0
 * The same core as on the FM-1, for the browser: one block of sound, one screen, the panel. Built by web/build.sh */
#define PD_FM1
#include "../app/core/sound.c"
#undef POOL
#undef W
#include "../app/core/panel.c"
#define X(n) __attribute__((export_name(#n))) n
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *q, unsigned n) { unsigned char *p = d; const unsigned char *z = q; while (n--) *p++ = *z++; return d; }
static float lr[512]; static uint16_t scr[240 * 240];
float *X(w_audio)(int n) { pd_render(lr, (uint32_t)n); return lr; }
uint16_t *X(w_screen)(int all) { pu_head(scr, all); pu_scene(scr + 240 * PU_HEAD); pu_foot(scr + 240 * (PU_HEAD + PU_SCENE), all); return scr; }
pd_store_t *X(w_store)(void) { return &pd_store; }
int X(w_store_size)(void) { return (int)sizeof pd_store; }
void X(w_start)(int bytes) { pd_store_loaded(bytes); pd_init(&pd_store); pu_init(); }
void X(w_button)(int b, int down, int ms) { pu_button(b, down, (uint32_t)ms); }
void X(w_key)(int k) { pu_key(k); }
void X(w_enc)(int e, int d, int ms) { pu_enc(e, d, (uint32_t)ms); }
int X(w_tick)(int ms) { pu_tick((uint32_t)ms); if (pu_want_save()) { pu_saved(1); return 1; } return 0; }
uint32_t X(w_lit_buttons)(void) { return pu_lit_buttons(); }
uint32_t X(w_lit_keys)(void) { return pu_lit_keys(); }
int X(w_page)(void) { return pu_page(); }
const char *X(w_name)(int i) { return i < E_N ? pu_enc_label(i) : i < 2 * E_N ? pu_enc_value(i - E_N) : pu_btn_label(i - 2 * E_N); }
int X(w_on)(void) { return pv.on; }
