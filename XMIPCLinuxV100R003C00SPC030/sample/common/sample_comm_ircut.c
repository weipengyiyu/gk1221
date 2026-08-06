
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/mman.h>
#include "sample_comm_ircut.h"

static xmedia_s32  g_mem_dev = 0;

static xmedia_s32 sample_comm_ircut_memopen(xmedia_void)
{
    if (g_mem_dev <= 0) {
        g_mem_dev = open ("/dev/mem", O_CREAT | O_RDWR | O_SYNC);
        if (g_mem_dev <= 0) {
            return XMEDIA_FAILURE;
        }
    }
    return XMEDIA_SUCCESS;
}

static xmedia_void sample_comm_ircut_memclose(xmedia_void)
{
    if (g_mem_dev > 0) {
        close(g_mem_dev);
        g_mem_dev = 0;
    }
}

static xmedia_void* sample_comm_ircut_memmap(xmedia_u32 phy_addr, xmedia_u32 size)
{
    xmedia_u32 diff;
    xmedia_u32 page_phy;
    xmedia_u32 page_size;
    xmedia_u8* page_addr;

    page_phy = phy_addr & 0xfffff000;
    diff = phy_addr - page_phy;

    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;
    page_addr = mmap((void *)0, page_size, PROT_READ|PROT_WRITE, MAP_SHARED, g_mem_dev, page_phy);
    if (MAP_FAILED == page_addr) {
        perror("mmap error\n");
        return NULL;
    }

    return (xmedia_void *) (page_addr + diff);
}

static xmedia_s32 sample_comm_ircut_memunmap(xmedia_void* vir_addr, xmedia_u32 size)
{
    xmedia_u32 page_addr;
    xmedia_u32 page_size;
    xmedia_u32 diff;

    page_addr = (((xmedia_u32)vir_addr) & 0xfffff000);
    diff      = (xmedia_u32)vir_addr - page_addr;
    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;

    return munmap((xmedia_void*)page_addr, page_size);
}

static xmedia_void sample_comm_ircut_set_reg(xmedia_u32 addr,xmedia_u32 value)
{
    xmedia_u32 *port_vir_addr;
    port_vir_addr  = sample_comm_ircut_memmap(addr,sizeof(value));
    *port_vir_addr = value;
    sample_comm_ircut_memunmap(port_vir_addr,sizeof(value));
}

xmedia_s32 sample_comm_ircut_set_status_ir(xmedia_s32 vi_dev)
{
    xmedia_s32 ret = 0;

    if (vi_dev >= VI_MAX_DEV_NUM) {
        return XMEDIA_FAILURE;
    }

    ret = sample_comm_ircut_memopen();
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    if ((vi_dev == 0) || (vi_dev == 1)) {
        //pin_mux-- GPIO2_0,GPIO2_1
        sample_comm_ircut_set_reg(0x112C00BC,0x1400);
        sample_comm_ircut_set_reg(0x112C00C0,0x1400);

        //dir
        sample_comm_ircut_set_reg(0x120B2400,0x03);

        //data
        sample_comm_ircut_set_reg(0x120B200C,0x01);
    } else if ((vi_dev == 2) || (vi_dev == 3)) {
        //pin_mux-- GPIO5_0,GPIO5_1
        sample_comm_ircut_set_reg(0x112C00C8,0x1400);
        sample_comm_ircut_set_reg(0x112C00CC,0x1400);

        //dir
        sample_comm_ircut_set_reg(0x120B5400,0x03);

        //data
        sample_comm_ircut_set_reg(0x120B500C,0x01);
    }

    sample_comm_ircut_memclose();
    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_ircut_set_status_normal(xmedia_s32 vi_dev)
{
    xmedia_s32 ret = 0;

    if (vi_dev >= VI_MAX_DEV_NUM) {
        return XMEDIA_FAILURE;
    }

    ret = sample_comm_ircut_memopen();
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    if ((vi_dev == 0) || (vi_dev == 1)) {
        //pin_mux-- GPIO2_0,GPIO2_1
        sample_comm_ircut_set_reg(0x112C00BC,0x1400);
        sample_comm_ircut_set_reg(0x112C00C0,0x1400);

        //dir
        sample_comm_ircut_set_reg(0x120B2400,0x03);

        //data
        sample_comm_ircut_set_reg(0x120B200C,0x02);
    } else if ((vi_dev == 2) || (vi_dev == 3)) {
        //pin_mux-- GPIO5_0,GPIO5_1
        sample_comm_ircut_set_reg(0x112C00C8,0x1400);
        sample_comm_ircut_set_reg(0x112C00CC,0x1400);

        //dir
        sample_comm_ircut_set_reg(0x120B5400,0x03);

        //data
        sample_comm_ircut_set_reg(0x120B500C,0x02);
    }

    sample_comm_ircut_memclose();
    return XMEDIA_SUCCESS;
}



