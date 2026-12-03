#include "ui.h"
#include "io.h"
#include "process.h"
#include "scheduler.h"
#include "memory.h"
#include "deadlock_rag.h"

static uint16_t shadow[UI_ROWS][UI_COLS];
static volatile uint16_t *const vga_mem = (volatile uint16_t *)0x000B8000;

typedef struct {
    uint16_t r_top, r_bot;
    uint16_t c_left, c_right;
    uint16_t cur_r, cur_c;
} scroll_box_t;

static scroll_box_t shell_box = { 29, 48, 1, 38, 29, 1 };
static scroll_box_t audit_box = { 29, 48, 41, 78, 29, 41 };

#define GANTT_LEN 64
static uint32_t gantt_ring[GANTT_LEN];
static uint32_t gantt_count = 0;

static inline uint16_t vga_entry(char c, uint8_t attr) {
    return (uint16_t)(uint8_t)c | ((uint16_t)attr << 8);
}

static void vga_set_dac_entry(uint8_t idx, uint8_t r8, uint8_t g8, uint8_t b8) {
    outb(0x3C8, idx);
    outb(0x3C9, r8 >> 2);
    outb(0x3C9, g8 >> 2);
    outb(0x3C9, b8 >> 2);
}

static void ui_apply_palette(void) {
    (void)inb(0x3DA);
    for (uint8_t i = 0; i < 16; i++) {
        outb(0x3C0, i);
        outb(0x3C0, i);
    }
    outb(0x3C0, 0x20);

    vga_set_dac_entry(0x0, 0x00, 0x00, 0x00); /* Black background */
    vga_set_dac_entry(0x1, 0x77, 0x4f, 0x20); /* #774f20 Darker Brown */
    vga_set_dac_entry(0x2, 0xd3, 0xb2, 0x82); /* #d3b282 Beige (SAFE banner bg) */
    vga_set_dac_entry(0x3, 0xd0, 0x79, 0x53); /* #d07953 Orangey Pop */
    vga_set_dac_entry(0x4, 0x8b, 0x3e, 0x28); /* #8b3e28 Dark Orange (ALERT bg) */
    vga_set_dac_entry(0x5, 0xe6, 0xb0, 0x5b); /* #e6b05b Yellowish */
    vga_set_dac_entry(0x6, 0x77, 0x4f, 0x20); /* #774f20 Darker Brown (Top bar bg) */
    vga_set_dac_entry(0x7, 0xd3, 0xb2, 0x82); /* #d3b282 Beige (Anchor body text) */
    vga_set_dac_entry(0x8, 0x77, 0x4f, 0x20); /* #774f20 Darker Brown (Borders/muted) */
    vga_set_dac_entry(0x9, 0xd3, 0xb2, 0x82); /* #d3b282 Beige (Gantt) */
    vga_set_dac_entry(0xA, 0xd3, 0xb2, 0x82); /* #d3b282 Beige (Anchor active/OK) */
    vga_set_dac_entry(0xB, 0xd0, 0x79, 0x53); /* #d07953 Orangey (Pop headers) */
    vga_set_dac_entry(0xC, 0x8b, 0x3e, 0x28); /* #8b3e28 Dark Orange (Errors/Blocked) */
    vga_set_dac_entry(0xD, 0xd0, 0x79, 0x53); /* #d07953 Orangey (Audit header) */
    vga_set_dac_entry(0xE, 0xe6, 0xb0, 0x5b); /* #e6b05b Yellowish (Title/Frag/Warn) */
    vga_set_dac_entry(0xF, 0xff, 0xff, 0xff); /* #ffffff Crisp White */
}

static void draw_char_at(char c, uint16_t r, uint16_t c_idx, uint8_t attr) {
    if (r < UI_ROWS && c_idx < UI_COLS) {
        shadow[r][c_idx] = vga_entry(c, attr);
    }
}

static void draw_str_at(const char *s, uint16_t r, uint16_t col, uint16_t max_col, uint8_t attr) {
    while (*s && col <= max_col) {
        draw_char_at(*s++, r, col++, attr);
    }
}

static void draw_int_at(int32_t val, uint16_t r, uint16_t *col, uint16_t max_col, uint8_t attr) {
    char buf[16];
    int idx = 0;
    if (val < 0) {
        if (*col <= max_col) draw_char_at('-', r, (*col)++, attr);
        val = -val;
    }
    if (val == 0) {
        buf[idx++] = '0';
    } else {
        while (val > 0 && idx < 15) {
            buf[idx++] = (char)('0' + (val % 10));
            val /= 10;
        }
    }
    while (idx > 0 && *col <= max_col) {
        draw_char_at(buf[--idx], r, (*col)++, attr);
    }
}

