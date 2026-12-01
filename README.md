# CHiCKenOS (CpE 3106 – Group 1)

## 1. Overview
**CHiCKenOS** is a custom, bootable 32-bit x86 operating system written from scratch in **x86 Assembly (NASM)** and **freestanding 32-bit C (GCC)** without standard library dependencies (`-nostdlib -ffreestanding`). Built for the **CpE 3106 (Operating Systems)** course at the **University of San Carlos (USC)**, CHiCKenOS boots directly from a legacy BIOS Master Boot Record (MBR) into 32-bit Protected Mode and launches a real-time, interactive **80×50 Multi-Pane System Monitor & Stress-Test Suite**.

The kernel demonstrates three core operating system subsystems running concurrently in real time:
1. **Preemptive Round Robin (RR) Process Scheduling** with dynamic time-quantum configuration and live Gantt chart visualization.
2. **Fixed-Size Memory Partition Management** supporting First-Fit, Best-Fit, and Worst-Fit allocation policies, internal fragmentation tracking, and admission queuing.
3. **Resource Allocation Graph (RAG) Deadlock Avoidance** utilizing a bipartite adjacency matrix and 3-color Depth-First Search (DFS) cycle detection to intercept circular waits prior to resource assignment.

---

## 2. System & Boot Architecture

### 2.1 Boot Sequence (`boot/boot.asm` & `boot/entry.asm`)
1. **16-Bit Real-Mode Initialization (`0x00007C00`):**
   - Clears segment registers (`DS`, `ES`, `SS`), initializes the real-mode stack at `0x7C00`, and saves the BIOS boot drive number (`DL`).
   - Enables the **A20 address line** via the Fast A20 Gate (`port 0x92`) to allow memory access above 1 MB.
2. **CHS-Aware Multi-Sector Disk Loader:**
   - Reads **`64` sectors (`32,768` bytes / `32 KB`)** from the 1.44 MB raw disk image (`build/chickenos.img`) into physical memory starting at `0x00010000` (`ES:BX = 0x1000:0x0000`) using BIOS interrupt `INT 13h, AH=02h`.
   - Advances one 512-byte sector at a time and automatically wraps across floppy sectors (`1–18`), heads (`0–1`), and cylinders, preventing BIOS track-boundary read failures on both QEMU and physical USB boot drives.
3. **80×50 VGA Text Mode Setup:**
   - Invokes BIOS video service `INT 10h, AX=0x1112` to load the 8×8 ROM character generator font, expanding the standard `80×25` hardware VGA text buffer (`0x000B8000`) into an **`80 columns × 50 rows`** console (`4,000` character cells).
4. **Global Descriptor Table (GDT) & 32-Bit Protected Mode Transition:**
   - Disables real-mode interrupts (`CLI`), loads a flat 3-entry GDT (Null Descriptor, 4 GB Ring-0 Code Segment `0x08`, 4 GB Ring-0 Data Segment `0x10`) via `LGDT`, sets the `PE` bit (`CR0 |= 0x1`), and executes a far jump (`JMP 0x08:init_pm`) to flush the instruction prefetch queue.
   - Configures 32-bit data segments, initializes the Protected Mode stack pointer (`ESP = 0x0009FC00`) just below the Extended BIOS Data Area (EBDA), and jumps to `kernel_main()` at `0x00010000`.

### 2.2 Hardware I/O & Polling Architecture (`include/io.h`, `kernel/io.c`)
Because CHiCKenOS operates in 32-bit Protected Mode with interrupts masked (`IF=0`) to avoid unhandled-IRQ triple faults without an IDT, hardware timing and user input are driven by deterministic port-mapped I/O (`inb` / `outb`):
- **Programmable Interval Timer (PIT 8253/8254):** Channel 0 is programmed in Mode 2 (Rate Generator, `0x34` on command port `0x43`) at the base oscillator frequency of **$1,193,182\text{ Hz}$**. `pit_tick_elapsed()` latches the 16-bit down-counter (`0x00` on `0x43`, read via `0x40`) and accumulates elapsed cycles, emitting a deterministic **`100 ms` system tick** every $119,318$ cycles.
- **PS/2 Keyboard Controller (`8042`):** `kbd_poll_char()` polls status port `0x64` (`bit 0` output buffer full, ignoring `bit 5` auxiliary mouse packets) and reads Set 1 make/break scancodes from data port `0x60`, translating US QWERTY keystrokes (including Shift state tracking, `Backspace`, and `Enter`) into ASCII characters without blocking the scheduler loop.

