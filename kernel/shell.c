#include "shell.h"
#include "ui.h"
#include "io.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

#define CMD_BUF_MAX 64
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

static void cmd_spawn(const char *args) {
    char name[16], size_str[16];
    args = next_arg(args, name, sizeof(name));
    next_arg(args, size_str, sizeof(size_str));
    uint32_t size_kb = (uint32_t)k_atoi(size_str);

    if (name[0] == '\0' || size_kb == 0) {
        ui_shell_print("Usage: spawn <name> <size_kb>\n", 0x0C);
        return;
    }

    int32_t pid = rr_add_process(name, 12);
    if (pid < 0) {
        ui_log_audit("SCHED FULL: max procs reached", 0x0C);
        return;
    }

    int32_t slot = mem_alloc_fixed((uint32_t)pid, size_kb);
    if (slot >= 0) {
        ui_shell_print("Spawned PID ", 0x0A);
        char num[4] = { (char)('0' + (pid % 10)), '\0', 0, 0 };
        ui_shell_print(num, 0x0F);
        ui_shell_print("\n", 0x0F);
        ui_log_audit("ALLOC OK -> fixed partition", 0x0A);
    } else {
        rr_kill_process((uint32_t)pid);
        ui_shell_print("OOM: no partition fits\n", 0x0C);
        ui_log_audit("MEM REJECT: no fitting slot", 0x0C);
    }
}

static void cmd_kill(const char *args) {
    char pid_str[16];
    next_arg(args, pid_str, sizeof(pid_str));
    if (pid_str[0] == '\0') {
        ui_shell_print("Usage: kill <pid>\n", 0x0C);
        return;
    }
    uint32_t pid = (uint32_t)k_atoi(pid_str);
    if (rr_kill_process(pid)) {
        mem_free_by_pid(pid);
        mem_try_admit_waiting();
        if (pid < MAX_RAG_PROCS) rag_helper_on_process_exit(pid);
        ui_shell_print("Terminated PID\n", 0x0E);
        ui_log_audit("KILL: freed RAM & RAG locks", 0x0E);
    } else {
        ui_shell_print("PID not found\n", 0x0C);
    }
}

static void cmd_quantum(const char *args) {
    char q_str[16];
    next_arg(args, q_str, sizeof(q_str));
    uint32_t q = (uint32_t)k_atoi(q_str);
    if (q == 0) {
        ui_shell_print("Usage: quantum <ticks>\n", 0x0C);
        return;
    }
    rr_set_quantum(q);
    ui_shell_print("Quantum updated\n", 0x0B);
    ui_log_audit("RR quantum updated", 0x0B);
}

static void cmd_deadlock_test(void) {
    rag_init();
    ui_log_audit("RAG Test: P0->R0, P1->R1", 0x0B);
    rag_helper_request(0, 0);
    rag_helper_request(1, 1);
    rag_helper_request(0, 1); /* P0 waits on R1 (safe) */
    bool ok = rag_helper_request(1, 0); /* P1 requests R0 -> cycle! */
    if (!ok) {
        ui_shell_print("Cycle blocked! Deadlock avoided.\n", 0x0A);
        ui_log_audit("RAG BLOCKED P1->R0 (cycle)", 0x0C);
    }
}

static void cmd_mem_stress(void) {
    ui_log_audit("Stress: 17K, 65K, 110K, 90K", 0x0E);
    cmd_spawn("frag1 17");   /* Fits 100KB slot -> 83KB internal frag */
    cmd_spawn("frag2 65");   /* Fits 250KB slot -> 185KB internal frag */
    cmd_spawn("frag3 110");  /* Fits 500KB slot -> 390KB internal frag */
    cmd_spawn("oom4 90");    /* Exhausts all 3 partitions -> rejected */
}

static void execute_command(const char *line) {
    char cmd[24];
    const char *rest = next_arg(line, cmd, sizeof(cmd));

    if (cmd[0] == '\0') return;
    if (k_strcmp(cmd, "help") == 0) {
        ui_shell_print("spawn <n> <kb> | kill <pid>\n", 0x0F);
        ui_shell_print("quantum <t> | deadlock_test\n", 0x0F);
        ui_shell_print("mem_stress | demo | clear\n", 0x0F);
    } else if (k_strcmp(cmd, "spawn") == 0) {
        cmd_spawn(rest);
    } else if (k_strcmp(cmd, "kill") == 0) {
        cmd_kill(rest);
    } else if (k_strcmp(cmd, "quantum") == 0) {
        cmd_quantum(rest);
    } else if (k_strcmp(cmd, "deadlock_test") == 0) {
        cmd_deadlock_test();
    } else if (k_strcmp(cmd, "mem_stress") == 0) {
        cmd_mem_stress();
    } else if (k_strcmp(cmd, "demo") == 0) {
        shell_run_demo_sequence();
    } else if (k_strcmp(cmd, "clear") == 0) {
        ui_shell_clear();
    } else {
        ui_shell_print("Unknown cmd. Type 'help'\n", 0x0C);
    }
}

void shell_init(void) {
    cmd_len = 0;
    ui_shell_print("Type 'help' for commands.\n", 0x07);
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
    ui_log_audit("Running scripted demo...", 0x0B);
    cmd_mem_stress();
    cmd_deadlock_test();
}
