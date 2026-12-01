#include "io.h"
#include "ui.h"
#include "shell.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

void kernel_main(void) {
    pit_init();
    mem_init(0x00100000);
    mem_set_fit(MEM_FIT_BEST);
    rr_init(2);
    rag_init();

    ui_init();
    shell_init();

    /* Run initial showcase so boot screenshots work out of the box */
    shell_run_demo_sequence();

    uint32_t ticks = 0;
    bool dirty = true;

    while (1) {
        /* Poll keyboard continuously for responsive typing */
        char c = kbd_poll_char();
        if (c != 0) {
            shell_handle_char(c);
            dirty = true;
        }

        /* Advance Round Robin scheduler & dashboard every ~100ms */
        if (pit_tick_elapsed()) {
            ticks++;
            if (ticks % 3 == 0) {
                rr_tick();
                uint32_t cur = rr_get_current_pid();
                if (cur > 0) {
                    ui_gantt_push(cur);
                }
            }
            dirty = true;
        }

        if (dirty) {
            ui_refresh_dashboard(ticks);
            ui_flush();
            dirty = false;
        }
    }
}