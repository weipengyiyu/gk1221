/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include "pwm.h"
#include "xmedia_ae.h"
#include "sample_vehicle_backlight.h"

#ifdef CUSTOM
#define BACKLIGHT_PWM_CHN 1
#else
#define BACKLIGHT_PWM_CHN 15
#endif

#define PWM_PERIOD 1000000  // 1kHz

#define PWM_DYNAMIC_COUNT 6
#define PWM_DYNAMIC_STABLE_CNT 15

typedef struct {
    xmedia_bool init;
    pthread_t task;
    xmedia_bool created_task;
    xmedia_bool task_exit;
    xmedia_u64 last_exp;
    xmedia_u32 last_duty;
    xmedia_u32 last_level;
    xmedia_u32 stable_count;
} sample_dynamic_pwm;

typedef struct {
    xmedia_s32 sensor_type;
    xmedia_u64 sns_threadhold_ltoh[PWM_DYNAMIC_COUNT];
    xmedia_u64 sns_threadhold_htol[PWM_DYNAMIC_COUNT];
} sample_dynamic_iso;

static const sample_dynamic_iso g_pwm_dyn_iso[] = {
    { SMART_SC200AI_MIPI_2M_30FPS_10BIT,
      { 58000000, 100000000, 420000000, 900000000, 3000000000, 4800000000 },
      { 45000000,  58000000, 110000000, 420000000,  900000000, 3000000000 }
    },
    { SMART_SC450AI_MIPI_4M_30FPS_10BIT,
      { 58000000, 100000000, 420000000, 900000000, 3000000000, 4800000000 },
      { 45000000,  58000000, 110000000, 420000000,  900000000, 3000000000 }
    },
    { OMNIVISION_OS04A10_MIPI_4M_30FPS_12BIT,
      { 32000000,  64000000, 128000000, 512000000, 1024000000, 1504000000 },
      { 34000000,  68000000, 132000000, 520000000, 1104000000, 1604000000 }
    },
    { SMART_SC485SL_MIPI_4M_4LANE_30FPS_12BIT,
      { 32000000,  64000000, 128000000, 512000000, 1024000000, 1504000000 },
      { 34000000,  68000000, 132000000, 520000000, 1104000000, 1604000000 }
    },
    { OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN,
      { 14000000, 180000000, 220000000, 270000000,  270000000,  270000000 },
      { 14000000, 180000000, 220000000, 270000000,  270000000,  270000000 }
    },
};

static sample_dynamic_pwm g_dynamic_pwm = {0};

/* backlight brightness 90%, 70%, 50%, 30%, 10%, 1% */
#ifdef CUSTOM
static const xmedia_u32 g_pwm_duty[PWM_DYNAMIC_COUNT] = { 800000, 750000, 600000, 400000, 300000, 100000 };
#else
static const xmedia_u32 g_pwm_duty[PWM_DYNAMIC_COUNT] = { 720000, 650000, 580000, 500000, 350000, 300000 };
#endif

static xmedia_void sample_dynamic_set_pwm(xmedia_s32 pipe, xmedia_u64 exp_sns, xmedia_s32 sensor_type)
{
    const xmedia_u64 *threshold_sel = NULL;
    xmedia_u32 i, exp_level;

    for (i = 0; i < sizeof(g_pwm_dyn_iso) / sizeof(g_pwm_dyn_iso[0]); i++) {
        if (sensor_type == g_pwm_dyn_iso[i].sensor_type) {
            threshold_sel = (exp_sns >= g_dynamic_pwm.last_exp) ?
                g_pwm_dyn_iso[i].sns_threadhold_ltoh : g_pwm_dyn_iso[i].sns_threadhold_htol;
            break;
        }
    }
    if (i == sizeof(g_pwm_dyn_iso) / sizeof(g_pwm_dyn_iso[0])) {
        return;
    }

    for (exp_level = 0; exp_level < PWM_DYNAMIC_COUNT; exp_level++) {
        if (exp_sns <= threshold_sel[exp_level]) {
            break;
        }
    }
    if (exp_level == PWM_DYNAMIC_COUNT) {
        exp_level = PWM_DYNAMIC_COUNT - 1;
    }

    if (exp_level == g_dynamic_pwm.last_level) {
        g_dynamic_pwm.stable_count++;
    } else {
        g_dynamic_pwm.stable_count = 0;
        g_dynamic_pwm.last_level = exp_level;
    }
    g_dynamic_pwm.last_exp = exp_sns;

    if (g_dynamic_pwm.stable_count > PWM_DYNAMIC_STABLE_CNT) {
        if (g_pwm_duty[exp_level] != g_dynamic_pwm.last_duty) {
            // set pwm
            pwm_set_duty_cycle_ns(0, BACKLIGHT_PWM_CHN, g_pwm_duty[exp_level]);
            pwm_disable(0, BACKLIGHT_PWM_CHN);
            pwm_enable(0, BACKLIGHT_PWM_CHN);
            printf("dynamic pwm duty: %d\n", g_pwm_duty[exp_level]);
            g_dynamic_pwm.last_duty = g_pwm_duty[exp_level];
        }
        g_dynamic_pwm.stable_count = 0;
    }
}

