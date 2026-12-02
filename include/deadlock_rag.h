#ifndef CHICKENV_DEADLOCK_RAG_H
#define CHICKENV_DEADLOCK_RAG_H

#include "types.h"
#include "process.h"

#define MAX_RAG_PROCS MAX_PROCS
#define MAX_RAG_RES   4

typedef enum {
    RAG_GRANTED = 0,
    RAG_WAITING,
    RAG_DENIED_CYCLE,
    RAG_ERR_INVALID
} rag_req_status_t;

void rag_init(void);
rag_req_status_t rag_request_resource(uint32_t proc_slot, uint32_t res_id);
rag_req_status_t rag_request_by_pid(uint32_t pid, uint32_t res_id);
bool rag_release_resource(uint32_t proc_slot, uint32_t res_id);
bool rag_release_by_pid(uint32_t pid, uint32_t res_id);
void rag_release_all(uint32_t proc_slot);
bool rag_has_cycle(void);
int32_t rag_get_holder(uint32_t res_id);
bool rag_is_waiting(uint32_t proc_slot, uint32_t res_id);

#endif