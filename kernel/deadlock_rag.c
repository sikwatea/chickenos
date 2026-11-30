#include "deadlock_rag.h"
#include "vga.h"

#define TOTAL_NODES (MAX_RAG_PROCS + MAX_RAG_RES)

static bool adj[TOTAL_NODES][TOTAL_NODES];
static int32_t res_holder[MAX_RAG_RES];

static bool dfs_cycle(uint32_t u, uint8_t *state) {
    state[u] = 1;
    for (uint32_t v = 0; v < TOTAL_NODES; v++) {
        if (!adj[u][v]) continue;
        if (state[v] == 1) return true;
        if (state[v] == 0 && dfs_cycle(v, state)) return true;
    }
    state[u] = 2;
    return false;
}

bool rag_has_cycle(void) {
    uint8_t state[TOTAL_NODES];
    for (uint32_t i = 0; i < TOTAL_NODES; i++) state[i] = 0;

    for (uint32_t i = 0; i < TOTAL_NODES; i++) {
        if (state[i] == 0 && dfs_cycle(i, state)) {
            return true;
        }
    }
    return false;
}

void rag_init(void) {
    for (uint32_t i = 0; i < TOTAL_NODES; i++) {
        for (uint32_t j = 0; j < TOTAL_NODES; j++) {
            adj[i][j] = false;
        }
    }
    for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
        res_holder[r] = -1;
    }
}

bool rag_request_resource(uint32_t proc_id, uint32_t res_id) {
    if (proc_id >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) return false;

    uint32_t p_node = proc_id;
    uint32_t r_node = MAX_RAG_PROCS + res_id;

    if (res_holder[res_id] == (int32_t)proc_id) {
        return true;
    }

    if (res_holder[res_id] == -1) {
        adj[r_node][p_node] = true;
        res_holder[res_id] = (int32_t)proc_id;
        if (rag_has_cycle()) {
            adj[r_node][p_node] = false;
            res_holder[res_id] = -1;
            return false;
        }
        return true;
    } else {
        adj[p_node][r_node] = true;
        if (rag_has_cycle()) {
            adj[p_node][r_node] = false;
            return false;
        }
        return true;
    }
}

void rag_release_resource(uint32_t proc_id, uint32_t res_id) {
    if (proc_id >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) return;
    uint32_t p_node = proc_id;
    uint32_t r_node = MAX_RAG_PROCS + res_id;

    adj[p_node][r_node] = false;
    adj[r_node][p_node] = false;
    if (res_holder[res_id] == (int32_t)proc_id) {
        res_holder[res_id] = -1;
        for (uint32_t p = 0; p < MAX_RAG_PROCS; p++) {
            if (adj[p][r_node]) {
                adj[p][r_node] = false;
                adj[r_node][p] = true;
                res_holder[res_id] = (int32_t)p;
                break;
            }
        }
    }
}

void rag_release_all(uint32_t proc_id) {
    if (proc_id >= MAX_RAG_PROCS) return;
    for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
        rag_release_resource(proc_id, r);
    }
}

void rag_dump_state(void) {
    vga_print("[RAG] Holders (-1=FREE):\n");
    for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
        vga_print("  R");
        vga_print_int((int32_t)r);
        vga_print(" -> P");
        vga_print_int(res_holder[r]);
        vga_print("\n");
    }

    vga_print("[RAG] Pending Requests (P -> R):\n");
    for (uint32_t p = 0; p < MAX_RAG_PROCS; p++) {
        for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
            if (adj[p][MAX_RAG_PROCS + r]) {
                vga_print("  P");
                vga_print_int((int32_t)p);
                vga_print(" -> R");
                vga_print_int((int32_t)r);
                vga_print("\n");
            }
        }
    }
}

bool rag_helper_request(uint32_t proc_slot, uint32_t res_id) {
    if (proc_slot >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) {
        return false;
    }
    return rag_request_resource(proc_slot, res_id);
}

void rag_helper_release(uint32_t proc_slot, uint32_t res_id) {
    if (proc_slot >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) {
        return;
    }
    rag_release_resource(proc_slot, res_id);
}

void rag_helper_on_process_exit(uint32_t proc_slot) {
    if (proc_slot >= MAX_RAG_PROCS) {
        return;
    }
    rag_release_all(proc_slot);
}

int32_t rag_get_holder(uint32_t res_id) {
    if (res_id >= MAX_RAG_RES) return -1;
    return res_holder[res_id];
}

bool rag_is_waiting(uint32_t proc_id, uint32_t res_id) {
    if (proc_id >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) return false;
    return adj[proc_id][MAX_RAG_PROCS + res_id];
}
