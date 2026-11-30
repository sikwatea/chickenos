#include "vga.h"

#define VGA_MEMORY ((volatile uint16_t*)0xB8000)
#define VGA_WIDTH  80
#define VGA_HEIGHT 25

static uint8_t cursor_x = 0;
static uint8_t cursor_y = 0;
static uint8_t current_color = 0x0F;

static uint16_t vga_entry(char c, uint8_t color) {
    return ((uint16_t)color << 8) | (uint8_t)c;
}

static void scroll_if_needed(void) {
    if (cursor_y < VGA_HEIGHT) return;
    for (uint32_t y = 1; y < VGA_HEIGHT; y++) {
        for (uint32_t x = 0; x < VGA_WIDTH; x++) {
            VGA_MEMORY[(y - 1) * VGA_WIDTH + x] = VGA_MEMORY[y * VGA_WIDTH + x];
        }
    }
    for (uint32_t x = 0; x < VGA_WIDTH; x++) {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = vga_entry(' ', current_color);
    }
    cursor_y = VGA_HEIGHT - 1;
}

void vga_clear(uint8_t color) {
    current_color = color;
    for (uint32_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        VGA_MEMORY[i] = vga_entry(' ', current_color);
    }
    cursor_x = 0;
    cursor_y = 0;
}

void vga_set_color(uint8_t color) {
    current_color = color;
}

void vga_putc(char c) {
    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
        scroll_if_needed();
        return;
    }
    if (c == '\r') {
        cursor_x = 0;
        return;
    }
    VGA_MEMORY[cursor_y * VGA_WIDTH + cursor_x] = vga_entry(c, current_color);
    cursor_x++;
    if (cursor_x >= VGA_WIDTH) {
        cursor_x = 0;
        cursor_y++;
        scroll_if_needed();
    }
}

void vga_print(const char *str) {
    if (!str) return;
    for (uint32_t i = 0; str[i] != '\0'; i++) {
        vga_putc(str[i]);
    }
}

void vga_print_int(int32_t val) {
    char buf[16];
    int idx = 0;
    bool neg = false;

    if (val == 0) {
        vga_putc('0');
        return;
    }
    if (val < 0) {
        neg = true;
        val = -val;
    }
    while (val > 0 && idx < 15) {
        buf[idx++] = (char)('0' + (val % 10));
        val /= 10;
    }
    if (neg) vga_putc('-');
    while (idx > 0) {
        vga_putc(buf[--idx]);
    }
}
