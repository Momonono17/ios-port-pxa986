/* PE shim: the PE has its own types.h (uintptr_t is unsigned long there), so
 * the shared drivers/xnu headers get only the fixed-width types from here. */
#ifndef PE_SHIM_STDINT_H
#define PE_SHIM_STDINT_H
typedef unsigned int       uint32_t;
typedef unsigned long long uint64_t;
#endif