### 2.3 Hardware & Memory Map Constants
| Constant / Symbol | Address / Value | Defined In | Purpose |
| :--- | :--- | :--- | :--- |
| Boot Sector Load Address | `0x00007C00` | `boot/boot.asm` (`ORG 0x7C00`) | Standard x86 BIOS MBR load address (`512` bytes, signature `0xAA55`). |
| Kernel Load Address | `0x00010000` | `boot/boot.asm`, `linker.ld` | 32-bit kernel `.text.entry` base address (`64 KB`). |
| Kernel Sector Cap | `64` sectors (`32 KB`) | `boot/boot.asm` (`KERNEL_SECTORS`) | Maximum kernel binary size loaded from boot media. |
| Protected Mode Stack Top | `0x0009FC00` | `boot/boot.asm` | Initial 32-bit `ESP` below the EBDA. |
| VGA Text Framebuffer | `0x000B8000` | `kernel/ui.c`, `kernel/vga.c` | `80×50` memory-mapped character/attribute buffer (`8,000` bytes). |
| Fixed Memory Pool Base | `0x00100000` | `kernel/kernel_main.c`, `kernel/shell.c` | Start of the `850 KB` fixed memory partition pool (`1 MB` mark). |

---

## 3. Core Kernel Subsystems

### 3.1 Round Robin (RR) Process Scheduler (`include/scheduler.h`, `kernel/scheduler.c`)
- **Process Control Block (`pcb_t`):** Supports up to `MAX_PROCS = 8` concurrent entries tracking `pid`, `name[16]`, `state` (`PROC_UNUSED`, `PROC_READY`, `PROC_RUNNING`, `PROC_BLOCKED`, `PROC_WAITING_MEM`, `PROC_TERMINATED`), `burst_remaining`, `quantum_used`, and `esp`.
- **Circular Ready Queue (`ready_q`):** Implements a FIFO ring buffer of `proc_table` indices (`q_push` / `q_pop`).
- **Preemptive Time-Slicing:**
  - `kernel_main()` invokes `rr_tick()` every **3 PIT ticks (`300 ms`)**.
  - On each scheduler tick, the `PROC_RUNNING` process increments `quantum_used` and decrements `burst_remaining`.
  - When `burst_remaining == 0`, the process transitions to `PROC_TERMINATED` (`END`) and the next ready process is dispatched.
  - When `quantum_used >= time_quantum` (default `DEFAULT_QUANTUM = 2`, dynamically adjustable via `rr_set_quantum()`), the active process is preempted back to `PROC_READY`, re-enqueued at the tail of `ready_q`, and replaced by the head of `ready_q`.
- **Process Termination (`rr_kill_process`):** Forcefully sets the target PID's state to `PROC_TERMINATED`, zeroes `burst_remaining`, and clears `current_idx` so the CPU immediately yields to the next ready process.

### 3.2 Fixed-Size Memory Partition Manager (`include/memory.h`, `kernel/memory.c`)
- **Partition Layout (`NUM_PARTITIONS = 3`):** Contiguously subdivides physical RAM starting at `0x00100000` into three fixed partitions totaling **`850 KB`**:
  - **Slot 0:** `100 KB` (`0x00100000` – `0x00118FFF`)
  - **Slot 1:** `250 KB` (`0x00119000` – `0x001577FF`)
  - **Slot 2:** `500 KB` (`0x00157800` – `0x001D47FF`)
