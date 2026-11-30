# IV. Screenshots

## 4.1 QEMU Boot
- Boot the raw disk image `build/chickenos.img` in QEMU.
- Capture the QEMU window showing the boot process, including the BIOS MBR boot sector and the kernel loading.

## 4.2 Round Robin Ticks
- Run the QEMU instance in a loop to simulate Round Robin scheduling.
- Capture the QEMU window showing the process states and the tick progression.

## 4.3 Fixed-Size Memory Partition Allocation/Rejection
- Allocate and reject memory partitions using the `mem_alloc_fixed` and `mem_free_by_pid` functions.
- Capture the QEMU window showing the memory allocation and deallocation process.

## 4.4 Resource Allocation Graph (RAG) Cycle Rejection
- Request resources using the `rag_request_resource` function.
- Capture the QEMU window showing the resource allocation graph and cycle rejection.

## 4.5 Physical Drive Boot
- Flash the raw disk image `build/chickenos.img` to a physical removable drive (e.g., USB drive).
- Boot the physical drive in QEMU.
- Capture the QEMU window showing the boot process, including the BIOS MBR boot sector and the kernel loading.
