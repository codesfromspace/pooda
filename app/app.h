/* SPDX-License-Identifier: MPL-2.0
 * Puda on fm1-base: the app's half of the contract with the platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PUDA"
#define APP_SPLASH_RGB RGB(243, 220, 147)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 192u)      /* the attic, drawn whole each frame */

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_OSC, OBJ_MOT, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDA000u, 0xD8000u}
#define SMP_FLASH 0x97000u               /* eight samples of 32 KiB, up to 0xD7000 */

#define FM1B_ERASE_SLICED 1              /* the sound plays on while a sample is stored */

/* the samples are files for the computer (companion = true: base/docs/COMPANION.md; web/index.html sends them) */
#define APP_VERSION "0.7"
#define APP_FILES
#define APP_FILE_COUNT
#define APP_COMPANION_EXTRAS "puda=1"
uint32_t app_file_count(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
