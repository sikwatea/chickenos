#include "scheduler.h"
#include "vga.h"

#define MAX_PROCS 8
#define TIME_QUANTUM 2

static pcb_t proc_table[MAX_PROCS];
static uint32_t time_quantum = TIME_QUANTUM;
static int32_t current_idx = -1;
static uint32_t next_pid = 1;

static void copy_name(char *dst, const char *src) {
    uint32_t i = 0;
    while (src && src[i] != '\0' && i < 15) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int32_t find_next_ready(int32_t start_after) {
    for (uint32_t offset = 1; offset <= MAX_PROCS; offset++) {
        uint32_t idx = (uint32_t)(start_after + (int32_t)offset) % MAX_PROCS;
        if (proc_table[idx].state == PROC_READY) {
            return (int32_t)idx;
        }
    }
    return -1;
}

void rr_init(uint32_t time_quantum) {
    time_quantum = (time_quantum == 0) ? 1 : time_quantum;
    current_idx = -1;
    next_pid = 1;
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        proc_table[i].state = PROC_UNUSED;
        proc_table[i].pid = 0;
        proc_table[i].burst_remaining = 0;
        proc_table[i].quantum_used = 0;
        proc_table[i].esp = 0;
        proc_table[i].name[0] = '\0';
    }
}

int32_t rr_add_process(const char *name, uint32_t burst_ticks) {
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) {
            proc_table[i].pid = next_pid++;
            copy_name(proc_table[i].name, name);
            proc_table[i].state = PROC_READY;
            proc_table[i].burst_remaining = burst_ticks;
            proc_table[i].quantum_used = 0;

            if (current_idx < 0) {
                current_idx = (int32_t)i;
                proc_table[i].state = PROC_RUNNING;
            }
            return (int32_t)proc_table[i].pid;
        }
    }
    return -1;
}

void rr_tick(void) {
    if (current_idx < 0 || proc_table[current_idx].state != PROC_RUNNING) {
        current_idx = find_next_ready(-1);
        if (current_idx >= 0) {
            proc_table[current_idx].state = PROC_RUNNING;
            proc_table[current_idx].quantum_used = 0;
        }
        return;
    }

    pcb_t *p = &proc_table[current_idx];
    if (p->burst_remaining > 0) {
        p->burst_remaining--;
    }
    p->quantum_used++;

    if (p->burst_remaining == 0) {
        p->state = PROC_TERMINATED;
        int32_t next = find_next_ready(current_idx);
        current_idx = next;
        if (current_idx >= 0) {
            proc_table[current_idx].state = PROC_RUNNING;
            proc_table[current_idx].quantum_used = 0;
        }
        return;
    }

    if (p->quantum_used >= time_quantum) {
        p->state = PROC_READY;
        p->quantum_used = 0;
        int32_t next = find_next_ready(current_idx);
        if (next >= 0) {
            current_idx = next;
            proc_table[current_idx].state = PROC_RUNNING;
            proc_table[current_idx].quantum_used = 0;
        } else {
            p->state = PROC_RUNNING;
        }
    }
}

void rr_dump_table(void) {
    vga_print("[RR] Quantum=");
    vga_print_int((int32_t)time_quantum);
    vga_print("\n");
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) continue;
        vga_print("  PID ");
        vga_print_int((int32_t)proc_table[i].pid);
        vga_print(" (");
        vga_print(proc_table[i].name);
        vga_print(") state=");
        vga_print_int((int32_t)proc_table[i].state);
        vga_print(" rem=");
        vga_print_int((int32_t)proc_table[i].burst_remaining);
        vga_print("\n");
    }
}
