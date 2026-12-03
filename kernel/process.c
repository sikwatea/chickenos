#include "process.h"
#include "memory.h"
#include "deadlock_rag.h"
#include "scheduler.h"
#include "io.h"
#include "ui.h"

static pcb_t proc_table[MAX_PROCS];
static uint32_t next_pid = 1;

/* FIFO ready queue storing proc_table slot indices (0..MAX_PROCS-1) */
static int32_t ready_q[MAX_PROCS];
static uint32_t ready_count = 0;

/* FIFO memory admission queue storing proc_table slot indices */
static int32_t wait_q[MAX_MEM_WAITING];
static uint32_t wait_count = 0;

static bool q_contains(const int32_t *q, uint32_t count, int32_t slot) {
    for (uint32_t i = 0; i < count; i++) {
        if (q[i] == slot) return true;
    }
    return false;
}

static void ready_q_push(int32_t slot) {
    if (ready_count >= MAX_PROCS || q_contains(ready_q, ready_count, slot)) {
        return;
    }
    ready_q[ready_count++] = slot;
}

static void ready_q_remove(int32_t slot) {
    for (uint32_t i = 0; i < ready_count; i++) {
        if (ready_q[i] == slot) {
            for (uint32_t j = i; j + 1 < ready_count; j++) {
                ready_q[j] = ready_q[j + 1];
            }
            ready_count--;
            return;
        }
    }
}

static void wait_q_push(int32_t slot) {
    if (wait_count >= MAX_MEM_WAITING || q_contains(wait_q, wait_count, slot)) {
        return;
    }
    wait_q[wait_count++] = slot;
}

static void wait_q_remove(int32_t slot) {
    for (uint32_t i = 0; i < wait_count; i++) {
        if (wait_q[i] == slot) {
            for (uint32_t j = i; j + 1 < wait_count; j++) {
                wait_q[j] = wait_q[j + 1];
            }
            wait_count--;
            return;
        }
    }
}

static bool is_valid_transition(proc_state_t from, proc_state_t to) {
    if (from == to) return true;
    switch (from) {
        case PROC_NEW:
            return to == PROC_READY || to == PROC_WAITING_MEM || to == PROC_TERMINATED;
        case PROC_WAITING_MEM:
            return to == PROC_READY || to == PROC_TERMINATED;
        case PROC_READY:
            return to == PROC_RUNNING || to == PROC_BLOCKED || to == PROC_TERMINATED;
        case PROC_RUNNING:
            return to == PROC_READY || to == PROC_BLOCKED || to == PROC_TERMINATED;
        case PROC_BLOCKED:
            return to == PROC_READY || to == PROC_TERMINATED;
        default:
            return false; /* PROC_UNUSED and PROC_TERMINATED are terminal */
    }
}

void proc_init(void) {
    next_pid = 1;
    ready_count = 0;
    wait_count = 0;
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        proc_table[i].pid = 0;
        proc_table[i].name[0] = '\0';
        proc_table[i].state = PROC_UNUSED;
        proc_table[i].mem_kb = 0;
        proc_table[i].partition = -1;
        proc_table[i].burst_remaining = 0;
        proc_table[i].quantum_used = 0;
    }
}

int32_t proc_slot_by_pid(uint32_t pid) {
    if (pid == 0) return -1;
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].pid == pid &&
            proc_table[i].state != PROC_UNUSED &&
            proc_table[i].state != PROC_TERMINATED) {
            return (int32_t)i;
        }
    }
    return -1;
}

uint32_t proc_pid_by_slot(uint32_t slot) {
    if (slot >= MAX_PROCS) return 0;
    if (proc_table[slot].state == PROC_UNUSED ||
        proc_table[slot].state == PROC_TERMINATED) {
        return 0;
    }
    return proc_table[slot].pid;
}

pcb_t *proc_get_by_pid(uint32_t pid) {
    int32_t slot = proc_slot_by_pid(pid);
    return (slot >= 0) ? &proc_table[slot] : NULL;
}

pcb_t *proc_get_by_slot(uint32_t slot) {
    if (slot >= MAX_PROCS) return NULL;
    return &proc_table[slot];
}

const pcb_t *proc_get_table(void) {
    return proc_table;
}

int32_t proc_ready_pop(void) {
    if (ready_count == 0) return -1;
    int32_t slot = ready_q[0];
    for (uint32_t i = 0; i + 1 < ready_count; i++) {
        ready_q[i] = ready_q[i + 1];
    }
    ready_count--;
    return slot;
}

