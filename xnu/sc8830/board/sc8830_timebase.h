/*
 * Spreadtrum SC8830 timebase interface for XNU pexpert.
 */

#ifndef _PEXPERT_ARM_SC8830_TIMEBASE_H
#define _PEXPERT_ARM_SC8830_TIMEBASE_H

#include <stdint.h>

uint32_t sc8830_get_decrementer(void);
void sc8830_set_decrementer(uint32_t value);

#endif /* ! _PEXPERT_ARM_SC8830_TIMEBASE_H */
