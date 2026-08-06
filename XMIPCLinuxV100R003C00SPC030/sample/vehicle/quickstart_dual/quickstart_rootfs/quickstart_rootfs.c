#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

#include "sample_comm.h"
#include "sample_comm_sys.h"

xmedia_void quickstart_media_start(xmedia_void)
{
    //system("killall -15 sample_quickstart");

    return;
}

xmedia_s32 main(xmedia_void)
{
    quickstart_media_start();
    return 0;
}
