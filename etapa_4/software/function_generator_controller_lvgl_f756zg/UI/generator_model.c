#include "generator_model.h"
#include <stddef.h>
#include "signal_control_config.h"

static const generator_parameter_info_t parameters[GENERATOR_PARAMETER_COUNT] = {
    {"Frequencia", "1 Hz", "20 kHz", 1, 20000},
    {"Amplitude", "0 Vpp", "9.8 Vpp", 0, 98},
    {"Offset", NULL, NULL, -SIGNAL_MAX_OFFSET_TENTHS_V, SIGNAL_MAX_OFFSET_TENTHS_V},
    {"Duty cycle", NULL, NULL, SIGNAL_MIN_DUTY_PERCENT, SIGNAL_MAX_DUTY_PERCENT}
};

static int32_t clamp(int32_t value, int32_t minimum, int32_t maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static int32_t map(int32_t value, int32_t in_min, int32_t in_max,
                   int32_t out_min, int32_t out_max)
{
    return out_min + (value - in_min) * (out_max - out_min) / (in_max - in_min);
}

static int32_t volts_to_tenths(float volts)
{
    const float scaled = volts * 10.0f;
    return (int32_t)(scaled + (scaled < 0.0f ? -0.5f : 0.5f));
}

bool generator_model_init(generator_model_t *model)
{
    signal_control_settings_t settings;
    if (!signal_control_get_settings(&settings)) return false;

    *model = (generator_model_t){
        .wave = (generator_wave_t)settings.waveform,
        .values = {
            [GENERATOR_FREQUENCY] = (int32_t)settings.frequency_hz,
            [GENERATOR_AMPLITUDE] = volts_to_tenths(settings.amplitude_vpp),
            [GENERATOR_OFFSET] = volts_to_tenths(settings.offset_v),
            [GENERATOR_DUTY] = (int32_t)settings.duty_percent
        }
    };
    return true;
}

const generator_parameter_info_t *generator_parameter_info(generator_parameter_t parameter)
{
    return (unsigned)parameter < GENERATOR_PARAMETER_COUNT ? &parameters[parameter] : NULL;
}

void generator_parameter_limits(const generator_model_t *model, generator_parameter_t parameter,
                                int32_t *minimum, int32_t *maximum)
{
    if (parameter == GENERATOR_DUTY) {
        *minimum = (int32_t)signal_control_square_min_duty_percent(
            (uint32_t)model->values[GENERATOR_FREQUENCY]);
        *maximum = 100 - *minimum;
    } else {
        const generator_parameter_info_t *info = &parameters[parameter];
        *minimum = info->minimum;
        *maximum = info->maximum;
    }
}

bool generator_parameter_enabled(const generator_model_t *model, generator_parameter_t parameter)
{
    return generator_parameter_info(parameter) != NULL &&
           (parameter != GENERATOR_DUTY || model->wave == GENERATOR_SQUARE);
}

bool generator_select_wave(generator_model_t *model, generator_wave_t wave)
{
    if (model->editing || (unsigned)wave >= GENERATOR_WAVE_COUNT) return false;
    if (!signal_control_set_waveform((signal_waveform_t)wave)) return false;
    return generator_model_init(model);
}

bool generator_begin_edit(generator_model_t *model, generator_parameter_t parameter)
{
    if (model->editing || !generator_parameter_enabled(model, parameter)) return false;
    model->parameter = parameter;
    model->draft = model->values[parameter];
    model->editing = true;
    return true;
}

int32_t generator_edit_step(const generator_model_t *model)
{
    return model->parameter == GENERATOR_FREQUENCY && model->draft >= 1000 ? 100 : 1;
}

void generator_nudge(generator_model_t *model, int direction)
{
    if (!model->editing || direction == 0) return;
    int32_t minimum, maximum;
    generator_parameter_limits(model, model->parameter, &minimum, &maximum);
    model->draft = clamp(model->draft + (direction > 0 ? 1 : -1) * generator_edit_step(model),
                         minimum, maximum);
}

void generator_set_slider(generator_model_t *model, int32_t position)
{
    if (!model->editing) return;
    position = clamp(position, 0, 1000);
    if (model->parameter == GENERATOR_FREQUENCY) {
        /* Half the travel is reserved for 1..1000 Hz, like the original UI. */
        model->draft = position <= 500 ? map(position, 0, 500, 1, 1000) :
                       ((map(position, 500, 1000, 1000, 20000) + 50) / 100) * 100;
    } else {
        int32_t minimum, maximum;
        generator_parameter_limits(model, model->parameter, &minimum, &maximum);
        model->draft = map(position, 0, 1000, minimum, maximum);
    }
}

int32_t generator_slider_position(const generator_model_t *model)
{
    if (model->parameter == GENERATOR_FREQUENCY) {
        return model->draft <= 1000 ? map(model->draft, 1, 1000, 0, 500) :
               map(model->draft, 1000, 20000, 500, 1000);
    }
    int32_t minimum, maximum;
    generator_parameter_limits(model, model->parameter, &minimum, &maximum);
    return map(model->draft, minimum, maximum, 0, 1000);
}

static bool apply_parameter(generator_parameter_t parameter, int32_t value)
{
    switch (parameter) {
    case GENERATOR_FREQUENCY: return signal_control_set_frequency((uint32_t)value);
    case GENERATOR_AMPLITUDE: return signal_control_set_amplitude((float)value / 10.0f);
    case GENERATOR_OFFSET: return signal_control_set_offset((float)value / 10.0f);
    case GENERATOR_DUTY: return signal_control_set_duty((uint32_t)value);
    default: return false;
    }
}

bool generator_save(generator_model_t *model)
{
    if (!model->editing) return false;
    const generator_parameter_info_t *info = &parameters[model->parameter];
    const int32_t value = clamp(model->draft, info->minimum, info->maximum);
    if (!apply_parameter(model->parameter, value)) return false;
    model->values[model->parameter] = value;
    model->editing = false;
    return true;
}

void generator_cancel(generator_model_t *model)
{
    model->editing = false;
    model->draft = model->values[model->parameter];
}
