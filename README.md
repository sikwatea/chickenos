# CHiCKenOS (CpE 3106 – Group 1)

## Overview
**CHiCKenOS** is a bootable 32-bit x86 operating system written from scratch in **x86 Assembly (NASM)** and **freestanding 32-bit C (GCC)** (`-m32 -ffreestanding -nostdlib`). Built for **CpE 3106 (Operating Systems)** at the **University of San Carlos (USC)**, it boots from a legacy BIOS Master Boot Record (MBR) into 32-bit Protected Mode and launches a real-time, interactive **80×50 Multi-Pane System Monitor & Stress-Test Suite** decorated with a poultry/coop theme alongside standard operating system terminology.

It implements and visually proves three core kernel subsystems running concurrently:
1. **Round Robin (RR) Process Scheduling (*The Flock / Feeding Line*)**: Preemptive time-sliced CPU scheduling with dynamic quantum adjustment (`quantum <ticks>`), process lifecycle management (`spawn`, `kill`), and a live scrolling Gantt timeline.
2. **Fixed-Size Memory Partition Management (*The Coop*)**: Contiguous `850 KB` memory pool divided into three fixed nests/partitions (`100 KB`, `250 KB`, `500 KB`) supporting First-Fit, Best-Fit, and Worst-Fit allocation policies, real-time internal fragmentation visualization, and waiting-queue admission.
3. **Resource Allocation Graph (RAG) Deadlock Avoidance (*Fox Guard*)**: Bipartite resource-process adjacency matrix with 3-color Depth-First Search (DFS) cycle detection that intercepts and rolls back unsafe resource requests before circular waits can occur.

---

## System Architecture & Features

### 1. Bootloader & 80×50 VGA Initialization (`boot/boot.asm`, `boot/entry.asm`)
- **Real-Mode Setup (`0x00007C00`):** Initializes real-mode segments and stack (`0x7C00`), prints `"CHiCKenOS is hatching..."` via BIOS teletype (`INT 10h, AH=0x0E`), and enables the **A20 address line** via the Fast A20 Gate (`port 0x92`).
- **CHS-Aware Multi-Sector Disk Loader:** Reads `64` sectors (`32,768` bytes / `32 KB`) from the 1.44 MB floppy image (`build/chickenos.img`) into physical address `0x00010000` one 512-byte sector at a time (`INT 13h, AH=0x02`), automatically wrapping across sectors (`1–18`), heads (`0–1`), and cylinders to ensure compatibility on both QEMU and physical USB drives.
- **80×50 Hardware Text Mode:** Executes `INT 10h, AX=0x1112` before entering Protected Mode to load the 8×8 ROM font, expanding the memory-mapped VGA text console (`0x000B8000`) from `80×25` to **`80 columns × 50 rows`** (`4,000` cells).
- **Protected Mode Transition:** Loads a 3-entry flat Global Descriptor Table (Null, 4 GB Ring-0 Code `0x08`, 4 GB Ring-0 Data `0x10`), sets `CR0.PE = 1`, sets `ESP = 0x0009FC00`, and jumps to `kernel_main()` at `0x00010000`.

### 2. Hardware Polling & Timer Subsystem (`include/io.h`, `kernel/io.c`)
Because the kernel runs in Protected Mode with hardware interrupts masked (`IF=0`), timing and keyboard input operate via deterministic port-mapped I/O:
- **8253/8254 Programmable Interval Timer (PIT):** Channel 0 runs in Mode 2 (Rate Generator) at $1,193,182\text{ Hz}$. `pit_tick_elapsed()` latches the hardware counter (`ports 0x43`/`0x40`) and generates a **`100 ms` tick** every $119,318$ cycles.
- **8042 PS/2 Keyboard Polling:** `kbd_poll_char()` reads status port `0x64` and scancode port `0x60`, translating US QWERTY Set 1 scancodes (including Shift, `Backspace`, and `Enter`) into ASCII characters without blocking the render or scheduler loops.

