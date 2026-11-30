#ifndef CHICKENV_SCHEDULER_H
#define CHICKENV_SCHEDULER_H

#include "types.h"

#define MAX_PROCS 8

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY,
    PROC_RUNNING,
    PROC_BLOCKED,
    PROC_WAITING_MEM,
    PROC_TERMINATED
} proc_state_t;

typedef struct {
    uint32_t pid;
    char name[16];
    proc_state_t state;
    uint32_t burst_remaining;
    uint32_t quantum_used;
    uint32_t esp;
} pcb_t;

void rr_init(uint32_t time_quantum);
int32_t rr_add_process(const char *name, uint32_t burst_ticks);
void rr_tick(void);
void rr_dump_table(void);
bool rr_set_state(uint32_t pid, proc_state_t state);
const pcb_t *rr_get_procs(void);
uint32_t     rr_get_quantum(void);
void         rr_set_quantum(uint32_t q);
uint32_t     rr_get_current_pid(void);
bool         rr_kill_process(uint32_t pid);

#endif
