#include "signal_control.h"

#include <stddef.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "semphr.h"

#include "diagnostic_uart.h"
#include "offset_control.h"
#include "signal_control_config.h"
#include "signal_path_gpio.h"
#include "waveform_generator.h"

// configuracao interna

#define FIXED_DUTY_FOR_EXTERNAL_WAVEFORMS 50U

static SemaphoreHandle_t control_mutex;
static signal_control_settings_t current_settings;

static inline float abs_f(float value)
{
	return (value < 0.0f) ? -value : value;
}

// validacao e traducao das formas de onda

static bool signal_waveform_is_valid(signal_waveform_t waveform)
{
	return (waveform == SIGNAL_WAVEFORM_SINE) ||
		   (waveform == SIGNAL_WAVEFORM_SQUARE) ||
		   (waveform == SIGNAL_WAVEFORM_TRIANGLE) ||
		   (waveform == SIGNAL_WAVEFORM_SAW);
}

static const char *signal_waveform_name(signal_waveform_t waveform)
{
	switch (waveform)
	{
	case SIGNAL_WAVEFORM_SQUARE:
		return "quadrada";
	case SIGNAL_WAVEFORM_TRIANGLE:
		return "triangular";
	case SIGNAL_WAVEFORM_SAW:
		return "dente_de_serra";
	case SIGNAL_WAVEFORM_SINE:
	default:
		return "senoide";
	}
}

static waveform_type_t effective_driver_waveform(signal_waveform_t waveform)
{
	return (waveform == SIGNAL_WAVEFORM_SINE) ?
			   WAVEFORM_TYPE_SINE : WAVEFORM_TYPE_SQUARE;
}

static uint32_t effective_driver_frequency(signal_waveform_t waveform,
										   uint32_t frequency_hz)
{
	if (waveform == SIGNAL_WAVEFORM_SAW)
	{
		return (frequency_hz >= 2U) ? (frequency_hz / 2U) : 1U;
	}

	return frequency_hz;
}

static uint32_t effective_driver_duty(signal_waveform_t waveform,
									  uint32_t configured_duty_percent)
{
	if ((waveform == SIGNAL_WAVEFORM_TRIANGLE) ||
		(waveform == SIGNAL_WAVEFORM_SAW))
	{
		return FIXED_DUTY_FOR_EXTERNAL_WAVEFORMS;
	}

	return configured_duty_percent;
}

// saida de diagnostico

static void log_decimal_hundredths(uint32_t value_hundredths)
{
	diagnostic_uart_write_u32(value_hundredths / 100U);
	diagnostic_uart_write(".");
	if ((value_hundredths % 100U) < 10U)
	{
		diagnostic_uart_write("0");
	}
	diagnostic_uart_write_u32(value_hundredths % 100U);
}

static void log_signed_decimal_hundredths(float value)
{
	uint32_t absolute_hundredths;

	if (value < 0.0f)
	{
		diagnostic_uart_write("-");
		value = -value;
	}
	else
	{
		diagnostic_uart_write("+");
	}

	absolute_hundredths = (uint32_t)((value * 100.0f) + 0.5f);
	log_decimal_hundredths(absolute_hundredths);
}

