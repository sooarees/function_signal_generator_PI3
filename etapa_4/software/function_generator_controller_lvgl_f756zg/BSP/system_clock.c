#include "system_clock.h"

#include "stm32f7xx.h"

// configuracao do clock

#define CLOCK_READY_TIMEOUT 1000000UL
#define CLOCK_PLL_M         16UL
#define CLOCK_PLL_N         336UL
#define CLOCK_PLL_Q         7UL

// espera com limite de tempo

static bool wait_for_value(volatile uint32_t *reg,
					   uint32_t mask,
					   uint32_t expected)
{
	uint32_t timeout = CLOCK_READY_TIMEOUT;

	while (((*reg & mask) != expected) && (timeout > 0U))
	{
		timeout--;
	}

	return ((*reg & mask) == expected);
}

// retorno ao clock interno em caso de falha

static void restore_safe_hsi(void)
{
	SET_BIT(RCC->CR, RCC_CR_HSION);
	(void)wait_for_value(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY);

	MODIFY_REG(RCC->CFGR, RCC_CFGR_SW, RCC_CFGR_SW_HSI);
	(void)wait_for_value(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI);

	CLEAR_BIT(RCC->CR, RCC_CR_PLLON);
	MODIFY_REG(RCC->CFGR,
			   RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2,
			   RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV1 | RCC_CFGR_PPRE2_DIV1);
	SystemCoreClockUpdate();
}

// hsi de 16 mhz, pll em 168 mhz e apb1 em 42 mhz

bool system_clock_configure(void)
{
	uint32_t pll_configuration;

	SET_BIT(RCC->CR, RCC_CR_HSION);
	if (!wait_for_value(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY))
	{
		return false;
	}

	MODIFY_REG(RCC->CFGR, RCC_CFGR_SW, RCC_CFGR_SW_HSI);
	if (!wait_for_value(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI))
	{
		return false;
	}

	CLEAR_BIT(RCC->CR, RCC_CR_PLLON);
	if (!wait_for_value(&RCC->CR, RCC_CR_PLLRDY, 0U))
	{
		return false;
	}

	SET_BIT(RCC->APB1ENR, RCC_APB1ENR_PWREN);
	(void)READ_BIT(RCC->APB1ENR, RCC_APB1ENR_PWREN);
	SET_BIT(PWR->CR1, PWR_CR1_VOS);

	MODIFY_REG(FLASH->ACR, FLASH_ACR_LATENCY, FLASH_ACR_LATENCY_5WS);
	if ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_5WS)
	{
		restore_safe_hsi();
		return false;
	}

	MODIFY_REG(RCC->CFGR,
			   RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2,
			   RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2);
	CLEAR_BIT(RCC->DCKCFGR1, RCC_DCKCFGR1_TIMPRE);

	pll_configuration =
		(CLOCK_PLL_M << RCC_PLLCFGR_PLLM_Pos) |
		(CLOCK_PLL_N << RCC_PLLCFGR_PLLN_Pos) |
		(CLOCK_PLL_Q << RCC_PLLCFGR_PLLQ_Pos);
	RCC->PLLCFGR = pll_configuration;

	SET_BIT(RCC->CR, RCC_CR_PLLON);
	if (!wait_for_value(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY) ||
		!wait_for_value(&PWR->CSR1, PWR_CSR1_VOSRDY, PWR_CSR1_VOSRDY))
	{
		restore_safe_hsi();
		return false;
	}

	MODIFY_REG(RCC->CFGR, RCC_CFGR_SW, RCC_CFGR_SW_PLL);
	if (!wait_for_value(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL))
	{
		restore_safe_hsi();
		return false;
	}

	__DSB();
	__ISB();
	SystemCoreClockUpdate();
	if (SystemCoreClock != SYSTEM_CLOCK_HZ)
	{
		restore_safe_hsi();
		return false;
	}

	return true;
}
