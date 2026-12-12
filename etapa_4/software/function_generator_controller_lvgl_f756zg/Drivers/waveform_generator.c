#include "waveform_generator.h"

#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "stm32f7xx.h"
#include "system_clock.h"

// configuracao da saida

#define SINE_MASTER_SAMPLE_COUNT 250U
#define SINE_MAX_SAMPLE_RATE_HZ  200000U
#define SINE_DEFAULT_MIDPOINT_X10_MV 15600U
#define DAC_REFERENCE_MV         3300U
#define DAC_MAX_VALUE            4095U
#define SINE_SCALE               10000
#define APB1_TIMER_CLOCK_HZ      (SYSTEM_CLOCK_HZ / 2U)
#define TIMER_MAX_DIVISOR        65536U
#define WAVEFORM_IRQ_PRIORITY   4U
#define DMA_STOP_TIMEOUT        10000U
#define DAC1_DMA_STREAM         DMA1_Stream5
#define DAC1_DMA_IRQ            DMA1_Stream5_IRQn
#define DAC1_DMA_FLAGS          (DMA_HIFCR_CFEIF5 | DMA_HIFCR_CDMEIF5 | \
                                 DMA_HIFCR_CTEIF5 | DMA_HIFCR_CHTIF5 | DMA_HIFCR_CTCIF5)
#define DAC1_DMA_ERRORS         (DMA_HISR_TEIF5 | DMA_HISR_DMEIF5)
#define DAC_CHANNEL1_CONFIG_MASK (DAC_CR_EN1 | DAC_CR_BOFF1 | DAC_CR_TEN1 | \
                                  DAC_CR_TSEL1 | DAC_CR_WAVE1 | DAC_CR_MAMP1 | \
                                  DAC_CR_DMAEN1 | DAC_CR_DMAUDRIE1)

// quantidades de pontos da senoide

static const uint16_t supported_sample_counts[] = {
    250U, 125U, 50U, 25U, 10U
};

// tabela mestre da senoide

// cosseno normalizado com 250 pontos, escalado de -10000 a 10000
static const int16_t sine_master_shape[SINE_MASTER_SAMPLE_COUNT] = {
	10000, 9997, 9987, 9972, 9950, 9921, 9887, 9846, 9799, 9745,
	9686, 9620, 9549, 9471, 9387, 9298, 9202, 9101, 8994, 8881,
	8763, 8639, 8510, 8375, 8235, 8090, 7940, 7785, 7624, 7459,
	7290, 7115, 6937, 6753, 6566, 6374, 6179, 5979, 5776, 5569,
	5358, 5144, 4927, 4707, 4484, 4258, 4029, 3798, 3564, 3328,
	3090, 2850, 2608, 2365, 2120, 1874, 1626, 1378, 1129, 879,
	628, 377, 126, -126, -377, -628, -879, -1129, -1378, -1626,
	-1874, -2120, -2365, -2608, -2850, -3090, -3328, -3564, -3798, -4029,
	-4258, -4484, -4707, -4927, -5144, -5358, -5569, -5776, -5979, -6179,
	-6374, -6566, -6753, -6937, -7115, -7290, -7459, -7624, -7785, -7940,
	-8090, -8235, -8375, -8510, -8639, -8763, -8881, -8994, -9101, -9202,
	-9298, -9387, -9471, -9549, -9620, -9686, -9745, -9799, -9846, -9887,
	-9921, -9950, -9972, -9987, -9997, -10000, -9997, -9987, -9972, -9950,
	-9921, -9887, -9846, -9799, -9745, -9686, -9620, -9549, -9471, -9387,
	-9298, -9202, -9101, -8994, -8881, -8763, -8639, -8510, -8375, -8235,
	-8090, -7940, -7785, -7624, -7459, -7290, -7115, -6937, -6753, -6566,
	-6374, -6179, -5979, -5776, -5569, -5358, -5144, -4927, -4707, -4484,
	-4258, -4029, -3798, -3564, -3328, -3090, -2850, -2608, -2365, -2120,
	-1874, -1626, -1378, -1129, -879, -628, -377, -126, 126, 377,
	628, 879, 1129, 1378, 1626, 1874, 2120, 2365, 2608, 2850,
	3090, 3328, 3564, 3798, 4029, 4258, 4484, 4707, 4927, 5144,
	5358, 5569, 5776, 5979, 6179, 6374, 6566, 6753, 6937, 7115,
	7290, 7459, 7624, 7785, 7940, 8090, 8235, 8375, 8510, 8639,
	8763, 8881, 8994, 9101, 9202, 9298, 9387, 9471, 9549, 9620,
	9686, 9745, 9799, 9846, 9887, 9921, 9950, 9972, 9987, 9997
};

