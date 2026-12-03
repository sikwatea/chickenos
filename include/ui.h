#ifndef CHICKENV_UI_H
#define CHICKENV_UI_H

#include "types.h"

#define UI_COLS 80
#define UI_ROWS 50

void ui_init(void);
void ui_flush(void);

/* Gantt chart & audit log hooks */
void ui_gantt_push(uint32_t pid);
void ui_log_audit(const char *msg, uint8_t color);

/* Panel 5A (Interactive Shell) output */
void ui_shell_print(const char *s, uint8_t color);
void ui_shell_putchar(char c, uint8_t color);
void ui_shell_clear(void);

/* Refresh Panels 0-4 from live kernel subsystems */
void ui_refresh_dashboard(uint32_t uptime_ticks);

#endif
