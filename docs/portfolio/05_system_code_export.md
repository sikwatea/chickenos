# V. System Code

## System Code Export Instructions

### Instructions for Exporting System Code to `CpE3106 Portfolio.docx`

1. **Export Source Listings:**
   - **Kernel Source Listings:** Export the source code from `kernel/kernel_main.c`, `kernel/io.c`, `kernel/vga.c`, `kernel/scheduler.c`, `kernel/memory.c`, and `kernel/deadlock_rag.c` to `CpE3106 Portfolio.docx` in 2 columns per page, using Arial Narrow font at 8pt.
   - **Tests:** Export the source code from `tests/host_logic_tests.c` to `CpE3106 Portfolio.docx` in 2 columns per page, using Arial Narrow font at 8pt.

2. **Format Source Listings:**
   - Ensure each source file is formatted to fit within 2 columns on a single page of `CpE3106 Portfolio.docx`.
   - Use the following template for each source file:
     ```c
     /* Source code listing */
     ```
     Replace `/* Source code listing */` with the actual source code.

3. **Export to `CpE3106 Portfolio.docx`:**
   - Use a text editor or a markdown editor to copy the formatted source listings into `CpE3106 Portfolio.docx`.
   - Ensure the document is saved as `CpE3106 Portfolio.docx` and is formatted as specified.

### Example Source Listing Format

#### Kernel Main
```c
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
```

#### Host Logic Tests
```c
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
```

### Final Steps
1. **Save the Document:** Save the `CpE3106 Portfolio.docx` file.
2. **Verify the Format:** Ensure the document is formatted as specified (2 columns per page, Arial Narrow, 8pt).

By following these instructions, you can successfully export the system code to `CpE3106 Portfolio.docx` for your project documentation.

---