// o linker coloca a tabela na sram acessivel pelo dma
static uint32_t sine_samples[SINE_MASTER_SAMPLE_COUNT]
	__attribute__((section(".dma_samples"), aligned(4)));

static volatile uint32_t active_sample_count;
static volatile uint32_t dma_faults;
static volatile bool sine_dma_armed;
static volatile bool square_output_high;
static uint32_t square_high_ticks;
static uint32_t square_low_ticks;
static uint16_t square_high_code;
static uint16_t square_low_code;
static waveform_type_t current_type;
static uint32_t current_frequency_hz;
static uint32_t current_amplitude_mvpp;
static uint32_t current_duty_percent;
static uint32_t current_midpoint_x10_mv = SINE_DEFAULT_MIDPOINT_X10_MV;
static bool generator_initialized;

// sincronismo da entrada A do mux U10 (dente de serra) com a quadrada do dac.
// com o Q1 removido, o PC8 (SawtoothEN) aciona o pino 11 do U10 pelo R18.
// polaridade igual a do circuito original: dac alto -> A = 0 (X0, triangular
// negativa); dac baixo -> A = 1 (X1, triangular). troque para 0 para inverter
// o sentido da rampa.
#define SAW_SYNC_A_HIGH_WHEN_DAC_LOW 1

static volatile bool saw_sync_enabled;

static inline void saw_sync_write(bool dac_high)
{
	bool a_high;

	if (!saw_sync_enabled)
	{
		return;
	}

#if SAW_SYNC_A_HIGH_WHEN_DAC_LOW
	a_high = !dac_high;
#else
	a_high = dac_high;
#endif

	if (a_high)
	{
		BOARD_SIGNAL_SAW_ENABLE_GPIO->BSRR = BOARD_SIGNAL_SAW_ENABLE_PIN;
	}
	else
	{
		BOARD_SIGNAL_SAW_ENABLE_GPIO->BSRR = BOARD_SIGNAL_SAW_ENABLE_PIN << 16U;
	}
}

static bool waveform_type_is_valid(waveform_type_t type)
{
	return (type == WAVEFORM_TYPE_SINE) || (type == WAVEFORM_TYPE_SQUARE);
}

// conversao entre tensao e codigo do dac (resolucao de meio-LSB para media exata)

static uint16_t tenths_mv_to_dac_code(uint32_t voltage_x10_mv)
{
	return (uint16_t)((((uint64_t)voltage_x10_mv * DAC_MAX_VALUE) +
						((DAC_REFERENCE_MV * 10U) / 2U)) /
					   (DAC_REFERENCE_MV * 10U));
}

static uint32_t midpoint_to_dac_code_x2(uint32_t midpoint_x10_mv)
{
	return (uint32_t)((((uint64_t)midpoint_x10_mv * (DAC_MAX_VALUE * 2U)) +
						((DAC_REFERENCE_MV * 10U) / 2U)) /
					   (DAC_REFERENCE_MV * 10U));
}

static uint16_t offset_dac_code(void)
{
	return (uint16_t)((midpoint_to_dac_code_x2(current_midpoint_x10_mv) + 1U) / 2U);
}

// escolha automatica da quantidade de pontos

static uint32_t select_sample_count(uint32_t frequency_hz)
{
	uint32_t index;

	if ((frequency_hz < WAVEFORM_GENERATOR_MIN_FREQUENCY_HZ) ||
		(frequency_hz > WAVEFORM_GENERATOR_MAX_FREQUENCY_HZ))
	{
		return 0U;
	}

	for (index = 0U;
		 index < (sizeof(supported_sample_counts) / sizeof(supported_sample_counts[0]));
		 index++)
	{
		if (((uint64_t)frequency_hz * supported_sample_counts[index]) <=
			SINE_MAX_SAMPLE_RATE_HZ)
		{
			return supported_sample_counts[index];
		}
	}

	return 0U;
}