uint32_t proc_ready_count(void) {
    return ready_count;
}

bool proc_set_state(uint32_t pid, proc_state_t to) {
    int32_t slot = proc_slot_by_pid(pid);
    if (slot < 0) return false;

    pcb_t *p = &proc_table[slot];
    proc_state_t from = p->state;
    if (!is_valid_transition(from, to)) return false;
    if (from == to) return true;

    /* Cleanly detach from previous state queues */
    if (from == PROC_READY) {
        ready_q_remove(slot);
    } else if (from == PROC_WAITING_MEM) {
        wait_q_remove(slot);
    }

    bool was_running = (rr_get_current_pid() == pid);
    p->state = to;

    switch (to) {
        case PROC_READY:
            if (p->partition < 0) {
                p->state = from;
                return false;
            }
            p->quantum_used = 0;
            ready_q_push(slot);
            if (rr_get_current_pid() == 0) {
                rr_dispatch();
            }
            break;

        case PROC_WAITING_MEM:
            wait_q_push(slot);
            break;

        case PROC_RUNNING:
            p->quantum_used = 0;
            break;

        case PROC_BLOCKED:
            p->quantum_used = 0;
            if (was_running) {
                rr_on_current_vacated();
            }
            break;

        case PROC_TERMINATED:
            p->burst_remaining = 0;
            p->quantum_used = 0;
            if (p->partition >= 0) {
                mem_free_by_pid(p->pid);
                p->partition = -1;
            }
            /* Release held/waited RAG edges (may wake BLOCKED processes) */
            rag_release_all((uint32_t)slot);
            /* Admit next compatible WAITING_MEM process into freed nest */
            proc_admit_waiting();
            /* Immediately yield CPU and dispatch next READY process */
            if (was_running) {
                rr_on_current_vacated();
            }
            break;

        default:
            break;
    }

    return true;
}

int32_t proc_create(const char *name, uint32_t mem_kb, uint32_t burst_ticks) {
    if (!name || name[0] == '\0' || mem_kb == 0 || mem_kb > PARTITION_SIZE_KB || burst_ticks == 0) {
        return PROC_ERR_INVALID;
    }

    /* Find an UNUSED slot first; reuse a TERMINATED slot if none are UNUSED */
    int32_t slot = -1;
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) {
            slot = (int32_t)i;
            break;
        }
    }
    if (slot < 0) {
        for (uint32_t i = 0; i < MAX_PROCS; i++) {
            if (proc_table[i].state == PROC_TERMINATED) {
                slot = (int32_t)i;
                break;
            }
        }
    }
    if (slot < 0) {
        return PROC_ERR_TABLE_FULL;
    }

    uint32_t pid = next_pid++;
    int32_t part = mem_alloc_fixed(pid, mem_kb);

    /* If all 3 partitions are full, enforce the 3-slot admission queue cap */
    if (part < 0 && wait_count >= MAX_MEM_WAITING) {
        next_pid--; /* Roll back unused PID */
        return PROC_ERR_WAIT_FULL;
    }

    /* Ensure slot has no leftover RAG edges before activation */
    rag_release_all((uint32_t)slot);

    pcb_t *p = &proc_table[slot];
    p->pid = pid;
    k_strcpy(p->name, name, PROC_NAME_LEN);
    p->state = PROC_NEW;
    p->mem_kb = mem_kb;
    p->partition = part;
    p->burst_remaining = burst_ticks;
    p->quantum_used = 0;

    if (part >= 0) {
        proc_set_state(pid, PROC_READY);
    } else {
        proc_set_state(pid, PROC_WAITING_MEM);
    }

    return (int32_t)pid;
}

uint32_t proc_admit_waiting(void) {
    uint32_t admitted = 0;
    uint32_t i = 0;

    while (i < wait_count) {
        int32_t slot = wait_q[i];
        pcb_t *p = &proc_table[slot];
        if (p->state != PROC_WAITING_MEM) {
            wait_q_remove(slot);
            continue;
        }

        int32_t part = mem_alloc_fixed(p->pid, p->mem_kb);
        if (part >= 0) {
            p->partition = part;
            /* proc_set_state removes slot from wait_q and enqueues to ready_q */
            proc_set_state(p->pid, PROC_READY);
            ui_log_audit("MEM ADMIT: Queued egg -> Nest", 0x0A);
            admitted++;
        } else {
            i++;
        }
    }

    return admitted;
}

bool proc_kill(uint32_t pid) {
    return proc_set_state(pid, PROC_TERMINATED);
}