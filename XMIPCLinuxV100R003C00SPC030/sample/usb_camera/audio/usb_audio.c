#include <stdio.h>

#include "uac.h"
#include "uac_log.h"

static uac_t* g_uac_dev = NULL;

int usb_audio_init(void)
{
     g_uac_dev = get_uac();
     if (!g_uac_dev) {
        uac_loge("Get uac device failed.\n");
        return -1;
    }

    if (g_uac_dev && g_uac_dev->init) {
        g_uac_dev->init();
    } else {
        uac_loge("Not found uac init().\n");
        return -1;
    }

    if (g_uac_dev && g_uac_dev->open) {
        g_uac_dev->open();
    } else {
        uac_loge("Not found uac open().\n");
        return -1;
    }

    return 0;
}

int usb_audio_deinit(void)
{
    if (g_uac_dev && g_uac_dev->close) {
        g_uac_dev->close();
    } else {
        uac_loge("Not found uac close().\n");
        return -1;
    }

    if (g_uac_dev && g_uac_dev->deinit) {
        g_uac_dev->deinit();
    } else {
        uac_loge("Not found uac deinit().\n");
        return -1;
    }

    g_uac_dev = NULL;

    return 0;
}

int usb_audio_start(void)
{

    if (g_uac_dev && g_uac_dev->run) {
        g_uac_dev->run();
    } else {
        uac_loge("Not found uac run().\n");
        return -1;
    }

    return 0;
}

int usb_audio_stop(void)
{
    if (g_uac_dev && g_uac_dev->stop) {
        g_uac_dev->stop();
    } else {
        uac_loge("Not found uac stop().\n");
        return -1;
    }

    return 0;
}

