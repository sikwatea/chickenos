#include "memory.h"
#include "vga.h"

static mem_partition_t partitions[NUM_PARTITIONS];
static const uint32_t partition_sizes_kb[NUM_PARTITIONS] = {100, 250, 500};
static mem_fit_t fit_algorithm = MEM_FIT_FIRST;

typedef struct {
    uint32_t pid;
    uint32_t req_kb;
    bool active;
} mem_waiting_request_t;

static mem_waiting_request_t waiting[MAX_MEM_WAITING];
static uint32_t waiting_count;

void mem_set_fit(mem_fit_t fit) {
    if (fit <= MEM_FIT_WORST) {
        fit_algorithm = fit;
    }
}

mem_fit_t mem_get_fit(void) {
    return fit_algorithm;
}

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
    fit_algorithm = MEM_FIT_FIRST;
    waiting_count = 0;
    for (uint32_t i = 0; i < MAX_MEM_WAITING; i++) {
        waiting[i].active = false;
        waiting[i].pid = 0;
        waiting[i].req_kb = 0;
    }
}

int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb) {
    if (req_kb == 0 || req_kb > partition_sizes_kb[NUM_PARTITIONS - 1]) {
        return MEM_ERR_INVALID;
    }

    /* If this pid already has a partition, just return it. */
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (partitions[i].occupied && partitions[i].owner_pid == pid) {
            return (int32_t)partitions[i].id;
        }
    }

    /* First Fit takes the first free partition that is big enough.
       Best Fit keeps the smallest one that fits.
       Worst Fit keeps the largest one that fits. */
    int32_t selected = -1;
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        if (partitions[i].occupied || partitions[i].size_kb < req_kb) {
            continue;
        }

        if (selected < 0) {
            selected = (int32_t)i;
            continue;
        }

        if (fit_algorithm == MEM_FIT_BEST &&
            partitions[i].size_kb < partitions[selected].size_kb) {
            selected = (int32_t)i;
        } else if (fit_algorithm == MEM_FIT_WORST &&
                   partitions[i].size_kb > partitions[selected].size_kb) {
            selected = (int32_t)i;
        }
    }

    if (selected < 0) {
        return MEM_ERR_NO_SPACE;
    }

    partitions[selected].occupied = true;
    partitions[selected].owner_pid = pid;
    partitions[selected].allocated_kb = req_kb;
    return selected;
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

int32_t mem_request(uint32_t pid, uint32_t req_kb) {
    int32_t slot = mem_alloc_fixed(pid, req_kb);
    if (slot >= 0 || slot == MEM_ERR_INVALID) {
        return slot;
    }

    /* No free partition fits: put the request in the waiting list. */
    mem_cancel_wait(pid);
    for (uint32_t i = 0; i < MAX_MEM_WAITING; i++) {
        if (!waiting[i].active) {
            waiting[i].active = true;
            waiting[i].pid = pid;
            waiting[i].req_kb = req_kb;
            waiting_count++;
            return MEM_QUEUED;
        }
    }
    return MEM_ERR_QUEUE_FULL;
}

uint32_t mem_try_admit_waiting(void) {
    uint32_t admitted = 0;
    for (uint32_t i = 0; i < MAX_MEM_WAITING && waiting_count > 0; i++) {
        if (!waiting[i].active) continue;

        int32_t slot = mem_alloc_fixed(waiting[i].pid, waiting[i].req_kb);
        if (slot >= 0) {
            waiting[i].active = false;
            waiting[i].pid = 0;
            waiting[i].req_kb = 0;
            waiting_count--;
            admitted++;
        }
    }
    return admitted;
}

void mem_cancel_wait(uint32_t pid) {
    for (uint32_t i = 0; i < MAX_MEM_WAITING; i++) {
        if (waiting[i].active && waiting[i].pid == pid) {
            waiting[i].active = false;
            waiting[i].pid = 0;
            waiting[i].req_kb = 0;
            waiting_count--;
        }
    }
}

bool mem_is_waiting(uint32_t pid) {
    for (uint32_t i = 0; i < MAX_MEM_WAITING; i++) {
        if (waiting[i].active && waiting[i].pid == pid) {
            return true;
        }
    }
    return false;
}

uint32_t mem_waiting_count(void) {
    return waiting_count;
}

void mem_dump_partitions(void) {
    vga_print("[MEM] Fixed Partitions:\n");
    vga_print("  Policy=");
    if (fit_algorithm == MEM_FIT_FIRST) vga_print("FIRST FIT");
    else if (fit_algorithm == MEM_FIT_BEST) vga_print("BEST FIT");
    else vga_print("WORST FIT");
    vga_print("\n");
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        vga_print("  Part ");
        vga_print_int((int32_t)partitions[i].id);
        vga_print(" (");
        vga_print_int((int32_t)partitions[i].size_kb);
        vga_print("KB): ");
        if (partitions[i].occupied) {
            vga_print("BUSY PID=");
            vga_print_int((int32_t)partitions[i].owner_pid);
            vga_print(" req=");
            vga_print_int((int32_t)partitions[i].allocated_kb);
            vga_print("KB");
        } else {
            vga_print("FREE");
        }
        vga_print("\n");
    }
    vga_print("  Waiting requests=");
    vga_print_int((int32_t)waiting_count);
    vga_print("\n");
}

const mem_partition_t *mem_get_partitions(void) {
    return partitions;
}
