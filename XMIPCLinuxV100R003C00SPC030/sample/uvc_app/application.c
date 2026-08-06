/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#include "app_log.h"

#include "camera.h"
#include "frame_cache.h"
#include "config_svc.h"

unsigned int g_bulk = 1;
unsigned int g_uvc = 1;
unsigned int g_uac = 1;

volatile sig_atomic_t g_need_quit_flag = 0;

static void sample_uvc_usage(char *process)
{
    app_logt("Usage : %s <param>\n", process);
    app_logt("param:\n");
    app_logt("\t -h        --for help.\n");
    app_logt("\t -bulkmode --use bulkmode.\n");

    return;
}

void sample_uvc_handle_signal(int signo)
{
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGINT || signo == SIGTERM) {
        g_need_quit_flag = 1;
    }
}

static int create_cache(void)
{
    if (create_uvc_cache() != 0) {
        return -1;
    }

    if (create_uac_cache() != 0) {
        destroy_uvc_cache();
        return -1;
    }

    return 0;
}

static void destroy_cache(void)
{
    destroy_uvc_cache();
    destroy_uac_cache();

    return;
}

static int run_camera(void)
{
    if (get_camera()->init() != 0) {
        return -1;
    }

    if (get_camera()->open() != 0) {
        get_camera()->deinit();

        return -1;
    }

    if (get_camera()->run() != 0) {
        get_camera()->close();
        get_camera()->deinit();

        return -1;
    }

    return 0;
}

void stop_camera(void)
{
    get_camera()->stop();
    get_camera()->close();
    get_camera()->deinit();

    return;
}

int main(int argc, char *argv[])
{
    int i = argc;

    app_logt("\n@@@@@ UVC App Sample @@@@@\n\n");

    while (i > 1) {
        if (strcmp(argv[i-1], "-bulkmode") == 0) {
            g_bulk = 1;
        }

        if (strcmp(argv[i-1], "-h") == 0) {
            sample_uvc_usage(argv[0]);
        }

        i--;
    }

    signal(SIGINT, sample_uvc_handle_signal);
    signal(SIGTERM, sample_uvc_handle_signal);

    if (create_config_svc("./uvc_app.conf") != 0) {
        goto EXIT0;
    }

    if (create_cache() != 0) {
        goto EXIT1;
    }

    if (run_camera() != 0) {
        goto EXIT2;
    }

    while(!g_need_quit_flag) {
        sleep(2);
    }

EXIT2:
    stop_camera();
    destroy_cache();

EXIT1:
    release_cofnig_svc();

EXIT0:
    app_logt("uvc_app exit!\n");

    return 0;
}
