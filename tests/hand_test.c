/* What a hand does to a layer, and that the machine then leaves it alone. */
#include "../app/core/puda.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define KNOB(l, k, d) pd_send(C_KNOB, l, (k) + 32 * (128 + (d)))
static int fails; static float buf[512];
static void ok(int c, const char *m) { printf("  %s %s\n", c ? "ok  " : "FAIL", m); fails += !c; }
static double run(double sec) { double q = 0; long i, k, n = (long)(sec * PD_SR / 256); for (i = 0; i < n; i++) { pd_render(buf, 256); for (k = 0; k < 512; k++) { if (!isfinite(buf[k]) || fabsf(buf[k]) > 1) { ok(0, "sound within bounds"); exit(1); } q += buf[k] * buf[k]; } } return sqrt(q / (512. * n + 1)); }
static int count(int l) { int i, c = 0; for (i = 0; i < 32; i++) c += l == L_KICK ? !!pv.pat.kick[i] : l == L_TICK ? !!pv.pat.hat[i] + !!pv.pat.clap[i] + !!pv.pat.wood[i] : l == L_BASS ? !!pv.pat.bass[i][2] : !!pv.pat.stab[i]; if (l == L_MEL) for (c = i = 0; i < 64; i++) c += !!pv.pat.mel[i][1]; return c; }
int main(int argc, char **argv)
{
    (void)argv;
    int l, i, k; pd_pat_t was; double a, b;
    pd_init(0); pd_send(C_LOAD, 0, 0); pd_send(C_PLAY, 1, 0); run(.1);
    pd_send(C_WIPE, L_KICK, 0); run(.1); ok(count(L_KICK) == 0 && pv.x.mine == 1, "a wiped layer is empty, and the hand's");
    pd_send(C_STEP, L_KICK + 8 * 10, 3 + 16 * 15); run(.1); ok(pv.pat.kick[3] == 255 && pv.pat.kick[19] == 255 && count(L_KICK) == 2, "a step goes to every bar");
    pd_send(C_STEP, L_KICK + 8 * 10, 3 + 16 * 2); run(.1); ok(pv.pat.kick[3] && !pv.pat.kick[19], "again, to one bar: it clears that one");
    for (l = 1; l < 5; l++) { pd_send(C_WIPE, l, 0); for (i = 0; i < 11; i++) pd_send(C_STEP, l + 8 * i, i + 16); run(.05); if (count(l) != 11) ok(0, "every brush leaves a step"); }
    ok(pv.x.mine == 31, "all five are the hand's");
    pd_send(C_PAR, P_MEM, -100); was = pv.pat; run(90); ok(!memcmp(&was, &pv.pat, sizeof was) && pv.bar > 40, "90 s with no memory at all: nothing the hand made has changed");
    for (i = 0; i < NL; i++) if (!pv.here[i] && i != L_DUST) ok(0, "nor gone");
    pd_send(C_FRESH, 5, 5); run(.1); ok(!memcmp(&was, &pv.pat, sizeof was), "HOME leaves it too");
    pd_send(C_AGAIN, L_MEL, 0); run(.1); ok(pv.x.mine == 15 && memcmp(was.mel, pv.pat.mel, 128) && !memcmp(was.kick, pv.pat.kick, 32), "one layer goes back to the machine");
    for (l = 0; l < 5; l++) { was = pv.pat; k = count(l); pd_send(C_TURN, l, 5); pd_send(C_TURN, l, -5); run(.05); if (memcmp(&was, &pv.pat, sizeof was)) ok(0, "along and back is where it was"); pd_send(C_MORE, l, 3); run(.05); i = count(l); pd_send(C_MORE, l, -3); run(.05); if (i != k + 3 || count(l) > k) ok(0, "three more, three fewer"); }
    pd_send(C_WIPE, L_BASS, 0); pd_send(C_REC, 0, 0); pd_send(C_PAD, L_BASS, 4); run(.5); pd_send(C_PAD, L_BASS, 7); run(.5); pd_send(C_REC, 0, 0); run(.05); ok(count(L_BASS) == 2, "pads are recorded");
    if (argc < 2) for (l = 0; l < NL; l++) {               /* each knob, from end to end, alone: something changes, nothing breaks */
        pd_send(C_LOAD, 0, 0); for (i = 0; i < NL; i++) if (i != l) pd_send(C_MUTE, i, 0);
        pd_send(C_MUTE, l, 0); pd_send(C_MUTE, l, 0); pd_send(C_PAR, P_MEM, 100); run(12);
        for (k = 0; k < 4; k++) {
            KNOB(l, k, -60); pd_send(C_PLAY, 0, 0); run(9); pd_send(C_PLAY, 1, 0); a = run(12);
            KNOB(l, k, +60); KNOB(l, k, +60); pd_send(C_PLAY, 1, 0); b = run(12);
            printf("       layer %d knob %d: %.1f dB at 0, %.1f dB at 100\n", l, k, 20 * log10(a + 1e-9), 20 * log10(b + 1e-9));
            if (k == 3 && !(a < b * .05)) ok(0, "level 0 is silence");
            KNOB(l, k, -50); run(.02);
        }
        if (pv.x.lp[l][0] != 50 || pv.x.lp[l][3] != 50) ok(0, "knobs back in the middle");
    }
    pd_send(C_LOAD, 1, 0); run(5); pd_send(C_SOLO, L_DUST + 1, 0); a = run(4); pd_send(C_SOLO, 0, 0); b = run(4); ok(a < b * .3, "solo");
    for (l = 0; l < NL; l++) { pd_send(C_ECHO, 1, l); run(6); pd_send(C_ECHO, 0, l); run(1); } ok(1, "the echo of every layer");
    KNOB(L_BASS, 1, 10); pd_send(C_SNAP, 0, 0); run(.05); pd_store.s[0] = pv.shot; pd_store.m[0] = pv.shot_m; pd_store.n = 1;
    pd_store_loaded(sizeof pd_store); pd_send(C_LOAD, 2, 0); pd_send(C_SLOT, 0, 0); run(.05); ok(pv.x.lp[L_BASS][1] == 60 && pv.song == 1, "a saved song has its knobs");
    {   /* what 0.2 and 0.3 left in the flash */
        pd_hand_t *h = (pd_hand_t *)(void *)pd_store.m; int base = (int)(sizeof pd_store - sizeof pd_store.m);
        memset(pd_store.m, 0xEE, sizeof pd_store.m); pd_store_loaded(base); pd_send(C_SLOT, 0, 0); run(.05);
        ok(base == 2428 && pd_store.n == 1 && pv.x.lp[L_BASS][1] == 50 && !pv.x.mine && pv.x.autop && pv.x.nch == 4, "one saved by 0.2 loads, all as the song has it");
        memset(h, 50, 6 * sizeof *h); h[0].mine = 5; h[0].lp[L_BASS][1] = 61; h[0].lp[L_CHORD][2] = 80; pd_store_loaded(base + 6 * 28); pd_send(C_SLOT, 0, 0); run(.05);
        ok(sizeof *h == 28 && pv.x.lp[L_BASS][1] == 61 && pv.x.mine == 5 && pv.x.lp[L_CHORD][LK_ECHO] == 80 && pv.x.lp[L_CHORD][2] == 50, "one saved by 0.3 loads, its echo on the new page");
        memset(pd_store.m, 0xEE, sizeof pd_store.m); pd_send(C_SLOT, 0, 0); run(3); ok(pv.x.nch <= 8 && pv.x.lp[0][LK_LEN] <= 32, "a spoilt flash does no harm");
    }
    if (argc < 2) {
    pd_send(C_LOAD, 0, 0); run(3);            /* sounds: every type of every layer, by itself, is there and is another */
    for (l = 0; l < NL; l++) {
        double e[8]; pd_send(C_LOAD, 0, 0); pd_send(C_AUTO, 0, 0); for (i = 0; i < NL; i++) if (i != l) pd_send(C_MUTE, i, 0);
        for (k = 0; k < pd_types(l); k++) { pd_send(C_PLAY, 1, 0); run(6); e[k] = run(8); if (e[k] < (l == L_DUST ? .002 : .008)) ok(0, "a type is silent"); pd_send(C_TYPE, l, 1); }
        printf("       layer %d types:", l); for (k = 0; k < pd_types(l); k++) printf(" %.1f", 20 * log10(e[k])); printf(" dB\n");
    }
    for (l = 0; l < NL; l++) for (k = LK_FILT; k < LK_TURN; k++) {      /* the other pages: each knob does something to its layer */
        double e[2]; int d; float *z[2]; long n = PD_SR * 6L / 256 * 512, m; z[0] = malloc((size_t)n * 4); z[1] = malloc((size_t)n * 4);
        for (d = 0; d < 2; d++) {
            pd_init(0); pd_send(C_LOAD, 0, 0); pd_send(C_AUTO, 0, 0); pd_send(C_PAR, P_MEM, 100);
            if (k == LK_RATE || k == LK_DEST || k == LK_SHAPE) KNOB(l, LK_DEPTH, 100);
            if (k == LK_RES) KNOB(l, LK_FILT, -30);
            if (k == LK_RATE || k == LK_SHAPE) KNOB(l, LK_DEST, 1);
            if (d) KNOB(l, k, k == LK_CHANCE ? -100 : k == LK_DEST || k == LK_SHAPE ? 1 : k == LK_RATE ? 3 : 100);
            pd_send(C_PLAY, 1, 0); run(4); for (m = 0; m < n; m += 512) pd_render(z[d] + m, 256);
        }
        for (e[0] = e[1] = 0, m = 0; m < n; m++) { double q = z[0][m] - z[1][m]; e[0] += q * q; e[1] += z[0][m] * z[0][m]; }
        if (e[0] < e[1] * 1e-6 && !((l == L_KICK || l == L_DUST) && k == LK_PUMP && 0) && !(l == L_DUST && k == LK_CHANCE)) { printf("       layer %d knob %d\n", l, k); ok(0, "a knob that does nothing"); }
        free(z[0]); free(z[1]);
    }
    ok(1, "every knob of every page is heard");
    }
    pd_init(0); pd_send(C_PLAY, 1, 0); run(1); { int8_t c[5];
        pd_chord(0, c); ok(c[0] == 0 && c[1] == 3 && c[4] == 14, "the song's own chord");
        pd_send(C_CHORD, 0 * 4 + CH_TYPE, 1); run(.05); pd_chord(0, c); ok(pv.x.ch[0][CH_TYPE] == 0 && c[0] == 0 && c[4] == 14, "the first turn names it (m9), nothing moves");
        pd_send(C_CHORD, 0 * 4 + CH_TYPE, 6); pd_send(C_CHORD, 0 * 4 + CH_ROOT, 5); run(.05); pd_chord(0, c); ok(pv.x.ch[0][CH_TYPE] == 6 && c[0] == 5, "then type and root are the hand's");
        for (i = 0; i < 12; i++) for (k = 0; k < PD_NTYPE; k++) for (l = 0; l < 4; l++) { int a2; pv.x.ch[7][0] = (uint8_t)i; pv.x.ch[7][1] = (uint8_t)k; pv.x.ch[7][2] = (uint8_t)l; pd_chord(7, c); for (a2 = 1; a2 < 5; a2++) if (c[a2] < 0 || c[a2] > 27) ok(0, "a chord out of range"); }
        for (i = 0; i < 4; i++) pd_send(C_CHORD, i * 4 + CH_LEN, -20); pd_send(C_NCH, 0, -2); pd_send(C_PLAY, 1, 0); run(1); i = pv.ci; run(2); ok(i == 0 && pv.ci == 1, "two chords of a bar each"); }
    pd_init(0); pd_send(C_PLAY, 1, 0); run(1); pd_send(C_MUTE, L_BASS, 0); pd_send(C_SCENE, 3, 0); run(3); pd_send(C_MUTE, L_KICK, 0); run(.1);
    ok(pv.x.cur == 3 && pv.mute[L_KICK] && pv.mute[L_BASS], "a new scene starts as the last was"); pd_send(C_SCENE, 0, 0); run(.5); i = pv.x.cur; run(2.5); ok(pv.x.cur == 0 && !pv.mute[L_KICK] && pv.mute[L_BASS] && i == 3, "a scene comes back, at the bar");
    pd_send(C_SCLEN, 0, -9); pd_send(C_CHAIN, 0, 1); pd_send(C_PLAY, 1, 0); run(3); ok(pv.x.cur == 3, "the chain goes on by itself"); run(16.2); ok(pv.x.cur == 0, "and round, past the empty ones");
    pd_send(C_LOAD, 0, 0); pd_send(C_AUTO, 0, 0); pd_send(C_PAR, P_MEM, -100); run(.1); was = pv.pat; run(60); for (k = 1, i = 0; i < NL; i++) k &= pv.here[i]; ok(k && !memcmp(&was, &pv.pat, sizeof was), "no autopilot: 60 s and nothing came, went or changed");
    KNOB(L_KICK, LK_LEN, -20); run(9); for (k = i = 0; i < 2000; i++) { pd_render(buf, 256); if (pv.pos[L_KICK] > k) k = pv.pos[L_KICK]; } ok(k == 11, "a loop of twelve steps");
    pd_store_loaded(-1); ok(pd_store.n == 0, "an empty flash is no songs");
    for (i = 0; i < 60000; i++) { pd_send(rand() % C_NCMD, rand() % 6, rand() % 8192 - (rand() & 1) * 40); if (i % 9 == 0) { if (!pv.on) pd_send(C_PLAY, 1, 0); pd_render(buf, 256); for (k = 0; k < 512; k++) if (!isfinite(buf[k])) { ok(0, "random hands"); return 1; } } }
    ok(1, "60 000 random touches");
    printf(fails ? "%d FAILED\n" : "all by hand passed\n", fails); return fails != 0;
}
