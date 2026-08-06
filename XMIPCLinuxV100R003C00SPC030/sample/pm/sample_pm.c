/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>

#include <assert.h>
#include <linux/fb.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include "xmedia_pm.h"

#define MESSAGE_LEN 32

typedef struct {
    xmedia_char cmd[MESSAGE_LEN];
    xmedia_s32(*f_process)(void);
} pm_func_map;

static xmedia_s32 get_attr(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_pm_attr attr;

    printf("all attr:\n");
    ret = xmedia_pm_get_attr(&attr);
    if (ret != XMEDIA_SUCCESS) {
        printf("get_all_attr failed, 0x%08x !\n", ret);
        return ret;
    }

    printf("button_adj_enable:%d button_adj_time:%d(100ms)\n", attr.button_attr.button_adj_enable, attr.button_attr.button_adj_time);
    printf("rct_enable:%d rtc_timeout:%d\n", attr.rtc_attr.rtc_enable, attr.rtc_attr.rtc_timeout);
    printf("startup_enable:%d \n", attr.startup_enable);
    printf("wakeup_enable:%d polarity:%d\n", attr.wakeup_attr.wakeup_enable, attr.wakeup_attr.wakeup_polarity);


    return XMEDIA_SUCCESS;
}

static xmedia_s32 set_attr(xmedia_void)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 value1, value2, value3, value4;
    xmedia_pm_attr param;

    ret = xmedia_pm_get_attr(&param);
    if (ret != XMEDIA_SUCCESS) {
        printf("get_wakeup_param failed, 0x%08x !\n", ret);
        return ret;
    }
    printf("wakeup param value:\n");
    printf("wakeup_enable:%d wakeup_polarity:%d\n", param.wakeup_attr.wakeup_enable, param.wakeup_attr.wakeup_polarity);
    printf("startup:%d\n", param.startup_enable);
    printf("button_adj_enable:%d button_adj_time:%d(100ms)\n", param.button_attr.button_adj_enable, param.button_attr.button_adj_time);
    printf("rtc_enable:%d rtc_timeout value:%d\n", param.rtc_attr.rtc_enable, param.rtc_attr.rtc_timeout);

    printf("Input startup enable value 0/1:");
    ret= scanf("%d", &value1);
    while (getchar() != '\n'); // 清除输入缓冲区
    if (ret <=0) {
        printf("scanf err!\n");
        return XMEDIA_FAILURE;
    }

    value1 &= 1;
    if ((value1 == 0) || (value1 == 1)) {
        param.startup_enable = value1;
    } else {
        printf("scanf startup_enable param err!\n");
        return XMEDIA_FAILURE;
    }

    printf("Input button adjust enable value 0/1:");
    ret= scanf("%d", &value2);
    while (getchar() != '\n'); // 清除输入缓冲区
    if (ret <=0) {
        printf("scanf err!\n");
        return XMEDIA_FAILURE;
    }
    value2 &= 1;
    if ((value2 == 0) || (value2 == 1)) {
        param.button_attr.button_adj_enable = value2;
    } else {
        printf("scanf button_adjust_enable param err!\n");
        return XMEDIA_FAILURE;
    }

    if (param.button_attr.button_adj_enable == 1) {
        printf("Input button adjust time value(100ms):\n");
        ret= scanf("%d", &(param.button_attr.button_adj_time));
        while (getchar() != '\n'); // 清除输入缓冲区
        if (ret <=0) {
            printf("scanf err!\n");
            return XMEDIA_FAILURE;
        }
    }

    printf("Input rtc enable value 0/1:");
    ret= scanf("%d", &value3);
    if (ret <=0) {
        printf("scanf err!\n");
        return XMEDIA_FAILURE;
    }
    value3 &= 1;
    if ((value3 == 0) || (value3 == 1)) {
        param.rtc_attr.rtc_enable = value3;
    } else {
        printf("scanf rtc_enable param err!\n");
        return XMEDIA_FAILURE;
    }
    if (param.rtc_attr.rtc_enable == 1) {
        printf("Input rtc wakeup time value(10ms):\n");
        ret= scanf("%d", &(param.rtc_attr.rtc_timeout));
        while (getchar() != '\n'); // 清除输入缓冲区
        if (ret <=0 ) {
            printf("scanf err!\n");
            return XMEDIA_FAILURE;
        }
    }

    printf("Input wakeup enable value 0/1:");
    ret= scanf("%d", &value4);
    while (getchar() != '\n'); // 清除输入缓冲区
    if (ret <=0) {
        printf("scanf err!\n");
        return XMEDIA_FAILURE;
    }
    value4 &= 1;
    if ((value4 == 0) || (value4 == 1)) {
        param.wakeup_attr.wakeup_enable = value4;
    } else {
        printf("scanf wakeup_enable param err!\n");
        return XMEDIA_FAILURE;
    }
    if (param.wakeup_attr.wakeup_enable == 1) {
        printf("Input wakeup polarity:0->rising_edge,1->falling_edge,2->high_level,3->low_level,else not support");
        ret= scanf("%u", &(param.wakeup_attr.wakeup_polarity));
        while (getchar() != '\n'); // 清除输入缓冲区
        if ((ret <=0 ) || (param.wakeup_attr.wakeup_polarity >= PMC_PWR_MAX) || (param.wakeup_attr.wakeup_polarity < PMC_PWR_RISING_EDGE)) {
            printf("scanf err!\n");
            return XMEDIA_FAILURE;
        }
    }

    printf("wakeup param value:\n");
    printf("wakeup_enable:%d wakeup_polarity:%d\n", param.wakeup_attr.wakeup_enable, param.wakeup_attr.wakeup_polarity);
    printf("startup:%d\n", param.startup_enable);
    printf("button_adj_enable:%d button_adj_time:%d(100ms)\n", param.button_attr.button_adj_enable, param.button_attr.button_adj_time);
    printf("rtc_enable:%d rtc_timeout value:%d\n", param.rtc_attr.rtc_enable, param.rtc_attr.rtc_timeout);

    ret = xmedia_pm_set_attr(&param);
    if (ret != XMEDIA_SUCCESS) {
        printf("set_wakeup_param failed, 0x%08x !\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 err_test(xmedia_void)
{
    xmedia_pm_attr param;

    if (xmedia_pm_get_wakeup_source(XMEDIA_NULL) != XMEDIA_ERRCODE_NULL_PTR) {
        printf("xmedia_pm_get_wakeup_source err1\n");
        return XMEDIA_FAILURE;
    }
    if (xmedia_pm_get_attr(XMEDIA_NULL) != XMEDIA_ERRCODE_NULL_PTR) {
        printf("xmedia_pm_get_attr err1\n");
        return XMEDIA_FAILURE;
    }
    if (xmedia_pm_set_attr(XMEDIA_NULL) != XMEDIA_ERRCODE_NULL_PTR) {
        printf("xmedia_pm_set_attr err1\n");
        return XMEDIA_FAILURE;
    }

    param.button_attr.button_adj_enable = 0;
    param.rtc_attr.rtc_enable = 1;
    param.wakeup_attr.wakeup_enable = 0;
    param.wakeup_attr.wakeup_polarity = PMC_PWR_MAX;
    param.startup_enable = 0;
    if (xmedia_pm_set_attr(&param) != XMEDIA_ERRCODE_INVALID_PARAM) {
        printf("xmedia_pm_set_attr err2\n");
        return XMEDIA_FAILURE;
    }

    xmedia_pm_deinit();

    if (xmedia_pm_get_attr(&param) != XMEDIA_ERRCODE_NOT_INIT) {
        printf("xmedia_pm_get_attr err2\n");
        return XMEDIA_FAILURE;
    }

    xmedia_pm_init();

    printf("err_test success\n");

    return XMEDIA_SUCCESS;
}

static xmedia_s32 get_wakeup_source(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_pm_wakeup_source type = PM_WKMODE_MAX;

    ret = xmedia_pm_get_wakeup_source(&type);
    if (ret != XMEDIA_SUCCESS) {
        printf("get_wakeup_type failed, 0x%08x !\n", ret);
        return ret;
    }
    printf("wakeup source:0->WAKEUP,1->STARTUP,2->BUTTON,3->rtc,now is %d\n",type);

    return XMEDIA_SUCCESS;
}

#define AOV_PERIOD 1000 //ms
xmedia_pm_attr pm_wakeup_src = {
    .wakeup_attr = {
        .wakeup_enable = 0,//1,
        .wakeup_polarity = PMC_PWR_FALLING_EDGE,
    },
    .rtc_attr = {
        .rtc_enable = 1,
        .rtc_timeout = AOV_PERIOD / 10,
    },
    .button_enable = 1,
    .startup_enable = 1,
    .button_attr = {
        .button_adj_enable = 0,
        .button_adj_time = 0,
    },
};

#define DEFAULT_TEST_COUNT        1000000
int test_count = DEFAULT_TEST_COUNT;
static xmedia_s32 aov_test(void)
{
    int count = 0;
    int cycle;

    cycle = test_count;
    while(cycle--) {
        if (xmedia_pm_set_attr(&pm_wakeup_src) != XMEDIA_SUCCESS) {
            printf("xmedia_pm_set_attr err2\n");
            return XMEDIA_FAILURE;
        }
        count++;
        printf("test count:%d\n", count);
        system("echo mem > /sys/power/state");
    }
    return XMEDIA_SUCCESS;
}

static pm_func_map g_setting_functions[] = {
    { "attr",         set_attr },
    { "err_test",      err_test},
    { "aov_test",       aov_test},
};

static pm_func_map g_getting_functions[] = {
    { "wakeup_source",      get_wakeup_source },
    { "attr",         get_attr},
};

xmedia_void show_usage_info(xmedia_void)
{
    printf("usage: sample_pm [-s set] [-g get].\n");
    printf("command as follows:\n");
    printf("sample_pm -h    -- show usage info.\n");
    printf("sample_pm -s attr        -- configure all_attr.\n");
    printf("sample_pm -s err_test        -- err test.\n");
    printf("sample_pm -s aov_test 10000       -- 10000 cycle aov str wakeup test.\n");
    printf("sample_pm -g wakeup_source     -- get wakeup source.\n");
    printf("sample_pm -g attr        -- get all attr value.\n");

    return;
}

xmedia_s32 main(xmedia_s32 argc, xmedia_char *argv[])
{
    xmedia_s32 ret, result;
    xmedia_u8 i;

    ret = xmedia_pm_init();
    if (ret) {
        printf("Fail to open pm dev!");
        exit(-1);
    }

    if (argc == 4) {
        test_count = (unsigned int) atoi(argv[3]);
    }
    result = getopt(argc, argv, "s:h:g:");
    switch (result) {
        case 's' :
            for (i = 0; i < sizeof(g_setting_functions) / sizeof(g_setting_functions[0]); i++) {
                if (!strcmp(g_setting_functions[i].cmd, optarg)) {
                    ret = g_setting_functions[i].f_process();
                    xmedia_pm_deinit();
                    return ret;
                }
            }
            break;
        case 'g':
            for (i = 0; i < sizeof(g_getting_functions) / sizeof(g_getting_functions[0]); i++) {
                if (!strcmp(g_getting_functions[i].cmd, optarg)) {
                    ret = g_getting_functions[i].f_process();
                    xmedia_pm_deinit();
                    return ret;
                }
            }
            break;
       default:
           show_usage_info();
            break;
    }
    xmedia_pm_deinit();
    return 0;
}

