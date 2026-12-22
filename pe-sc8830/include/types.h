/* Freestanding types for the PXA986 platform expert.
 * No libc, no compiler headers: everything the PE needs is here. */
#ifndef PXA986_TYPES_H
#define PXA986_TYPES_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef signed int         s32;
typedef unsigned long      uintptr_t;

typedef unsigned long      vm_offset_t;
typedef unsigned long      vm_size_t;

#define NULL ((void *)0)

#endif