### 3. Core Kernel Subsystems
- **Round Robin Scheduler (`include/scheduler.h`, `kernel/scheduler.c`):**
  - Manages up to `MAX_PROCS = 8` Process Control Blocks (`pcb_t`) tracking `pid`, `name[16]`, `state` (`PROC_UNUSED`, `PROC_READY`, `PROC_RUNNING`, `PROC_BLOCKED`, `PROC_WAITING_MEM`, `PROC_TERMINATED`), `burst_remaining` (*Pecks*), and `quantum_used`.
  - Uses a circular FIFO `ready_q` (`q_push` / `q_pop`). `kernel_main()` calls `rr_tick()` every **3 PIT ticks (`300 ms`)**, decrementing `burst_remaining` and preempting processes back to `PROC_READY` once `quantum_used >= time_quantum` (default `2` ticks).
- **Fixed-Size Memory Partition Manager (`include/memory.h`, `kernel/memory.c`):**
  - Subdivides physical memory starting at `0x00100000` into `NUM_PARTITIONS = 3` contiguous partitions totaling **`850 KB`**: **Nest 0 (`100 KB`)**, **Nest 1 (`250 KB`)**, and **Nest 2 (`500 KB`)**.
  - Defaults to **Best-Fit (`MEM_FIT_BEST`)**, selecting the smallest free partition where `size_kb >= req_kb` to minimize internal fragmentation ($\text{size\_kb} - \text{req\_kb}$). Also implements `MEM_FIT_FIRST`, `MEM_FIT_WORST`, and a `MAX_MEM_WAITING = 8` admission queue (`mem_request()` / `mem_try_admit_waiting()`).
- **Resource Allocation Graph Deadlock Avoidance (`include/deadlock_rag.h`, `kernel/deadlock_rag.c`):**
  - Models `MAX_RAG_PROCS = 4` processes (`P0..P3`) and `MAX_RAG_RES = 4` single-instance resources (`R0..R3`) in an `8 × 8` directed boolean adjacency matrix (`adj[TOTAL_NODES][TOTAL_NODES]`) and `res_holder[4]` array.
  - Assignment edges ($R_r \rightarrow P_p$) represent held resources; request edges ($P_p \rightarrow R_r$) represent pending waits.
  - On every `rag_request_resource()`, `rag_has_cycle()` runs a **3-color Depth-First Search** (`0 = unvisited`, `1 = visiting`, `2 = visited`). If the tentative edge closes a directed cycle, the edge is immediately rolled back and the request is denied.

### 4. 80×50 Multi-Pane UI & Custom VGA DAC Palette (`include/ui.h`, `kernel/ui.c`)
- **Double-Buffered Rendering:** Writes all UI updates to an `8,000`-byte `shadow[50][80]` buffer in RAM before flushing atomically to `0x000B8000` via `ui_flush()`.
- **Custom 16-Color VGA DAC Theme (`ui_apply_palette()`):** Reprograms the VGA Attribute Controller (`0x3C0`) and DAC registers (`0x3C8`/`0x3C9`) with a warm earthy palette: `#774f20` (Darker Brown borders/status bar), `#d3b282` (Beige anchor text/active slots/SAFE banner), `#e6b05b` (Gold title/fragmentation/warnings), `#d07953` (Terracotta panel headers/capacities/Gantt tags), `#8b3e28` (Dark Rust OOM/RAG cycle alerts), and `#ffffff` (White input/labels).
- **6-Panel Layout (`80 × 50` Grid):**
  - **Panel 0 (`Rows 0–1`):** Top Status Bar displaying OS version, uptime (`Up: XXs`), active Round Robin `Quantum`, `Active Procs`, and `Allocated RAM: XXX/850 KB`.
  - **Panel 1 (`Rows 3–17, Cols 0–47`):** `[1] FLOCK PCB` table listing `PID`, `Name`, `St` (`RUN`, `RDY`, `BLK`, `MEM`, `END`), assigned `Nest`, remaining `Pecks`, and `QUsed`.
  - **Panel 3 (`Rows 3–17, Cols 49–79`):** `[3] THE COOP: PARTITIONS` displaying `Nest 0..2`, capacity, owner PID or `EMPTY`, 16-character ASCII utilization bar (`[#...]`), and internal fragmentation (`F:xxK`).
  - **Panel 2 (`Rows 19–21, Cols 0–79`):** `[2] FEEDING LINE: ROUND ROBIN GANTT TIMELINE` showing a scrolling ring buffer of `[Px]` time-slice tags.
  - **Panel 4 (`Rows 23–26, Cols 0–79`):** `[4] FOX GUARD: RESOURCE ALLOCATION GRAPH (RAG)` showing the `[RAG STATUS: SAFE - NO CYCLES]` banner and live directed edges (`R0->P0`, `P0->R1`, etc.).
  - **Panel 5A (`Rows 28–48, Cols 1–38`):** `[5A] COOP SHELL` bounded-scrolling interactive terminal with an ASCII chick welcome banner and `coop> ` prompt.
  - **Panel 5B (`Rows 28–48, Cols 41–78`):** `[5B] FARMER'S AUDIT & RAG LOG` bounded-scrolling event log recording allocations, OOM rejections, kills, quantum changes, and RAG cycle blocks.