static void fill_rect(uint16_t r0, uint16_t r1, uint16_t c0, uint16_t c1, char ch, uint8_t attr) {
    for (uint16_t r = r0; r <= r1; r++) {
        for (uint16_t c = c0; c <= c1; c++) {
            draw_char_at(ch, r, c, attr);
        }
    }
}

static void draw_hline(uint16_t r, uint16_t c0, uint16_t c1, uint8_t attr) {
    for (uint16_t c = c0; c <= c1; c++) {
        draw_char_at('-', r, c, attr);
    }
}

static void box_scroll_up(scroll_box_t *b, uint8_t attr) {
    for (uint16_t r = b->r_top; r < b->r_bot; r++) {
        for (uint16_t c = b->c_left; c <= b->c_right; c++) {
            shadow[r][c] = shadow[r + 1][c];
        }
    }
    fill_rect(b->r_bot, b->r_bot, b->c_left, b->c_right, ' ', attr);
}

static void box_putchar(scroll_box_t *b, char ch, uint8_t attr) {
    if (ch == '\n') {
        b->cur_c = b->c_left;
        if (b->cur_r < b->r_bot) b->cur_r++;
        else box_scroll_up(b, attr);
        return;
    }
    if (ch == '\b') {
        if (b->cur_c > b->c_left) {
            b->cur_c--;
            draw_char_at(' ', b->cur_r, b->cur_c, attr);
        }
        return;
    }
    draw_char_at(ch, b->cur_r, b->cur_c, attr);
    b->cur_c++;
    if (b->cur_c > b->c_right) {
        b->cur_c = b->c_left;
        if (b->cur_r < b->r_bot) b->cur_r++;
        else box_scroll_up(b, attr);
    }
}

static void box_print(scroll_box_t *b, const char *s, uint8_t attr) {
    while (*s) box_putchar(b, *s++, attr);
}

void ui_shell_putchar(char c, uint8_t color) {
    box_putchar(&shell_box, c, color);
}

void ui_shell_print(const char *s, uint8_t color) {
    box_print(&shell_box, s, color);
}

void ui_shell_clear(void) {
    fill_rect(shell_box.r_top, shell_box.r_bot, shell_box.c_left, shell_box.c_right, ' ', 0x0F);
    shell_box.cur_r = shell_box.r_top;
    shell_box.cur_c = shell_box.c_left;
}

void ui_log_audit(const char *msg, uint8_t color) {
    box_print(&audit_box, "> ", 0x08);
    box_print(&audit_box, msg, color);
    box_putchar(&audit_box, '\n', color);
}

void ui_gantt_push(uint32_t pid) {
    if (gantt_count < GANTT_LEN) {
        gantt_ring[gantt_count++] = pid;
    } else {
        for (uint32_t i = 1; i < GANTT_LEN; i++) {
            gantt_ring[i - 1] = gantt_ring[i];
        }
        gantt_ring[GANTT_LEN - 1] = pid;
    }
}

void ui_init(void) {
    ui_apply_palette();
    fill_rect(0, UI_ROWS - 1, 0, UI_COLS - 1, ' ', 0x07);

    draw_hline(2, 0, 79, 0x08);
    draw_str_at("[1] FLOCK PCB (PID Name    St Nest Pecks QUsed)", 3, 1, 47, 0x0B);
    draw_str_at("[3] THE COOP: PARTITIONS", 3, 50, 78, 0x0B);
    for (uint16_t r = 3; r <= 17; r++) draw_char_at('|', r, 48, 0x08);

    draw_hline(18, 0, 79, 0x08);
    draw_str_at("[2] FEEDING LINE: ROUND ROBIN GANTT TIMELINE", 19, 1, 78, 0x0B);

    draw_hline(22, 0, 79, 0x08);
    draw_str_at("[4] FOX GUARD: RESOURCE ALLOCATION GRAPH (RAG)", 23, 1, 78, 0x0B);

    draw_hline(27, 0, 79, 0x08);
    draw_str_at("[5A] COOP SHELL", 28, 1, 38, 0x0E);
    draw_str_at("[5B] FARMER'S AUDIT & RAG LOG", 28, 41, 78, 0x0D);
    for (uint16_t r = 28; r <= 48; r++) draw_char_at('|', r, 39, 0x08);

    draw_hline(49, 0, 79, 0x08);
    ui_flush();
}

