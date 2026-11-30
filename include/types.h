#ifndef CHICKENV_TYPES_H
#define CHICKENV_TYPES_H

typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef int                int32_t;
typedef unsigned int       size_t;

#if !defined(__bool_true_false_are_defined) && (!defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L)
typedef _Bool              bool;
#define true               1
#define false              0
#define __bool_true_false_are_defined 1
#endif

#define NULL ((void*)0)

#endif
