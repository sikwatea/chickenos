#include "shell.h"
#include "ui.h"
#include "io.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

#define CMD_BUF_MAX 96

static char cmd_buf[CMD_BUF_MAX];
static uint32_t cmd_len = 0;

static void print_prompt(void) {
    ui_shell_print("chick> ", 0x0A);
}

static const char *next_arg(const char *s, char *out, uint32_t max_len) {
    while (*s == ' ') s++;
    uint32_t i = 0;
    while (*s && *s != ' ' && i + 1 < max_len) {
        out[i++] = *s++;
    }
    out[i] = '\0';
    return s;
}

static bool parse_uint(const char *s, uint32_t *out) {
    if (!s || s[0] < '0' || s[0] > '9') return false;
    for (uint32_t i = 0; s[i] != '\0'; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    *out = (uint32_t)k_atoi(s);
    return true;
}

static bool parse_res_id(const char *s, uint32_t *out) {
    if (!s || s[0] == '\0') return false;
    if (s[0] == 'R' || s[0] == 'r') s++;
    return parse_uint(s, out);
}

static void print_uint(uint32_t val, uint8_t color) {
    char buf[12];
    int i = 0;
    if (val == 0) {
        ui_shell_putchar('0', color);
        return;
    }
    while (val > 0 && i < 11) {
        buf[i++] = (char)('0' + (val % 10));
        val /= 10;
    }
    while (i > 0) {
        ui_shell_putchar(buf[--i], color);
    }
}

static void cmd_spawn(const char *args) {
    char name[PROC_NAME_LEN];
    char size_str[16];
    uint32_t parsed_pairs = 0;

    while (1) {
        args = next_arg(args, name, sizeof(name));
        if (name[0] == '\0') {
            if (parsed_pairs == 0) {
                ui_shell_print("Usage: spawn <n> <kb> [...]\n", 0x0C);
            }
            return;
        }

        args = next_arg(args, size_str, sizeof(size_str));
        if (size_str[0] == '\0') {
            ui_shell_print("Missing size for ", 0x0C);
            ui_shell_print(name, 0x0C);
            ui_shell_print("\n", 0x0C);
            return;
        }

        parsed_pairs++;
        uint32_t size_kb = 0;
        if (!parse_uint(size_str, &size_kb) || size_kb == 0 || size_kb > PARTITION_SIZE_KB) {
            ui_shell_print("OOM: ", 0x0C);
            ui_shell_print(name, 0x0C);
            ui_shell_print(" invalid (>300KB)\n", 0x0C);
            ui_log_audit("MEM REJECT: size > 300KB", 0x0C);
            continue;
        }

        int32_t res = proc_create(name, size_kb, 12);
        if (res > 0) {
            pcb_t *pcb = proc_get_by_pid((uint32_t)res);
            if (pcb && pcb->state == PROC_WAITING_MEM) {
                ui_shell_print("Queued PID ", 0x0E);
                print_uint((uint32_t)res, 0x0F);
                ui_shell_print(" -> MEM\n", 0x0E);
                ui_log_audit("MEM WAIT: Egg queued (MEM)", 0x0E);
            } else {
                ui_shell_print("Spawned PID ", 0x0A);
                print_uint((uint32_t)res, 0x0F);
                ui_shell_print("\n", 0x0A);
                ui_log_audit("ALLOC OK -> Egg placed in Nest", 0x0A);
            }
        } else if (res == PROC_ERR_WAIT_FULL) {
            ui_shell_print("OOM: wait queue full (", 0x0C);
            ui_shell_print(name, 0x0C);
            ui_shell_print(")\n", 0x0C);
            ui_log_audit("MEM REJECT: wait queue full", 0x0C);
        } else {
            ui_shell_print("SCHED FULL: max 8 PCBs\n", 0x0C);
            ui_log_audit("SCHED FULL: max procs reached", 0x0C);
        }
    }
}

static void cmd_kill(const char *args) {
    char pid_str[16];
    next_arg(args, pid_str, sizeof(pid_str));
    uint32_t pid = 0;
    if (!parse_uint(pid_str, &pid) || pid == 0) {
        ui_shell_print("Usage: kill <pid>\n", 0x0C);
        return;
    }

    if (proc_kill(pid)) {
        ui_shell_print("Terminated PID ", 0x0E);
        print_uint(pid, 0x0F);
        ui_shell_print("\n", 0x0E);
        ui_log_audit("KILL: Freed nest & RAG locks", 0x0E);
    } else {
        ui_shell_print("PID not found\n", 0x0C);
    }
}

static void cmd_quantum(const char *args) {
    char q_str[16];
    next_arg(args, q_str, sizeof(q_str));
    uint32_t q = 0;
    if (!parse_uint(q_str, &q) || q == 0) {
        ui_shell_print("Usage: quantum <ticks>\n", 0x0C);
        return;
    }
    rr_set_quantum(q);
    ui_shell_print("Quantum updated\n", 0x0B);
    ui_log_audit("RR quantum updated", 0x0B);
}

static void cmd_req(const char *args) {
    char pid_str[16], res_str[16];
    args = next_arg(args, pid_str, sizeof(pid_str));
    next_arg(args, res_str, sizeof(res_str));

    uint32_t pid = 0, res_id = 0;
    if (!parse_uint(pid_str, &pid) || !parse_res_id(res_str, &res_id)) {
        ui_shell_print("Usage: req <pid> <res>\n", 0x0C);
        return;
    }

    rag_req_status_t st = rag_request_by_pid(pid, res_id);
    if (st == RAG_GRANTED) {
        ui_shell_print("P", 0x0A);
        print_uint(pid, 0x0A);
        ui_shell_print(" req R", 0x0A);
        print_uint(res_id, 0x0A);
        ui_shell_print(" -> HELD\n", 0x0A);
        ui_log_audit("RAG: Resource granted (SAFE)", 0x0A);
    } else if (st == RAG_WAITING) {
        ui_shell_print("P", 0x0E);
        print_uint(pid, 0x0E);
        ui_shell_print(" req R", 0x0E);
        print_uint(res_id, 0x0E);
        ui_shell_print(" -> WAIT (BLK)\n", 0x0E);
        ui_log_audit("RAG: Process BLOCKED (SAFE)", 0x0E);
    } else if (st == RAG_DENIED_CYCLE) {
        ui_shell_print("P", 0x0C);
        print_uint(pid, 0x0C);
        ui_shell_print(" req R", 0x0C);
        print_uint(res_id, 0x0C);
        ui_shell_print(" -> CYCLE! DENIED\n", 0x0C);
        ui_log_audit("RAG: Cycle denied (SAFE)", 0x0C);
    } else {
        ui_shell_print("Invalid PID or resource (0-3)\n", 0x0C);
    }
}

static void cmd_rel(const char *args) {
    char pid_str[16], res_str[16];
    args = next_arg(args, pid_str, sizeof(pid_str));
    next_arg(args, res_str, sizeof(res_str));

    uint32_t pid = 0, res_id = 0;
    if (!parse_uint(pid_str, &pid) || !parse_res_id(res_str, &res_id)) {
        ui_shell_print("Usage: rel <pid> <res>\n", 0x0C);
        return;
    }

    if (rag_release_by_pid(pid, res_id)) {
        ui_shell_print("P", 0x0A);
        print_uint(pid, 0x0A);
        ui_shell_print(" released R", 0x0A);
        print_uint(res_id, 0x0A);
        ui_shell_print("\n", 0x0A);
        ui_log_audit("RAG: Resource released", 0x0A);
    } else {
        ui_shell_print("No active edge for PID/res\n", 0x0C);
    }
}

static void cmd_deadlock_test(void) {
    rag_init();

    /* Collect two active slots; spawn two processes if fewer than 2 are active */
    uint32_t active_slots[2];
    uint32_t found = 0;
    for (uint32_t s = 0; s < MAX_PROCS && found < 2; s++) {
        if (proc_pid_by_slot(s) > 0) {
            active_slots[found++] = s;
        }
    }
    if (found < 2) {
        cmd_spawn("ragA 80 ragB 100");
        found = 0;
        for (uint32_t s = 0; s < MAX_PROCS && found < 2; s++) {
            if (proc_pid_by_slot(s) > 0) {
                active_slots[found++] = s;
            }
        }
        if (found < 2) return;
    }

    uint32_t s0 = active_slots[0];
    uint32_t s1 = active_slots[1];
    uint32_t p0 = proc_pid_by_slot(s0);
    uint32_t p1 = proc_pid_by_slot(s1);

    ui_shell_print("--- RAG Deadlock Avoidance ---\n", 0x0E);
    ui_log_audit("RAG Test: Reset graph (SAFE)", 0x0B);

    if (rag_request_resource(s0, 0) == RAG_GRANTED) {
        ui_shell_print("1. P", 0x0A); print_uint(p0, 0x0A);
        ui_shell_print(" req R0 -> HELD\n", 0x0A);
        ui_log_audit("1. R0 assigned to 1st proc", 0x0A);
    }

    if (rag_request_resource(s1, 1) == RAG_GRANTED) {
        ui_shell_print("2. P", 0x0A); print_uint(p1, 0x0A);
        ui_shell_print(" req R1 -> HELD\n", 0x0A);
        ui_log_audit("2. R1 assigned to 2nd proc", 0x0A);
    }

    if (rag_request_resource(s0, 1) == RAG_WAITING) {
        ui_shell_print("3. P", 0x0E); print_uint(p0, 0x0E);
        ui_shell_print(" req R1 -> WAIT (BLK)\n", 0x0E);
        ui_log_audit("3. 1st proc BLOCKED on R1", 0x0E);
    }

    if (rag_request_resource(s1, 0) == RAG_DENIED_CYCLE) {
        ui_shell_print("4. P", 0x0C); print_uint(p1, 0x0C);
        ui_shell_print(" req R0 -> CYCLE! DENIED\n", 0x0C);
        ui_shell_print(" Action: Request DENIED (SAFE)\n", 0x0F);
        ui_log_audit("4. CYCLE DENIED (SAFE)", 0x0C);
    }
}

static void cmd_mem_stress(void) {
    ui_log_audit("Stress: 50K, 120K, 210K, 90K", 0x0E);
    cmd_spawn("frag1 50 frag2 120 frag3 210 wait4 90");
}

static void reset_demo_env(uint32_t quantum) {
    mem_init(0x00100000);
    proc_init();
    rr_init(quantum);
    rag_init();
}

static void run_demo_1(void) {
    reset_demo_env(2);
    ui_shell_print("=== DEMO 1: Frag & 2-Proc RAG ===\n", 0x0E);
    ui_log_audit("DEMO 1: Frag & 2-Proc RAG", 0x0B);
    cmd_mem_stress();
    cmd_deadlock_test();
}

static void run_demo_2(void) {
    reset_demo_env(1);
    ui_shell_print("=== DEMO 2: Fast RR & Tight Fit ===\n", 0x0E);
    ui_log_audit("DEMO 2: Q=1 & Tight First-Fit", 0x0B);
    cmd_spawn("render 270 solver 285 db_eng 295");
    ui_shell_print("Q=1 active: watch rapid Gantt!\n", 0x07);
}

static void run_demo_3(void) {
    reset_demo_env(2);
    ui_shell_print("=== DEMO 3: 3-Hop RAG Chain ===\n", 0x0E);
    ui_log_audit("DEMO 3: 3-Way RAG Chain Test", 0x0B);

    cmd_spawn("nodeA 64 nodeB 128 nodeC 256");

    rag_request_resource(0, 0); /* R0 -> P1 */
    rag_request_resource(1, 1); /* R1 -> P2 */
    rag_request_resource(2, 2); /* R2 -> P3 */
    ui_shell_print("1. R0->P1, R1->P2, R2->P3 (HELD)\n", 0x0A);
    ui_log_audit("1. R0->P1, R1->P2, R2->P3 held", 0x0A);

    rag_request_resource(0, 1); /* P1 waits on R1 -> BLK */
    rag_request_resource(1, 2); /* P2 waits on R2 -> BLK */
    ui_shell_print("2. P1->R1 & P2->R2 -> WAIT (BLK)\n", 0x0E);
    ui_log_audit("2. P1 & P2 BLOCKED (SAFE)", 0x0E);

    if (rag_request_resource(2, 0) == RAG_DENIED_CYCLE) {
        ui_shell_print("3. P3 req R0 -> CYCLE DETECTED!\n", 0x0C);
        ui_shell_print(" P3->R0->P1->R1->P2->R2->P3\n", 0x0C);
        ui_shell_print(" Action: DENIED (Deadlock safe)\n", 0x0F);
        ui_log_audit("3. BLOCKED P3->R0 (3-hop cycle)", 0x0C);
    }
}

static void cmd_demo(const char *args) {
    char num_str[16];
    next_arg(args, num_str, sizeof(num_str));
    if (num_str[0] == '\0' || k_strcmp(num_str, "1") == 0) {
        run_demo_1();
    } else if (k_strcmp(num_str, "2") == 0) {
        run_demo_2();
    } else if (k_strcmp(num_str, "3") == 0) {
        run_demo_3();
    } else {
        ui_shell_print("Usage: demo [1|2|3]\n", 0x0C);
    }
}

static void execute_command(const char *line) {
    char cmd[24];
    const char *rest = next_arg(line, cmd, sizeof(cmd));
    if (cmd[0] == '\0') return;

    if (k_strcmp(cmd, "help") == 0) {
        ui_shell_print("spawn <n> <kb> [...] | kill <pid>\n", 0x0F);
        ui_shell_print("quantum <t> | req/rel <pid> <res>\n", 0x0F);
        ui_shell_print("deadlock_test | mem_stress\n", 0x0F);
        ui_shell_print("demo <1|2|3> | cluck | peck | clear\n", 0x0E);
    } else if (k_strcmp(cmd, "cluck") == 0) {
        ui_shell_print("Bawk! The flock is healthy.\n", 0x0E);
        ui_log_audit("CLUCK: Farmer checked the coop", 0x0E);
    } else if (k_strcmp(cmd, "peck") == 0) {
        ui_shell_print("Peck peck! Turning grains into\n", 0x0A);
        ui_shell_print("CPU ticks via Round Robin.\n", 0x07);
    } else if (k_strcmp(cmd, "spawn") == 0) {
        cmd_spawn(rest);
    } else if (k_strcmp(cmd, "kill") == 0) {
        cmd_kill(rest);
    } else if (k_strcmp(cmd, "quantum") == 0) {
        cmd_quantum(rest);
    } else if (k_strcmp(cmd, "req") == 0) {
        cmd_req(rest);
    } else if (k_strcmp(cmd, "rel") == 0) {
        cmd_rel(rest);
    } else if (k_strcmp(cmd, "deadlock_test") == 0) {
        cmd_deadlock_test();
    } else if (k_strcmp(cmd, "mem_stress") == 0) {
        cmd_mem_stress();
    } else if (k_strcmp(cmd, "demo") == 0) {
        cmd_demo(rest);
    } else if (k_strcmp(cmd, "clear") == 0) {
        ui_shell_clear();
    } else {
        ui_shell_print("Unknown cmd. Type 'help'\n", 0x0C);
    }
}

void shell_init(void) {
    cmd_len = 0;
    ui_shell_print("\n", 0x0E);
    ui_shell_print("<(o)_ CHiCKenOS v0.2\n", 0x0E);
    ui_shell_print(" (.>/ RR | Coop | RAG\n", 0x07);
    ui_shell_print(" '-'  Type 'help'\n", 0x08);
    print_prompt();
}

void shell_handle_char(char c) {
    if (c == '\n') {
        ui_shell_putchar('\n', 0x0F);
        cmd_buf[cmd_len] = '\0';
        execute_command(cmd_buf);
        cmd_len = 0;
        print_prompt();
    } else if (c == '\b') {
        if (cmd_len > 0) {
            cmd_len--;
            ui_shell_putchar('\b', 0x0F);
        }
    } else if (c >= 32 && c <= 126 && cmd_len + 1 < CMD_BUF_MAX) {
        cmd_buf[cmd_len++] = c;
        ui_shell_putchar(c, 0x0F);
    }
}

void shell_run_demo_sequence(void) {
    cmd_demo("1");
}