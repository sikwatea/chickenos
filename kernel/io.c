#include "io.h"

int32_t k_strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return (int32_t)(uint8_t)(*a) - (int32_t)(uint8_t)(*b);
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

int32_t k_atoi(const char *s) {
    int32_t res = 0;
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') {
        res = res * 10 + (*s - '0');
        s++;
    }
    return res;
}

static const char scancode_map[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0, '\\','z','x','c','v','b','n','m',',','.','/', 0,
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
    if (!(status & 0x01)) return 0; /* Output buffer empty */
    if (status & 0x20) return 0;    /* Ignore mouse packets */

    uint8_t sc = inb(0x60);
    if (sc == 0x2A || sc == 0x36) { shift_held = true;  return 0; }
    if (sc == 0xAA || sc == 0xB6) { shift_held = false; return 0; }
    if (sc & 0x80) return 0;        /* Ignore key release */
    if (sc >= 128) return 0;

    return shift_held ? scancode_shift[sc] : scancode_map[sc];
}