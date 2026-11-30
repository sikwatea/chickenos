/*
 * Host-mode tests for kernel/process.c (plain C on your own computer).
 * Build and run from the repo root:
 *   gcc -std=gnu11 -Wall -Wextra -g -Iinclude tests/test_process.c kernel/process.c -o build/test_process
 *   ./build/test_process
 *
 * kernel/memory.c is NOT linked. A fake memory manager below mimics the
 * real header (4 partitions of 64 KB, -1 when nothing fits), so these tests
 * do not depend on Cyrus's work.
 * libc headers are deliberately not included: types.h defines size_t and
 * friends itself and would clash with them.
 */
#include "process.h"
#include "memory.h"

extern int printf(const char *fmt, ...);

/* ---------------- fake memory manager ---------------- */
static uint32_t owner[NUM_PARTITIONS];
static int free_calls;

int32_t mem_alloc_fixed(uint32_t pid, uint32_t req_kb)
{
    if (req_kb > PARTITION_SIZE_KB) return -1;
    for (int i = 0; i < NUM_PARTITIONS; i++) {
        if (owner[i] == 0) { owner[i] = pid; return i; }
    }
    return -1;
}

bool mem_free_by_pid(uint32_t pid)
{
    free_calls++;
    for (int i = 0; i < NUM_PARTITIONS; i++) {
        if (owner[i] == pid) { owner[i] = 0; return true; }
    }
    return false;
}

static int partitions_in_use(void)
{
    int n = 0;
    for (int i = 0; i < NUM_PARTITIONS; i++) if (owner[i] != 0) n++;
    return n;
}

