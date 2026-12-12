#include "signal_path_gpio.h"
#include "board.h"
#include "stm32f7xx.h"

static uint8_t current_resistor = 0U;
static uint8_t current_capacitor = 0U;
static uint8_t current_output = 0U;
static bool current_sawtooth = false;

static void gpio_write(GPIO_TypeDef *gpio, uint32_t pin, bool high)
{
	if (high)
	{
		gpio->BSRR = pin;
	}
	else
	{
		gpio->BSRR = pin << 16U;
	}
}

static void gpio_configure_output(GPIO_TypeDef *gpio, uint32_t pin)
{
	uint32_t pin_number = 0U;
	uint32_t mode_shift;

	while (((pin >> pin_number) & 1U) == 0U)
	{
		pin_number++;
	}

	mode_shift = pin_number * 2U;

	// define nivel baixo antes de transformar o pino em saida

	gpio->BSRR = pin << 16U;
	MODIFY_REG(gpio->MODER, 3U << mode_shift, 1U << mode_shift);
	CLEAR_BIT(gpio->OTYPER, pin);
	CLEAR_BIT(gpio->OSPEEDR, 3U << mode_shift);
	CLEAR_BIT(gpio->PUPDR, 3U << mode_shift);
}

// escrita dos canais binarios

bool signal_path_select_resistor(uint8_t channel)
{
	if (channel >= RESISTOR_CHANNEL_COUNT)
	{
		return false;
	}

	current_resistor = channel;
	gpio_write(BOARD_SIGNAL_RES_A_GPIO, BOARD_SIGNAL_RES_A_PIN, (channel & 1U) != 0U);
	gpio_write(BOARD_SIGNAL_RES_B_GPIO, BOARD_SIGNAL_RES_B_PIN, (channel & 2U) != 0U);
	gpio_write(BOARD_SIGNAL_RES_C_GPIO, BOARD_SIGNAL_RES_C_PIN, (channel & 4U) != 0U);

	return true;
}

bool signal_path_select_capacitor(uint8_t channel)
{
	if (channel >= CAPACITOR_CHANNEL_COUNT)
	{
		return false;
	}

	current_capacitor = channel;
	gpio_write(BOARD_SIGNAL_CAP_A_GPIO, BOARD_SIGNAL_CAP_A_PIN, (channel & 1U) != 0U);
	gpio_write(BOARD_SIGNAL_CAP_B_GPIO, BOARD_SIGNAL_CAP_B_PIN, (channel & 2U) != 0U);

	return true;
}

bool signal_path_select_output(uint8_t channel)
{
	if (channel >= OUTPUT_CHANNEL_COUNT)
	{
		return false;
	}

	current_output = channel;
	gpio_write(BOARD_SIGNAL_OUT_B_GPIO, BOARD_SIGNAL_OUT_B_PIN, (channel & 1U) != 0U);
	gpio_write(BOARD_SIGNAL_OUT_C_GPIO, BOARD_SIGNAL_OUT_C_PIN, (channel & 2U) != 0U);

	return true;
}

void signal_path_set_sawtooth_enabled(bool enabled)
{
	current_sawtooth = enabled;
	gpio_write(BOARD_SIGNAL_SAW_ENABLE_GPIO, BOARD_SIGNAL_SAW_ENABLE_PIN, enabled);
}

uint8_t signal_path_get_resistor(void)
{
	return current_resistor;
}

uint8_t signal_path_get_capacitor(void)
{
	return current_capacitor;
}

uint8_t signal_path_get_output(void)
{
	return current_output;
}

bool signal_path_is_sawtooth_enabled(void)
{
	return current_sawtooth;
}

// inicializacao segura e deterministica

void signal_path_gpio_init(void)
{
	SET_BIT(RCC->AHB1ENR, BOARD_SIGNAL_PATH_CLOCK_ENABLE);
	(void)READ_BIT(RCC->AHB1ENR, BOARD_SIGNAL_PATH_CLOCK_ENABLE);

	gpio_configure_output(BOARD_SIGNAL_RES_A_GPIO, BOARD_SIGNAL_RES_A_PIN);
	gpio_configure_output(BOARD_SIGNAL_RES_B_GPIO, BOARD_SIGNAL_RES_B_PIN);
	gpio_configure_output(BOARD_SIGNAL_RES_C_GPIO, BOARD_SIGNAL_RES_C_PIN);
	gpio_configure_output(BOARD_SIGNAL_CAP_A_GPIO, BOARD_SIGNAL_CAP_A_PIN);
	gpio_configure_output(BOARD_SIGNAL_CAP_B_GPIO, BOARD_SIGNAL_CAP_B_PIN);
	gpio_configure_output(BOARD_SIGNAL_OUT_B_GPIO, BOARD_SIGNAL_OUT_B_PIN);
	gpio_configure_output(BOARD_SIGNAL_OUT_C_GPIO, BOARD_SIGNAL_OUT_C_PIN);
	gpio_configure_output(BOARD_SIGNAL_SAW_ENABLE_GPIO, BOARD_SIGNAL_SAW_ENABLE_PIN);

	(void)signal_path_select_resistor(0U);
	(void)signal_path_select_capacitor(0U);
	(void)signal_path_select_output(0U);
	signal_path_set_sawtooth_enabled(false);
}
