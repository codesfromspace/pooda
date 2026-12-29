/* Everything the screen says about a control fits on it. */
#include "../app/core/sound.c"
#undef POOL
#include "../app/core/panel.c"
#include <stdio.h>
static int bad;
static void fits(const pd_font_t *f, const char *s, int w, const char *what) { if (width(f, s) > w) { printf("  too wide (%d of %d), %s: %s\n", width(f, s), w, what, s); bad++; } }
int main(void)
{
    static float lr[512]; int pg, bk, e, i, n = 0;
    pd_init(0); pu_init(); pd_render(lr, 256);
    for (pg = PG_MAIN; pg <= PG_ALL; pg++) for (bk = 0; bk < (pg == PG_MAIN ? 1 : pg == PG_ALL ? NBANK : NZ); bk++) {
        u.open = pg; u.bank[pg == PG_ALL] = bk;
        for (e = 0; e < E_N; e++) { n++; fits(&F_head, pu_enc_label(e), e < E_K1 ? 112 : 160, "label"); if (e >= E_K1) fits(&F_small, pu_enc_label(e), 59, "foot"); fits(&F_small, about(e), 228, "about"); }
        for (e = 0; e < K_NB; e++) { n++; if (e < 12) fits(&F_small, pu_btn_label(e), 40, "button"); fits(&F_small, about(E_N + e), 228, "about"); }
    }
    pv.fz = 1; for (e = 0; e < 4; e++) { n++; fits(&F_small, kname(e), 59, "foot"); fits(&F_small, about(E_K1 + e), 228, "about"); for (i = 0; i < 7; i++) { int lo, hi, mid; char b[32]; pv.fzk[e] = (uint8_t)(e == 3 ? i * 16 : i < 6 || !e ? i : 5); value(e, &lo, &hi, &mid, b); fits(&F_head, b, 206, "value"); } } pv.fz = 0;
    pd_smp[0].len = 100; for (e = 0; e < NL; e++) { pv.x.type[e] = (uint8_t)(pd_own(e) + 1); u.open = e; u.bank[0] = Z_OSC; for (i = 0; i < 4; i++) { fits(&F_small, kname(i), 59, "foot"); fits(&F_small, about(E_K1 + i), 228, "about"); } }
    for (e = 0; e < NL; e++) for (i = 0; i <= pd_own(e); i++) fits(&F_small, tname(e, i), 74, "type");
    for (i = 0; i < NZ; i++) { fits(&F_small, BN[0][i], 78, "page"); fits(&F_small, BN[1][i], 78, "page"); }
    for (i = 0; i < PD_NSCALE; i++) fits(&F_small, SCN[i], 72, "scale");
    printf("words: %d controls, %d too wide\n", n, bad); return bad != 0;
}
