#include "io.h"
#include "ui.h"
#include "shell.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

/* Program PIT Channel 0 in rate generator mode (1193182 Hz) */
static uint16_t last_pit = 0;
static uint32_t accum_cycles = 0;

void pit_init(void) {
    outb(0x43, 0x34); /* Channel 0, lobyte/hibyte, mode 2 */
    outb(0x40, 0xFF);
    outb(0x40, 0xFF);
    last_pit = 0xFFFF;
    accum_cycles = 0;
}

bool pit_tick_elapsed(void) {
    outb(0x43, 0x00); /* Latch channel 0 count */
    uint8_t lo = inb(0x40);
    uint8_t hi = inb(0x40);
    uint16_t cur = ((uint16_t)hi << 8) | lo;
    uint16_t delta = (uint16_t)(last_pit - cur); /* PIT counts down */
    last_pit = cur;

    accum_cycles += delta;
    /* ~119,318 cycles = 100 ms */
    if (accum_cycles >= 119318) {
        accum_cycles -= 119318;
        return true;
    }
    return false;
}

void kernel_main(void) {
    pit_init();
    mem_init(0x00100000);
    proc_init();
    rr_init(2);
    rag_init();
    ui_init();
    shell_init();

    /* Populate dashboard with initial showcase on boot */
    shell_run_demo_sequence();

    uint32_t ticks = 0;
    bool dirty = true;

    while (1) {
        char c = kbd_poll_char();
        if (c != 0) {
            shell_handle_char(c);
            dirty = true;
        }

        /* Advance Round Robin scheduler & Gantt every 300 ms (3 PIT ticks) */
        if (pit_tick_elapsed()) {
            ticks++;
            if (ticks % 3 == 0) {
                rr_tick();
                uint32_t cur = rr_get_current_pid();
                ui_gantt_push(cur);
                dirty = true;
            }
            ui_refresh_dashboard(ticks);
            dirty = true;
        }

        if (dirty) {
            ui_refresh_dashboard(ticks);
            ui_flush();
            dirty = false;
        }
    }
}