static void log_current_settings(void)
{
	const waveform_type_t driver_waveform =
		effective_driver_waveform(current_settings.waveform);
	const uint32_t driver_duty =
		effective_driver_duty(current_settings.waveform,
							  current_settings.duty_percent);
	const uint32_t amplitude_hundredths =
		(uint32_t)((current_settings.amplitude_vpp * 100.0f) + 0.5f);

	diagnostic_uart_write("onda=");
	diagnostic_uart_write(signal_waveform_name(current_settings.waveform));
	diagnostic_uart_write(" | geracao_dac=");
	diagnostic_uart_write((driver_waveform == WAVEFORM_TYPE_SINE) ?
						  "senoide" : "quadrada");
	diagnostic_uart_write(" | frequencia=");
	diagnostic_uart_write_u32(current_settings.frequency_hz);
	diagnostic_uart_write(" Hz");
	if (driver_waveform == WAVEFORM_TYPE_SINE)
	{
		const uint32_t sample_count = waveform_generator_get_sample_count();
		diagnostic_uart_write(" | pontos_senoide=");
		diagnostic_uart_write_u32(sample_count);
		diagnostic_uart_write(sample_count > 0U ? " | modo_PA4=dma" : " | modo_PA4=parado");
	}
	diagnostic_uart_write(" | dma_falhas=");
	diagnostic_uart_write_u32(waveform_generator_get_dma_faults());
	diagnostic_uart_write(" | amplitude=");
	log_decimal_hundredths(amplitude_hundredths);
	diagnostic_uart_write(" Vpp | offset=");
	log_signed_decimal_hundredths(current_settings.offset_v);
	diagnostic_uart_write(" V | duty_configurado=");
	diagnostic_uart_write_u32(current_settings.duty_percent);
	diagnostic_uart_write("%");
	if (driver_waveform == WAVEFORM_TYPE_SQUARE)
	{
		diagnostic_uart_write(" | duty_dac=");
		diagnostic_uart_write_u32(driver_duty);
		diagnostic_uart_write("%");
	}
	{
		const uint32_t mid_x10 = waveform_generator_get_midpoint_x10_mv();
		diagnostic_uart_write(" | mid=");
		diagnostic_uart_write_u32(mid_x10 / 10U);
		diagnostic_uart_write(".");
		diagnostic_uart_write_u32(mid_x10 % 10U);
		diagnostic_uart_write(" mV | dac=");
		diagnostic_uart_write_u32(waveform_generator_get_amplitude());
		diagnostic_uart_write(" mVpp | res=");
	}
	diagnostic_uart_write_u32((uint32_t)signal_path_get_resistor());
	diagnostic_uart_write(" cap=");
	diagnostic_uart_write_u32((uint32_t)signal_path_get_capacitor());
	diagnostic_uart_write(" out=");
	diagnostic_uart_write_u32((uint32_t)signal_path_get_output());
	diagnostic_uart_write(" saw=");
	diagnostic_uart_write(signal_path_is_sawtooth_enabled() ? "1\r\n" : "0\r\n");
}

static bool settings_are_valid(signal_waveform_t waveform,
							   uint32_t frequency_hz,
							   float amplitude_vpp,
							   float offset_v,
							   uint32_t duty_percent)
{
	return signal_waveform_is_valid(waveform) &&
		   (frequency_hz >= SIGNAL_MIN_FREQUENCY_HZ) &&
		   (frequency_hz <= SIGNAL_MAX_FREQUENCY_HZ) &&
		   (amplitude_vpp >= SIGNAL_MIN_AMPLITUDE_VPP) &&
		   (amplitude_vpp <= SIGNAL_MAX_AMPLITUDE_VPP) &&
		   (offset_v >= SIGNAL_MIN_OFFSET_V) &&
		   (offset_v <= SIGNAL_MAX_OFFSET_V) &&
		   (duty_percent >= SIGNAL_MIN_DUTY_PERCENT) &&
		   (duty_percent <= SIGNAL_MAX_DUTY_PERCENT);
}

static bool take_control_mutex(void)
{
	return (control_mutex != NULL) &&
		   (xSemaphoreTake(control_mutex, portMAX_DELAY) == pdTRUE);
}

// selecao automatica dos multiplexadores U10/U6/U8 e compensacao do DAC

