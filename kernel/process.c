#include "process.h"
#include "memory.h"

/* No malloc, no string.h: everything is static and tiny helpers are local. */

static process_t table[PROC_TABLE_SIZE];
static uint32_t  next_pid = 1;
static uint32_t  now = 0;

static int32_t  ready_q[PROC_TABLE_SIZE];
static uint32_t ready_n = 0;
static int32_t  wait_q[PROC_TABLE_SIZE];
static uint32_t wait_n = 0;

/* ---------------- small queue helpers ---------------- */

static int q_push(int32_t *q, uint32_t *n, int32_t pid)
{
    if (*n >= PROC_TABLE_SIZE) return -1;
    q[*n] = pid;
    (*n)++;
    return 0;
}

static void q_remove(int32_t *q, uint32_t *n, int32_t pid)
{
    for (uint32_t i = 0; i < *n; i++) {
        if (q[i] == pid) {
            for (uint32_t j = i; j + 1 < *n; j++) q[j] = q[j + 1];
            (*n)--;
            return;
        }
    }
}

/* ---------------- lookup ---------------- */

static process_t *find(uint32_t pid)
{
    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        if (table[i].state != PS_UNUSED && table[i].pid == pid) return &table[i];
    }
    return NULL;
}

/* ---------------- transitions ---------------- */

static bool legal(pstate_t from, pstate_t to)
{
    switch (from) {
    case PS_NEW:         return to == PS_READY || to == PS_WAITING_MEM || to == PS_TERMINATED;
    case PS_WAITING_MEM: return to == PS_READY || to == PS_TERMINATED;
    case PS_READY:       return to == PS_RUNNING || to == PS_TERMINATED;
    case PS_RUNNING:     return to == PS_READY || to == PS_TERMINATED;
    default:             return false;   /* UNUSED and TERMINATED are dead ends */
    }
}

/* Does the transition and all of its side effects. Caller has validated. */
static void enter_state(process_t *p, pstate_t to)
{
    pstate_t from = p->state;

    if (from == PS_READY)       q_remove(ready_q, &ready_n, (int32_t)p->pid);
    if (from == PS_WAITING_MEM) q_remove(wait_q,  &wait_n,  (int32_t)p->pid);

    p->state = to;

    switch (to) {
    case PS_READY:
        q_push(ready_q, &ready_n, (int32_t)p->pid);   /* tail: RR re-queue too */
        break;
    case PS_WAITING_MEM:
        q_push(wait_q, &wait_n, (int32_t)p->pid);
        break;
    case PS_RUNNING:
        if (!p->started) { p->started = true; p->start_time = now; }
        break;
    case PS_TERMINATED: {
        uint32_t executed = p->burst_time - p->remaining_time;
        p->finish_time     = now;
        p->turnaround_time = p->finish_time - p->arrival_time;
        p->waiting_time    = (p->turnaround_time > executed)
                           ? (p->turnaround_time - executed) : 0;
        if (p->partition >= 0) {            /* guard against a double free */
            mem_free_by_pid(p->pid);
            p->partition = -1;
        }
        break;
    }
    default:
        break;
    }
}

/* ---------------- public API ---------------- */

void proc_init(void)
{
    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        table[i].state = PS_UNUSED;
        table[i].pid = 0;
        table[i].partition = -1;
    }
    ready_n = 0;
    wait_n = 0;
    next_pid = 1;
    now = 0;
}

int32_t proc_create(const char *name, uint32_t mem_kb, uint32_t burst)
{
    if (mem_kb == 0 || burst == 0) return -1;

    process_t *p = NULL;
    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        if (table[i].state == PS_UNUSED) { p = &table[i]; break; }
    }
    if (p == NULL) return -1;               /* table full */

    p->pid = next_pid++;
    uint32_t k = 0;
    if (name != NULL) {
        while (name[k] != '\0' && k < PROC_NAME_LEN - 1) { p->name[k] = name[k]; k++; }
    }
    p->name[k] = '\0';

    p->state = PS_NEW;
    p->mem_kb = mem_kb;
    p->partition = -1;
    p->burst_time = burst;
    p->remaining_time = burst;
    p->arrival_time = now;
    p->start_time = 0;
    p->finish_time = 0;
    p->waiting_time = 0;
    p->turnaround_time = 0;
    p->started = false;

    int32_t slot = mem_alloc_fixed(p->pid, mem_kb);
    if (slot >= 0) {
        p->partition = slot;
        enter_state(p, PS_READY);
    } else {
        enter_state(p, PS_WAITING_MEM);
    }
    return (int32_t)p->pid;
}

