# III. Systems Design

## 3.1 Software Architecture & Data Flow

### 3.1.1 Software Architecture
The CHiCKenOS software architecture is designed to be modular and scalable, allowing for the integration of various system functionalities. It consists of the following components:

- **Bootloader:** The bootloader is responsible for loading the kernel into memory and initializing the system. It is implemented in x86 assembly (`boot/boot.asm` and `boot/entry.asm`).
- **Kernel:** The kernel is written in freestanding 32-bit C (`kernel/*.c`). It manages processes, memory, and handles system-level tasks such as process scheduling, memory allocation, and deadlock avoidance.
- **User Space:** User applications interact with the kernel through system calls. The kernel provides a set of services to facilitate communication between user space and kernel space.

### 3.1.2 Data Flow
The data flow in the CHiCKenOS system is as follows:

1. **Bootloader:** The bootloader loads the kernel into memory and initializes the system. It reads the kernel from the boot sector and loads it into memory starting at `0x00010000`.
2. **Kernel:** The kernel initializes the memory management, process management, and deadlock avoidance mechanisms. It then enters protected mode and jumps to the entry point of the kernel.
3. **User Space:** User applications interact with the kernel through system calls. The kernel provides a set of services to facilitate communication between user space and kernel space.

## 3.2 Process Management (Round Robin)

### 3.2.1 Process States
The CHiCKenOS process management system supports the following process states:

- **PROC_UNUSED:** The process is not currently active.
- **PROC_READY:** The process is ready to run but not currently executing.
- **PROC_RUNNING:** The process is currently executing.
- **PROC_BLOCKED:** The process is waiting for a resource or a condition to be met.
- **PROC_TERMINATED:** The process has completed execution.

### 3.2.2 Process Scheduling
The process scheduling algorithm used in CHiCKenOS is Round Robin (RR). The RR algorithm works as follows:

1. **Initialization:** The RR algorithm initializes the time quantum and processes.
2. **Process Addition:** The RR algorithm adds processes to the ready queue. Each process is assigned a burst time and a quantum.
3. **Process Execution:** The RR algorithm executes processes in the ready queue. Each process runs for a time quantum, then the next process in the queue is executed.
4. **Process Termination:** The RR algorithm terminates processes when their burst time has been completed.

## 3.3 Memory Management (Fixed-Size Partitions)

### 3.3.1 Memory Partitioning
The CHiCKenOS memory management system uses fixed-size memory partitions. The memory pool starts at `0x00100000` and is divided into 100KB, 250KB, and 500KB partitions. The partitions can be allocated using first-fit, best-fit, or worst-fit selection.

### 3.3.2 Memory Allocation
The memory allocation process in CHiCKenOS is as follows:

1. **Initialization:** The memory management system initializes the partitions and allocates memory to processes.
2. **Allocation:** The memory management system allocates memory to processes using the configured first-fit, best-fit, or worst-fit policy. If a suitable partition is unavailable, the request is placed in a bounded FIFO waiting set and the process enters `WAITING_MEM`.
3. **Deallocation:** The memory management system deallocates memory from processes using the owner PID. The memory is freed and the partition is marked as free.

## 3.4 Deadlock Avoidance (Resource Allocation Graph)

### 3.4.1 Resource Allocation Graph
The CHiCKenOS deadlock avoidance mechanism uses a Resource Allocation Graph (RAG). The RAG is used to detect cycles in the allocation graph and prevent resource requests from causing deadlocks.

### 3.4.2 Resource Request Handling
The resource request handling process in CHiCKenOS is as follows:

1. **Initialization:** The RAG is initialized with the resource allocation graph.
2. **Resource Request:** The RAG handles resource requests by checking for cycles in the allocation graph. If a cycle is detected, the request is rolled back and the resource is not granted.
3. **Resource Allocation:** If no cycles are detected, the resource is allocated to the process and the allocation is marked as completed.
