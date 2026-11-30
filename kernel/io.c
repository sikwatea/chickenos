#include "io.h"

uint32_t k_strlen(const char *s) {
    uint32_t n = 0;
    while (s && s[n]) n++;
    return n;
}

int32_t k_strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int32_t)(uint8_t)(*a) - (int32_t)(uint8_t)(*b);
}

int32_t k_strncmp(const char *a, const char *b, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        if (a[i] != b[i] || !a[i] || !b[i])
            return (int32_t)(uint8_t)a[i] - (int32_t)(uint8_t)b[i];
    }
    return 0;
}

void k_strcpy(char *dst, const char *src, uint32_t max_len) {
    if (max_len == 0) return;
    uint32_t i = 0;
    while (i + 1 < max_len && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void k_memset(void *dst, uint8_t val, uint32_t len) {
    uint8_t *p = (uint8_t *)dst;
    for (uint32_t i = 0; i < len; i++) p[i] = val;
}

int32_t k_atoi(const char *s) {
    int32_t res = 0;
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') {
        res = res * 10 + (*s - '0');
        s++;
    }
    return res;
}

/* Program PIT Channel 0 in rate generator mode (1193182 Hz) */
static uint16_t last_pit = 0;
static uint32_t accum_cycles = 0;

void pit_init(void) {
    outb(0x43, 0x34); /* Channel 0, lobyte/hibyte, mode 2 */
    outb(0x40, 0xFF);
    outb(0x40, 0xFF);
    last_pit = 0xFFFF;
    accum_cycles = 0;
}

bool pit_tick_elapsed(void) {
    outb(0x43, 0x00); /* Latch channel 0 count */
    uint8_t lo = inb(0x40);
    uint8_t hi = inb(0x40);
    uint16_t cur = ((uint16_t)hi << 8) | lo;
    uint16_t delta = (uint16_t)(last_pit - cur); /* PIT counts down */
    last_pit = cur;
    accum_cycles += delta;
    /* ~119,318 cycles = 100 ms */
    if (accum_cycles >= 119318) {
        accum_cycles -= 119318;
        return true;
    }
    return false;
}

/* US QWERTY Set 1 scancode lookup */
static const char scancode_map[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,  '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' '
};

static const char scancode_shift[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,  'A','S','D','F','G','H','J','K','L',':','"','~',
    0,  '|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' '
};

static bool shift_held = false;

char kbd_poll_char(void) {
    uint8_t status = inb(0x64);
    if (!(status & 0x01)) return 0;      /* Output buffer empty */
    if (status & 0x20) return 0;         /* Ignore mouse packets */

    uint8_t sc = inb(0x60);
    if (sc == 0x2A || sc == 0x36) { shift_held = true; return 0; }
    if (sc == 0xAA || sc == 0xB6) { shift_held = false; return 0; }
    if (sc & 0x80) return 0;             /* Key release */
    if (sc >= 128) return 0;

    return shift_held ? scancode_shift[sc] : scancode_map[sc];
}