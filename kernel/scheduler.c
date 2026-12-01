#include "scheduler.h"
#include "vga.h"

#define DEFAULT_QUANTUM 2

static pcb_t proc_table[MAX_PROCS];
static uint32_t time_quantum = DEFAULT_QUANTUM;
static int32_t current_idx = -1;
static uint32_t next_pid = 1;

/* FIFO ready queue of proc_table indices (circular buffer). */
static int32_t ready_q[MAX_PROCS];
static uint32_t q_head = 0;
static uint32_t q_count = 0;

static void q_push(int32_t idx) {
    if (q_count >= MAX_PROCS) return;
    ready_q[(q_head + q_count) % MAX_PROCS] = idx;
    q_count++;
}

static int32_t q_pop(void) {
    if (q_count == 0) return -1;
    int32_t idx = ready_q[q_head];
    q_head = (q_head + 1) % MAX_PROCS;
    q_count--;
    return idx;
}

static void q_remove(int32_t idx) {
    int32_t remaining[MAX_PROCS];
    uint32_t remaining_count = 0;

    while (q_count > 0) {
        int32_t queued = q_pop();
        if (queued != idx) {
            remaining[remaining_count++] = queued;
        }
    }
    q_head = 0;
    for (uint32_t i = 0; i < remaining_count; i++) {
        q_push(remaining[i]);
    }
}

static void copy_name(char *dst, const char *src) {
    uint32_t i = 0;
    while (src && src[i] != '\0' && i < 15) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static const char *state_name(proc_state_t s) {
    switch (s) {
        case PROC_UNUSED:     return "UNUSED";
        case PROC_READY:      return "READY";
        case PROC_RUNNING:    return "RUNNING";
        case PROC_BLOCKED:    return "BLOCKED";
        case PROC_WAITING_MEM: return "WAITING_MEM";
        case PROC_TERMINATED: return "DONE";
    }
    return "?";
}

/* Take the next process off the ready queue and make it the running one. */
static void dispatch_next(void) {
    current_idx = q_pop();
    if (current_idx >= 0) {
        proc_table[current_idx].state = PROC_RUNNING;
        proc_table[current_idx].quantum_used = 0;
    }
}

void rr_init(uint32_t quantum) {
    /* Parameter renamed: the old name shadowed the global, so the
       global quantum was never actually updated. */
    time_quantum = (quantum == 0) ? 1 : quantum;
    current_idx = -1;
    next_pid = 1;
    q_head = 0;
    q_count = 0;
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
        /* Terminated slots are reusable so the table never fills up. */
        if (proc_table[i].state == PROC_UNUSED ||
            proc_table[i].state == PROC_TERMINATED) {
            proc_table[i].pid = next_pid++;
            copy_name(proc_table[i].name, name);
            proc_table[i].burst_remaining = burst_ticks;
            proc_table[i].quantum_used = 0;
            proc_table[i].esp = 0;

            if (current_idx < 0) {
                current_idx = (int32_t)i;
                proc_table[i].state = PROC_RUNNING;
            } else {
                proc_table[i].state = PROC_READY;
                q_push((int32_t)i);
            }
            return (int32_t)proc_table[i].pid;
        }
    }
    return -1; /* process table full */
}

void rr_tick(void) {
    /* CPU idle: pick up work if any has arrived. */
    if (current_idx < 0) {
        dispatch_next();
        return;
    }

    pcb_t *p = &proc_table[current_idx];
    if (p->burst_remaining > 0) p->burst_remaining--;
    p->quantum_used++;

    if (p->burst_remaining == 0) {
        /* Finished: free the CPU and run the next ready process. */
        p->state = PROC_TERMINATED;
        dispatch_next();
    } else if (p->quantum_used >= time_quantum) {
        /* Quantum expired: preempt to the back of the queue. */
        if (q_count > 0) {
            p->state = PROC_READY;
            p->quantum_used = 0;
            q_push(current_idx);
            dispatch_next();
        } else {
            p->quantum_used = 0; /* nobody else waiting: keep running */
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
        vga_print(") ");
        vga_print(state_name(proc_table[i].state));
        vga_print(" rem=");
        vga_print_int((int32_t)proc_table[i].burst_remaining);
        vga_print("\n");
    }
}

bool rr_set_state(uint32_t pid, proc_state_t state) {
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].pid == pid &&
            proc_table[i].state != PROC_UNUSED &&
            proc_table[i].state != PROC_TERMINATED) {
            if (state == PROC_WAITING_MEM || state == PROC_BLOCKED ||
                state == PROC_TERMINATED) {
                q_remove((int32_t)i);
            }
            proc_table[i].state = state;
            if (state == PROC_READY && (int32_t)i != current_idx) {
                q_push((int32_t)i);
            }
            return true;
        }
    }
    return false;
}

const pcb_t *rr_get_procs(void) {
    return proc_table;
}

uint32_t rr_get_quantum(void) {
    return time_quantum;
}

void rr_set_quantum(uint32_t q) {
    if (q > 0) {
        time_quantum = q;
    }
}

uint32_t rr_get_current_pid(void) {
    if (current_idx >= 0 && current_idx < MAX_PROCS) {
        return proc_table[current_idx].pid;
    }
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_RUNNING) {
            return proc_table[i].pid;
        }
    }
    return 0;
}

bool rr_kill_process(uint32_t pid) {
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].pid == pid && proc_table[i].state != PROC_UNUSED) {
            proc_table[i].state = PROC_TERMINATED;
            proc_table[i].burst_remaining = 0;
            if (current_idx == (int32_t)i) {
                current_idx = -1;
            }
            return true;
        }
    }
    return false;
}
