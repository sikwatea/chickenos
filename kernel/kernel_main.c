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
    int32_t slot0 = mem_alloc_fixed(1, 32);
    int32_t slot1 = mem_alloc_fixed(2, 64);
    vga_print("Alloc P1(32KB)->slot "); vga_print_int(slot0); vga_print("\n");
    vga_print("Alloc P2(64KB)->slot "); vga_print_int(slot1); vga_print("\n");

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