static uint32_t configure_signal_path_and_compute_dac(signal_waveform_t waveform,
													  uint32_t frequency_hz,
													  float amplitude_vpp)
{
	// C14, C15, C17, C18 (valores novos: 3u3, 270n, 22n, 1n8)
	static const float cap_values[CAPACITOR_CHANNEL_COUNT] = {
		3.3e-6f, 270.0e-9f, 22.0e-9f, 1.8e-9f
	};
	// R8, R9, R10, R12, R13, R14, R16, R17 (valores novos, todos >= 5k6 para a carga do DAC)
	static const float res_values[RESISTOR_CHANNEL_COUNT] = {
		47000.0f, 33000.0f, 27000.0f, 18000.0f, 15000.0f, 10000.0f, 8200.0f, 5600.0f
	};
	// Resistencia interna tipica do CD4051B (U8) com VDD=+3.3V e VEE=-12V (~125 ohms)
	const float cd4051_ron_ohms = 125.0f;
	const float max_r_eff = res_values[0] + cd4051_ron_ohms;
	static const float cap_correction[CAPACITOR_CHANNEL_COUNT] = {
		SIGNAL_INTEGRATOR_CORRECTION_C14, SIGNAL_INTEGRATOR_CORRECTION_C15,
		SIGNAL_INTEGRATOR_CORRECTION_C17, SIGNAL_INTEGRATOR_CORRECTION_C18
	};
	const float saw_extra = (waveform == SIGNAL_WAVEFORM_SAW) ?
		SIGNAL_SAW_INTEGRATOR_EXTRA : 1.0f;

	float dac_mvpp_f;
	uint32_t dac_mvpp;

	if (waveform == SIGNAL_WAVEFORM_SINE)
	{
		(void)signal_path_select_output(2U);
		waveform_generator_set_saw_sync(false);
		signal_path_set_sawtooth_enabled(false);
		dac_mvpp_f = (amplitude_vpp / SIGNAL_OUTPUT_AMPLIFIER_GAIN) * 1000.0f;
	}
	else if (waveform == SIGNAL_WAVEFORM_SQUARE)
	{
		(void)signal_path_select_output(3U);
		waveform_generator_set_saw_sync(false);
		signal_path_set_sawtooth_enabled(false);
		dac_mvpp_f = (amplitude_vpp / SIGNAL_OUTPUT_AMPLIFIER_GAIN) * 1000.0f;
	}
	else
	{
		const uint32_t integrator_freq_hz =
			effective_driver_frequency(waveform, frequency_hz);
		const float freq_f = (float)integrator_freq_hz;
		uint8_t best_cap = 0U;
		uint8_t best_res = 0U;
		float best_k = 1.0f;
		float best_score = 0.0f;
		bool found_valid = false;
		uint8_t fallback_cap = 0U;
		uint8_t fallback_res = 0U;
		float min_fallback_k = 0.0f;
		uint8_t c_idx;
		uint8_t r_idx;

		if (waveform == SIGNAL_WAVEFORM_TRIANGLE)
		{
			(void)signal_path_select_output(1U);
			waveform_generator_set_saw_sync(false);
			signal_path_set_sawtooth_enabled(false);
		}
		else
		{
			(void)signal_path_select_output(0U);
			signal_path_set_sawtooth_enabled(true);
			waveform_generator_set_saw_sync(true);
		}

		for (c_idx = 0U; c_idx < CAPACITOR_CHANNEL_COUNT; c_idx++)
		{
			const float pole_hz = 1.0f / (6.2831853f * 1.0e6f * cap_values[c_idx]);

			for (r_idx = 0U; r_idx < RESISTOR_CHANNEL_COUNT; r_idx++)
			{
				const float r_eff = res_values[r_idx] + cd4051_ron_ohms;
				const float k = 4.0f * freq_f * r_eff * cap_values[c_idx] *
								cap_correction[c_idx] * saw_extra;
				const float dac_test =
					(amplitude_vpp / SIGNAL_OUTPUT_AMPLIFIER_GAIN) * k * 1000.0f;

				if (((c_idx == 0U) && (r_idx == 0U)) || (k < min_fallback_k))
				{
					min_fallback_k = k;
					fallback_cap = c_idx;
					fallback_res = r_idx;
				}

				if (dac_test <= (float)WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP)
				{
					float score = 0.0f;

					// Mantem a frequencia bem acima do polo de R5=1M para rampa linear
					if (freq_f < (10.0f * pole_hz))
					{
						score += 1000.0f * ((10.0f * pole_hz) / freq_f);
					}
					// Evita amplitude muito baixa no DAC (mantem SNR e disparo firme de U9A)
					if ((amplitude_vpp > 0.05f) && (dac_test < 250.0f))
					{
						const float safe_dac = (dac_test > 1.0f) ? dac_test : 1.0f;
						score += 300.0f * (250.0f / safe_dac);
					}
					// Prioriza fortemente o maior resistor possivel: reduz ganho CC (1M/R)
					// e reduz o degrau de R_ON da chave U6 nos picos da triangular.
					score += (max_r_eff / r_eff) * 60.0f;
					score += abs_f(dac_test - 1400.0f) * 0.005f;

					if (!found_valid || (score < best_score))
					{
						best_score = score;
						best_k = k;
						best_cap = c_idx;
						best_res = r_idx;
						found_valid = true;
					}
				}
			}
		}

		if (!found_valid)
		{
			best_cap = fallback_cap;
			best_res = fallback_res;
			best_k = min_fallback_k;
		}

		(void)signal_path_select_capacitor(best_cap);
		(void)signal_path_select_resistor(best_res);
		dac_mvpp_f = (amplitude_vpp / SIGNAL_OUTPUT_AMPLIFIER_GAIN) * best_k * 1000.0f;
	}

	if (dac_mvpp_f <= 0.0f)
	{
		return 0U;
	}

	dac_mvpp = (uint32_t)(dac_mvpp_f + 0.5f);
	if (dac_mvpp > WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP)
	{
		dac_mvpp = WAVEFORM_GENERATOR_MAX_AMPLITUDE_MVPP;
	}

	return dac_mvpp;
}

