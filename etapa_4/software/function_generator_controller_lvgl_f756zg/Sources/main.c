#include "FreeRTOS.h"
#include "task.h"

#include "stm32f7xx.h"

#include "signal_path_gpio.h"
#include "board.h"
#include "diagnostic_uart.h"
#include "signal_control.h"
#include "signal_control_task.h"
#include "serial_control_task.h"
#include "system_clock.h"
#include "ui_task.h"

// tamanhos das pilhas

#define SIGNAL_CONTROL_TASK_STACK_WORDS (configMINIMAL_STACK_SIZE * 3U)
#define SERIAL_CONTROL_TASK_STACK_WORDS (configMINIMAL_STACK_SIZE * 3U)
#define UI_TASK_STACK_WORDS             3072U

// prioridades das tarefas

#define SIGNAL_CONTROL_TASK_PRIORITY 5U
#define SERIAL_CONTROL_TASK_PRIORITY 4U
#define UI_TASK_PRIORITY             (tskIDLE_PRIORITY + 1U)

// tratamento de falhas

// a serial de diagnostico e escrita por polling, entao funciona mesmo
// com as interrupcoes desligadas ou dentro do hardfault.

// led vermelho ld3 (pb14) da nucleo acende em qualquer falha

static void failure_led_on(void)
{
	SET_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOBEN);
	(void)READ_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOBEN);
	GPIOB->BSRR = GPIO_BSRR_BS14;
	MODIFY_REG(GPIOB->MODER, GPIO_MODER_MODER14, GPIO_MODER_MODER14_0);
}

static void failure_write_hex(uint32_t value)
{
	static const char digits[] = "0123456789ABCDEF";
	char text[11];

	text[0] = '0';
	text[1] = 'x';
	for (uint32_t index = 0U; index < 8U; index++)
	{
		text[2U + index] = digits[(value >> (28U - (index * 4U))) & 0xFU];
	}
	text[10] = '\0';
	diagnostic_uart_write(text);
}

static void enter_safe_failure_state(const char *reason, const char *detail,
									 uint32_t number)
{
	taskDISABLE_INTERRUPTS();
	signal_control_emergency_stop();
	failure_led_on();
	diagnostic_uart_write("\r\n!!! FALHA: ");
	diagnostic_uart_write(reason);
	if (detail != NULL)
	{
		diagnostic_uart_write(" | ");
		diagnostic_uart_write(detail);
		diagnostic_uart_write(":");
		diagnostic_uart_write_u32(number);
	}
	diagnostic_uart_write("\r\n");
	for (;;)
	{
	}
}

void vApplicationMallocFailedHook(void)
{
	enter_safe_failure_state("heap do FreeRTOS esgotado", NULL, 0U);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
	(void)task;
	enter_safe_failure_state("estouro de pilha na tarefa", task_name, 0U);
}

void vAssertCalled(const char *file, int line)
{
	enter_safe_failure_state("assert", file, (uint32_t)line);
}

// hardfault: mostra onde o processador parou (pc/lr) e o motivo (cfsr/hfsr)

void hard_fault_report(const uint32_t *frame)
{
	taskDISABLE_INTERRUPTS();
	signal_control_emergency_stop();
	failure_led_on();
	diagnostic_uart_write("\r\n!!! FALHA: HardFault pc=");
	failure_write_hex(frame[6]); // endereço de execução que o processador salvou quando entrou no HardFault
	diagnostic_uart_write(" lr=");
	failure_write_hex(frame[5]); // valor salvo no registrador de retorno.
	diagnostic_uart_write(" cfsr=");
	failure_write_hex(SCB->CFSR); // bits que detalham a causa da falha
	diagnostic_uart_write(" hfsr=");
	failure_write_hex(SCB->HFSR); // status geral do HardFault, como a indicação de que outra exceção virou um HardFault.
	diagnostic_uart_write(" bfar=");
	failure_write_hex(SCB->BFAR); // endereço de memória associado a uma falha de barramento,
	diagnostic_uart_write(" mmfar=");
	failure_write_hex(SCB->MMFAR); // endereço de memória associado a uma violação de acesso ou proteção,
	diagnostic_uart_write("\r\n");
	for (;;)
	{
	}
}

__attribute__((naked)) void HardFault_Handler(void)
{
	__asm volatile(
		"tst lr, #4      \n"
		"ite eq          \n"
		"mrseq r0, msp   \n"
		"mrsne r0, psp   \n"
		"b hard_fault_report \n");
}

// inicio do programa

int main(void)
{
	// cache de instrucoes do cortex-m7 (o lvgl roda da flash).
	// o d-cache fica desligado para o dma ler a tabela diretamente da sram.
	SCB_EnableICache();

	// clock principal

	if (!system_clock_configure())
	{
		vAssertCalled(__FILE__, __LINE__);
	}

	// estado inicial dos seletores da pci

	signal_path_gpio_init();
	diagnostic_uart_init();
	diagnostic_uart_write("\r\n[boot] gerador f756zg com display: clock ok, iniciando tarefas\r\n");

	// criacao das tarefas

	if (xTaskCreate(signal_control_task,
					"SignalControl",
					SIGNAL_CONTROL_TASK_STACK_WORDS,
					NULL,
					SIGNAL_CONTROL_TASK_PRIORITY,
					NULL) != pdPASS)
	{
		vApplicationMallocFailedHook();
	}

	if (xTaskCreate(serial_control_task,
					"SerialControl",
					SERIAL_CONTROL_TASK_STACK_WORDS,
					NULL,
					SERIAL_CONTROL_TASK_PRIORITY,
					NULL) != pdPASS)
	{
		vApplicationMallocFailedHook();
	}

	if (xTaskCreate(ui_task,
					"Interface",
					UI_TASK_STACK_WORDS,
					NULL,
					UI_TASK_PRIORITY,
					NULL) != pdPASS)
	{
		vApplicationMallocFailedHook();
	}

	// inicio do freertos

	vTaskStartScheduler();

	// o programa so chega aqui se o scheduler falhar

	for (;;)
	{
	}
}
