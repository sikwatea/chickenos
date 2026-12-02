#include "scheduler.h"
#include "process.h"

#define DEFAULT_QUANTUM 2U

static uint32_t time_quantum = DEFAULT_QUANTUM;
static uint32_t current_pid = 0;

void rr_init(uint32_t quantum) {
    time_quantum = (quantum == 0) ? 1U : quantum;
    current_pid = 0;
}

void rr_dispatch(void) {
    if (current_pid != 0) {
        pcb_t *cur = proc_get_by_pid(current_pid);
        if (cur && cur->state == PROC_RUNNING) {
            return;
        }
        current_pid = 0;
    }

    while (proc_ready_count() > 0) {
        int32_t next_slot = proc_ready_pop();
        if (next_slot < 0) break;

        pcb_t *next = proc_get_by_slot((uint32_t)next_slot);
        if (next && next->state == PROC_READY) {
            current_pid = next->pid;
            proc_set_state(current_pid, PROC_RUNNING);
            return;
        }
    }
}

void rr_on_current_vacated(void) {
    current_pid = 0;
    rr_dispatch();
}

void rr_tick(void) {
    if (current_pid == 0) {
        rr_dispatch();
        return;
    }

    pcb_t *p = proc_get_by_pid(current_pid);
    if (!p || p->state != PROC_RUNNING) {
        current_pid = 0;
        rr_dispatch();
        return;
    }

    if (p->burst_remaining > 0) {
        p->burst_remaining--;
    }
    p->quantum_used++;

    if (p->burst_remaining == 0) {
        /* Natural termination: frees RAM, releases RAG locks, admits waiters, dispatches next */
        proc_set_state(p->pid, PROC_TERMINATED);
    } else if (p->quantum_used >= time_quantum) {
        if (proc_ready_count() > 0) {
            uint32_t preempted_pid = p->pid;
            current_pid = 0;
            proc_set_state(preempted_pid, PROC_READY);
            rr_dispatch();
        } else {
            /* Sole ready process: start fresh quantum slice */
            p->quantum_used = 0;
        }
    }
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
    return current_pid;
}