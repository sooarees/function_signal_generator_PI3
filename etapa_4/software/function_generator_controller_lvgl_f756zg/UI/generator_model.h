#ifndef GENERATOR_MODEL_H
#define GENERATOR_MODEL_H

#include <stdbool.h>
#include <stdint.h>
#include "signal_control.h"

typedef enum {
    GENERATOR_SINE = SIGNAL_WAVEFORM_SINE,
    GENERATOR_SQUARE = SIGNAL_WAVEFORM_SQUARE,
    GENERATOR_TRIANGLE = SIGNAL_WAVEFORM_TRIANGLE,
    GENERATOR_SAW = SIGNAL_WAVEFORM_SAW,
    GENERATOR_WAVE_COUNT
} generator_wave_t;

typedef enum {
    GENERATOR_FREQUENCY, GENERATOR_AMPLITUDE, GENERATOR_OFFSET, GENERATOR_DUTY,
    GENERATOR_PARAMETER_COUNT
} generator_parameter_t;

typedef struct {
    const char *name;
    const char *minimum_text;
    const char *maximum_text;
    int32_t minimum;
    int32_t maximum;
} generator_parameter_info_t;

// amplitude e offset em decimos de volt
typedef struct {
    generator_wave_t wave;
    int32_t values[GENERATOR_PARAMETER_COUNT];
    bool editing;
    generator_parameter_t parameter;
    int32_t draft;
} generator_model_t;

bool generator_model_init(generator_model_t *model);
const generator_parameter_info_t *generator_parameter_info(generator_parameter_t parameter);
void generator_parameter_limits(const generator_model_t *model, generator_parameter_t parameter,
                                int32_t *minimum, int32_t *maximum);
bool generator_parameter_enabled(const generator_model_t *model, generator_parameter_t parameter);
bool generator_select_wave(generator_model_t *model, generator_wave_t wave);
bool generator_begin_edit(generator_model_t *model, generator_parameter_t parameter);
int32_t generator_edit_step(const generator_model_t *model);
void generator_nudge(generator_model_t *model, int direction);
void generator_set_slider(generator_model_t *model, int32_t position);
int32_t generator_slider_position(const generator_model_t *model);
bool generator_save(generator_model_t *model);
void generator_cancel(generator_model_t *model);

#endif