// calculo dos niveis de saida

static void update_sine_samples(uint32_t amplitude_mvpp, uint32_t sample_count)
{
	uint32_t index;
	uint32_t master_step;
	int64_t voltage_x10_mv;

	master_step = SINE_MASTER_SAMPLE_COUNT / sample_count;

	for (index = 0U; index < sample_count; index++)
	{
		// o ponto zero fica no ultimo slot para ser carregado antes do primeiro disparo
		const uint32_t phase = (index + 1U) % sample_count;
		voltage_x10_mv = (int64_t)current_midpoint_x10_mv +
						 (((int64_t)amplitude_mvpp * 10 *
						   sine_master_shape[phase * master_step]) /
						  (2 * SINE_SCALE));
		if (voltage_x10_mv < 0)
		{
			voltage_x10_mv = 0;
		}
		else if (voltage_x10_mv > (int64_t)(DAC_REFERENCE_MV * 10U))
		{
			voltage_x10_mv = (int64_t)(DAC_REFERENCE_MV * 10U);
		}
		sine_samples[index] = tenths_mv_to_dac_code((uint32_t)voltage_x10_mv);
	}
}

static void update_square_levels(uint32_t amplitude_mvpp)
{
	// Garante (square_low_code + square_high_code) == center_x2 para qualquer amplitude,
	// eliminando deriva CC no integrador ao mudar amplitude ou frequencia.
	const uint32_t center_x2 = midpoint_to_dac_code_x2(current_midpoint_x10_mv);
	const uint32_t amp_codes = (uint32_t)((((uint64_t)amplitude_mvpp * DAC_MAX_VALUE) +
											(DAC_REFERENCE_MV / 2U)) /
										   DAC_REFERENCE_MV);
	uint32_t low_code;
	uint32_t high_code;

	if (center_x2 > amp_codes)
	{
		low_code = (center_x2 - amp_codes) / 2U;
	}
	else
	{
		low_code = 0U;
	}

	high_code = center_x2 - low_code;
	if (high_code > DAC_MAX_VALUE)
	{
		high_code = DAC_MAX_VALUE;
		low_code = (center_x2 > high_code) ? (center_x2 - high_code) : 0U;
	}

	square_low_code = (uint16_t)low_code;
	square_high_code = (uint16_t)high_code;
}

// calculo do timer

static bool calculate_sine_timer(uint32_t frequency_hz,
								 uint32_t sample_count,
								 uint32_t *prescaler,
								 uint32_t *period)
{
	uint64_t sample_rate_hz;
	uint64_t prescaler_divisor;
	uint64_t period_divisor;
	uint64_t period_ticks;

	if ((sample_count == 0U) || (prescaler == NULL) || (period == NULL))
	{
		return false;
	}

	sample_rate_hz = (uint64_t)frequency_hz * sample_count;
	prescaler_divisor = ((uint64_t)APB1_TIMER_CLOCK_HZ +
						 (sample_rate_hz * TIMER_MAX_DIVISOR) - 1U) /
						(sample_rate_hz * TIMER_MAX_DIVISOR);

	if ((prescaler_divisor == 0U) ||
		(prescaler_divisor > TIMER_MAX_DIVISOR))
	{
		return false;
	}

	period_divisor = prescaler_divisor * sample_rate_hz;
	period_ticks = ((uint64_t)APB1_TIMER_CLOCK_HZ +
					(period_divisor / 2U)) / period_divisor;

	if ((period_ticks == 0U) || (period_ticks > TIMER_MAX_DIVISOR))
	{
		return false;
	}

	*prescaler = (uint32_t)(prescaler_divisor - 1U);
	*period = (uint32_t)(period_ticks - 1U);
	return true;
}

