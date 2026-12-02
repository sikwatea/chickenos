#ifndef CHICKENV_SCHEDULER_H
#define CHICKENV_SCHEDULER_H

#include "types.h"

void rr_init(uint32_t time_quantum);
void rr_dispatch(void);
void rr_on_current_vacated(void);
void rr_tick(void);
uint32_t rr_get_quantum(void);
void rr_set_quantum(uint32_t q);
uint32_t rr_get_current_pid(void);

#endif