#ifndef SIGNAL_PATH_GPIO_H
#define SIGNAL_PATH_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#define RESISTOR_CHANNEL_COUNT   8U
#define CAPACITOR_CHANNEL_COUNT  4U
#define OUTPUT_CHANNEL_COUNT     4U

void signal_path_gpio_init(void);
bool signal_path_select_resistor(uint8_t channel);
bool signal_path_select_capacitor(uint8_t channel);
bool signal_path_select_output(uint8_t channel);
void signal_path_set_sawtooth_enabled(bool enabled);

uint8_t signal_path_get_resistor(void);
uint8_t signal_path_get_capacitor(void);
uint8_t signal_path_get_output(void);
bool signal_path_is_sawtooth_enabled(void);

#endif