/* ---------------- tiny test harness ---------------- */
static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("  FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static void fresh(void)
{
    for (int i = 0; i < NUM_PARTITIONS; i++) owner[i] = 0;
    free_calls = 0;
    proc_init();
}

static pstate_t st(int32_t pid) { return proc_get((uint32_t)pid)->state; }

static void line_out(const char *s) { printf("    %s", s); }

/* ---------------- tests ---------------- */

static void t_create_ready(void)
{
    printf("1. create -> READY\n"); fresh();
    int32_t a = proc_create("init", 32, 5);
    CHECK(a > 0);
    CHECK(st(a) == PS_READY);
    CHECK(proc_get(a)->partition >= 0);
    CHECK(proc_ready_count() == 1 && proc_ready_at(0) == a);
}

static void t_memory_full_waits(void)
{
    printf("2. memory full -> WAITING_MEM, then promoted when freed\n"); fresh();
    int32_t p[4];
    for (int i = 0; i < 4; i++) p[i] = proc_create("p", 64, 3);
    int32_t w = proc_create("late", 64, 3);
    CHECK(st(w) == PS_WAITING_MEM);
    CHECK(proc_get(w)->partition == -1);
    CHECK(proc_waiting_count() == 1);

    CHECK(proc_kill(p[1]) == 0);          /* frees a partition ... */
    CHECK(st(w) == PS_READY);             /* ... waiter is admitted automatically */
    CHECK(proc_waiting_count() == 0);
    CHECK(proc_get(w)->partition >= 0);
}

static void t_oversize_waits(void)
{
    printf("3. request bigger than every partition just waits (known limit)\n"); fresh();
    int32_t big = proc_create("huge", 200, 3);
    CHECK(st(big) == PS_WAITING_MEM);
}

static void t_illegal(void)
{
    printf("4. illegal transitions are rejected\n"); fresh();
    int32_t a = proc_create("a", 10, 3);
    CHECK(proc_set_state(a, PS_NEW) == -1);
    CHECK(proc_set_state(a, PS_WAITING_MEM) == -1);
    CHECK(proc_set_state(a, PS_READY) == -1);       /* READY -> READY */
    CHECK(st(a) == PS_READY);

    for (int i = 0; i < 3; i++) proc_create("fill", 64, 3);
    int32_t w = proc_create("w", 64, 3);            /* waits: all 4 used */
    CHECK(st(w) == PS_WAITING_MEM);
    CHECK(proc_set_state(w, PS_RUNNING) == -1);     /* WAITING_MEM -> RUNNING */
    CHECK(proc_set_state(w, PS_READY) == -1);       /* no partition yet */
    CHECK(proc_kill(a) == 0);
    CHECK(proc_set_state(a, PS_READY) == -1);       /* TERMINATED is final */
    CHECK(proc_set_state(999, PS_READY) == -1);     /* unknown pid */
}

static void t_lifecycle(void)
{
    printf("5. READY -> RUNNING -> TERMINATED, partition released\n"); fresh();
    int32_t a = proc_create("a", 32, 2);
    int32_t b = proc_create("b", 32, 2);
    CHECK(partitions_in_use() == 2);

    CHECK(proc_set_state(a, PS_RUNNING) == 0);
    CHECK(proc_ready_count() == 1);                 /* left the ready queue */
    CHECK(proc_running_pid() == a);
    CHECK(proc_set_state(b, PS_RUNNING) == -1);     /* one CPU only */

    CHECK(proc_finish(a) == -1);                    /* burst not used up yet */
    proc_tick(); proc_tick();
    CHECK(proc_get(a)->remaining_time == 0);
    CHECK(proc_finish(a) == 0);
    CHECK(st(a) == PS_TERMINATED);
    CHECK(proc_get(a)->partition == -1);
    CHECK(partitions_in_use() == 1);
    CHECK(proc_running_pid() == -1);
}

static void t_kill_each_state(void)
{
    printf("6. kill in every state, bad pid, no double free\n"); fresh();
    int32_t r = proc_create("running", 64, 5);
    int32_t y = proc_create("ready", 64, 5);
    proc_create("x", 64, 5);
    proc_create("x", 64, 5);
    int32_t w = proc_create("waiting", 64, 5);
    CHECK(proc_set_state(r, PS_RUNNING) == 0);
    CHECK(st(w) == PS_WAITING_MEM);

    CHECK(proc_kill(w) == 0);  CHECK(st(w) == PS_TERMINATED);
    CHECK(proc_waiting_count() == 0);
    CHECK(free_calls == 0);                         /* waiter never held memory */

    CHECK(proc_kill(y) == 0);  CHECK(st(y) == PS_TERMINATED);
    CHECK(free_calls == 1);
    for (uint32_t i = 0; i < proc_ready_count(); i++)
        CHECK(proc_ready_at(i) != y);               /* no ghost in the queue */

    CHECK(proc_kill(r) == 0);  CHECK(st(r) == PS_TERMINATED);
    CHECK(proc_running_pid() == -1);
    CHECK(free_calls == 2);

    CHECK(proc_kill(r) == -1);                      /* already dead */
    CHECK(free_calls == 2);                         /* not freed twice */
    CHECK(proc_kill(424242) == -1);                 /* nonexistent */
}

static void t_table_full(void)
{
    printf("7. table full fails cleanly; reaping makes room\n"); fresh();
    int ok = 0;
    for (int i = 0; i < PROC_TABLE_SIZE; i++) if (proc_create("p", 1, 1) > 0) ok++;
    CHECK(ok == PROC_TABLE_SIZE);
    CHECK(proc_create("overflow", 1, 1) == -1);
    CHECK(proc_create("zero", 0, 1) == -1);         /* bad arguments */
    CHECK(proc_create("zero", 1, 0) == -1);

    for (int32_t pid = 1; pid <= 4; pid++) CHECK(proc_kill((uint32_t)pid) == 0);
    CHECK(proc_reap_terminated() == 4);
    CHECK(proc_create("again", 1, 1) > 0);
}

static void t_metrics(void)
{
    printf("8. metrics: arrival 0, burst 5, finish at 12 -> turnaround 12, waiting 7\n"); fresh();
    int32_t a = proc_create("a", 32, 5);
    for (int i = 0; i < 7; i++) proc_tick();        /* sits in READY until tick 7 */
    CHECK(proc_set_state(a, PS_RUNNING) == 0);
    CHECK(proc_get(a)->start_time == 7);
    for (int i = 0; i < 5; i++) proc_tick();
    CHECK(proc_now() == 12);
    CHECK(proc_finish(a) == 0);
    CHECK(proc_get(a)->finish_time == 12);
    CHECK(proc_get(a)->turnaround_time == 12);
    CHECK(proc_get(a)->waiting_time == 7);
}

static void t_pids(void)
{
    printf("9. pids are unique and never reused\n"); fresh();
    int32_t a = proc_create("a", 1, 1);
    int32_t b = proc_create("b", 1, 1);
    CHECK(a != b);
    proc_kill((uint32_t)a);
    proc_reap_terminated();
    int32_t c = proc_create("c", 1, 1);
    CHECK(c != a && c != b);
}

static void t_round_robin_requeue(void)
{
    printf("10. RUNNING -> READY goes to the tail (Round Robin)\n"); fresh();
    int32_t a = proc_create("a", 8, 9);
    int32_t b = proc_create("b", 8, 9);
    int32_t c = proc_create("c", 8, 9);
    CHECK(proc_ready_at(0) == a);
    CHECK(proc_set_state(a, PS_RUNNING) == 0);
    proc_tick(); proc_tick();
    CHECK(proc_set_state(a, PS_READY) == 0);        /* quantum expired */
    CHECK(proc_ready_count() == 3);
    CHECK(proc_ready_at(0) == b && proc_ready_at(1) == c && proc_ready_at(2) == a);
    CHECK(proc_get(a)->remaining_time == 7);
}

static void t_ps_output(void)
{
    printf("11. ps output (look at it)\n"); fresh();
    proc_create("init", 32, 3);
    proc_create("workerA", 64, 4);
    proc_set_state(1, PS_RUNNING);
    for (int i = 0; i < 3; i++) proc_create("filler", 64, 2);
    proc_dump_table(line_out);
}

int main(void)
{
    t_create_ready();
    t_memory_full_waits();
    t_oversize_waits();
    t_illegal();
    t_lifecycle();
    t_kill_each_state();
    t_table_full();
    t_metrics();
    t_pids();
    t_round_robin_requeue();
    t_ps_output();
    printf("\n%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}