#ifndef CHICKENV_PROCESS_H
#define CHICKENV_PROCESS_H

/*
 * CHiCKenOS Process Management (Casimera Espenido)
 *
 * Owns: the process table, the PCBs, the legal state transitions, the
 * READY queue and the WAITING_MEM (admission) queue.
 * Does NOT decide who runs next: the schedulers (FCFS / RR / SJF) look at
 * the ready queue through proc_ready_count()/proc_ready_at() and then call
 * proc_set_state() to dispatch.
 *
 * Names are prefixed (process_t, pstate_t, PS_*, PROC_TABLE_SIZE) so this
 * header can sit next to the existing scheduler.h without clashes.
 */

#include "types.h"

#define PROC_TABLE_SIZE 16
#define PROC_NAME_LEN   16

typedef enum {
    PS_UNUSED = 0,   /* free slot in the table                          */
    PS_NEW,          /* PCB created, memory not decided yet             */
    PS_READY,        /* has a partition, waiting for the CPU            */
    PS_RUNNING,      /* on the (single) virtual CPU                     */
    PS_WAITING_MEM,  /* no partition available: held in admission queue */
    PS_TERMINATED    /* finished or killed, partition released          */
} pstate_t;

typedef struct {
    uint32_t pid;
    char     name[PROC_NAME_LEN];
    pstate_t state;

    uint32_t mem_kb;          /* memory requested (from the file manager) */
    int32_t  partition;       /* partition slot, -1 if none               */

    uint32_t burst_time;      /* total CPU ticks needed                   */
    uint32_t remaining_time;  /* ticks still to run                       */

    uint32_t arrival_time;    /* tick when the PCB was created            */
    uint32_t start_time;      /* tick of first dispatch                   */
    uint32_t finish_time;     /* tick of termination                      */
    uint32_t waiting_time;    /* set at termination                       */
    uint32_t turnaround_time; /* set at termination                       */
    bool     started;         /* true once dispatched at least once       */
} process_t;

/* ---- lifecycle ---------------------------------------------------- */
void    proc_init(void);                        /* reset everything, clock = 0 */
int32_t proc_create(const char *name, uint32_t mem_kb, uint32_t burst);
                                                /* returns pid, or -1          */
int32_t proc_set_state(uint32_t pid, pstate_t to); /* 0 ok, -1 rejected        */
int32_t proc_finish(uint32_t pid);              /* RUNNING + remaining==0 only */
int32_t proc_kill(uint32_t pid);                /* any live state              */
void    proc_admit_waiting(void);               /* retry the admission queue   */
void    proc_tick(void);                        /* advance the simulated clock */
uint32_t proc_reap_terminated(void);            /* free finished slots         */

/* ---- queries (used by the schedulers and the shell) --------------- */
const process_t *proc_get(uint32_t pid);        /* NULL if unknown             */
uint32_t proc_now(void);
int32_t  proc_running_pid(void);                /* -1 if the CPU is idle       */
uint32_t proc_ready_count(void);
int32_t  proc_ready_at(uint32_t index);         /* 0 = head of the queue       */
uint32_t proc_waiting_count(void);
int32_t  proc_waiting_at(uint32_t index);

/* ---- output: backs the `ps` and `waitq` shell commands ------------- */
/* `out` receives one line at a time, each already ending in "\n"; pass your vga print function. */
void proc_dump_table(void (*out)(const char *line));
const char *proc_state_name(pstate_t s);

#endif