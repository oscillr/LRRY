/* SPDX-License-Identifier: GPL-3.0-only */
/* HANG: a sound load (PRESETS turn) while notes play must never freeze the audio or the main loop. L/RRY has one part and one voice: load a preset, hold a chord, render, step
 * presets with the chord held, keep rendering + running the UI under an alarm watchdog.  Built and run by host_tests.sh (name: hang). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <signal.h>
#include <unistd.h>
static volatile uint32_t where_;
static void wd(int s) { (void)s; printf("hang: WATCHDOG at step %u\n", (unsigned)where_); abort(); }
int main(void)
{
    int32_t o[2u * CTL];
    uint32_t s, b, k, bad = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGALRM, wd);
    alarm(20);
    ui_power_on();
    frame();
    apply_preset(0);
    for (s = 0; s < 12u; s++) {
        where_ = s;
        for (k = 0; k < 4u; k++)
            trk_note_on(&trk, 48u + 4u * k, 110);
        for (b = 0; b < 8u; b++)
            mix_block(o, CTL);
        turn(EN_PRESET, 1);
        for (b = 0; b < 120u; b++) {
            mix_block(o, CTL);
            if (b % 4u == 0u)
                frame();
        }
    }
    alarm(0);
    printf("hang: 12 preset steps with a chord held: no hang  ok\n");
    return bad;
}
