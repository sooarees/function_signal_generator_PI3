#ifndef SIGNAL_CONTROL_CONFIG_H
#define SIGNAL_CONTROL_CONFIG_H

#include "signal_control.h"

// configuracao inicial

#define SIGNAL_DEFAULT_WAVEFORM           SIGNAL_WAVEFORM_SINE
#define SIGNAL_DEFAULT_FREQUENCY_HZ       1000U
#define SIGNAL_DEFAULT_AMPLITUDE_VPP      1.00f
#define SIGNAL_DEFAULT_OFFSET_V           0.00f
#define SIGNAL_DEFAULT_DUTY_PERCENT       50U

// limites compartilhados pelo controle

#define SIGNAL_MIN_FREQUENCY_HZ           1U
#define SIGNAL_MAX_FREQUENCY_HZ           20000U
#define SIGNAL_MIN_AMPLITUDE_VPP          0.00f
#define SIGNAL_MAX_AMPLITUDE_VPP          9.80f
#define SIGNAL_MAX_OFFSET_TENTHS_V        50
#define SIGNAL_MIN_OFFSET_V               -5.00f
#define SIGNAL_MAX_OFFSET_V               5.00f
#define SIGNAL_MIN_DUTY_PERCENT           0U
#define SIGNAL_MAX_DUTY_PERCENT           100U
// ganho efetivo medido na bancada (antes 3,6 nominal)
#define SIGNAL_OUTPUT_AMPLIFIER_GAIN      3.744f

// correcao do integrador por capacitor: fator real / fator nominal 4*f*R*C.
// base global 0,3869 (2,5 Vpp pedidos sairam 6,72 Vpp com ganho 3,6),
// refinada com a triangular de 2,5 Vpp medida por faixa:
//   C14 3u3  -> sem medida, usa o mesmo valor do 270n (faixa vizinha)
//   C15 270n -> 100 Hz saiu 2,82 V: 0,3869 * 2,5 / 2,82 = 0,3430
//   C17 22n  -> 1 kHz saiu 2,92 V:  0,3869 * 2,5 / 2,92 = 0,3312
//   C18 1n8  -> 5 kHz saiu 2,50 V:  0,3869
#define SIGNAL_INTEGRATOR_CORRECTION_C14  0.3430f
#define SIGNAL_INTEGRATOR_CORRECTION_C15  0.3430f
#define SIGNAL_INTEGRATOR_CORRECTION_C17  0.3312f
#define SIGNAL_INTEGRATOR_CORRECTION_C18  0.3869f
// a dente de serra usa o mesmo integrador; ajuste extra so para ela (1 = igual)
#define SIGNAL_SAW_INTEGRATOR_EXTRA       1.0f

#endif