static bool calculate_square_timer(uint32_t frequency_hz,
								   uint32_t duty_percent,
								   uint32_t *prescaler,
								   uint32_t *high_ticks,
								   uint32_t *low_ticks)
{
	uint64_t prescaler_divisor;
	uint64_t period_divisor;
	uint64_t period_ticks;
	uint64_t calculated_high_ticks;

	if ((frequency_hz < WAVEFORM_GENERATOR_MIN_FREQUENCY_HZ) ||
		(frequency_hz > WAVEFORM_GENERATOR_MAX_FREQUENCY_HZ) ||
		(duty_percent > WAVEFORM_GENERATOR_MAX_DUTY_PERCENT) ||
		(prescaler == NULL) || (high_ticks == NULL) || (low_ticks == NULL))
	{
		return false;
	}

	prescaler_divisor = ((uint64_t)APB1_TIMER_CLOCK_HZ +
						 ((uint64_t)frequency_hz * TIMER_MAX_DIVISOR) - 1U) /
						((uint64_t)frequency_hz * TIMER_MAX_DIVISOR);
	if ((prescaler_divisor == 0U) ||
		(prescaler_divisor > TIMER_MAX_DIVISOR))
	{
		return false;
	}

	period_divisor = prescaler_divisor * frequency_hz;
	period_ticks = ((uint64_t)APB1_TIMER_CLOCK_HZ +
					(period_divisor / 2U)) / period_divisor;
	if ((period_ticks < 2U) || (period_ticks > TIMER_MAX_DIVISOR))
	{
		return false;
	}

	if ((duty_percent == 50U) && ((period_ticks & 1U) != 0U))
	{
		period_ticks = (period_ticks > 2U) ? (period_ticks - 1U) : (period_ticks + 1U);
	}
	calculated_high_ticks = ((period_ticks * duty_percent) + 50U) / 100U;
	if ((duty_percent > 0U) && (calculated_high_ticks == 0U))
	{
		calculated_high_ticks = 1U;
	}
	if ((duty_percent < 100U) && (calculated_high_ticks >= period_ticks))
	{
		calculated_high_ticks = period_ticks - 1U;
	}

	*prescaler = (uint32_t)(prescaler_divisor - 1U);
	*high_ticks = (uint32_t)calculated_high_ticks;
	*low_ticks = (uint32_t)(period_ticks - calculated_high_ticks);
	return true;
}

static void configure_timer(uint32_t prescaler, uint32_t period_ticks)
{
	TIM6->PSC = prescaler;
	TIM6->ARR = period_ticks - 1U;
	TIM6->CNT = 0U;
	TIM6->EGR = TIM_EGR_UG;
	TIM6->SR = 0U;
}

// dma circular da senoide

static bool stop_output(void)
{
	NVIC_DisableIRQ(TIM6_DAC_IRQn);
	NVIC_DisableIRQ(DAC1_DMA_IRQ);
	CLEAR_BIT(TIM6->CR1, TIM_CR1_CEN);
	CLEAR_BIT(TIM6->DIER, TIM_DIER_UIE);
	CLEAR_BIT(DAC1->CR, DAC_CR_TEN1 | DAC_CR_DMAEN1 | DAC_CR_DMAUDRIE1);
	CLEAR_BIT(TIM6->CR2, TIM_CR2_MMS);
	active_sample_count = 0U;

	if (sine_dma_armed)
	{
		// es0290: pausa o clock para cancelar pedidos pendentes sem resetar o canal 2
		CLEAR_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
		(void)READ_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
		CLEAR_BIT(DAC1_DMA_STREAM->CR, DMA_SxCR_EN);
		uint32_t timeout = DMA_STOP_TIMEOUT;
		while ((READ_BIT(DAC1_DMA_STREAM->CR, DMA_SxCR_EN) != 0U) && (timeout > 0U))
		{
			timeout--;
		}
		SET_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
		(void)READ_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
		if (READ_BIT(DAC1_DMA_STREAM->CR, DMA_SxCR_EN) != 0U)
		{
			dma_faults |= WAVEFORM_DMA_STOP_TIMEOUT;
			return false;
		}
		sine_dma_armed = false;
	}

	DMA1->HIFCR = DAC1_DMA_FLAGS;
	DAC1->SR = DAC_SR_DMAUDR1;
	TIM6->SR = 0U;
	NVIC_ClearPendingIRQ(DAC1_DMA_IRQ);
	NVIC_ClearPendingIRQ(TIM6_DAC_IRQn);
	return true;
}