int32_t proc_set_state(uint32_t pid, pstate_t to)
{
    process_t *p = find(pid);
    if (p == NULL) return -1;
    if (!legal(p->state, to)) return -1;

    /* READY needs a partition; only memory admission may grant one. */
    if (to == PS_READY && p->partition < 0) return -1;

    /* One virtual CPU: refuse a second RUNNING process. */
    if (to == PS_RUNNING && proc_running_pid() >= 0) return -1;

    enter_state(p, to);
    if (to == PS_TERMINATED) proc_admit_waiting();   /* memory just freed */
    return 0;
}

int32_t proc_finish(uint32_t pid)
{
    process_t *p = find(pid);
    if (p == NULL || p->state != PS_RUNNING || p->remaining_time != 0) return -1;
    return proc_set_state(pid, PS_TERMINATED);
}

int32_t proc_kill(uint32_t pid)
{
    process_t *p = find(pid);
    if (p == NULL || p->state == PS_TERMINATED) return -1;
    return proc_set_state(pid, PS_TERMINATED);
}

void proc_admit_waiting(void)
{
    /* First come, first served. enter_state() removes the entry from
     * wait_q, so only advance the index when the process stays queued. */
    uint32_t i = 0;
    while (i < wait_n) {
        process_t *p = find((uint32_t)wait_q[i]);
        if (p == NULL) { q_remove(wait_q, &wait_n, wait_q[i]); continue; }
        int32_t slot = mem_alloc_fixed(p->pid, p->mem_kb);
        if (slot >= 0) {
            p->partition = slot;
            enter_state(p, PS_READY);
        } else {
            i++;
        }
    }
}

void proc_tick(void)
{
    int32_t rp = proc_running_pid();
    if (rp >= 0) {
        process_t *p = find((uint32_t)rp);
        if (p != NULL && p->remaining_time > 0) p->remaining_time--;
    }
    now++;
}

uint32_t proc_reap_terminated(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        if (table[i].state == PS_TERMINATED) {
            table[i].state = PS_UNUSED;
            table[i].pid = 0;
            n++;
        }
    }
    return n;
}

/* ---------------- queries ---------------- */

const process_t *proc_get(uint32_t pid) { return find(pid); }
uint32_t proc_now(void) { return now; }

int32_t proc_running_pid(void)
{
    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        if (table[i].state == PS_RUNNING) return (int32_t)table[i].pid;
    }
    return -1;
}

uint32_t proc_ready_count(void) { return ready_n; }
int32_t  proc_ready_at(uint32_t index) { return index < ready_n ? ready_q[index] : -1; }
uint32_t proc_waiting_count(void) { return wait_n; }
int32_t  proc_waiting_at(uint32_t index) { return index < wait_n ? wait_q[index] : -1; }

/* ---------------- ps output ---------------- */

const char *proc_state_name(pstate_t s)
{
    switch (s) {
    case PS_UNUSED:      return "UNUSED";
    case PS_NEW:         return "NEW";
    case PS_READY:       return "READY";
    case PS_RUNNING:     return "RUNNING";
    case PS_WAITING_MEM: return "WAITING_MEM";
    case PS_TERMINATED:  return "TERMINATED";
    default:             return "?";
    }
}

static void put_str(char *buf, uint32_t *pos, const char *s)
{
    while (*s != '\0' && *pos < 78) buf[(*pos)++] = *s++;
}

static void put_uint(char *buf, uint32_t *pos, uint32_t v)
{
    char tmp[11];
    uint32_t n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0 && n < 10) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n > 0 && *pos < 78) buf[(*pos)++] = tmp[--n];
}

static void pad_to(char *buf, uint32_t *pos, uint32_t col)
{
    while (*pos < col && *pos < 78) buf[(*pos)++] = ' ';
}

void proc_dump_table(void (*out)(const char *line))
{
    char line[80];
    uint32_t pos;

    pos = 0;
    put_str(line, &pos, "PID  NAME            STATE        MEM  PART BURST REM");
    line[pos++] = '\n'; line[pos] = '\0';
    out(line);

    for (uint32_t i = 0; i < PROC_TABLE_SIZE; i++) {
        const process_t *p = &table[i];
        if (p->state == PS_UNUSED) continue;
        pos = 0;
        put_uint(line, &pos, p->pid);              pad_to(line, &pos, 5);
        put_str(line, &pos, p->name);              pad_to(line, &pos, 21);
        put_str(line, &pos, proc_state_name(p->state)); pad_to(line, &pos, 34);
        put_uint(line, &pos, p->mem_kb);           pad_to(line, &pos, 39);
        if (p->partition < 0) put_str(line, &pos, "-");
        else put_uint(line, &pos, (uint32_t)p->partition);
        pad_to(line, &pos, 44);
        put_uint(line, &pos, p->burst_time);       pad_to(line, &pos, 50);
        put_uint(line, &pos, p->remaining_time);
        line[pos++] = '\n'; line[pos] = '\0';
        out(line);
    }
}