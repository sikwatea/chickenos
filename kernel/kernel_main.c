#include "vga.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

void kernel_main(void) {
    vga_clear(0x07);
    vga_set_color(0x0E);
    vga_print("=== CHiCKenOS v0.1 (CpE 3106 - USC) ===\n");
    vga_set_color(0x0F);

    mem_init(0x00100000);
    mem_set_fit(MEM_FIT_BEST);
    int32_t slot0 = mem_alloc_fixed(1, 80);
    int32_t slot1 = mem_alloc_fixed(2, 180);
    vga_print("Alloc P1(80KB)->slot "); vga_print_int(slot0); vga_print("\n");
    vga_print("Alloc P2(180KB)->slot "); vga_print_int(slot1); vga_print("\n");
    int32_t slot2 = mem_alloc_fixed(3, 450);
    vga_print("Alloc P3(450KB)->slot "); vga_print_int(slot2); vga_print("\n");
    int32_t waiting_slot = mem_request(4, 300);
    vga_print("Request P4(300KB)->");
    vga_print_int(waiting_slot);
    vga_print(" (waiting)\n");
    mem_free_by_pid(3);
    uint32_t admitted = mem_try_admit_waiting();
    vga_print("Admitted waiting requests=");
    vga_print_int((int32_t)admitted);
    vga_print("\n");
    mem_dump_partitions();

    rr_init(2);
    rr_add_process("init", 3);
    rr_add_process("workerA", 4);
    for (int t = 0; t < 4; t++) {
        rr_tick();
    }
    rr_dump_table();

    rag_init();
    bool ok1 = rag_request_resource(0, 0);
    bool ok2 = rag_request_resource(1, 1);
    bool ok3 = rag_request_resource(0, 1);
    bool ok4 = rag_request_resource(1, 0);
    vga_print("RAG reqs ok=");
    vga_print_int(ok1 && ok2 && ok3);
    vga_print(" blocked_cycle=");
    vga_print_int(!ok4);
    vga_print("\n");
    rag_dump_state();

    vga_set_color(0x0A);
    vga_print("\nKernel demo complete. Halting CPU.\n");
}