- **Allocation Policies (`mem_fit_t`):** Supports `MEM_FIT_FIRST`, `MEM_FIT_BEST` *(active default)*, and `MEM_FIT_WORST`. Best-Fit scans all free partitions where `size_kb >= req_kb` and selects the partition minimizing internal fragmentation ($\text{size\_kb} - \text{req\_kb}$).
- **Admission Queue & Deallocation:** Tracks `occupied`, `owner_pid`, and `allocated_kb` per slot, supports up to `MAX_MEM_WAITING = 8` queued requests (`mem_request()` / `mem_try_admit_waiting()`), and releases partitions by PID via `mem_free_by_pid()`.

### 3.3 Resource Allocation Graph (RAG) Deadlock Avoidance (`include/deadlock_rag.h`, `kernel/deadlock_rag.c`)
- **Bipartite Graph Model:** Models `MAX_RAG_PROCS = 4` processes (`P0..P3`, nodes `0..3`) and `MAX_RAG_RES = 4` single-instance system resources (`R0..R3`, nodes `4..7`) in an `8 × 8` directed boolean adjacency matrix (`adj[TOTAL_NODES][TOTAL_NODES]`) paired with `res_holder[MAX_RAG_RES]`.
  - **Assignment Edge ($R_r \rightarrow P_p$):** `adj[MAX_RAG_PROCS + r][p] = true` (resource `r` is currently held by process `p`).
  - **Request Edge ($P_p \rightarrow R_r$):** `adj[p][MAX_RAG_PROCS + r] = true` (process `p` is waiting for resource `r`).
- **3-Color DFS Cycle Detection (`rag_has_cycle()`):**
  - When `rag_request_resource(proc_id, res_id)` is called, the kernel tentatively inserts the assignment or request edge and runs a Depth-First Search across all 8 nodes using a 3-state visitation array (`0 = unvisited`, `1 = visiting on active recursion stack`, `2 = visited`).
  - If DFS encounters a back-edge to a node with `state == 1`, a circular wait cycle exists. The kernel immediately rolls back the tentative edge (`adj[...] = false`) and denies the request (`returns false`), guaranteeing the system never enters a deadlock state.

---

## 4. 80×50 Multi-Pane UI & Custom VGA Palette (`include/ui.h`, `kernel/ui.c`)

### 4.1 Double-Buffered Rendering & Custom DAC Palette
- **Shadow Buffer (`shadow[50][80]`):** All UI primitives (`draw_char_at`, `draw_str_at`, `draw_int_at`, `fill_rect`) render into an `8,000`-byte `uint16_t` RAM buffer before `ui_flush()` copies the frame to `0x000B8000`, preventing flicker during rapid timer and keyboard updates.
- **Custom 16-Color VGA DAC Theme (`ui_apply_palette()`):** Reprograms the VGA Attribute Controller (`0x3C0`) 1:1 and writes 6-bit RGB values to the VGA DAC (`0x3C8`/`0x3C9`) to apply an earthy amber/terracotta theme:
  - `#774f20` (**Darker Brown**): Panel borders, dividers, status bar background, and `END`/`FREE` labels.
  - `#d3b282` (**Lighter Brown / Beige**): Primary anchor text, `RUN` states, `chick> ` prompt, active partition bars, held RAG edges, and `SAFE` banner fill.
  - `#e6b05b` (**Gold / Yellow**): OS title, shell header, uptime/quantum counters, and internal fragmentation (`F:xxK`) readouts.
  - `#d07953` (**Terracotta / Orange**): Panel headers, partition capacities, and Gantt timeline tags.
  - `#8b3e28` (**Dark Rust Orange**): `BLK` states, OOM rejections, RAG cycle alerts, and waiting RAG edges.
  - `#ffffff` (**White**): Typed user input, `RDY` states, PID labels, and status bar labels.

