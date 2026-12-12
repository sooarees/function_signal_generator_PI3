#include "FreeRTOS.h"
#include "task.h"

#include "signal_control.h"
#include "stm32f7xx.h"
#include "signal_control_task.h"

// led azul ld2 (pb7) da nucleo pisca enquanto o freertos roda: permite ver
// sem usb/serial se o mcu esta vivo.

static void heartbeat_led_init(void)
{
	SET_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOBEN);
	(void)READ_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOBEN);
	GPIOB->BSRR = GPIO_BSRR_BR7;
	MODIFY_REG(GPIOB->MODER, GPIO_MODER_MODER7, GPIO_MODER_MODER7_0);
}

static void heartbeat_led_toggle(void)
{
	GPIOB->ODR ^= GPIO_ODR_OD7;
}

// inicializacao do gerador

void signal_control_task(void *argument)
{
	bool control_started;

	(void)argument;
	heartbeat_led_init();

	control_started = signal_control_init();
	configASSERT(control_started);
	if (!control_started)
	{
		for (;;)
		{
			vTaskDelay(portMAX_DELAY);
		}
	}

	// o controle funciona por interrupcao e aguarda comandos das outras tarefas

	for (;;)
	{
		heartbeat_led_toggle();
		vTaskDelay(pdMS_TO_TICKS(1000U)); // 1 s aceso, 1 s apagado
	}
}
