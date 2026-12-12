#include "FreeRTOS.h"
#include "task.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analog_self_test.h"
#include "diagnostic_uart.h"
#include "serial_control_task.h"
#include "signal_control.h"
#include "signal_path_gpio.h"

#define SERIAL_COMMAND_BUFFER_SIZE 96U

// leitura dos argumentos

static bool token_equals(const char *token, uint32_t token_length, const char *expected)
{
	uint32_t index = 0U;

	while ((index < token_length) && (expected[index] != '\0'))
	{
		if (token[index] != expected[index])
		{
			return false;
		}
		index++;
	}

	return (index == token_length) && (expected[index] == '\0');
}

static char *next_token(char **cursor)
{
	char *p = *cursor;
	char *start;

	while (*p == ' ')
	{
		p++;
	}
	if (*p == '\0')
	{
		*cursor = p;
		return NULL;
	}

	start = p;
	while ((*p != '\0') && (*p != ' '))
	{
		p++;
	}
	if (*p == ' ')
	{
		*p = '\0';
		p++;
	}

	*cursor = p;
	return start;
}

static bool parse_u32(const char *text, uint32_t *value)
{
	uint32_t result = 0U;
	uint32_t digit;

	if ((text == NULL) || (*text == '\0') || (value == NULL))
	{
		return false;
	}

	while (*text != '\0')
	{
		if ((*text < '0') || (*text > '9'))
		{
			return false;
		}

		digit = (uint32_t)(*text - '0');
		if (result > ((UINT32_MAX - digit) / 10U))
		{
			return false;
		}

		result = (result * 10U) + digit;
		text++;
	}

	*value = result;
	return true;
}

static bool parse_signed_float(const char *text, float *value)
{
	uint32_t whole = 0U;
	uint32_t fraction = 0U;
	uint32_t fraction_divisor = 1U;
	bool negative = false;
	bool decimal_found = false;
	bool digit_found = false;
	float result;

	if ((text == NULL) || (*text == '\0') || (value == NULL))
	{
		return false;
	}

	if (*text == '-')
	{
		negative = true;
		text++;
	}
	else if (*text == '+')
	{
		text++;
	}

	while (*text != '\0')
	{
		if ((*text == '.') || (*text == ','))
		{
			if (decimal_found)
			{
				return false;
			}
			decimal_found = true;
		}
		else if ((*text >= '0') && (*text <= '9'))
		{
			const uint32_t digit = (uint32_t)(*text - '0');

			digit_found = true;
			if (!decimal_found)
			{
				if (whole > ((UINT32_MAX - digit) / 10U))
				{
					return false;
				}
				whole = (whole * 10U) + digit;
			}
			else
			{
				if (fraction_divisor >= 1000U)
				{
					return false;
				}
				fraction = (fraction * 10U) + digit;
				fraction_divisor *= 10U;
			}
		}
		else
		{
			return false;
		}

		text++;
	}

	if (!digit_found)
	{
		return false;
	}

	result = (float)whole + ((float)fraction / (float)fraction_divisor);
	*value = negative ? -result : result;
	return true;
}

static bool parse_waveform(const char *text, signal_waveform_t *waveform)
{
	uint32_t length = 0U;

	if ((text == NULL) || (waveform == NULL))
	{
		return false;
	}
	while (text[length] != '\0')
	{
		length++;
	}

	if (token_equals(text, length, "sine") ||
		token_equals(text, length, "senoide"))
	{
		*waveform = SIGNAL_WAVEFORM_SINE;
		return true;
	}
	if (token_equals(text, length, "square") ||
		token_equals(text, length, "quadrada"))
	{
		*waveform = SIGNAL_WAVEFORM_SQUARE;
		return true;
	}
	if (token_equals(text, length, "triangle") ||
		token_equals(text, length, "triangular"))
	{
		*waveform = SIGNAL_WAVEFORM_TRIANGLE;
		return true;
	}
	if (token_equals(text, length, "saw") ||
		token_equals(text, length, "sawtooth") ||
		token_equals(text, length, "dente_de_serra"))
	{
		*waveform = SIGNAL_WAVEFORM_SAW;
		return true;
	}

	return false;
}

// comandos e retorno

static void write_help(void)
{
	diagnostic_uart_write(
		"wave sine|square|triangle|saw | freq 1..20000 | amp 0..9.8 | offset -5..5 | duty 0..100\r\n"
		"set <wave> <freq> <amp> <offset> [duty]\r\n"
		"res 0..7 | cap 0..3 | out 0..3 (OutC:OutB) | saw 0|1\r\n"
		"mid 1000..2200 | status | get | selftest | help\r\n");
}

static void write_selectors(void)
{
	diagnostic_uart_write("pci: res=");
	diagnostic_uart_write_u32((uint32_t)signal_path_get_resistor());
	diagnostic_uart_write(" cap=");
	diagnostic_uart_write_u32((uint32_t)signal_path_get_capacitor());
	diagnostic_uart_write(" out=");
	diagnostic_uart_write_u32((uint32_t)signal_path_get_output());
	diagnostic_uart_write(" saw=");
	diagnostic_uart_write(signal_path_is_sawtooth_enabled() ? "1\r\n" : "0\r\n");
}

