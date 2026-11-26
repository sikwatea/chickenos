#include "memory.h"
#include "vga.h"

static mem_partition_t partitions[NUM_PARTITIONS];

void mem_init(uint32_t pool_base_addr) {
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        partitions[i].id = i;
        partitions[i].base_addr = pool_base_addr + (i * PARTITION_SIZE_KB * 1024U);
        partitions[i].size_kb = PARTITION_SIZE_KB;
        partitions[i].occupied = false;
        partitions[i].owner_pid = 0;
    }
}

int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb) {
    if (req_kb == 0 || req_kb > PARTITION_SIZE_KB) {
        return -1;
    }
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (!partitions[i].occupied) {
            partitions[i].occupied = true;
            partitions[i].owner_pid = pid;
            return (int32_t)partitions[i].id;
        }
    }
    return -2;
}

bool mem_free_by_pid(uint32_t pid) {
    bool freed = false;
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (partitions[i].occupied && partitions[i].owner_pid == pid) {
            partitions[i].occupied = false;
            partitions[i].owner_pid = 0;
            freed = true;
        }
    }
    return freed;
}

void mem_dump_partitions(void) {
    vga_print("[MEM] Fixed Partitions (64KB each):\n");
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        vga_print("  Part ");
        vga_print_int((int32_t)partitions[i].id);
        vga_print(": ");
        if (partitions[i].occupied) {
            vga_print("BUSY PID=");
            vga_print_int((int32_t)partitions[i].owner_pid);
        } else {
            vga_print("FREE");
        }
        vga_print("\n");
    }
}
