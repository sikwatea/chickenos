#include <assert.h>
#include <stdio.h>
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

int main(void) {
    mem_init(0x00100000);
    assert(mem_alloc_fixed(1, 32) == 0);
    assert(mem_alloc_fixed(2, 65) == -1);
    assert(mem_free_by_pid(1) == true);

    rag_init();
    assert(rag_request_resource(0, 0) == true);
    assert(rag_request_resource(1, 1) == true);
    assert(rag_request_resource(0, 1) == true);
    assert(rag_request_resource(1, 0) == false);

    printf("All host logic assertions passed.\n");
    return 0;
}