static void arm_sine_dma(uint32_t sample_count)
{
	DAC1_DMA_STREAM->PAR = (uint32_t)(uintptr_t)&DAC1->DHR12R1;
	DAC1_DMA_STREAM->M0AR = (uint32_t)(uintptr_t)sine_samples;
	DAC1_DMA_STREAM->NDTR = sample_count;
	DAC1_DMA_STREAM->FCR = 0U;
	// canal 7, palavras de 32 bits da sram para o dac
	DAC1_DMA_STREAM->CR =
		(7U << DMA_SxCR_CHSEL_Pos) | DMA_SxCR_DIR_0 | DMA_SxCR_MINC | DMA_SxCR_CIRC |
		DMA_SxCR_MSIZE_1 | DMA_SxCR_PSIZE_1 | DMA_SxCR_PL_1 |
		DMA_SxCR_TEIE | DMA_SxCR_DMEIE;

	// carrega a primeira amostra antes de ligar o timer
	DAC1->DHR12R1 = sine_samples[sample_count - 1U];
	// tim6 dispara o dac a cada estouro (trgo com tsel1 em zero)
	MODIFY_REG(TIM6->CR2, TIM_CR2_MMS, TIM_CR2_MMS_1);
	__DMB();
	sine_dma_armed = true;
	SET_BIT(DAC1_DMA_STREAM->CR, DMA_SxCR_EN);
	// a cada disparo, o dac usa a amostra atual e pede a proxima ao dma
	SET_BIT(DAC1->CR, DAC_CR_TEN1 | DAC_CR_DMAEN1 | DAC_CR_DMAUDRIE1);
	NVIC_EnableIRQ(DAC1_DMA_IRQ);
}

// aplicacao da configuracao atual

static bool apply_current_configuration(void)
{
	uint32_t prescaler;
	uint32_t period;
	bool timer_required = true;

	if (!stop_output())
	{
		return false;
	}

	if (current_type == WAVEFORM_TYPE_SINE)
	{
		const uint32_t sample_count = select_sample_count(current_frequency_hz);
		if (!calculate_sine_timer(current_frequency_hz,
								  sample_count,
								  &prescaler,
								  &period))
		{
			return false;
		}

		update_sine_samples(current_amplitude_mvpp, sample_count);
		active_sample_count = sample_count;
		TIM6->CR1 = TIM_CR1_ARPE;
		configure_timer(prescaler, period + 1U);
	}
	else
	{
		if (!calculate_square_timer(current_frequency_hz,
									current_duty_percent,
									&prescaler,
									&square_high_ticks,
									&square_low_ticks))
		{
			return false;
		}

		active_sample_count = 0U;
		update_square_levels(current_amplitude_mvpp);
		TIM6->CR1 = 0U;

		if ((current_duty_percent == 0U) || (current_amplitude_mvpp == 0U))
		{
			DAC1->DHR12R1 = square_low_code;
			saw_sync_write(false);
			timer_required = false;
		}
		else if (current_duty_percent == 100U)
		{
			DAC1->DHR12R1 = square_high_code;
			saw_sync_write(true);
			timer_required = false;
		}
		else
		{
			square_output_high = true;
			DAC1->DHR12R1 = square_high_code;
			saw_sync_write(true);
			configure_timer(prescaler, square_high_ticks);
		}
	}

	dma_faults = 0U;
	if (timer_required)
	{
		if (current_type == WAVEFORM_TYPE_SINE)
		{
			arm_sine_dma(active_sample_count);
		}
		else
		{
			SET_BIT(TIM6->DIER, TIM_DIER_UIE);
		}
		NVIC_ClearPendingIRQ(TIM6_DAC_IRQn);
		NVIC_EnableIRQ(TIM6_DAC_IRQn);
		// inicia os disparos da senoide ou as interrupcoes da quadrada
		SET_BIT(TIM6->CR1, TIM_CR1_CEN);
	}

	return true;
}

