#include "lgt_comparator.h"

// Linked only when a sketch calls Comparator0.attachInterrupt().
void (*lgt_ac0_callback)();
ISR(ANALOG_COMP_0_vect) { lgt_ac0_callback(); }