### 5. Interactive Coop Shell Commands (`include/shell.h`, `kernel/shell.c`)
On boot, `kernel_main()` automatically runs `demo 1` so all panels are populated immediately upon running `make qemu`.

| Command | Syntax | Description |
| :--- | :--- | :--- |
| `help` | `help` | Lists all available shell commands and arguments inside Panel 5A. |
| `spawn` | `spawn <name> <size_kb>` | Creates a process (`12`-peck burst) in the Round Robin queue and allocates a Best-Fit fixed partition; logs an OOM rejection if no free nest fits `<size_kb>`. |
| `kill` | `kill <pid>` | Terminates `<pid>`, frees its memory partition back to `EMPTY`, admits waiting requests, and releases its RAG resource locks. |
| `quantum` | `quantum <ticks>` | Dynamically changes the Round Robin time slice (`1 tick = 300 ms`), altering preemption speed on the Panel 2 Gantt timeline. |
| `deadlock_test` | `deadlock_test` | Resets the RAG and runs a step-by-step 2-process circular wait test (`P0` holds `R0` & requests `R1`; `P1` holds `R1` & requests `R0`), showing DFS cycle detection blocking `P1 -> R0`. |
| `mem_stress` | `mem_stress` | Spawns four processes (`17 KB`, `65 KB`, `110 KB`, and `90 KB`) to showcase internal fragmentation (`F:83K`, `F:185K`, `F:390K`) and OOM rejection. |
| `demo` | `demo [1\|2\|3]` | Resets kernel state and runs one of three showcase scenarios:<br>• `demo 1` *(default)*: Internal fragmentation, OOM rejection, and 2-process RAG cycle prevention.<br>• `demo 2`: High-frequency Round Robin (`Quantum = 1`) with tight Best-Fit allocations (`90 KB`, `230 KB`, `475 KB` = `795/850 KB`).<br>• `demo 3`: Transitive 3-process, 3-resource RAG chain (`R0->P0->R1->P1->R2->P2`) intercepting a 3-hop cycle when `P2` requests `R0`. |
| `cluck` | `cluck` | Easter egg command printing a coop status message and logging a farmer check in Panel 5B. |
| `peck` | `peck` | Easter egg command explaining how CPU burst "pecks" map to Round Robin ticks. |
| `clear` | `clear` | Clears Panel 5A terminal output while preserving Panel 5B logs and kernel state. |

---

## Build & Emulate
### Build Raw Disk Image
To build the raw disk image, run:
```bash
make
```
This compiles `boot/boot.asm`, `boot/entry.asm`, and all `kernel/*.c` modules, creating a 1.44 MB raw disk image named `build/chickenos.img`.

