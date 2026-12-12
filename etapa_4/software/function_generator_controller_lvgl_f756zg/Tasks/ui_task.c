#include "FreeRTOS.h"
#include "task.h"

#include "diagnostic_uart.h"
#include "display.h"
#include "generator_ui.h"
#include "lvgl.h"
#include "lvgl_port.h"
#include "touch.h"
#include "ui_task.h"

// o lvgl usa o tempo do freertos e roda so nesta tarefa

static uint32_t ui_milliseconds(void)
{
	return (uint32_t)xTaskGetTickCount() * (uint32_t)portTICK_PERIOD_MS;
}

void ui_task(void *argument)
{
	(void)argument;
	// sem usb a placa pode ser alimentada pela pci (conversores boost), que
	// sobem mais devagar; espera os 5 v do shield estabilizarem antes do reset.
	vTaskDelay(pdMS_TO_TICKS(500U));
	diagnostic_uart_write("[ui] iniciando lcd\r\n");
	display_init();
	diagnostic_uart_write(display_cycle_counter_running() ?
		"[ui] lcd iniciado (dwt ok)\r\n" : "[ui] lcd iniciado (dwt parado, usando laco)\r\n");
	touch_init();
	lv_init();
	lv_tick_set_cb(ui_milliseconds);
	if (!lvgl_port_init() || !generator_ui_create())
	{
		diagnostic_uart_write("[ui] falha ao criar a interface lvgl\r\n");
		configASSERT(false);
		for (;;)
		{
			vTaskDelay(portMAX_DELAY);
		}
	}

	diagnostic_uart_write("[ui] interface pronta\r\n");
	for (;;)
	{
		(void)lv_timer_handler();
		vTaskDelay(pdMS_TO_TICKS(5U));
	}
}