static xmedia_void *sample_pwm_task(xmedia_void *args)
{
    sample_vehicle_backlight_param param = *((sample_vehicle_backlight_param *)args);
    xmedia_s32 pipe = param.pipe;
    xmedia_ae_exp_info exp_info;
    xmedia_s32 ret;

    while (g_dynamic_pwm.task_exit == XMEDIA_FALSE) {
        ret = xmedia_ae_query_exposure_info(pipe, &exp_info);
        if (ret !=  XMEDIA_SUCCESS) {
            SAMPLE_ERR("xmedia_ae_query_exposure_info failed !\n");
            continue;
        }

        sample_dynamic_set_pwm(pipe, exp_info.iso * exp_info.exp_time, param.sensor_type);
        usleep(30000);
    }

    return XMEDIA_NULL;
}

xmedia_s32 sample_vehicle_backlight_create_task(sample_vehicle_backlight_param *param)
{
    xmedia_s32 ret;

    if (param == XMEDIA_NULL) {
        SAMPLE_ERR("null pointer!\n");
        return XMEDIA_FAILURE;
    }
    if (g_dynamic_pwm.init != XMEDIA_TRUE) {
        SAMPLE_ERR("pwm not init!\n");
        return XMEDIA_FAILURE;
    }
    if (g_dynamic_pwm.created_task == XMEDIA_TRUE) {
        SAMPLE_PRT("task already!\n");
        return XMEDIA_SUCCESS;
    }

    g_dynamic_pwm.task_exit = XMEDIA_FALSE;
    ret = pthread_create(&g_dynamic_pwm.task, NULL, sample_pwm_task, param);
    usleep(20 * 1000);

    g_dynamic_pwm.created_task = (ret == 0) ? XMEDIA_TRUE : XMEDIA_FALSE;

    return ret;
}

xmedia_s32 sample_vehicle_backlight_destroy_task(xmedia_void)
{
    if (g_dynamic_pwm.init != XMEDIA_TRUE) {
        SAMPLE_ERR("pwm not init!\n");
        return XMEDIA_FAILURE;
    }
    if (g_dynamic_pwm.created_task == XMEDIA_FALSE) {
        SAMPLE_PRT("no task!\n");
        return XMEDIA_SUCCESS;
    }

    g_dynamic_pwm.task_exit = XMEDIA_TRUE;
    pthread_join(g_dynamic_pwm.task, NULL);

    g_dynamic_pwm.created_task = XMEDIA_FALSE;
    g_dynamic_pwm.task_exit = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_backlight_init(xmedia_void)
{
    xmedia_s32 ret;

    if (g_dynamic_pwm.init == XMEDIA_TRUE) {
        SAMPLE_PRT("init already!\n");
        return XMEDIA_SUCCESS;
    }

    memset(&g_dynamic_pwm, 0, sizeof(sample_dynamic_pwm));

    /* gpio8_4 backlight enable */
    system("xmmm 0x11980044 0x1430");
    system("echo 68 > /sys/class/gpio/export");
    system("echo out > /sys/class/gpio/gpio68/direction");
    system("echo 1 > /sys/class/gpio/gpio68/value");

    /* pwm enable */
#ifdef CUSTOM
    system("xmmm 0x119800e0 0x1401");  // pwm1 pinmux
#else
    system("xmmm 0x11980040 0x1035");  // pwm15
#endif
    ret = pwm_open(0, BACKLIGHT_PWM_CHN);
    if (ret != 0) {
        printf("pwm open error %d\n", ret);
        return ret;
    }

    pwm_set_period_ns(0, BACKLIGHT_PWM_CHN, PWM_PERIOD);
    pwm_set_duty_cycle_ns(0, BACKLIGHT_PWM_CHN, g_pwm_duty[1]);  // 70% duty cycle
    pwm_enable(0, BACKLIGHT_PWM_CHN);

    g_dynamic_pwm.init = XMEDIA_TRUE;
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_backlight_deinit(xmedia_void)
{
    if (g_dynamic_pwm.init == XMEDIA_FALSE) {
        SAMPLE_PRT("not init!\n");
        return XMEDIA_SUCCESS;
    }

    system("echo 0 > /sys/class/gpio/gpio68/value");
    system("echo 68 > /sys/class/gpio/unexport");

    pwm_disable(0, BACKLIGHT_PWM_CHN);
    pwm_close(0, BACKLIGHT_PWM_CHN);

    memset(&g_dynamic_pwm, 0, sizeof(sample_dynamic_pwm));
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vehicle_backlight_set_dutycycle(xmedia_u32 duty_of_million)
{
    if (g_dynamic_pwm.init == XMEDIA_FALSE) {
        SAMPLE_PRT("not init!\n");
        return XMEDIA_SUCCESS;
    }

    pwm_set_duty_cycle_ns(0, BACKLIGHT_PWM_CHN, duty_of_million);
    pwm_disable(0, BACKLIGHT_PWM_CHN);
    pwm_enable(0, BACKLIGHT_PWM_CHN);

    return XMEDIA_SUCCESS;
}
