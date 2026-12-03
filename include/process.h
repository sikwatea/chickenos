#ifndef CHICKENV_PROCESS_H
#define CHICKENV_PROCESS_H

#include "types.h"

#define MAX_PROCS       8
#define MAX_MEM_WAITING 3
#define PROC_NAME_LEN   16

#define PROC_ERR_TABLE_FULL (-1)
#define PROC_ERR_WAIT_FULL  (-2)
#define PROC_ERR_INVALID    (-3)

typedef enum {
    PROC_UNUSED = 0,
    PROC_NEW,
    PROC_READY,
    PROC_RUNNING,
    PROC_BLOCKED,
    PROC_WAITING_MEM,
    PROC_TERMINATED
} proc_state_t;

typedef struct {
    uint32_t pid;
    char name[PROC_NAME_LEN];
    proc_state_t state;
    uint32_t mem_kb;
    int32_t partition;
    uint32_t burst_remaining;
    uint32_t quantum_used;
} pcb_t;

void proc_init(void);
int32_t proc_create(const char *name, uint32_t mem_kb, uint32_t burst_ticks);
bool proc_set_state(uint32_t pid, proc_state_t to);
bool proc_kill(uint32_t pid);
uint32_t proc_admit_waiting(void);

/* Ready queue interface for the CPU scheduler */
int32_t proc_ready_pop(void);
uint32_t proc_ready_count(void);

/* PCB and slot/PID lookup helpers */
pcb_t *proc_get_by_pid(uint32_t pid);
pcb_t *proc_get_by_slot(uint32_t slot);
int32_t proc_slot_by_pid(uint32_t pid);
uint32_t proc_pid_by_slot(uint32_t slot);
const pcb_t *proc_get_table(void);

#endif