void ui_flush(void) {
    for (uint16_t r = 0; r < UI_ROWS; r++) {
        for (uint16_t c = 0; c < UI_COLS; c++) {
            vga_mem[r * UI_COLS + c] = shadow[r][c];
        }
    }
}

void ui_refresh_dashboard(uint32_t uptime_ticks) {
    const pcb_t *procs = proc_get_table();
    const mem_partition_t *parts = mem_get_partitions();

    /* Panel 0: Top Status Bar */
    fill_rect(0, 1, 0, 79, ' ', 0x6F);
    draw_str_at(" CHiCKenOS v0.2 | Flock & Coop Monitor", 0, 0, 41, 0x6E);

    uint16_t col = 44;
    draw_str_at("Up:", 0, col, 79, 0x6F); col += 3;
    draw_int_at((int32_t)(uptime_ticks / 10), 0, &col, 79, 0x6E);
    draw_str_at("s  Quantum:", 0, col, 79, 0x6F); col += 11;
    draw_int_at((int32_t)rr_get_quantum(), 0, &col, 79, 0x6E);

    uint32_t active = 0, used_kb = 0, total_kb = 0, usable_kb = 0;
    for (uint32_t i = 0; i < MAX_PROCS; i++) {
        if (procs[i].state != PROC_UNUSED && procs[i].state != PROC_TERMINATED) {
            active++;
        }
    }
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        total_kb += parts[i].size_kb;
        if (parts[i].occupied) {
            used_kb += parts[i].allocated_kb;
        } else {
            usable_kb += parts[i].size_kb;
        }
    }

    col = 1;
    draw_str_at("Active Procs: ", 1, col, 79, 0x6F); col += 14;
    draw_int_at((int32_t)active, 1, &col, 79, 0x6E);
    draw_str_at(" | Allocated RAM: ", 1, col, 79, 0x6F); col += 18;
    draw_int_at((int32_t)used_kb, 1, &col, 79, 0x6E);
    draw_char_at('/', 1, col++, 0x6F);
    draw_int_at((int32_t)total_kb, 1, &col, 79, 0x6E);
    draw_char_at('/', 1, col++, 0x6F);
    draw_int_at((int32_t)usable_kb, 1, &col, 79, 0x6E);
    draw_str_at(" KB", 1, col, 79, 0x6F);

    /* Panel 1: Flock PCB Table */
    fill_rect(5, 16, 1, 47, ' ', 0x07);
    uint16_t row = 5;
    for (uint32_t i = 0; i < MAX_PROCS && row <= 16; i++) {
        if (procs[i].state == PROC_UNUSED) continue;

        uint8_t st_attr = 0x07;
        const char *st_str = "UNK";
        if (procs[i].state == PROC_RUNNING)          { st_attr = 0x0A; st_str = "RUN"; }
        else if (procs[i].state == PROC_READY)       { st_attr = 0x0F; st_str = "RDY"; }
        else if (procs[i].state == PROC_BLOCKED)     { st_attr = 0x0C; st_str = "BLK"; }
        else if (procs[i].state == PROC_WAITING_MEM) { st_attr = 0x0E; st_str = "MEM"; }
        else if (procs[i].state == PROC_TERMINATED)  { st_attr = 0x08; st_str = "END"; }

        uint16_t c = 2;
        draw_char_at('P', row, c++, 0x0F);
        draw_int_at((int32_t)procs[i].pid, row, &c, 47, 0x0F);

        draw_str_at(procs[i].name, row, 6, 13, 0x07);
        draw_str_at(st_str, row, 15, 18, st_attr);

        c = 20;
        if (procs[i].partition >= 0) {
            draw_int_at(procs[i].partition, row, &c, 47, 0x0B);
        } else {
            draw_char_at('-', row, c, 0x08);
        }

        c = 25;
        draw_int_at((int32_t)procs[i].burst_remaining, row, &c, 47, 0x07);

        c = 31;
        draw_int_at((int32_t)procs[i].quantum_used, row, &c, 47, 0x07);
        row++;
    }

    /* Panel 3: The Coop - Fixed Memory Partitions */
    fill_rect(5, 16, 50, 78, ' ', 0x07);
    for (uint32_t i = 0; i < NUM_PARTITIONS; i++) {
        uint16_t r_hdr = (uint16_t)(5 + i * 4);
        uint16_t r_bar = (uint16_t)(r_hdr + 1);
        uint16_t c = 50;

        draw_str_at("Nest ", r_hdr, c, 78, 0x0F); c += 5;
        draw_int_at((int32_t)parts[i].id, r_hdr, &c, 78, 0x0F);
        draw_str_at(" [", r_hdr, c, 78, 0x07); c += 2;
        draw_int_at((int32_t)parts[i].size_kb, r_hdr, &c, 78, 0x0B);
        draw_str_at("KB]: ", r_hdr, c, 78, 0x07); c += 5;

        if (parts[i].occupied) {
            draw_char_at('P', r_hdr, c++, 0x0A);
            draw_int_at((int32_t)parts[i].owner_pid, r_hdr, &c, 78, 0x0A);
        } else {
            draw_str_at("EMPTY", r_hdr, c, 78, 0x08);
        }

        uint32_t filled = parts[i].occupied
            ? (parts[i].allocated_kb * 16U) / parts[i].size_kb
            : 0;
        draw_char_at('[', r_bar, 50, 0x07);
        for (uint32_t b = 0; b < 16; b++) {
            draw_char_at(b < filled ? '#' : '.', r_bar, (uint16_t)(51 + b),
                         b < filled ? 0x0A : 0x08);
        }
        draw_char_at(']', r_bar, 67, 0x07);

        if (parts[i].occupied) {
            uint16_t fc = 69;
            draw_str_at("F:", r_bar, fc, 78, 0x0E); fc += 2;
            draw_int_at((int32_t)(parts[i].size_kb - parts[i].allocated_kb), r_bar, &fc, 78, 0x0E);
            draw_char_at('K', r_bar, fc, 0x0E);
        }
    }

    /* Panel 2: Scrolling Round Robin Gantt Timeline */
    fill_rect(20, 20, 1, 78, ' ', 0x07);
    uint16_t gc = 1;
    uint32_t start = (gantt_count > 18) ? (gantt_count - 18) : 0;
    for (uint32_t i = start; i < gantt_count && gc + 4 <= 78; i++) {
        uint32_t pid = gantt_ring[i];
        if (pid == 0) {
            draw_str_at("[--]", 20, gc, 78, 0x08);
            gc += 4;
        } else {
            uint8_t tag_attr = (uint8_t)(0x09 + (pid % 6));
            draw_str_at("[P", 20, gc, 78, tag_attr); gc += 2;
            draw_int_at((int32_t)pid, 20, &gc, 78, tag_attr);
            draw_char_at(']', 20, gc++, 0x07);
        }
    }

    /* Panel 4: Fox Guard - Resource Allocation Graph (RAG) */
    fill_rect(24, 26, 1, 78, ' ', 0x07);
    if (rag_has_cycle()) {
        draw_str_at("[RAG ALERT: CYCLE DETECTED]", 24, 1, 40, 0x4F);
    } else {
        draw_str_at("[RAG STATUS: SAFE - NO CYCLES]", 24, 1, 40, 0x20);
    }

    uint16_t ec = 1;
    draw_str_at("Edges: ", 25, ec, 78, 0x0F); ec += 7;
    for (uint32_t r = 0; r < MAX_RAG_RES && ec + 7 <= 78; r++) {
        int32_t holder_slot = rag_get_holder(r);
        if (holder_slot >= 0) {
            uint32_t h_pid = proc_pid_by_slot((uint32_t)holder_slot);
            if (h_pid > 0) {
                draw_char_at('R', 25, ec++, 0x0A);
                draw_int_at((int32_t)r, 25, &ec, 78, 0x0A);
                draw_str_at("->P", 25, ec, 78, 0x07); ec += 3;
                draw_int_at((int32_t)h_pid, 25, &ec, 78, 0x0A);
                draw_char_at(' ', 25, ec++, 0x07);
            }
        }
        for (uint32_t s = 0; s < MAX_RAG_PROCS && ec + 7 <= 78; s++) {
            if (rag_is_waiting(s, r)) {
                uint32_t w_pid = proc_pid_by_slot(s);
                if (w_pid > 0) {
                    draw_char_at('P', 25, ec++, 0x0C);
                    draw_int_at((int32_t)w_pid, 25, &ec, 78, 0x0C);
                    draw_str_at("->R", 25, ec, 78, 0x07); ec += 3;
                    draw_int_at((int32_t)r, 25, &ec, 78, 0x0C);
                    draw_char_at(' ', 25, ec++, 0x07);
                }
            }
        }
    }
}