static bool apply_driver_state(signal_waveform_t waveform,
							   uint32_t frequency_hz,
							   float amplitude_vpp,
							   uint32_t configured_duty_percent)
{
	const waveform_type_t requested_type = effective_driver_waveform(waveform);
	const uint32_t requested_duty =
		effective_driver_duty(waveform, configured_duty_percent);
	const uint32_t dac_mvpp =
		configure_signal_path_and_compute_dac(waveform, frequency_hz, amplitude_vpp);

	if (requested_type == WAVEFORM_TYPE_SINE)
	{
		if (!waveform_generator_set_type(requested_type) ||
			!waveform_generator_set_duty(requested_duty))
		{
			return false;
		}
	}
	else
	{
		if (!waveform_generator_set_duty(requested_duty) ||
			!waveform_generator_set_type(requested_type))
		{
			return false;
		}
	}

	if (!waveform_generator_set_frequency(effective_driver_frequency(waveform, frequency_hz)) ||
		!waveform_generator_set_amplitude(dac_mvpp))
	{
		return false;
	}

	return true;
}

static void restore_current_driver_state(void)
{
	(void)apply_driver_state(current_settings.waveform,
							 current_settings.frequency_hz,
							 current_settings.amplitude_vpp,
							 current_settings.duty_percent);
}

// inicializacao do estado central e da saida

bool signal_control_init(void)
{
	uint32_t dac_amplitude_mvpp;
	const waveform_type_t driver_waveform =
		effective_driver_waveform(SIGNAL_DEFAULT_WAVEFORM);
	const uint32_t driver_duty =
		effective_driver_duty(SIGNAL_DEFAULT_WAVEFORM,
							  SIGNAL_DEFAULT_DUTY_PERCENT);

	if ((control_mutex != NULL) ||
		!settings_are_valid(SIGNAL_DEFAULT_WAVEFORM,
							SIGNAL_DEFAULT_FREQUENCY_HZ,
							SIGNAL_DEFAULT_AMPLITUDE_VPP,
							SIGNAL_DEFAULT_OFFSET_V,
							SIGNAL_DEFAULT_DUTY_PERCENT))
	{
		return false;
	}

	control_mutex = xSemaphoreCreateMutex();
	if (control_mutex == NULL)
	{
		return false;
	}

	dac_amplitude_mvpp = configure_signal_path_and_compute_dac(
		SIGNAL_DEFAULT_WAVEFORM,
		SIGNAL_DEFAULT_FREQUENCY_HZ,
		SIGNAL_DEFAULT_AMPLITUDE_VPP);

	if (!waveform_generator_start(driver_waveform,
								  effective_driver_frequency(SIGNAL_DEFAULT_WAVEFORM, SIGNAL_DEFAULT_FREQUENCY_HZ),
								  dac_amplitude_mvpp,
								  driver_duty))
	{
		vSemaphoreDelete(control_mutex);
		control_mutex = NULL;
		return false;
	}

	offset_control_init();
	(void)offset_control_set_voltage(SIGNAL_DEFAULT_OFFSET_V);

	current_settings.waveform = SIGNAL_DEFAULT_WAVEFORM;
	current_settings.frequency_hz = SIGNAL_DEFAULT_FREQUENCY_HZ;
	current_settings.amplitude_vpp = SIGNAL_DEFAULT_AMPLITUDE_VPP;
	current_settings.offset_v = SIGNAL_DEFAULT_OFFSET_V;
	current_settings.duty_percent = SIGNAL_DEFAULT_DUTY_PERCENT;

	diagnostic_uart_init();
	log_current_settings();
	return true;
}

// parada imediata usada pelos tratamentos de falha

void signal_control_emergency_stop(void)
{
	// nao usa mutex porque tambem precisa funcionar durante falhas do freertos.
	waveform_generator_stop();
	offset_control_zero();
}

// escolha logica da forma e roteamento automatico

