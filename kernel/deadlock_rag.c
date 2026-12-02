#include "deadlock_rag.h"

#define TOTAL_NODES (MAX_RAG_PROCS + MAX_RAG_RES)

static bool adj[TOTAL_NODES][TOTAL_NODES];
static int32_t res_holder[MAX_RAG_RES];

static bool dfs_cycle(uint32_t u, uint8_t *state) {
    state[u] = 1; /* Visiting (gray) */
    for (uint32_t v = 0; v < TOTAL_NODES; v++) {
        if (!adj[u][v]) continue;
        if (state[v] == 1) return true;
        if (state[v] == 0 && dfs_cycle(v, state)) return true;
    }
    state[u] = 2; /* Visited (black) */
    return false;
}

static bool rag_proc_has_any_wait(uint32_t proc_slot) {
    for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
        if (adj[proc_slot][MAX_RAG_PROCS + r]) {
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

bool rag_has_cycle(void) {
    uint8_t state[TOTAL_NODES];
    for (uint32_t i = 0; i < TOTAL_NODES; i++) {
        state[i] = 0;
    }
    for (uint32_t i = 0; i < TOTAL_NODES; i++) {
        if (state[i] == 0 && dfs_cycle(i, state)) {
            return true;
        }
    }
    return false;
}

rag_req_status_t rag_request_resource(uint32_t proc_slot, uint32_t res_id) {
    if (proc_slot >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) {
        return RAG_ERR_INVALID;
    }

    uint32_t pid = proc_pid_by_slot(proc_slot);
    if (pid == 0) {
        return RAG_ERR_INVALID;
    }

    uint32_t p_node = proc_slot;
    uint32_t r_node = MAX_RAG_PROCS + res_id;

    /* Already holds this resource */
    if (res_holder[res_id] == (int32_t)proc_slot) {
        return RAG_GRANTED;
    }

    /* Already waiting on this resource */
    if (adj[p_node][r_node]) {
        return RAG_WAITING;
    }

    if (res_holder[res_id] == -1) {
        /* Resource is free: tentatively assign R -> P and verify safety */
        adj[r_node][p_node] = true;
        res_holder[res_id] = (int32_t)proc_slot;
        if (rag_has_cycle()) {
            adj[r_node][p_node] = false;
            res_holder[res_id] = -1;
            return RAG_DENIED_CYCLE;
        }
        return RAG_GRANTED;
    } else {
        /* Resource is busy: tentatively add request P -> R and verify safety */
        adj[p_node][r_node] = true;
        if (rag_has_cycle()) {
            adj[p_node][r_node] = false;
            return RAG_DENIED_CYCLE;
        }
        /* Safe wait: transition process to BLOCKED and remove from CPU */
        proc_set_state(pid, PROC_BLOCKED);
        return RAG_WAITING;
    }
}

rag_req_status_t rag_request_by_pid(uint32_t pid, uint32_t res_id) {
    int32_t slot = proc_slot_by_pid(pid);
    if (slot < 0) return RAG_ERR_INVALID;
    return rag_request_resource((uint32_t)slot, res_id);
}

bool rag_release_resource(uint32_t proc_slot, uint32_t res_id) {
    if (proc_slot >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) {
        return false;
    }

    uint32_t p_node = proc_slot;
    uint32_t r_node = MAX_RAG_PROCS + res_id;

    bool had_edge = adj[p_node][r_node] || adj[r_node][p_node];
    adj[p_node][r_node] = false;
    adj[r_node][p_node] = false;

    if (res_holder[res_id] == (int32_t)proc_slot) {
        res_holder[res_id] = -1;
        /* Grant resource to the first waiting process and wake it if unblocked */
        for (uint32_t p = 0; p < MAX_RAG_PROCS; p++) {
            if (adj[p][r_node]) {
                adj[p][r_node] = false;
                adj[r_node][p] = true;
                res_holder[res_id] = (int32_t)p;

                uint32_t wake_pid = proc_pid_by_slot(p);
                if (wake_pid > 0 && !rag_proc_has_any_wait(p)) {
                    proc_set_state(wake_pid, PROC_READY);
                }
                break;
            }
        }
        return true;
    }

    /* If process canceled its own pending request and has no other waits, wake it */
    if (had_edge) {
        uint32_t pid = proc_pid_by_slot(proc_slot);
        if (pid > 0 && !rag_proc_has_any_wait(proc_slot)) {
            pcb_t *pcb = proc_get_by_pid(pid);
            if (pcb && pcb->state == PROC_BLOCKED) {
                proc_set_state(pid, PROC_READY);
            }
        }
    }

    return had_edge;
}

bool rag_release_by_pid(uint32_t pid, uint32_t res_id) {
    int32_t slot = proc_slot_by_pid(pid);
    if (slot < 0) return false;
    return rag_release_resource((uint32_t)slot, res_id);
}

void rag_release_all(uint32_t proc_slot) {
    if (proc_slot >= MAX_RAG_PROCS) return;
    for (uint32_t r = 0; r < MAX_RAG_RES; r++) {
        rag_release_resource(proc_slot, r);
    }
}

int32_t rag_get_holder(uint32_t res_id) {
    if (res_id >= MAX_RAG_RES) return -1;
    return res_holder[res_id];
}

bool rag_is_waiting(uint32_t proc_slot, uint32_t res_id) {
    if (proc_slot >= MAX_RAG_PROCS || res_id >= MAX_RAG_RES) return false;
    return adj[proc_slot][MAX_RAG_PROCS + res_id];
}