#include "lgt_comparator.h"

// Linked only when a sketch calls Comparator1.attachInterrupt().
void (*lgt_ac1_callback)();
ISR(ANALOG_COMP_1_vect) { lgt_ac1_callback(); }
