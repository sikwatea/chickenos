#ifndef CHICKENV_MEMORY_H
#define CHICKENV_MEMORY_H

#include "types.h"

#define NUM_PARTITIONS  3
#define MAX_MEM_WAITING 8

/* Return codes for mem_alloc_fixed() / mem_request() */
#define MEM_ERR_INVALID    (-1)  /* req_kb is 0 or bigger than the largest partition */
#define MEM_ERR_NO_SPACE   (-2)  /* mem_alloc_fixed(): no free partition fits */
#define MEM_QUEUED         (-2)  /* mem_request(): request was queued (set WAITING_MEM) */
#define MEM_ERR_QUEUE_FULL (-3)  /* mem_request(): waiting queue is full */
/* Any value >= 0 is the partition index that was allocated. */

typedef enum {
    MEM_FIT_FIRST = 0,
    MEM_FIT_BEST,
    MEM_FIT_WORST
} mem_fit_t;

typedef struct {
    uint32_t id;
    uint32_t base_addr;
    uint32_t size_kb;
    bool occupied;
    uint32_t owner_pid;
    uint32_t allocated_kb;
} mem_partition_t;

void mem_init(uint32_t pool_base_addr);
void mem_set_fit(mem_fit_t fit);
mem_fit_t mem_get_fit(void);
int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb);

/* After freeing, call mem_try_admit_waiting() so queued programs can use the space. */
bool mem_free_by_pid(uint32_t pid);

int32_t mem_request(uint32_t pid, uint32_t req_kb);

/* Returns how many waiting programs were admitted. */
uint32_t mem_try_admit_waiting(void);

void mem_cancel_wait(uint32_t pid);
bool mem_is_waiting(uint32_t pid);
uint32_t mem_waiting_count(void);
void mem_dump_partitions(void);

const mem_partition_t *mem_get_partitions(void);

#endif