static bool settings_are_valid(waveform_type_t type,
							   uint32_t frequency_hz,
							   uint32_t amplitude_mvpp,
							   uint32_t duty_percent)
{
	return waveform_type_is_valid(type) &&
		   (frequency_hz >= WAVEFORM_GENERATOR_MIN_FREQUENCY_HZ) &&
		   (frequency_hz <= WAVEFORM_GENERATOR_MAX_FREQUENCY_HZ) &&
		   (amplitude_mvpp <= WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP) &&
		   (duty_percent <= WAVEFORM_GENERATOR_MAX_DUTY_PERCENT);
}

// controle do gerador

bool waveform_generator_start(waveform_type_t type,
							  uint32_t frequency_hz,
							  uint32_t amplitude_mvpp,
							  uint32_t duty_percent)
{
	if (generator_initialized ||
		!settings_are_valid(type, frequency_hz, amplitude_mvpp, duty_percent))
	{
		return false;
	}

	NVIC_DisableIRQ(TIM6_DAC_IRQn);
	NVIC_DisableIRQ(DAC1_DMA_IRQ);
	SET_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_DMA1EN);
	(void)READ_BIT(RCC->AHB1ENR, RCC_AHB1ENR_DMA1EN);
	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN | RCC_APB1ENR_TIM6EN);
	(void)READ_BIT(RCC->APB1ENR, RCC_APB1ENR_TIM6EN);

	CLEAR_BIT(TIM6->CR1, TIM_CR1_CEN);
	MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODER4, GPIO_MODER_MODER4);
	CLEAR_BIT(GPIOA->PUPDR, GPIO_PUPDR_PUPDR4);

	CLEAR_BIT(DAC1->CR, DAC_CHANNEL1_CONFIG_MASK);
	DAC1->DHR12R1 = offset_dac_code();
	SET_BIT(DAC1->CR, DAC_CR_EN1);

	current_type = type;
	current_frequency_hz = frequency_hz;
	current_amplitude_mvpp = amplitude_mvpp;
	current_duty_percent = duty_percent;
	generator_initialized = true;

	NVIC_ClearPendingIRQ(TIM6_DAC_IRQn);
	NVIC_SetPriority(TIM6_DAC_IRQn, WAVEFORM_IRQ_PRIORITY);
	NVIC_SetPriority(DAC1_DMA_IRQ, WAVEFORM_IRQ_PRIORITY);
	if (!apply_current_configuration())
	{
		waveform_generator_stop();
		return false;
	}

	return true;
}

void waveform_generator_stop(void)
{
	if (!generator_initialized)
	{
		return;
	}

	(void)stop_output();
	DAC1->DHR12R1 = offset_dac_code();
	generator_initialized = false;
}

bool waveform_generator_set_type(waveform_type_t type)
{
	waveform_type_t previous_type;

	if (!generator_initialized || !waveform_type_is_valid(type))
	{
		return false;
	}
	if ((type == current_type) && (dma_faults == 0U))
	{
		return true;
	}

	previous_type = current_type;
	current_type = type;
	if (!apply_current_configuration())
	{
		current_type = previous_type;
		(void)apply_current_configuration();
		return false;
	}
	return true;
}

bool waveform_generator_set_frequency(uint32_t frequency_hz)
{
	uint32_t previous_frequency_hz;

	if (!generator_initialized ||
		(frequency_hz < WAVEFORM_GENERATOR_MIN_FREQUENCY_HZ) ||
		(frequency_hz > WAVEFORM_GENERATOR_MAX_FREQUENCY_HZ))
	{
		return false;
	}

	previous_frequency_hz = current_frequency_hz;
	current_frequency_hz = frequency_hz;
	if (!apply_current_configuration())
	{
		current_frequency_hz = previous_frequency_hz;
		(void)apply_current_configuration();
		return false;
	}
	return true;
}

bool waveform_generator_set_amplitude(uint32_t amplitude_mvpp)
{
	uint32_t previous_amplitude_mvpp;

	if (!generator_initialized ||
		(amplitude_mvpp > WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP))
	{
		return false;
	}

	previous_amplitude_mvpp = current_amplitude_mvpp;
	current_amplitude_mvpp = amplitude_mvpp;
	if (!apply_current_configuration())
	{
		current_amplitude_mvpp = previous_amplitude_mvpp;
		(void)apply_current_configuration();
		return false;
	}
	return true;
}

