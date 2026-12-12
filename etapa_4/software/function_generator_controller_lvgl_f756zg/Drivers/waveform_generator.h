#ifndef WAVEFORM_GENERATOR_H
#define WAVEFORM_GENERATOR_H

#include <stdbool.h>
#include <stdint.h>

// limites eletricos do gerador

#define WAVEFORM_GENERATOR_MIN_FREQUENCY_HZ 1U
#define WAVEFORM_GENERATOR_MAX_FREQUENCY_HZ 20000U
#define WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP 2800U
#define WAVEFORM_GENERATOR_MIN_DUTY_PERCENT 0U
#define WAVEFORM_GENERATOR_MAX_DUTY_PERCENT 100U
#define WAVEFORM_GENERATOR_MIN_MIDPOINT_X10_MV 10000U
#define WAVEFORM_GENERATOR_MAX_MIDPOINT_X10_MV 22000U

#define WAVEFORM_DMA_TRANSFER_ERROR (1U << 0)
#define WAVEFORM_DMA_DAC_UNDERRUN    (1U << 1)
#define WAVEFORM_DMA_STOP_TIMEOUT   (1U << 2)

// formas produzidas diretamente pelo dac

typedef enum
{
	WAVEFORM_TYPE_SINE = 0,
	WAVEFORM_TYPE_SQUARE
} waveform_type_t;

// controle do gerador

bool waveform_generator_start(waveform_type_t type,
							  uint32_t frequency_hz,
							  uint32_t amplitude_mvpp,
							  uint32_t duty_percent);
void waveform_generator_stop(void);
bool waveform_generator_set_type(waveform_type_t type);
bool waveform_generator_set_frequency(uint32_t frequency_hz);
bool waveform_generator_set_amplitude(uint32_t amplitude_mvpp);
bool waveform_generator_set_duty(uint32_t duty_percent);
bool waveform_generator_set_midpoint_x10_mv(uint32_t midpoint_x10_mv);
uint32_t waveform_generator_get_midpoint_x10_mv(void);
waveform_type_t waveform_generator_get_type(void);
uint32_t waveform_generator_get_frequency(void);
uint32_t waveform_generator_get_amplitude(void);
uint32_t waveform_generator_get_duty(void);
uint32_t waveform_generator_get_sample_count(void);
uint32_t waveform_generator_get_dma_faults(void);
void waveform_generator_set_saw_sync(bool enabled);
bool waveform_generator_get_saw_sync(void);

#endif
