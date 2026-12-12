#ifndef OFFSET_CONTROL_H
#define OFFSET_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

void offset_control_init(void);
bool offset_control_set_voltage(float offset_v);
float offset_control_get_voltage(void);
void offset_control_zero(void);

#endif