bool signal_control_set_waveform(signal_waveform_t waveform)
{
	bool updated;

	if (!signal_waveform_is_valid(waveform) || !take_control_mutex())
	{
		return false;
	}

	updated = apply_driver_state(waveform,
								 current_settings.frequency_hz,
								 current_settings.amplitude_vpp,
								 current_settings.duty_percent);
	if (updated)
	{
		current_settings.waveform = waveform;
		log_current_settings();
	}
	else
	{
		restore_current_driver_state();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// frequencia compartilhada com reajuste automatico de RC e DAC

bool signal_control_set_frequency(uint32_t frequency_hz)
{
	bool updated;

	if ((frequency_hz < SIGNAL_MIN_FREQUENCY_HZ) ||
		(frequency_hz > SIGNAL_MAX_FREQUENCY_HZ) ||
		!take_control_mutex())
	{
		return false;
	}

	updated = apply_driver_state(current_settings.waveform,
								 frequency_hz,
								 current_settings.amplitude_vpp,
								 current_settings.duty_percent);
	if (updated)
	{
		current_settings.frequency_hz = frequency_hz;
		log_current_settings();
	}
	else
	{
		restore_current_driver_state();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// amplitude compartilhada com reajuste automatico de RC e DAC

bool signal_control_set_amplitude(float amplitude_vpp)
{
	bool updated;

	if (!((amplitude_vpp >= SIGNAL_MIN_AMPLITUDE_VPP) &&
		  (amplitude_vpp <= SIGNAL_MAX_AMPLITUDE_VPP)) ||
		!take_control_mutex())
	{
		return false;
	}

	updated = apply_driver_state(current_settings.waveform,
								 current_settings.frequency_hz,
								 amplitude_vpp,
								 current_settings.duty_percent);
	if (updated)
	{
		current_settings.amplitude_vpp = amplitude_vpp;
		log_current_settings();
	}
	else
	{
		restore_current_driver_state();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// offset aplicado eletricamente via DAC1_OUT2 (PA5) e PA6

bool signal_control_set_offset(float offset_v)
{
	bool updated;

	if (!((offset_v >= SIGNAL_MIN_OFFSET_V) &&
		  (offset_v <= SIGNAL_MAX_OFFSET_V)) ||
		!take_control_mutex())
	{
		return false;
	}

	updated = offset_control_set_voltage(offset_v);
	if (updated)
	{
		current_settings.offset_v = offset_v;
		log_current_settings();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// duty configurado pertence a quadrada; triangular e dente usam 50% no dac

bool signal_control_set_duty(uint32_t duty_percent)
{
	bool updated = true;

	if ((duty_percent < SIGNAL_MIN_DUTY_PERCENT) ||
		(duty_percent > SIGNAL_MAX_DUTY_PERCENT) ||
		!take_control_mutex())
	{
		return false;
	}

	if (current_settings.waveform == SIGNAL_WAVEFORM_SQUARE)
	{
		updated = waveform_generator_set_duty(duty_percent);
	}

	if (updated)
	{
		current_settings.duty_percent = duty_percent;
		log_current_settings();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// duty minimo da quadrada usado pela interface; o gerador do f756 aceita 0..100%

uint32_t signal_control_square_min_duty_percent(uint32_t frequency_hz)
{
	(void)frequency_hz;
	return SIGNAL_MIN_DUTY_PERCENT;
}

// ajuste fino do ponto medio do DAC (mV) para casar com V+ de U7A

bool signal_control_set_midpoint_mv(float midpoint_mv)
{
	uint32_t midpoint_x10_mv;
	bool updated;

	if (!((midpoint_mv >= 1000.0f) && (midpoint_mv <= 2200.0f)) ||
		!take_control_mutex())
	{
		return false;
	}

	midpoint_x10_mv = (uint32_t)((midpoint_mv * 10.0f) + 0.5f);
	updated = waveform_generator_set_midpoint_x10_mv(midpoint_x10_mv);
	if (updated)
	{
		log_current_settings();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// atualizacao conjunta de todos os parametros (comando serial "set")

bool signal_control_set_all(signal_waveform_t waveform,
							uint32_t frequency_hz,
							float amplitude_vpp,
							float offset_v,
							uint32_t duty_percent)
{
	bool updated;

	if (!settings_are_valid(waveform, frequency_hz, amplitude_vpp, offset_v, duty_percent) ||
		!take_control_mutex())
	{
		return false;
	}

	updated = offset_control_set_voltage(offset_v) &&
			  apply_driver_state(waveform, frequency_hz, amplitude_vpp, duty_percent);
	if (updated)
	{
		current_settings.waveform = waveform;
		current_settings.frequency_hz = frequency_hz;
		current_settings.amplitude_vpp = amplitude_vpp;
		current_settings.offset_v = offset_v;
		current_settings.duty_percent = duty_percent;
		log_current_settings();
	}
	else
	{
		(void)offset_control_set_voltage(current_settings.offset_v);
		restore_current_driver_state();
	}

	xSemaphoreGive(control_mutex);
	return updated;
}

// leitura do estado atual

bool signal_control_get_settings(signal_control_settings_t *settings)
{
	if ((settings == NULL) || !take_control_mutex())
	{
		return false;
	}

	*settings = current_settings;
	xSemaphoreGive(control_mutex);
	return true;
}

bool signal_control_log_settings(void)
{
	if (!take_control_mutex())
	{
		return false;
	}

	log_current_settings();
	xSemaphoreGive(control_mutex);
	return true;
}
