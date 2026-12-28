/* What a hand does to a layer, and that the machine then leaves it alone. */
#include "../app/core/puda.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails; static float buf[512];
static void ok(int c, const char *m) { printf("  %s %s\n", c ? "ok  " : "FAIL", m); fails += !c; }
static double run(double sec) { double q = 0; long i, k, n = (long)(sec * PD_SR / 256); for (i = 0; i < n; i++) { pd_render(buf, 256); for (k = 0; k < 512; k++) { if (!isfinite(buf[k]) || fabsf(buf[k]) > 1) { ok(0, "sound within bounds"); exit(1); } q += buf[k] * buf[k]; } } return sqrt(q / (512. * n + 1)); }
static int count(int l) { int i, c = 0; for (i = 0; i < 32; i++) c += l == L_KICK ? !!pv.pat.kick[i] : l == L_TICK ? !!pv.pat.hat[i] + !!pv.pat.clap[i] + !!pv.pat.wood[i] : l == L_BASS ? !!pv.pat.bass[i][2] : !!pv.pat.stab[i]; if (l == L_MEL) for (c = i = 0; i < 64; i++) c += !!pv.pat.mel[i][1]; return c; }
int main(void)
{
    int l, i, k; pd_pat_t was; double a, b;
    pd_init(0); pd_send(C_LOAD, 0, 0); pd_send(C_PLAY, 1, 0); run(.1);
    pd_send(C_WIPE, L_KICK, 0); run(.1); ok(count(L_KICK) == 0 && pv.mine == 1, "a wiped layer is empty, and the hand's");
    pd_send(C_STEP, L_KICK + 8 * 10, 3 + 16 * 15); run(.1); ok(pv.pat.kick[3] == 255 && pv.pat.kick[19] == 255 && count(L_KICK) == 2, "a step goes to every bar");
    pd_send(C_STEP, L_KICK + 8 * 10, 3 + 16 * 2); run(.1); ok(pv.pat.kick[3] && !pv.pat.kick[19], "again, to one bar: it clears that one");
    for (l = 1; l < 5; l++) { pd_send(C_WIPE, l, 0); for (i = 0; i < 11; i++) pd_send(C_STEP, l + 8 * i, i + 16); run(.05); if (count(l) != 11) ok(0, "every brush leaves a step"); }
    ok(pv.mine == 31, "all five are the hand's");
    pd_send(C_PAR, P_MEM, -100); was = pv.pat; run(90); ok(!memcmp(&was, &pv.pat, sizeof was) && pv.bar > 40, "90 s with no memory at all: nothing the hand made has changed");
    for (i = 0; i < NL; i++) if (!pv.here[i] && i != L_DUST) ok(0, "nor gone");
    pd_send(C_FRESH, 5, 5); run(.1); ok(!memcmp(&was, &pv.pat, sizeof was), "HOME leaves it too");
    pd_send(C_AGAIN, L_MEL, 0); run(.1); ok(pv.mine == 15 && memcmp(was.mel, pv.pat.mel, 128) && !memcmp(was.kick, pv.pat.kick, 32), "one layer goes back to the machine");
    for (l = 0; l < 5; l++) { was = pv.pat; k = count(l); pd_send(C_TURN, l, 5); pd_send(C_TURN, l, -5); run(.05); if (memcmp(&was, &pv.pat, sizeof was)) ok(0, "along and back is where it was"); pd_send(C_MORE, l, 3); run(.05); i = count(l); pd_send(C_MORE, l, -3); run(.05); if (i != k + 3 || count(l) > k) ok(0, "three more, three fewer"); }
    pd_send(C_WIPE, L_BASS, 0); pd_send(C_REC, 0, 0); pd_send(C_PAD, L_BASS, 4); run(.5); pd_send(C_PAD, L_BASS, 7); run(.5); pd_send(C_REC, 0, 0); run(.05); ok(count(L_BASS) == 2, "pads are recorded");
    for (l = 0; l < NL; l++) {               /* each knob, from end to end, alone: something changes, nothing breaks */
        pd_send(C_LOAD, 0, 0); for (i = 0; i < NL; i++) if (i != l) pd_send(C_MUTE, i, 0);
        pd_send(C_MUTE, l, 0); pd_send(C_MUTE, l, 0); pd_send(C_PAR, P_MEM, 100); run(12);
        for (k = 0; k < 4; k++) {
            pd_send(C_KNOB, l, k + 8 * (64 - 60)); pd_send(C_PLAY, 0, 0); run(9); pd_send(C_PLAY, 1, 0); a = run(12);
            pd_send(C_KNOB, l, k + 8 * (64 + 60)); pd_send(C_KNOB, l, k + 8 * (64 + 60)); pd_send(C_PLAY, 1, 0); b = run(12);
            printf("       layer %d knob %d: %.1f dB at 0, %.1f dB at 100\n", l, k, 20 * log10(a + 1e-9), 20 * log10(b + 1e-9));
            if (k == 3 && !(a < b * .05)) ok(0, "level 0 is silence");
            pd_send(C_KNOB, l, k + 8 * (64 - 50)); run(.02);
        }
        if (pv.lp[l][0] != 50 || pv.lp[l][3] != 50) ok(0, "knobs back in the middle");
    }
    pd_send(C_LOAD, 1, 0); run(5); pd_send(C_SOLO, L_DUST + 1, 0); a = run(4); pd_send(C_SOLO, 0, 0); b = run(4); ok(a < b * .3, "solo");
    for (l = 0; l < NL; l++) { pd_send(C_ECHO, 1, l); run(6); pd_send(C_ECHO, 0, l); run(1); } ok(1, "the echo of every layer");
    pd_send(C_KNOB, L_BASS, 1 + 8 * 74); pd_send(C_SNAP, 0, 0); run(.05); pd_store.s[0] = pv.shot; pd_store.h[0] = pv.shot_h; pd_store.n = 1;
    pd_store_loaded(sizeof pd_store); pd_send(C_LOAD, 2, 0); pd_send(C_SLOT, 0, 0); run(.05); ok(pv.lp[L_BASS][1] == 60 && pv.song == 1, "a saved song has its knobs");
    memset(pd_store.h, 0xEE, sizeof pd_store.h); pd_store_loaded(sizeof pd_store - sizeof pd_store.h); pd_send(C_SLOT, 0, 0); run(.05); ok(sizeof pd_store - sizeof pd_store.h == 2428 && pd_store.n == 1 && pv.lp[L_BASS][1] == 50 && !pv.mine, "one saved by 0.2 loads, knobs in the middle");
    pd_store_loaded(-1); ok(pd_store.n == 0, "an empty flash is no songs");
    for (i = 0; i < 60000; i++) { pd_send(rand() % (C_SOLO + 1), rand() % 6, rand() % 256); if (i % 9 == 0) { if (!pv.on) pd_send(C_PLAY, 1, 0); pd_render(buf, 256); for (k = 0; k < 512; k++) if (!isfinite(buf[k])) { ok(0, "random hands"); return 1; } } }
    ok(1, "60 000 random touches");
    printf(fails ? "%d FAILED\n" : "all by hand passed\n", fails); return fails != 0;
}