### 4.2 Screen Layout Partitioning (`80 Columns × 50 Rows`)
```text
+------------------------------------------------------------------------------+
| [PANEL 0] CHiCKenOS v0.2 | CpE 3106 Monitor | Up: XXs | Quantum: X           | Rows 0–1
|           Active Procs: X | Allocated RAM: XXX/850 KB                        |
+-----------------------------------------------+------------------------------+
| [PANEL 1] PCB TABLE (Cols 0–47)               | [PANEL 3] FIXED PARTITIONS   | Rows 3–17
| PID  Name     St  Part  Burst  QUsed          | Slot 0 [100KB]: P1 [##..]     | (Cols 49–79)
|                                               | Slot 1 [250KB]: P2 [####]     |
|                                               | Slot 2 [500KB]: P3 [###.]     |
+-----------------------------------------------+------------------------------+
| [PANEL 2] LIVE ROUND ROBIN GANTT TIMELINE (Scrolling [Px] ring buffer)       | Rows 19–21
+------------------------------------------------------------------------------+
| [PANEL 4] RESOURCE ALLOCATION GRAPH (RAG) Status Banner & Directed Edge List | Rows 23–26
+---------------------------------------+--------------------------------------+
| [PANEL 5A] INTERACTIVE SHELL          | [PANEL 5B] KERNEL AUDIT & RAG LOG    | Rows 28–48
| (Bounded-scrolling cols 1–38)         | (Bounded-scrolling cols 41–78)       |
+---------------------------------------+--------------------------------------+
```

---

## 5. Interactive Shell Commands (`include/shell.h`, `kernel/shell.c`)

On boot, `kernel_main()` automatically runs `demo 1` so all panels are populated immediately upon launching QEMU, while keeping the `chick> ` prompt active for live experimentation.

| Command | Syntax | Description |
| :--- | :--- | :--- |
| **`help`** | `help` | Lists all available shell commands and arguments inside Panel 5A. |
| **`spawn`** | `spawn <name> <size_kb>` | Creates a worker PCB (`12`-tick burst) in the Round Robin queue and allocates the Best-Fit fixed memory partition. Logs an OOM rejection in Panel 5B if no free partition fits `<size_kb>`. |
| **`kill`** | `kill <pid>` | Terminates `<pid>`, releases its fixed memory partition back to `FREE`, admits any waiting memory requests, and releases any RAG resources held by `<pid>`. |
| **`quantum`** | `quantum <ticks>` | Dynamically updates the Round Robin time slice (`1 tick = 300 ms`), altering preemption frequency on the Panel 2 Gantt timeline. |
| **`deadlock_test`** | `deadlock_test` | Resets the RAG and runs a step-by-step 2-process circular wait test (`P0` holds `R0` & requests `R1`; `P1` holds `R1` & requests `R0`), demonstrating DFS cycle detection blocking `P1 -> R0`. |
| **`mem_stress`** | `mem_stress` | Spawns four awkwardly sized processes (`17 KB`, `65 KB`, `110 KB`, and `90 KB`) to demonstrate internal fragmentation (`F:83K`, `F:185K`, `F:390K`) and partition exhaustion (OOM). |
| **`demo`** | `demo [1\|2\|3]` | Resets the kernel environment and runs one of three preset showcase scenarios:<br>• **`demo 1`** *(default)*: Internal fragmentation, OOM rejection, and 2-process RAG cycle prevention.<br>• **`demo 2`**: High-frequency Round Robin (`Quantum = 1`) with tight Best-Fit allocations (`90 KB`, `230 KB`, `475 KB` = `795/850 KB`).<br>• **`demo 3`**: Transitive 3-process, 3-resource RAG chain (`R0->P0->R1->P1->R2->P2`) intercepting a 3-hop cycle when `P2` requests `R0`. |
| **`clear`** | `clear` | Clears the command output inside Panel 5A without affecting Panel 5B's audit log or active kernel state. |

---

## 6. Build & Emulate

### Prerequisites
- `nasm` (Netwide Assembler)
- `gcc` with 32-bit multilib support (`-m32`)
- `ld` and `objcopy` (`binutils`)
- `qemu-system-i386`

### Make Targets
| Command | Action |
| :--- | :--- |
| `make` | Compiles `boot/boot.asm`, `boot/entry.asm`, and all `kernel/*.c` modules, links `build/kernel.elf`, extracts flat binary `build/kernel.bin`, and builds the 1.44 MB bootable disk image `build/chickenos.img`. |
| `make qemu` | Builds `build/chickenos.img` and launches it in `qemu-system-i386` via `scripts/run_qemu.sh`. |
| `make clean` | Removes the `build/` directory and all compiled object/image artifacts. |

