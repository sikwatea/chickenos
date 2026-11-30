#ifndef CHICKENV_DEADLOCK_RAG_H
#define CHICKENV_DEADLOCK_RAG_H

#include "types.h"

#define MAX_RAG_PROCS 4
#define MAX_RAG_RES   4

void rag_init(void);
bool rag_request_resource(uint32_t proc_id, uint32_t res_id);
void rag_release_resource(uint32_t proc_id, uint32_t res_id);
void rag_release_all(uint32_t proc_id);
bool rag_has_cycle(void);
void rag_dump_state(void);

/*helper functions to tie RAG & Scheduler together*/
bool rag_helper_request(uint32_t proc_slot, uint32_t res_id);
void rag_helper_release(uint32_t proc_slot, uint32_t res_id);
void rag_helper_on_process_exit(uint32_t proc_slot);

int32_t rag_get_holder(uint32_t res_id);
bool    rag_is_waiting(uint32_t proc_id, uint32_t res_id);

#endif
