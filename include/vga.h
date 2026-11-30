#ifndef CHICKENV_VGA_H
#define CHICKENV_VGA_H

#include "types.h"

void vga_clear(uint8_t color);
void vga_set_color(uint8_t color);
void vga_putc(char c);
void vga_print(const char *str);
void vga_print_int(int32_t val);

#endif
