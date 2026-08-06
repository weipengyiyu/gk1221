/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __PWM_H__
#define __PWM_H__

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PWM_ERROR_INVALID_ARG   = -1,  /* Invalid arguments */
    PWM_ERROR_INVALID_VALUE = -2,  /* Querying invalid value */
    PWM_ERROR_FILE_OPRATION = -3,  /* file open/close error */
    PWM_ERROR_NOT_OPENED    = -4,
    PWM_ERROR_IS_OPENED     = -5,
    PWM_ERROR_BUFFER_FULL   = -6,
    PWM_ERROR_MAX           = -7,
} pwm_error_code;

typedef enum {
    PWM_POLARITY_NORMAL,    /* Normal polarity */
    PWM_POLARITY_INVERSED,  /* Inversed polarity */
} pwm_polarity_t;

int pwm_open(unsigned int chip, unsigned int channel);
int pwm_close(unsigned int chip, unsigned int channel);
int pwm_enable(unsigned int chip, unsigned int channel);
int pwm_disable(unsigned int chip, unsigned int channel);
int pwm_get_enabled(unsigned int chip, unsigned int channel, bool *enabled);
int pwm_get_period_ns(unsigned int chip, unsigned int channel, uint64_t *period_ns);
int pwm_get_duty_cycle_ns(unsigned int chip, unsigned int channel, uint64_t *duty_cycle_ns);
int pwm_get_polarity(unsigned int chip, unsigned int channel, pwm_polarity_t *polarity);
int pwm_set_period_ns(unsigned int chip, unsigned int channel, uint64_t period_ns);
int pwm_set_duty_cycle_ns(unsigned int chip, unsigned int channel, uint64_t duty_cycle_ns);
int pwm_set_polarity(unsigned int chip, unsigned int channel, pwm_polarity_t polarity);

#endif