static bool set_selector(const char *name, uint32_t length, uint32_t value)
{
	uint8_t channel;

	if (value > UINT8_MAX)
	{
		return false;
	}

	channel = (uint8_t)value;
	if (token_equals(name, length, "res") && signal_path_select_resistor(channel))
	{
		write_selectors();
		return true;
	}
	if (token_equals(name, length, "cap") && signal_path_select_capacitor(channel))
	{
		write_selectors();
		return true;
	}
	if (token_equals(name, length, "out") && signal_path_select_output(channel))
	{
		write_selectors();
		return true;
	}
	if (token_equals(name, length, "saw") && (channel <= 1U))
	{
		signal_path_set_sawtooth_enabled(channel != 0U);
		write_selectors();
		return true;
	}

	return false;
}

static void process_command(char *command)
{
	char *name;
	char *argument;
	char *end;
	uint32_t name_length;
	uint32_t integer_value;
	float float_value;
	signal_waveform_t waveform_value;
	bool updated = false;

	name = command;
	while (*name == ' ')
	{
		name++;
	}

	end = name;
	while ((*end != '\0') && (*end != ' '))
	{
		end++;
	}
	name_length = (uint32_t)(end - name);

	while (*end == ' ')
	{
		end++;
	}
	argument = end;

	end = argument;
	while (*end != '\0')
	{
		end++;
	}
	while ((end > argument) && (end[-1] == ' '))
	{
		end--;
	}
	*end = '\0';

	if (*argument == '\0')
	{
		if (token_equals(name, name_length, "status") ||
			token_equals(name, name_length, "get"))
		{
			(void)signal_control_log_settings();
			write_selectors();
			return;
		}
		if (token_equals(name, name_length, "selftest"))
		{
			(void)analog_self_test_run();
			return;
		}
		if (token_equals(name, name_length, "help"))
		{
			write_help();
			return;
		}
	}

	if ((token_equals(name, name_length, "wave") ||
		 token_equals(name, name_length, "onda")) &&
		parse_waveform(argument, &waveform_value))
	{
		updated = signal_control_set_waveform(waveform_value);
	}
	else if (token_equals(name, name_length, "freq") &&
			 parse_u32(argument, &integer_value))
	{
		updated = signal_control_set_frequency(integer_value);
	}
	else if (token_equals(name, name_length, "duty") &&
			 parse_u32(argument, &integer_value))
	{
		updated = signal_control_set_duty(integer_value);
	}
	else if ((token_equals(name, name_length, "amp") ||
			  token_equals(name, name_length, "amplitude")) &&
			 parse_signed_float(argument, &float_value))
	{
		updated = signal_control_set_amplitude(float_value);
	}
	else if (token_equals(name, name_length, "offset") &&
			 parse_signed_float(argument, &float_value))
	{
		updated = signal_control_set_offset(float_value);
	}
	else if (token_equals(name, name_length, "mid") &&
			 parse_signed_float(argument, &float_value))
	{
		updated = signal_control_set_midpoint_mv(float_value);
	}
	else if (token_equals(name, name_length, "set"))
	{
		char *cursor = argument;
		char *w_str = next_token(&cursor);
		char *f_str = next_token(&cursor);
		char *a_str = next_token(&cursor);
		char *o_str = next_token(&cursor);
		char *d_str = next_token(&cursor);
		char *extra = next_token(&cursor);
		signal_waveform_t wave_arg;
		uint32_t freq_arg = 0U;
		float amp_arg = 0.0f;
		float offset_arg = 0.0f;
		uint32_t duty_arg = 50U;
		signal_control_settings_t current_st;

		if (signal_control_get_settings(&current_st))
		{
			duty_arg = current_st.duty_percent;
		}

		if ((extra == NULL) &&
			parse_waveform(w_str, &wave_arg) &&
			parse_u32(f_str, &freq_arg) &&
			parse_signed_float(a_str, &amp_arg) &&
			parse_signed_float(o_str, &offset_arg) &&
			((d_str == NULL) || parse_u32(d_str, &duty_arg)))
		{
			updated = signal_control_set_all(wave_arg, freq_arg, amp_arg, offset_arg, duty_arg);
		}
	}
	else if (parse_u32(argument, &integer_value))
	{
		updated = set_selector(name, name_length, integer_value);
	}

	if (!updated)
	{
		diagnostic_uart_write("erro: comando ou valor invalido, use help\r\n");
	}
}

// recepcao de uma linha por vez

void serial_control_task(void *argument)
{
	char command_buffer[SERIAL_COMMAND_BUFFER_SIZE];
	uint32_t command_length = 0U;
	bool discard_line = false;
	char character;

	(void)argument;
	write_help();

	for (;;)
	{
		while (diagnostic_uart_try_read(&character))
		{
			if ((character == '\r') || (character == '\n'))
			{
				if (!discard_line && (command_length > 0U))
				{
					command_buffer[command_length] = '\0';
					process_command(command_buffer);
				}
				command_length = 0U;
				discard_line = false;
			}
			else if (discard_line)
			{
				continue;
			}
			else if ((character == '\b') || (character == 0x7F))
			{
				if (command_length > 0U)
				{
					command_length--;
				}
			}
			else if ((character >= 32) && (character <= 126))
			{
				if (command_length < (SERIAL_COMMAND_BUFFER_SIZE - 1U))
				{
					if ((character >= 'A') && (character <= 'Z'))
					{
						character = (char)(character + ('a' - 'A'));
					}
					command_buffer[command_length] = character;
					command_length++;
				}
				else
				{
					discard_line = true;
					diagnostic_uart_write("erro: comando muito longo\r\n");
				}
			}
		}

		vTaskDelay(pdMS_TO_TICKS(1U));
	}
}
