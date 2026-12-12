#include "offset_control.h"
#include "board.h"
#include "stm32f7xx.h"
static float current_offset_v = 0.0f;
static inline float abs_f(float val)
{
	return (val < 0.0f) ? -val : val;
}
static inline float clamp_f(float val, float min_val, float max_val)
{
	if (val < min_val)
	{
		return min_val;
	}
	if (val > max_val)
	{
		return max_val;
	}
	return val;
}
void offset_control_init(void)
{
	uint32_t moder_mask;
	uint32_t pupdr_mask;
	uint32_t ospeedr_mask;
	// Habilita clock de GPIOA e DAC
	SET_BIT(RCC->AHB1ENR, BOARD_OFFSET_GPIO_CLOCK_ENABLE);
	(void)READ_BIT(RCC->AHB1ENR, BOARD_OFFSET_GPIO_CLOCK_ENABLE);
	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
	(void)READ_BIT(RCC->APB1ENR, RCC_APB1ENR_DACEN);
	// Configura PA5 como analogico (MODER5 = 3, PUPDR5 = 0)
	moder_mask = 3UL << (BOARD_OFFSET_NEG_PIN_NUMBER * 2U);
	pupdr_mask = 3UL << (BOARD_OFFSET_NEG_PIN_NUMBER * 2U);
	ospeedr_mask = 3UL << (BOARD_OFFSET_NEG_PIN_NUMBER * 2U);
	MODIFY_REG(BOARD_OFFSET_NEG_GPIO->MODER, moder_mask, 3UL << (BOARD_OFFSET_NEG_PIN_NUMBER * 2U));
	CLEAR_BIT(BOARD_OFFSET_NEG_GPIO->PUPDR, pupdr_mask);
	CLEAR_BIT(BOARD_OFFSET_NEG_GPIO->OSPEEDR, ospeedr_mask);
	// Configura PA6 como saida push-pull em nivel baixo
	moder_mask = 3UL << (BOARD_OFFSET_POS_PIN_NUMBER * 2U);
	pupdr_mask = 3UL << (BOARD_OFFSET_POS_PIN_NUMBER * 2U);
	ospeedr_mask = 3UL << (BOARD_OFFSET_POS_PIN_NUMBER * 2U);
	BOARD_OFFSET_POS_GPIO->BSRR = (uint32_t)BOARD_OFFSET_POS_PIN << 16U;
	MODIFY_REG(BOARD_OFFSET_POS_GPIO->MODER, moder_mask, 1UL << (BOARD_OFFSET_POS_PIN_NUMBER * 2U));
	CLEAR_BIT(BOARD_OFFSET_POS_GPIO->OTYPER, BOARD_OFFSET_POS_PIN);
	CLEAR_BIT(BOARD_OFFSET_POS_GPIO->OSPEEDR, ospeedr_mask);
	CLEAR_BIT(BOARD_OFFSET_POS_GPIO->PUPDR, pupdr_mask);
	// Limpa APENAS os bits do canal 2 em DAC1->CR sem mexer no canal 1
	CLEAR_BIT(DAC1->CR, (DAC_CR_EN2 | DAC_CR_BOFF2 | DAC_CR_TEN2 | DAC_CR_TSEL2 |
						 DAC_CR_WAVE2 | DAC_CR_MAMP2 | DAC_CR_DMAEN2 | DAC_CR_DMAUDRIE2));
	DAC1->DHR12R2 = 0U;
	SET_BIT(DAC1->CR, DAC_CR_EN2);
	current_offset_v = 0.0f;
}
bool offset_control_set_voltage(float offset_v)
{
	float v_pa5;
	uint32_t dac_code;
	if (!((offset_v >= -5.0f) && (offset_v <= 5.0f)))
	{
		return false;
	}
	current_offset_v = offset_v;
	if (abs_f(offset_v) < 0.001f)
	{
		// PA6 = 0, DAC1->DHR12R2 = 0
		BOARD_OFFSET_POS_GPIO->BSRR = (uint32_t)BOARD_OFFSET_POS_PIN << 16U;
		DAC1->DHR12R2 = 0U;
	}
	else if (offset_v > 0.0f)
	{
		// PA6 = 1 (3.3V), V_PA5 = clamp(3.3f - (offset_v / 1.5f), 0.0f, 3.3f)
		BOARD_OFFSET_POS_GPIO->BSRR = BOARD_OFFSET_POS_PIN;
		v_pa5 = clamp_f(3.3f - (offset_v / 1.5f), 0.0f, 3.3f);
		dac_code = (uint32_t)(((v_pa5 / 3.3f) * 4095.0f) + 0.5f);
		if (dac_code > 4095U)
		{
			dac_code = 4095U;
		}
		DAC1->DHR12R2 = dac_code;
	}
	else
	{
		// offset_v < 0.0f -> PA6 = 0 (0V), V_PA5 = clamp((-offset_v) / 1.5f, 0.0f, 3.3f)
		BOARD_OFFSET_POS_GPIO->BSRR = (uint32_t)BOARD_OFFSET_POS_PIN << 16U;
		v_pa5 = clamp_f((-offset_v) / 1.5f, 0.0f, 3.3f);
		dac_code = (uint32_t)(((v_pa5 / 3.3f) * 4095.0f) + 0.5f);
		if (dac_code > 4095U)
		{
			dac_code = 4095U;
		}
		DAC1->DHR12R2 = dac_code;
	}
	return true;
}
float offset_control_get_voltage(void)
{
	return current_offset_v;
}
void offset_control_zero(void)
{
	(void)offset_control_set_voltage(0.0f);
}
