# II. System Overview

## 2.1 Boot & Kernel Architecture
The CHiCKenOS system architecture is designed to boot and run on x86 platforms using a 32-bit protected mode environment. The boot process starts with a 512-byte BIOS MBR boot sector that loads the kernel into memory at `0x00010000`. The kernel is a 32-bit ELF binary with a flat binary output format for easy flashing to physical media.

## 2.2 Top-Level Console Overview
The system includes a 80x25 VGA text console at memory address `0x000B8000`. This console is used for system output and debugging. The kernel initializes the VGA memory and sets up the console buffer.

## 2.3 Team Roles & Task Matrix
- **Heaven Harley B. Silay:** Deadlock Avoidance (Resource Allocation Graph)
- **Cyrus Alain B. Durango:** Memory Management (Fixed-Size Memory Partitions)
- **Casimera A. Espenido:** Process Management (Round Robin Scheduling)
- **Kristine Anne M. Giangan:** Process Management (Round Robin Scheduling)

## 2.4 System Design
### 3.1 Software Architecture & Data Flow
The system architecture is designed to handle process scheduling, memory management, and deadlock avoidance. The data flow includes input/output operations, process creation and termination, memory allocation and deallocation, and resource management.

### 3.2 Process Management (Round Robin)
The system implements Round Robin (RR) process scheduling. Processes are managed using Process Control Blocks (PCBs) that store information such as process ID, name, state, burst time, and execution state. The scheduler uses a time quantum to manage process execution and handles preemption and tick progression.

### 3.3 Memory Management (Fixed-Size Partitions)
Memory is managed using fixed-size partitions. The system allocates memory using first-fit, best-fit, or worst-fit selection and deallocates memory by process ID. The memory pool is initialized at `0x00100000` and divided into 100KB, 250KB, and 500KB partitions.

### 3.4 Deadlock Avoidance (Resource Allocation Graph)
Deadlock avoidance is managed using a Resource Allocation Graph (RAG). The system detects cycles in the RAG to prevent resource requests from causing deadlocks. The RAG is initialized and managed by the scheduler, ensuring that resource requests are handled in a safe manner.

## 2.5 System Code
The system code is organized into several modules:
- **Kernel Main:** Initializes the system, sets up the console, and starts the process scheduler.
- **Process Management:** Implements Round Robin scheduling.
- **Memory Management:** Manages fixed-size memory partitions.
- **Deadlock Avoidance:** Uses the Resource Allocation Graph to avoid deadlocks.

## 2.6 Screenshots
- **QEMU Boot:** The system boots successfully in QEMU.
- **Round Robin Ticks:** The system demonstrates Round Robin scheduling by showing process execution in a tick-by-tick manner.
- **Fixed Partition Allocation/Rejection:** The system allocates and deallocates memory partitions.
- **RAG Cycle Rejection:** The system demonstrates the RAG cycle detection and resource request rollback.
- **Physical Drive Boot:** The system is flashed to a physical drive and boots successfully.

## 2.7 References
- x86 Manuals
- NASM/GCC Documentation
- OS Textbooks
