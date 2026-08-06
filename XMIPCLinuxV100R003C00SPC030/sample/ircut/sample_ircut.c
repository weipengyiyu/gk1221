/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>

#include "sample_comm.h"
#include "sample_comm_ircut.h"

xmedia_void sample_ircut_usage(xmedia_char* args)
{
    printf("Usage : %s videv status\n", args);
    printf("status:\n");
    printf("\t  0: ir -->  normal.\n");
    printf("\t  1) normal --> ir.\n");
    return;
}

int main(int argc,char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 vi_dev = 0;
    xmedia_s32 status = 0;

    if (argc < 3) {
        sample_ircut_usage(argv[0]);
        return 0;
    }

    vi_dev = atoi(argv[1]);
    status = !!atoi(argv[2]);

    if (status == 0) {
        ret = sample_comm_ircut_set_status_normal(vi_dev);
        if (ret == XMEDIA_SUCCESS) {
            printf("vi dev:%d ircut switch to normal success .\n",vi_dev);
        } else {
            printf("vi dev:%d ircut switch to normal failed .\n",vi_dev);
        }
    } else {
        ret = sample_comm_ircut_set_status_ir(vi_dev);
        if (ret == XMEDIA_SUCCESS) {
            printf("vi dev:%d ircut switch to ir success .\n",vi_dev);
        } else {
            printf("vi dev:%d ircut switch to ir failed .\n",vi_dev);
        }
    }

    return 0;
}