### Run in QEMU
To run the disk image in QEMU, use:
```bash
make qemu
```
This builds `build/chickenos.img` and launches it in `qemu-system-i386` via `scripts/run_qemu.sh`.

### Clean Build Artifacts
To clean up build artifacts, run:
```bash
make clean
```
This removes the `build/` directory and all generated object/image artifacts.

---

## Environment Variables & Configuration
### Environment Variables
| Variable | Default Value | Purpose |
| :--- | :--- | :--- |
| `AS` | `nasm` | Assembler executable for `boot/boot.asm` and `boot/entry.asm`. |
| `CC` | `gcc` | C compiler executable invoked with `-m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib`. |
| `LD` | `ld` | Linker executable invoked with `-m elf_i386 -T linker.ld`. |
| `OBJCOPY` | `objcopy` | Converts `build/kernel.elf` into flat binary `build/kernel.bin`. |
| `QEMU` | `qemu-system-i386` | x86 emulator executable for testing `build/chickenos.img`. |
| `KERNEL_SECTORS` | `64` | Number of 512-byte sectors read by `boot/boot.asm` (`64 * 512 = 32768` bytes max kernel size). |
| `IMG_TOTAL_SECTORS` | `2880` | Total 512-byte sectors in `build/chickenos.img` (`1474560` bytes / 1.44 MB). |
| `IMG_OUTPUT` | `build/chickenos.img` | Output path for the bootable raw disk image. |
| `TARGET_DRIVE` | *(unset)* | Block device path (e.g., `/dev/sdb`) used when flashing to physical media via `dd`. |

### Hardware & Memory Map Constants
| Constant / Symbol | Address / Value | Defined In | Purpose |
| :--- | :--- | :--- | :--- |
| Boot Sector Load Address | `0x00007C00` | `boot/boot.asm` (`ORG 0x7C00`) | Standard x86 BIOS MBR load address. |
| Kernel Load Address | `0x00010000` | `boot/boot.asm`, `linker.ld` | 32-bit kernel `.text.entry` base address (`64 KB`). |
| Protected Mode Stack Top | `0x0009FC00` | `boot/boot.asm` | Initial `ESP` below Extended BIOS Data Area (EBDA). |
| VGA Text Buffer | `0x000B8000` | `kernel/ui.c`, `kernel/vga.c` | `80×50` memory-mapped color text console (`8,000` bytes). |
| Fixed Memory Pool Base | `0x00100000` | `kernel/kernel_main.c`, `kernel/shell.c` | Start of `100KB`, `250KB`, and `500KB` fixed memory partitions (`850 KB` total). |

---

## Documentation
For detailed documentation and project specifications, refer to the `docs/portfolio` directory, which includes:
- `01_case_study.md`: Rationale and updated scope.
- `02_system_overview.md`: Boot and kernel architecture, top-level 80×50 console overview, and team roles.
- `03_systems_design.md`: Software architecture and data flow, process management, memory management, and deadlock avoidance.
- `04_screenshots_plan.md`: Labeled placeholders for QEMU boot, Round Robin ticks, Fixed Partition allocation/rejection, RAG cycle rejection, and physical drive boot.
- `05_system_code_export.md`: Instructions and concatenated source listings formatted for export to `CpE3106 Portfolio.docx` (2 columns per page, Arial Narrow, 8pt).
- `references.md`: References for x86 manuals, NASM/GCC documentation, and OS textbooks.
- `CpE3106_Portfolio_Checklist.md`: Verification checklist mapping each markdown file to `CpE3106 Portfolio.docx` sections.

## Additional Resources
For more information on NASM, GCC, and OS design, consult the following resources:
- NASM Documentation: <https://www.nasm.us/>
- GCC Documentation: <https://gcc.gnu.org/onlinedocs/>
- OS Textbooks: <https://www.google.com/search?q=os+textbooks>