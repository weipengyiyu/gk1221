#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

#include "quickstart_comm.h"

static xmedia_s32 g_rootfs_exit_flag = 0;

static xmedia_void quickstart_rootfs_signal_handle(xmedia_s32 signo)
{
    signal(SIGTERM, SIG_IGN);

    if (signo == SIGTERM) {
        g_rootfs_exit_flag = 1;
    }
}

xmedia_void quickstart_rootfs_start(xmedia_void)
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_s32 venc_chn[2] = {0,1};

    ret = xmedia_venc_init();
    if (ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("xmedia_venc_init fail");
        goto error0;
    }

    ret = quickstart_comm_venc_start_get_stream(venc_chn, 2);
    if (XMEDIA_SUCCESS != ret) {
        MEDIA_PRT("media init fail \n");
        goto error1;
    }

    MEDIA_PRT("----press killall -15 quickstart_rootfs to exit!----\n");\

    while (1) {
        if (g_rootfs_exit_flag) {
            MEDIA_PRT("quickstart rootfs exit\n");
            break;
        }

        usleep(100 * 1000);
    }

    (xmedia_void)quickstart_comm_venc_stop_get_stream();

error1:
    (xmedia_void)xmedia_venc_exit();

error0:
    MEDIA_PRT("----quickstart_rootfs to exit!----\n");\
    system("killall -15 sample_quickstart");

    return;
}

xmedia_s32 main(xmedia_void)
{
    signal(SIGTERM, quickstart_rootfs_signal_handle);

    quickstart_rootfs_start();

    return 0;
}
