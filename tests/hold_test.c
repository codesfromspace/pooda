/* The knobs' recorded ways, and the freeze. With a file's name: writes what a freeze sounds like (f32, stereo). */
#include "../app/core/puda.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define KNOB(l, k, d) pd_send(C_KNOB, l, (k) + 32 * (128 + (d)))
static int fails; static float buf[512]; static FILE *out;
static void ok(int c, const char *m) { printf("  %s %s\n", c ? "ok  " : "FAIL", m); fails += !c; }
static double jump;
static double run(double sec)
{
    double q = 0; long i, k, n = (long)(sec * PD_SR / 256); static float last[2];
    for (i = 0; i < n; i++) { pd_render(buf, 256); if (out) fwrite(buf, 4, 512, out); for (k = 0; k < 512; k++) { if (!isfinite(buf[k]) || fabsf(buf[k]) > 1) { ok(0, "sound within bounds"); exit(1); } if (fabs(buf[k] - last[k & 1]) > jump) jump = fabs(buf[k] - last[k & 1]); last[k & 1] = buf[k]; q += buf[k] * buf[k]; } }
    return sqrt(q / (512. * n + 1));
}
static double beat(void) { return 60. / pv.par[P_BPM]; }
static float *take(long n) { float *z = malloc((size_t)n * 512 * 4); long m; for (m = 0; m < n; m++) pd_render(z + m * 512, 256); return z; }
int main(int argc, char **argv)
{
    int i, k, l;
    pd_init(0); pd_send(C_AUTO, 0, 0); pd_send(C_PLAY, 1, 0); run(8 * beat());                 /* two bars in */
    pd_send(C_MREC, 1, 0); for (i = 0; i < 20; i++) { KNOB(L_CHORD, LK_FILT, -2); run(beat() * .19); } pd_send(C_MREC, 0, 0); run(.02);
    ok(pv.mdone == 1 && pv.mot[0].bars == 1 && pv.mot[0].id == L_CHORD * 32 + LK_FILT, "a bar's turn is a bar"); pv.mdone = 0;
    { int lo = 100, hi = 0, a[16], b[16], d = 0; for (i = 0; i < 16; i++) { run(beat() / 4); a[i] = pv.x.lp[L_CHORD][LK_FILT]; if (a[i] < lo) lo = a[i]; if (a[i] > hi) hi = a[i]; } for (i = 0; i < 16; i++) { run(beat() / 4); b[i] = pv.x.lp[L_CHORD][LK_FILT]; if (i) d += abs(a[i] - b[i]); } ok(lo < 16 && hi > 40 && d < 40, "it goes round, from end to end, the same every bar"); }
    pd_send(C_SNAP, 0, 0); run(.02); pd_store.s[0] = pv.shot; pd_store.m[0] = pv.shot_m; memcpy(pd_osc.os[0], pv.shot_o, sizeof pv.shot_o); memcpy(pd_mot.m[0], pd_shot_mot, sizeof pd_shot_mot); pd_store.n = 1; pd_osc.gen = pd_mot.gen = ++pd_store.rsv[0];
    KNOB(L_CHORD, LK_FILT, 2); run(.02); ok(!pv.mot[0].bars && pv.mdone == 254, "a hand on it ends it");
    pd_send(C_LOAD, 3, 0); pd_send(C_SLOT, 0, 0); run(.02); ok(pv.mot[0].bars == 1, "a saved song has it"); pd_send(C_LOAD, 3, 0); run(.02); ok(!pv.mot[0].bars, "another has not");
    pd_mot.gen ^= 1; pd_send(C_SLOT, 0, 0); run(.02); ok(!pv.mot[0].bars, "nor one saved by 0.6"); pd_mot.gen ^= 1;
    memset(pd_mot.m[0], 0xEE, sizeof pd_mot.m[0]); pd_send(C_SLOT, 0, 0); run(1); ok(!pv.mot[0].bars, "a spoilt flash does no harm");
    pd_send(C_LOAD, 0, 0); pd_send(C_PLAY, 1, 0); run(beat() * 3); pd_send(C_MREC, 1, 0); KNOB(L_BASS, LK_WAVE, 5); pd_send(C_FX, FX_FILT, -4); run(beat() * 6); KNOB(L_BASS, LK_WAVE, 20); pd_send(C_PAR, P_MIST, 9); run(beat() * 3); pd_send(C_MREC, 0, 0); run(.02);
    ok(pv.mdone == 4 && pv.mot[0].bars == 4 && pv.mot[1].id == MOT_FX + FX_FILT && pv.mot[2].id == MOT_PAR + P_MIST, "three knobs at once, over two bars: four");
    for (i = 0; i < 20; i++) { pd_send(C_MREC, 1, 0); KNOB(i % 6, LK_FILT + i % 11, 3); run(.1); pd_send(C_MREC, 0, 0); run(.02); } ok(pv.mdone == 255, "eight and no more");
    pd_send(C_MREC, 1, 0); pd_send(C_PAR, P_MIST, 3); run(40 * beat()); ok(!pv.mrec, "after eight bars it stops by itself"); pd_send(C_MREC, 0, 0);
    pd_send(C_MCLR, 0, 0); run(.02); for (k = i = 0; i < PD_NMOT; i++) k += pv.mot[i].bars; ok(!k, "all cleared");

    {   /* the freeze: held, it repeats; let go, the song is where it would have been */
        long n = (long)(PD_SR * 5L / 256), m; float *a, *b; double e = 0, q = 0, live;
        for (k = 0; k < 2; k++) { pd_init(0); pd_send(C_AUTO, 0, 0); pd_send(C_PAR, P_MEM, 100); pd_send(C_PLAY, 1, 0); run(12.3); if (k) pd_send(C_FREEZE, 1, 0); run(3.1); if (k) pd_send(C_FREEZE, 0, 0); run(.05); if (k) b = take(n); else a = take(n); }
        for (m = 0; m < n * 512; m++) { e += (a[m] - b[m]) * (a[m] - b[m]); q += a[m] * a[m]; } printf("       difference %.1f dB\n", 10 * log10(e / q + 1e-20)); ok(e < q * 1e-6, "let go, the song is where it would have been, to the sample"); free(a); free(b);
        for (l = 0; l < PD_NSONG; l += 5) {
            pd_init(0); pd_send(C_LOAD, l, 0); pd_send(C_AUTO, 0, 0); pd_send(C_PLAY, 1, 0); run(20.77 + l * .13); jump = 0; live = run(2); { double j0 = jump; jump = 0;
            printf("       song %d, %d BPM: %.1f dB;", l + 1, pv.par[P_BPM], 20 * log10(live));
            for (k = 1; k < FZ_NLEN; k++) { double z; pd_send(C_FZK, FZ_LEN, -10); pd_send(C_FZK, FZ_LEN, k); pd_send(C_FZK, FZ_ROT, -100); pd_send(C_FREEZE, 1, 0); z = run(2); printf(" %.1f", 20 * log10(z)); if (!pv.fz || z < live * .12) ok(0, "silent"); pd_send(C_FREEZE, 0, 0); run(4.1); }
            printf("; steepest %.2f live, %.2f held\n", j0, jump); }
        }
        pd_init(0); pd_send(C_PLAY, 1, 0); run(14); pd_send(C_FZK, FZ_LEN, 4); pd_send(C_FZK, FZ_ROT, -100); pd_send(C_FREEZE, 1, 0); run(.02);
        { long L = (long)(PD_SR * 240. / pv.par[P_BPM] / 8 + .5), j; float *z = take(400); for (e = q = 0, j = 3000; j < 60000; j++) { e += pow(z[2 * (j + L)] - z[2 * j], 2); q += z[2 * j] * z[2 * j]; } printf("       an eighth, against the eighth before it: %.1f dB\n", 10 * log10(e / q + 1e-12)); ok(e < q * .03, "it repeats"); free(z); }
        pd_send(C_FREEZE, 0, 0); run(.01); pd_send(C_FREEZE, 1, 0); run(.5); pd_send(C_FREEZE, 0, 0); run(2.5); ok(1, "twice in a row");
        pd_send(C_FREEZE, 1, 0); run(1); pd_send(C_LOAD, 7, 0); run(1); ok(pv.fz && pv.song == 7, "another song waits below"); pd_send(C_PLAY, 0, 0); run(1); pd_send(C_FREEZE, 0, 0); run(1); pd_send(C_FREEZE, 1, 0); run(.1); ok(!pv.fz, "nothing to hold when it is quiet");
        pd_send(C_PLAY, 1, 0); run(5); pd_send(C_SREC, 1, 0); run(.1); pd_send(C_FREEZE, 1, 0); run(.1); ok(!pv.fz && pv.srec, "nor while a sample is taken"); run(6); ok(pv.srec == 3, "the sample is whole"); pv.srec = 0;
        srand(4); for (i = 0; i < 30000; i++) { int t = rand() % 12; pd_send(t < 3 ? C_FREEZE : t < 6 ? C_FZK : t < 7 ? C_MREC : t < 10 ? C_KNOB : t < 11 ? C_PAR : C_FX, t < 3 ? rand() & 1 : t < 6 ? rand() & 3 : t < 7 ? rand() & 1 : rand() % 6, t < 7 || t > 9 ? rand() % 41 - 20 : rand() % 28 + 32 * (rand() % 41 + 108)); if (i % 500 == 0) { pd_send(C_LOAD, rand() % 24, 0); pd_send(C_PLAY, 1, 0); } pd_render(buf, 256); for (k = 0; k < 512; k++) if (!isfinite(buf[k]) || fabsf(buf[k]) > 1) { ok(0, "random touches"); return 1; } } ok(1, "30 000 random touches");
    }
    if (argc > 1 && (out = fopen(argv[1], "wb"))) { pd_init(0); pd_send(C_PLAY, 1, 0); run(24); pd_send(C_FREEZE, 1, 0); run(8); pd_send(C_FREEZE, 0, 0); run(4); fclose(out); }
    printf(fails ? "%d FAILED\n" : "hold: all passed\n", fails);
    return fails != 0;
}
