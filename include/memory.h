#ifndef CHICKENV_MEMORY_H
#define CHICKENV_MEMORY_H

#include "types.h"

#define NUM_PARTITIONS 4
#define PARTITION_SIZE_KB 64

typedef struct {
    uint32_t id;
    uint32_t base_addr;
    uint32_t size_kb;
    bool occupied;
    uint32_t owner_pid;
} mem_partition_t;

void mem_init(uint32_t pool_base_addr);
int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb);
bool mem_free_by_pid(uint32_t pid);
void mem_dump_partitions(void);

#endif