### Environment Variables
| Variable | Default Value | Purpose |
| :--- | :--- | :--- |
| `AS` | `nasm` | Assembler for `boot/boot.asm` and `boot/entry.asm`. |
| `CC` | `gcc` | 32-bit freestanding C compiler (`-m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib`). |
| `LD` | `ld` | Linker invoked with `-m elf_i386 -T linker.ld`. |
| `OBJCOPY` | `objcopy` | Converts `build/kernel.elf` into raw flat binary `build/kernel.bin`. |
| `QEMU` | `qemu-system-i386` | x86 emulator executable. |
| `IMG_TOTAL_SECTORS` | `2880` | Total 512-byte sectors in `build/chickenos.img` (`1,474,560` bytes / 1.44 MB). |
| `IMG_OUTPUT` | `build/chickenos.img` | Output path for the bootable raw disk image. |
| `TARGET_DRIVE` | *(unset)* | Block device path (e.g., `/dev/sdb`) used when flashing to physical media via `dd`. |

---

## 7. Repository Structure & Portfolio Documentation
```text
chickenos/
├── boot/
│   ├── boot.asm          # 16-bit BIOS MBR bootloader, 80x50 VGA init, GDT & Protected Mode switch
│   └── entry.asm         # 32-bit assembly kernel entry stub calling kernel_main()
├── include/
│   ├── deadlock_rag.h    # Resource Allocation Graph & DFS cycle-detection API
│   ├── io.h              # Port I/O, freestanding string helpers, PIT timer & PS/2 keyboard API
│   ├── memory.h          # Fixed-size memory partition manager API
│   ├── process.h         # Extended process table definitions
│   ├── scheduler.h       # Preemptive Round Robin scheduler API
│   ├── shell.h           # Interactive shell & demo scenario runner API
│   ├── types.h           # Freestanding fixed-width integer & boolean types
│   ├── ui.h              # 80x50 multi-pane dashboard renderer API
│   └── vga.h             # Legacy VGA text console helpers
├── kernel/
│   ├── deadlock_rag.c    # Adjacency matrix RAG & 3-color DFS cycle detection
│   ├── io.c              # PIT Channel 0 polling, Set 1 scancode translation & string utilities
│   ├── kernel_main.c     # Kernel initialization & main event/render loop
│   ├── memory.c          # 100KB / 250KB / 500KB fixed partition allocator & admission queue
│   ├── process.c         # Process table lifecycle management
│   ├── scheduler.c       # Round Robin ready queue, preemption & PCB management
│   ├── shell.c           # Command parser, step-by-step RAG output & demo 1/2/3 scenarios
│   ├── ui.c              # Double-buffered 80x50 panel renderer, bounded scroll & DAC palette
│   └── vga.c             # Low-level VGA text output routines
├── scripts/
│   ├── build_img.sh      # Assembles 1.44 MB floppy image from boot.bin & kernel.bin
│   └── run_qemu.sh       # Launches QEMU i386 emulator
├── docs/portfolio/       # Course portfolio markdown sources & verification checklist
├── linker.ld             # Linker script placing kernel at physical 0x00010000
└── Makefile              # Automated build and QEMU emulation rules
```

### Portfolio Reference Files (`docs/portfolio/`)
- `01_case_study.md`: Rationale, problem statement, and project scope.
- `02_system_overview.md`: Boot and kernel architecture, multi-pane console overview, and group member roles.
- `03_systems_design.md`: Software architecture, data flow, Round Robin scheduling, fixed partitioning, and RAG deadlock avoidance.
- `04_screenshots_plan.md`: Capture plan for QEMU boot, Round Robin Gantt timeline, Fixed Partition allocation/OOM rejection, RAG cycle rejection, and physical drive boot.
- `05_system_code_export.md`: Concatenated source listings formatted for export to `CpE3106 Portfolio.docx`.
- `references.md` & `CpE3106_Portfolio_Checklist.md`: Bibliography and portfolio completeness verification checklist.