# I. Case Study

## 1.1 Rationale
The rationale behind developing the CHiCKenOS project is to provide a comprehensive understanding of operating system concepts, specifically focusing on process management, memory management, and deadlock avoidance. This project aims to implement these concepts in a freestanding 32-bit environment, using x86 assembly and C, to create a bootable operating system image.

## 1.2 Updated Scope
- **Process Management:** Implement Round Robin (RR) scheduling with PCBs, process states, time quantum, and preemption/tick progression.
- **Memory Management:** Utilize fixed-size memory partitions with a partition table, first/best/worst-fit allocation, waiting admission, and deallocation by PID.
- **Deadlock Avoidance:** Employ Resource Allocation Graph (RAG) cycle detection and resource edge rollback before granting/queuing resources.

The updated scope includes these core functional modules and their respective implementations.
