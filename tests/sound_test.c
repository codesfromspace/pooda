/* Renders a song: sound_test SONG SECONDS OUT.f32 [MIST DUST MEM]; then the numbers the checks look at. */
#include "../app/core/puda.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v)
{
    int song = atoi(v[1]), sec = atoi(v[2]), i; uint32_t n = 0, k;
    FILE *f = fopen(v[3], "wb"); static float b[512];
    pd_init(0); pd_send(C_LOAD, song, 0);
    if (c > 4) { pd_send(C_PAR, P_MIST, atoi(v[4]) - 200); pd_send(C_PAR, P_MIST, atoi(v[4])); pd_send(C_PAR, P_DUST, -200); pd_send(C_PAR, P_DUST, atoi(v[5])); pd_send(C_ECHO, 1, 0); }
    if (c > 6) pd_send(C_PAR, P_MEM, atoi(v[6]) - 100);
    pd_send(C_PLAY, 1, 0);
    double pk = 0, sq = 0, m = 0;
    for (; n < (uint32_t)sec * PD_SR; n += 256) {
        if (c > 6 && n / 256 % 7 == 0) pd_send(rand() % C_SNAP, rand() % 6, rand() % 5 - 2);   /* anything a hand could do */
        if (c > 6 && !pv.on) pd_send(C_PLAY, 1, 0);
        pd_render(b, 256); fwrite(b, 4, 512, f);
        for (k = 0; k < 512; k++) { if (!isfinite(b[k])) { printf("NOT FINITE at %u\n", n); return 1; } if (fabs(b[k]) > pk) pk = fabs(b[k]); sq += b[k] * b[k]; m += b[k]; }
    }
    printf("song %d peak %.3f rms %.3f mean %.4f bars %u here", song + 1, pk, sqrt(sq / (2. * n)), m / (2. * n), (unsigned)pv.bar);
    for (i = 0; i < NL; i++) printf("%d", pv.here[i]);
    printf("\n"); fclose(f);
    return pk > .95 || fabs(m / (2. * n)) > .01;
}
