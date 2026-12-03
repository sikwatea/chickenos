#include "memory.h"

static mem_partition_t partitions[NUM_PARTITIONS];
static const uint32_t partition_sizes_kb[NUM_PARTITIONS] = {
    PARTITION_SIZE_KB, PARTITION_SIZE_KB, PARTITION_SIZE_KB
};

void mem_init(uint32_t pool_base_addr) {
    uint32_t offset_kb = 0;
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        partitions[i].id = i;
        partitions[i].base_addr = pool_base_addr + (offset_kb * 1024U);
        partitions[i].size_kb = partition_sizes_kb[i];
        partitions[i].occupied = false;
        partitions[i].owner_pid = 0;
        partitions[i].allocated_kb = 0;
        offset_kb += partition_sizes_kb[i];
    }
}

int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb) {
    if (req_kb == 0 || req_kb > PARTITION_SIZE_KB) {
        return MEM_ERR_INVALID;
    }

    /* Return existing partition if this PID already owns one */
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (partitions[i].occupied && partitions[i].owner_pid == pid) {
            return (int32_t)partitions[i].id;
        }
    }

    /* First Fit: select the lowest-indexed free 300 KB partition */
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (!partitions[i].occupied && partitions[i].size_kb >= req_kb) {
            partitions[i].occupied = true;
            partitions[i].owner_pid = pid;
            partitions[i].allocated_kb = req_kb;
            return (int32_t)i;
        }
    }

    return MEM_ERR_NO_SPACE;
}

bool mem_free_by_pid(uint32_t pid) {
    bool freed = false;
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (partitions[i].occupied && partitions[i].owner_pid == pid) {
            partitions[i].occupied = false;
            partitions[i].owner_pid = 0;
            partitions[i].allocated_kb = 0;
            freed = true;
        }
    }
    return freed;
}

const mem_partition_t *mem_get_partitions(void) {
    return partitions;
}