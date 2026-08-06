#include <stdio.h>
#include "mux_demux.h"

extern JM_AVMuxDemux_S mp4_mux;
extern JM_AVMuxDemux_S mp4_demux;
// extern JM_AVMuxDemux_S avi_mux;
// extern JM_AVMuxDemux_S avi_demux;

static const JM_AVMuxDemux_S * const muxdemux_list[] = {
    &mp4_mux,
    &mp4_demux,
    // &avi_mux,
    // &avi_demux,
    NULL };

JM_AVMuxDemux_S *JM_AVMuxdemux_find(JM_AVMuxDemux_ID_E id)
{
    const JM_AVMuxDemux_S *temp = NULL;
    int i = 0;
    while (NULL != (temp = muxdemux_list[i++])) 
    {
        if (temp->id == id)
        {
            break;
        }
    }

    return (JM_AVMuxDemux_S *)temp;
}