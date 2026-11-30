# CHiCKenOS (CpE 3106 – Group 1)

## Overview
CHiCKenOS is a bootable x86 operating system written in x86 Assembly and freestanding 32-bit C. It implements:
1. Round Robin (RR) Process Scheduling
2. Fixed-Size Memory Partition Management
3. Resource Allocation Graph (RAG) Deadlock Avoidance

## Build & Emulate
### Build Raw Disk Image
To build the raw disk image, run:
```bash
make
```
This will create a 1.44 MB raw disk image named `build/chickenos.img`.

### Run in QEMU
To run the disk image in QEMU, use:
```bash
make qemu
```
This will boot the image and run it in QEMU.

### Clean Build Artifacts
To clean up build artifacts, run:
```bash
make clean
```
This will remove the generated disk image and other build artifacts.

## Environment Variables & Configuration
### Environment Variables
| Variable | Default Value | Purpose |
| :--- | :--- | :--- |
| `AS` | `nasm` | Assembler executable for `boot/boot.asm` and `boot/entry.asm`. |
| `CC` | `gcc` | C compiler executable invoked with `-m32 -ffreestanding`. |
| `LD` | `ld` | Linker executable invoked with `-m elf_i386 -T linker.ld`. |
| `OBJCOPY` | `objcopy` | Converts `build/kernel.elf` into flat binary `build/kernel.bin`. |
| `QEMU` | `qemu-system-i386` | x86 emulator executable for testing `build/chickenos.img`. |
| `KERNEL_SECTORS` | `32` | Number of 512-byte sectors read by `boot/boot.asm` (`32 * 512 = 16384` bytes max kernel size). |
| `IMG_TOTAL_SECTORS` | `2880` | Total 512-byte sectors in `build/chickenos.img` (`1474560` bytes / 1.44 MB). |
| `IMG_OUTPUT` | `build/chickenos.img` | Output path for the bootable raw disk image. |
| `TARGET_DRIVE` | *(unset)* | Block device path (e.g., `/dev/sdb`) used when flashing to physical media via `dd`. |

### Hardware & Memory Map Constants
| Constant / Symbol | Address / Value | Defined In | Purpose |
| :--- | :--- | :--- | :--- |
| Boot Sector Load Address | `0x00007C00` | `boot/boot.asm` (`ORG 0x7C00`) | Standard x86 BIOS MBR load address. |
| Kernel Load Address | `0x00010000` | `boot/boot.asm`, `linker.ld` | 32-bit kernel `.text.entry` base address (`64 KB`). |
| Protected Mode Stack Top | `0x0009FC00` | `boot/boot.asm` | Initial `ESP` below Extended BIOS Data Area (EBDA). |
| VGA Text Buffer | `0x000B8000` | `kernel/vga.c` | 80×25 memory-mapped color text console. |
| Fixed Memory Pool Base | `0x00100000` | `kernel/kernel_main.c` | Start of 100KB, 250KB, and 500KB fixed memory partitions. |

## Documentation
For detailed documentation and project specifications, refer to the `docs/portfolio` directory, which includes:
- `01_case_study.md`: Rationale and updated scope.
- `02_system_overview.md`: Boot and kernel architecture, top-level console overview, and team roles.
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
