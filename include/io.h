#ifndef CHICKENV_IO_H
#define CHICKENV_IO_H

#include "types.h"

static inline void outb(uint16_t port, uint8_t val) {
    asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

int32_t k_strcmp(const char *a, const char *b);
void k_strcpy(char *dst, const char *src, uint32_t max_len);
int32_t k_atoi(const char *s);

void pit_init(void);
bool pit_tick_elapsed(void);
char kbd_poll_char(void);

#endif