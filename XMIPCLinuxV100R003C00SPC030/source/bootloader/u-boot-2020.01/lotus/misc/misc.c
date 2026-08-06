#include <common.h>

unsigned long ticks2usec(unsigned long  ticks)
{
        ulong tbclk = get_tbclk();

        tbclk /= 1000000;
        ticks /= tbclk;
        return ((ulong)ticks);
}

