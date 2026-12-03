#ifndef CHICKENV_MEMORY_H
#define CHICKENV_MEMORY_H

#include "types.h"

#define NUM_PARTITIONS   3
#define PARTITION_SIZE_KB 300U

#define MEM_ERR_INVALID  (-1) /* req_kb is 0 or > 300 KB */
#define MEM_ERR_NO_SPACE (-2) /* no free partition available */

typedef struct {
    uint32_t id;
    uint32_t base_addr;
    uint32_t size_kb;
    bool occupied;
    uint32_t owner_pid;
    uint32_t allocated_kb;
} mem_partition_t;

void mem_init(uint32_t pool_base_addr);
int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb);
bool mem_free_by_pid(uint32_t pid);
const mem_partition_t *mem_get_partitions(void);

#endif