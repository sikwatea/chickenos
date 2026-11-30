#include <assert.h>
#include <stdio.h>
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

int main(void) {
    mem_init(0x00100000);
    assert(mem_alloc_fixed(1, 80) == 0);
    assert(mem_alloc_fixed(2, 180) == 1);
    assert(mem_alloc_fixed(3, 600) == -1);
    assert(mem_alloc_fixed(4, 200) == 2);

    mem_set_fit(MEM_FIT_BEST);
    mem_free_by_pid(1);
    mem_free_by_pid(2);
    assert(mem_alloc_fixed(5, 180) == 1);
    mem_free_by_pid(5);
    mem_set_fit(MEM_FIT_WORST);
    assert(mem_alloc_fixed(6, 180) == 2);

    mem_init(0x00100000);
    assert(mem_request(10, 120) == 1);
    assert(mem_request(11, 300) == 2);
    assert(mem_request(12, 180) == -2);
    assert(mem_waiting_count() == 1);
    mem_free_by_pid(10);
    assert(mem_try_admit_waiting() == 1);
    assert(mem_waiting_count() == 0);

    mem_init(0x00100000);
    assert(mem_alloc_fixed(1, 80) == 0);
    assert(mem_free_by_pid(1) == true);

    rag_init();
    assert(rag_request_resource(0, 0) == true);
    assert(rag_request_resource(1, 1) == true);
    assert(rag_request_resource(0, 1) == true);
    assert(rag_request_resource(1, 0) == false);

    printf("All host logic assertions passed.\n");
    return 0;
}