bool waveform_generator_set_duty(uint32_t duty_percent)
{
	uint32_t previous_duty_percent;

	if (!generator_initialized ||
		(duty_percent > WAVEFORM_GENERATOR_MAX_DUTY_PERCENT))
	{
		return false;
	}

	previous_duty_percent = current_duty_percent;
	current_duty_percent = duty_percent;
	if ((current_type == WAVEFORM_TYPE_SQUARE) && !apply_current_configuration())
	{
		current_duty_percent = previous_duty_percent;
		(void)apply_current_configuration();
		return false;
	}
	return true;
}

bool waveform_generator_set_midpoint_x10_mv(uint32_t midpoint_x10_mv)
{
	uint32_t previous_midpoint_x10_mv;

	if (!generator_initialized ||
		(midpoint_x10_mv < WAVEFORM_GENERATOR_MIN_MIDPOINT_X10_MV) ||
		(midpoint_x10_mv > WAVEFORM_GENERATOR_MAX_MIDPOINT_X10_MV))
	{
		return false;
	}

	previous_midpoint_x10_mv = current_midpoint_x10_mv;
	current_midpoint_x10_mv = midpoint_x10_mv;
	if (!apply_current_configuration())
	{
		current_midpoint_x10_mv = previous_midpoint_x10_mv;
		(void)apply_current_configuration();
		return false;
	}
	return true;
}

uint32_t waveform_generator_get_midpoint_x10_mv(void)
{
	return current_midpoint_x10_mv;
}

waveform_type_t waveform_generator_get_type(void)
{
	return current_type;
}

uint32_t waveform_generator_get_frequency(void)
{
	return current_frequency_hz;
}

uint32_t waveform_generator_get_amplitude(void)
{
	return current_amplitude_mvpp;
}

uint32_t waveform_generator_get_duty(void)
{
	return current_duty_percent;
}

// liga/desliga o acionamento sincronizado do pino A do U10 (dente de serra)

void waveform_generator_set_saw_sync(bool enabled)
{
	saw_sync_enabled = enabled;
	if (enabled && (current_type == WAVEFORM_TYPE_SQUARE))
	{
		saw_sync_write(square_output_high);
	}
}

bool waveform_generator_get_saw_sync(void)
{
	return saw_sync_enabled;
}

uint32_t waveform_generator_get_sample_count(void)
{
	return active_sample_count;
}

uint32_t waveform_generator_get_dma_faults(void)
{
	return dma_faults;
}

// falhas interrompem a transferencia e mantem o dac no ponto medio

static void stop_on_dma_fault(uint32_t fault)
{
	dma_faults |= fault;
	(void)stop_output();
	DAC1->DHR12R1 = offset_dac_code();
}

void DMA1_Stream5_IRQHandler(void)
{
	if (READ_BIT(DMA1->HISR, DAC1_DMA_ERRORS) != 0U)
	{
		stop_on_dma_fault(WAVEFORM_DMA_TRANSFER_ERROR);
	}
}

// a interrupcao de update alterna os niveis da quadrada

void TIM6_DAC_IRQHandler(void)
{
	if (READ_BIT(DAC1->SR, DAC_SR_DMAUDR1) != 0U)
	{
		stop_on_dma_fault(WAVEFORM_DMA_DAC_UNDERRUN);
		return;
	}
	if ((READ_BIT(TIM6->DIER, TIM_DIER_UIE) == 0U) ||
		(READ_BIT(TIM6->SR, TIM_SR_UIF) == 0U))
	{
		return;
	}

	TIM6->SR = 0U;
	if (square_output_high)
	{
		DAC1->DHR12R1 = square_low_code;
		saw_sync_write(false);
		square_output_high = false;
		TIM6->ARR = square_low_ticks - 1U;
	}
	else
	{
		DAC1->DHR12R1 = square_high_code;
		saw_sync_write(true);
		square_output_high = true;
		TIM6->ARR = square_high_ticks - 1U;
	}
}

