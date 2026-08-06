#include "stdio.h"
#include "xmedia_type.h"
#include "xmedia_vi.h"
#include "defines.h"
#include "hal_vi.h"

/*
 * 系统控制寄存器，MISC_CTRL81
 * BIT [0] :
 * 0:MIPI_RX_PHY1连接MIPI_2L_RX0控制器
 * 1:MIPI_RX_PHY1连接MIPI_4L_RX0控制器
 * BIT [1] :
 * 0:MIPI_RX_PHY3连接MIPI_2L_RX1控制器
 * 1:MIPI_RX_PHY3连接MIPI_4L_RX1控制器
 * */
#define MIPI_MISC_CTRL                 0x12028900
#define VIPROC_EXTERNAL_TIMING_EN_ADDR 0x12028960

#define CRG_REGS_ADDR                  0x12010000

#define VICAP_IRQ_NUM                  89
#define VIPROC0_IRQ_NUM                86

#define VI_MAX_DEV_NUM                 5
#define VI_RESET_WAIT_CNT              100

#define VALUE_BETWEEN(x, min, max) (((x) >= (min)) && ((x) <= (max)))

#define MIPI_PHY_MAX_DATA_RATE     2500
#define MIPI_PHY_MAX_TIMER_HS_NUM  (MIPI_PHY_MAX_DATA_RATE / 100 + 1)

volatile xmedia_u32 g_vicap_all_reg[VICAP_IP_NUM] = { 0x11000000 };
volatile xmedia_u32 g_viproc_all_reg[VIPROC_IP_NUM] = { 0x11200000 };
STAGE1_GLOBAL volatile xmedia_u32 g_mipi_rx_reg[VI_MIPI_RX_NUM] = { 0x10fe0000, 0x11010000, 0x10ff0000, 0x11020000 };
STAGE1_GLOBAL volatile xmedia_u32 g_mipi_phy_reg_addr[VI_MIPI_RX_NUM] = { 0x11030000, 0x11040000, 0x11050000, 0x11060000 };

STAGE1_GLOBAL xmedia_u32 g_vi_mipi_phy_timer_hs[MIPI_PHY_MAX_TIMER_HS_NUM][2] = {
    { 0, 0xb },  { 0, 9 },    { 0, 5 },    { 1, 4 },    { 3, 3 },    { 4, 3 },    { 5, 2 },    { 6, 2 },   { 7, 1 },
    { 8, 1 },    { 9, 1 },    { 0xa, 1 },  { 0xb, 1 },  { 0xb, 1 },  { 0xc, 1 },  { 0xd, 1 },  { 0xe, 1 }, { 0xf, 1 },
    { 0x10, 1 }, { 0x11, 1 }, { 0x12, 1 }, { 0x13, 1 }, { 0x13, 1 }, { 0x14, 1 }, { 0x15, 1 }, { 0x16, 1 }
};

STAGE1_FUNC static xmedia_u32 vi_read_reg(volatile xmedia_uintptr_t addr)
{
    return *(volatile xmedia_u32 *)(addr);
}

STAGE1_FUNC static xmedia_void vi_write_reg(volatile xmedia_uintptr_t addr, xmedia_u32 val)
{
    *(volatile xmedia_u32 *)(addr) = val;
}

STAGE1_FUNC xmedia_void vi_reg_write_bit(xmedia_u32 addr, xmedia_u32 value, xmedia_u32 offset)
{
    xmedia_u32 t, mask;

    mask = 1 << offset;
    t = vi_read_reg(addr);
    t &= ~mask;
    t |= (value << offset) & mask;
    vi_write_reg(addr, t);
}

STAGE1_FUNC xmedia_void vi_reg_write_32(xmedia_u32 addr, xmedia_u32 value, xmedia_u32 mask)
{
    xmedia_u32 t;

    t = vi_read_reg(addr);
    t &= ~mask;
    t |= value & mask;
    vi_write_reg(addr, t);
}

static xmedia_s32 vi_dev_reset(xmedia_s32 dev, xmedia_bool reset)
{
    xmedia_bool reset_state = 0;
    xmedia_u32 wait_cnt = 0;
    xmedia_u32 reg;

    vi_reg_write_bit(CRG_REGS_ADDR + 0xf4, reset, 4 + dev); // 4 : pt0 offset

    reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
    reset_state = (reg & (0x1 << (8 + dev))) >> (8 + dev); // bit[8:12]: pt0-pt4 reset state

    while (reset_state != reset) {
        sleep_us(1);
        wait_cnt++;
        reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
        reset_state = (reg & (0x1 << (8 + dev))) >> (8 + dev); // bit[8:12]: pt0-pt4 reset state
        if (reset_state != reset && wait_cnt > VI_RESET_WAIT_CNT) {
            puts("dev reset err\n");
            return -1;
        }
    }

    return 0;
}

static xmedia_s32 vi_vicap_fe_reset(xmedia_s32 fe_id, xmedia_bool reset)
{
    xmedia_bool reset_state = 0;
    xmedia_u32 reg;
    xmedia_u32 wait_cnt = 0;

    vi_reg_write_bit(CRG_REGS_ADDR + 0xf4, reset, 9 + fe_id); // 9 : fe0 offset

    reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
    reset_state = (reg & (0x1 << (13 + fe_id))) >> (13 + fe_id); // bit[13:20]: fe0-fe7 reset state

    while (reset_state != reset) {
        sleep_us(1);
        wait_cnt++;
        reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
        reset_state = (reg & (0x1 << (13 + fe_id))) >> (13 + fe_id); // bit[13:20]: fe0-fe7 reset state
        if (reset_state != reset && wait_cnt > VI_RESET_WAIT_CNT) {
            puts("vicap reset failed\n");
            return -1;
        }
    }

    return 0;
}

static xmedia_s32 vi_viproc_reset_set(xmedia_u32 proc_id, xmedia_bool reset)
{
    xmedia_bool reset_state = 0;
    xmedia_u32 wait_cnt = 0;
    xmedia_u32 reg;

    vi_reg_write_bit(CRG_REGS_ADDR + 0xfc, reset, 4); // 4 : viproc reset offset

    reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
    reset_state = (reg & 0x80) >> 7; // bit[7]: viproc reset state

    while (reset_state != reset) {
        sleep_us(1);
        wait_cnt++;
        reg = vi_read_reg(CRG_REGS_ADDR + 0x1e4);
        reset_state = (reg & 0x80) >> 7; // bit[7]: viproc reset state
        if (reset_state != reset && wait_cnt > VI_RESET_WAIT_CNT) {
            puts("viproc reset failed\n");
            return -1;
        }
    }

    return 0;
}

static xmedia_s32 vi_vicap_clk_reset_init(xmedia_u32 cap_id)
{
    xmedia_s32 dev;
    xmedia_s32 fe;

    vi_reg_write_bit(CRG_REGS_ADDR + 0xf4, 1, 0); // enable vicap clk

    sleep_us(5); //等待时钟稳定

    for (dev = 0; dev < VI_MAX_DEV_NUM; dev++) {
        if (vi_dev_reset(dev, XMEDIA_TRUE) != 0) {
            return -1;
        }
    }

    for (fe = 0; fe < VI_MAX_PHY_PIPE_NUM; fe++) {
        if (vi_vicap_fe_reset(fe, XMEDIA_TRUE) != 0) {
            return -1;
        }
    }

    for (dev = 0; dev < VI_MAX_DEV_NUM; dev++) {
        if (vi_dev_reset(dev, XMEDIA_FALSE) != 0) {
            return -1;
        }
    }

    for (fe = 0; fe < VI_MAX_PHY_PIPE_NUM; fe++) {
        if (vi_vicap_fe_reset(fe, XMEDIA_FALSE) != 0) {
            return -1;
        }
    }

    return 0;
}

static xmedia_void vi_vicap_clk_reset_deinit(xmedia_u32 cap_id)
{
    xmedia_s32 dev;
    xmedia_s32 fe;

    for (dev = 0; dev < VI_MAX_DEV_NUM; dev++) {
        vi_dev_reset(dev, XMEDIA_TRUE);
    }

    for (fe = 0; fe < VI_MAX_PHY_PIPE_NUM; fe++) {
        vi_vicap_fe_reset(fe, XMEDIA_TRUE);
    }

    vi_reg_write_bit(CRG_REGS_ADDR + 0xf4, 0, 0);
}

static xmedia_s32 vi_viproc_clk_reset_init(xmedia_u32 proc_id)
{
    vi_reg_write_bit(CRG_REGS_ADDR + 0xfc, 1, 0);

    sleep_us(5); //等待时钟稳定

    if (vi_viproc_reset_set(proc_id, XMEDIA_TRUE) != 0) {
        puts("viproc clk reset true failed\n");
        return -1;
    }

    if (vi_viproc_reset_set(proc_id, XMEDIA_FALSE) != 0) {
        puts("viproc clk reset false failed\n");
        return -1;
    }

    return 0;
}

static xmedia_void vi_viproc_clk_reset_deinit(xmedia_u32 proc_id)
{
    vi_viproc_reset_set(proc_id, XMEDIA_TRUE);
    vi_reg_write_bit(CRG_REGS_ADDR + 0xfc, 0, 0);
}

STAGE1_FUNC static xmedia_void mipi_rx_set_misc_sel(xmedia_s32 dev_id, xmedia_vi_mipi_lane_divide_mode mipi_lane_num)
{
    volatile xmedia_u32 mipi_misc_reg = MIPI_MISC_CTRL;

    if (mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE) {
        if (dev_id == 0) {
            vi_reg_write_bit(mipi_misc_reg, 1, 0);
        } else {
            vi_reg_write_bit(mipi_misc_reg, 1, 1);
        }
    } else {
        if (dev_id == 0 || dev_id == 1) {
            vi_reg_write_bit(mipi_misc_reg, 0, 0);
        } else {
            vi_reg_write_bit(mipi_misc_reg, 0, 1);
        }
    }
}

STAGE1_FUNC static xmedia_void mipi_rx_phy_init(xmedia_s32 dev_id, xmedia_u32 mipi_rate, xmedia_bool is_related_2lane)
{
    xmedia_u32 i;
    mipi_phy_lane_ctrl lane_ctrl = { 0 };
    xmedia_u32 mipi_phy_addr = g_mipi_phy_reg_addr[dev_id];

    vi_write_reg(mipi_phy_addr + 0x100, 0); // timer_init_slv_reg

    if (mipi_rate == 0) {
        vi_write_reg(mipi_phy_addr + 0x108, 0); // timer_hs_delay_reg
        vi_write_reg(mipi_phy_addr + 0x130, 0xb); // timer_detect_hs_idle_reg
    } else {
        // 关闭自适应
        vi_write_reg(mipi_phy_addr + 0xa0c, 0x0);
        vi_write_reg(mipi_phy_addr + 0x120c, 0x0);
        vi_write_reg(mipi_phy_addr + 0x1a0c, 0x0);

        // 四舍五入：1440M按1400M配置，1550M按1600M配置
        if (VALUE_BETWEEN(mipi_rate, 0, 80)) {
            i = 0;
        } else if (VALUE_BETWEEN(mipi_rate % 100, 0, 49)) {
            i = mipi_rate / 100;
        } else { // mipi_phy_config->mipi_rate % 100 >= 50
            i = mipi_rate / 100 + 1;
        }

        vi_write_reg(mipi_phy_addr + 0x108, g_vi_mipi_phy_timer_hs[i][0]);
        vi_write_reg(mipi_phy_addr + 0x130, g_vi_mipi_phy_timer_hs[i][1]);
    }

    // eq
    vi_write_reg(mipi_phy_addr + 0x804, 0x7e);
    vi_write_reg(mipi_phy_addr + 0x1004, 0x7e);
    vi_write_reg(mipi_phy_addr + 0x1804, 0x7e);

    // r_dphy_delay force
    vi_write_reg(mipi_phy_addr + 0x900, 0x40330000);
    vi_write_reg(mipi_phy_addr + 0x1100, 0x40330000);
    vi_write_reg(mipi_phy_addr + 0x1900, 0x40330000);

    lane_ctrl.bits.pma_en = 1;
    lane_ctrl.bits.r_dphy_clk_lane_en = 0x4;

    if (dev_id == 0 || dev_id == 2) {
        lane_ctrl.bits.r_dphy_lane_group = 0;
        lane_ctrl.bits.r_dphy_lane_en = 0x7;
    }

    if (dev_id != 0 && dev_id != 2) {
        if (is_related_2lane == XMEDIA_TRUE) {
            lane_ctrl.bits.r_dphy_lane_group = 0;
            lane_ctrl.bits.r_dphy_lane_en = 0x3;
            lane_ctrl.bits.r_dphy_clk_lane_en = 0x0;
            lane_ctrl.bits.r_dphy_skew_grp_clk_src = 0x1;
        } else {
            lane_ctrl.bits.r_dphy_lane_group = 0x7;
            lane_ctrl.bits.r_dphy_lane_en = 0x7;
        }
    }

    vi_write_reg(mipi_phy_addr, lane_ctrl.u32);

    // ido
    vi_write_reg(mipi_phy_addr + 0xa04, 0x158);
    vi_write_reg(mipi_phy_addr + 0x1204, 0x158);
    vi_write_reg(mipi_phy_addr + 0x1a04, 0x158);
}

STAGE1_GLOBAL static xmedia_u32 ret_mipi_date_type[8] = {0x2a,0x2b,0x2c,0x2d,0x2e,0x18,0x1a,0x1e};

STAGE1_FUNC xmedia_u32 mipi_rx_get_data_type(xmedia_intf_mipi_csi_data_type data_type)
{
    switch (data_type) {
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_8BIT:
            return ret_mipi_date_type[0];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_10BIT:
            return ret_mipi_date_type[1];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_12BIT:
            return ret_mipi_date_type[2];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_14BIT:
            return ret_mipi_date_type[3];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_RAW_16BIT:
            return ret_mipi_date_type[4];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_YUV420_8BIT:
            return ret_mipi_date_type[5];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_YUV420_LEGACY_8BIT:
            return ret_mipi_date_type[6];
        case XMEDIA_INTF_MIPI_CSI_DATA_TYPE_YUV422_8BIT:
            return ret_mipi_date_type[7];
        default:
            return 0;
    }
}

STAGE1_FUNC xmedia_void mipi_rx_set_ipi_reg(xmedia_s32 dev_id, xmedia_intf_mipi_csi_data_type data_type)
{
    volatile unsigned int mipi_rx_addr = g_mipi_rx_reg[dev_id];
    xmedia_u32 ipi_data_type;

    vi_reg_write_bit(mipi_rx_addr + 0x80, 1, 24); // ipi enable
    vi_reg_write_bit(mipi_rx_addr + 0x80, 1, 16); // ipi_cut_through
    vi_reg_write_bit(mipi_rx_addr + 0x80, 1, 8); // ipi_color_com

    vi_reg_write_32(mipi_rx_addr + 0x84, 0, 0x3); // ipi vc id

    ipi_data_type = mipi_rx_get_data_type(data_type);
    vi_reg_write_32(mipi_rx_addr + 0x88, ipi_data_type, 0x3f); // ipi data type
    vi_reg_write_bit(mipi_rx_addr + 0x88, 1, 8); // embedded_data[A]

    vi_reg_write_bit(mipi_rx_addr + 0x8c, 1, 8); // ipi mem auto flush
    vi_reg_write_32(mipi_rx_addr + 0x90, 0xa, 0xfff); // hsa
    vi_reg_write_32(mipi_rx_addr + 0x94, 0xa, 0xfff); // hbp
    vi_reg_write_32(mipi_rx_addr + 0x98, 0xa, 0xfff); // hsd

    vi_reg_write_32(mipi_rx_addr + 0x9c, 0x898, 0x7fff); // hline_time
    vi_reg_write_bit(mipi_rx_addr + 0xa0, 1, 0); // soft reset

    vi_write_reg(mipi_rx_addr + 0xac, 0x17f0000); // advanced feature
}

xmedia_u32 vi_get_bit_width(xmedia_video_data_width data_width)
{
    xmedia_u32 bit_width;

    switch (data_width) {
        case XMEDIA_VIDEO_DATA_WIDTH_8:
            bit_width = 8;
            break;

        case XMEDIA_VIDEO_DATA_WIDTH_10:
            bit_width = 10;
            break;

        case XMEDIA_VIDEO_DATA_WIDTH_12:
            bit_width = 12;
            break;

        case XMEDIA_VIDEO_DATA_WIDTH_14:
            bit_width = 14;
            break;

        case XMEDIA_VIDEO_DATA_WIDTH_16:
            bit_width = 16;
            break;

        default:
            bit_width = 16;
            break;
    }

    return bit_width;
}

xmedia_void hal_vi_vicap_reg_newer(xmedia_s32 fe_id)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000 + 0x48), 1, 0);
}

xmedia_void hal_vi_vicap_online_config(xmedia_s32 fe_id, xmedia_vi_pipe_config *pipe_config)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];
    xmedia_u32 bit_width;

    // input_size
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x4), pipe_config->width, 0x3fff);
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x4), pipe_config->height << 16, 0x3fff << 16);

    // bit_width
    bit_width = vi_get_bit_width(pipe_config->bit_width);
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x28), bit_width << 16, 0x3f << 16);

    // output_size
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x2c), pipe_config->width, 0x3fff);
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x2c), pipe_config->height << 16, 0x3fff << 16);

    // vicap reg newer
    hal_vi_vicap_reg_newer(fe_id);

    // todo offline set_output_memory
    if (pipe_config->vi_work_mode == 1) {
    }
}

xmedia_u32 hal_vi_vicap_get_top_int_status(xmedia_u32 vicap_id)
{
    xmedia_u32 top_int_status;
    xmedia_u32 vicap_addr = g_vicap_all_reg[vicap_id];

    top_int_status = vi_read_reg(vicap_addr + 0x10);

    return top_int_status;
}

xmedia_u32 hal_vi_vicap_get_top_int_mask(xmedia_u32 vicap_id)
{
    xmedia_u32 top_int_mask;
    xmedia_u32 vicap_addr = g_vicap_all_reg[vicap_id];

    top_int_mask = vi_read_reg(vicap_addr + 0x14);

    return top_int_mask;
}

xmedia_u32 hal_vi_vicap_get_chn_int_status(xmedia_s32 fe_id)
{
    xmedia_u32 irq_status;
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    irq_status = vi_read_reg(vicap_addr + ((fe_id + 6) * 0x1000 + 0x40));
    return irq_status;
}

xmedia_void hal_vi_vicap_clear_int(xmedia_s32 fe_id, xmedia_u32 mask)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    vi_write_reg(vicap_addr + ((fe_id + 6) * 0x1000 + 0x40), mask); // clear int
}
xmedia_s32 hal_vi_get_vicap_irq_num(xmedia_u32 vicap_id)
{
    return VICAP_IRQ_NUM;
}

xmedia_s32 hal_vi_get_viproc_irq_num(xmedia_u32 viproc_id)
{
    return VIPROC0_IRQ_NUM;
}

xmedia_u32 hal_viproc_get_reg_public_int_status(xmedia_u32 viproc_id)
{
    xmedia_u32 int_status;
    xmedia_u32 viproc_addr = g_viproc_all_reg[viproc_id];

    int_status = vi_read_reg(viproc_addr + 0x50);
    return int_status;
}

xmedia_u32 hal_viproc_get_reg_public_int_mask(xmedia_u32 viproc_id)
{
    xmedia_u32 int_mask;
    xmedia_u32 viproc_addr = g_viproc_all_reg[viproc_id];

    int_mask = vi_read_reg(viproc_addr + 0x34);
    return int_mask;
}

xmedia_u32 hal_viproc_common_get_reg_early_mask(xmedia_u32 viproc_id)
{
    xmedia_u32 int_mask;
    xmedia_u32 viproc_addr = g_viproc_all_reg[viproc_id];

    int_mask = vi_read_reg(viproc_addr + 0x2c8);
    return int_mask;
}

xmedia_void hal_viproc_clr_reg_int(xmedia_u32 viproc_id, xmedia_u32 mask)
{
    xmedia_u32 viproc_addr = g_viproc_all_reg[viproc_id];

    vi_write_reg(viproc_addr + 0x50, mask);
}

STAGE1_FUNC xmedia_void hal_mipi_init(xmedia_void)
{
    vi_reg_write_32(CRG_REGS_ADDR + 0xa0, 0, 0x3);
}

STAGE1_FUNC xmedia_s32 hal_mipi_enable(xmedia_s32 dev, xmedia_vi_dev_config *dev_config)
{
    xmedia_u32 mipi_lane_num = 0;
    xmedia_u32 mipi_rx_addr = g_mipi_rx_reg[dev];
    xmedia_u32 sys_config_addr = CRG_REGS_ADDR + 0xf8;

    // mipi_rx mipi_phy clk enable
    vi_reg_write_bit(sys_config_addr, 1, dev); // enable mipi_rx clk
    vi_reg_write_bit(sys_config_addr, 1, 9 + dev); // enable mipi_rx phy clk
    if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE) {
        vi_reg_write_bit(sys_config_addr, 1, 9 + dev + 1);
    }

    // 延时5 us，等待时钟稳定
    sleep_us(5);

    // mipi_rx复位
    vi_reg_write_bit(mipi_rx_addr + 0x8, 0, 0);

    // 延时5us
    sleep_us(5);
    vi_reg_write_bit(mipi_rx_addr + 0x8, 1, 0);

    if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_1_LANE) {
        mipi_lane_num = 0x0;
    } else if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_2_LANE) {
        mipi_lane_num = 0x1;
    } else if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE) {
        mipi_lane_num = 0x3;
    } else {
        // mipi_lane错误参数
        puts("vi mipi lane is invalid\n");
    }

    vi_reg_write_32(mipi_rx_addr + 0x4, mipi_lane_num, 0x7); // mipi_lane
    vi_reg_write_bit(mipi_rx_addr + 0x44, 1, 0); //mipi0_dphy_rstz
    vi_reg_write_bit(mipi_rx_addr + 0x40, 1, 0); //mipi0_phy_shutdownz

    mipi_rx_set_misc_sel(dev, dev_config->mipi_lane_num);

    mipi_rx_phy_init(dev, dev_config->mipi_rate, XMEDIA_FALSE);
    if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE) {
        mipi_rx_phy_init(dev + 1, dev_config->mipi_rate, XMEDIA_TRUE);
    }

    // 延5us
    sleep_us(5);

    mipi_rx_set_ipi_reg(dev, dev_config->data_type); // ipi cfg, todo:暂不考虑wdr
    vi_reg_write_32(mipi_rx_addr + 0x654, 0x142, 0xffff); // rft_speeder

    return XMEDIA_SUCCESS;
}

xmedia_void hal_vi_init(xmedia_void)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];
    xmedia_u32 viproc_addr = g_viproc_all_reg[0];

    // 初始化mipi_rx、vicap、viproc时钟
    //vi_reg_write_32(CRG_REGS_ADDR + 0xa0, 0, 0x3); // bit[0:1]: mipi_rx_clk_sel
    vi_reg_write_32(CRG_REGS_ADDR + 0xa0, 0 << 2, 0x3 << 2); // bit[2:3]: vicap_clk_sel
    vi_reg_write_32(CRG_REGS_ADDR + 0xa0, 0 << 4, 0x3 << 4); // bit[4:5]: viproc_clk_sel

    // vicap时钟使能，dev、fe复位
    vi_vicap_clk_reset_init(0);

    // viproc时钟使能、复位
    vi_viproc_clk_reset_init(0);

    // vicap viproc outstanding
    vi_reg_write_32(vicap_addr + 0x74, 0x84, 0xff);
    vi_reg_write_32(viproc_addr + 0x10, 0x10 << 8, 0x1f << 8); // wr outstanding
    vi_reg_write_32(viproc_addr + 0x10, 0x20 << 16, 0x3f << 16); // rd outstanding

    // 屏蔽中断
    vi_reg_write_32(vicap_addr + 0x14, 0x1fff, 0x1fff); // top mask
}

xmedia_void hal_vi_exit(xmedia_void)
{
    // viproc时钟去使能，dev、fe复位
    vi_viproc_clk_reset_deinit(0);

    // vicap时钟去使能，dev、fe复位
    vi_vicap_clk_reset_deinit(0);
}

xmedia_s32 hal_vi_enable_dev(xmedia_s32 dev)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    // pt intf mode，todo ：其他接口待适配
    vi_reg_write_32(vicap_addr + 0xc, 0 << (dev * 2), 0x3 << (dev * 2));

    // enable pt
    vi_reg_write_bit(vicap_addr, 1, dev);

    if (dev < 4) {
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 1, 0); // pt_timing_en
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 1, 4); // debug_en
    } else {
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 1, 0); // pt_timing_en
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000 + 0x14), 1, 0); // update_pt_enable
    }

    return XMEDIA_SUCCESS;
}

xmedia_void hal_vi_disable_dev(xmedia_s32 dev, xmedia_vi_dev_config *dev_config)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];
#if 0
    xmedia_u32 mipi_rx_addr = g_mipi_rx_reg[dev];
    xmedia_u32 sys_config_addr = CRG_REGS_ADDR + 0xf8;

    vi_reg_write_bit(mipi_rx_addr + 0x44, 0, 0); //mipi0_dphy_rstz
    vi_reg_write_bit(mipi_rx_addr + 0x40, 0, 0); //mipi0_phy_shutdownz

    // mipi_rx mipi_phy clk disable
    vi_reg_write_bit(sys_config_addr, 0, dev); // diable mipi_rx clk
    vi_reg_write_bit(sys_config_addr, 0, 9 + dev); // diable mipi_rx phy clk
    if (dev_config->mipi_lane_num == XMEDIA_VI_MIPI_LANE_DIVIDE_MODE_4_LANE) {
        vi_reg_write_bit(sys_config_addr, 0, 9 + dev + 1);
    }
#endif

    // disable pt
    vi_reg_write_bit(vicap_addr, 0, dev);

    if (dev < 4) {
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 0, 0); // pt_timing_en
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 0, 4); // debug_en
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 0, 2); // ck_dyn_gt_en
    } else {
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000), 0, 0); // pt_timing_en
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000 + 0x14), 1, 0); // update_pt_enable
        vi_reg_write_bit(vicap_addr + ((dev + 1) * 0x1000)+ 0x2c, 0, 0); // ck_dyn_gt_en
    }
}

xmedia_s32 hal_vi_set_dev_bind_pipe(xmedia_s32 dev, xmedia_s32 fe_id)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    vi_reg_write_32(vicap_addr + 0x4, dev << (fe_id * 3), 0x7 << (fe_id * 3));

    return XMEDIA_SUCCESS;
}

xmedia_void hal_vi_set_dev_unbind_pipe(xmedia_s32 dev, xmedia_s32 fe_id)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    vi_reg_write_32(vicap_addr + 0x4, 0 << (fe_id * 3), 0x7 << (fe_id * 3));
}

xmedia_s32 hal_vi_start_vicap(xmedia_s32 fe_id, xmedia_vi_pipe_config *pipe_config)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    // 启动fe前复位一次，保证重启后第一次中断为帧起始中断
    vi_vicap_fe_reset(fe_id, XMEDIA_TRUE);
    vi_vicap_fe_reset(fe_id, XMEDIA_FALSE);

    // 打开对应fe上报中断开关、中断掩码
    vi_reg_write_bit(vicap_addr + 0x14, 0, fe_id + 5);
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x3c), 0x13e, 0xffff);

    // 设置early行号、early位置
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x1c), 1, 0x3);
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x1c), (pipe_config->height * 4 / 5) << 8, 0x3fff << 8);

    // 在线离线工作模式
    if (pipe_config->vi_work_mode == 0) {
        vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000), 1, 0); // online_en
        vi_reg_write_bit(VIPROC_EXTERNAL_TIMING_EN_ADDR, 1, 4); // viproc_external_timing_en
    } else {
        vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000), 0, 0);
        vi_reg_write_bit(VIPROC_EXTERNAL_TIMING_EN_ADDR, 0, 4);
    }

    // clear_int
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x40), 0xffff, 0xffff);

    hal_vi_vicap_online_config(fe_id, pipe_config);

    // enable fe fe_timing_en
    vi_reg_write_bit(vicap_addr, 1, fe_id + 5);
    vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000), 1, 2);

    return XMEDIA_SUCCESS;
}

xmedia_void hal_vi_viproc_reg_start(xmedia_u32 viproc_id)
{
    xmedia_u32 viproc_addr = g_viproc_all_reg[viproc_id];

    vi_reg_write_bit(viproc_addr + 0x14, 1, 0); // ctl_up_finish_enable
    vi_reg_write_bit(viproc_addr + 0x14, 1, 4); //filter_up_finish_enable
}

xmedia_u32 vi_viproc_get_bit_deepth(xmedia_video_data_width bit_width, xmedia_video_wdr_mode wdr_mode)
{
    if (wdr_mode == XMEDIA_VIDEO_WDR_MODE_NONE) {
        return VI_PACK_12BIT;
    } else if (wdr_mode == XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        if (bit_width == XMEDIA_VIDEO_DATA_WIDTH_8) {
            return VI_PACK_8BIT;
        } else if (bit_width == XMEDIA_VIDEO_DATA_WIDTH_10) {
            return VI_PACK_10BIT;
        } else if (bit_width == XMEDIA_VIDEO_DATA_WIDTH_12) {
            return VI_PACK_12BIT;
        } else if (bit_width == XMEDIA_VIDEO_DATA_WIDTH_14) {
            return VI_PACK_14BIT;
        } else if (bit_width == XMEDIA_VIDEO_DATA_WIDTH_16) {
            return VI_PACK_16BIT;
        } else {
            puts("viproc built-in wdr mode not support bit_width ");
            putdec(bit_width);
            puts("\n");
            return VI_PACK_12BIT;
        }
    } else {
        puts("viproc not support wdr_mode ");
        putdec(wdr_mode);
        puts("\n");
        return VI_PACK_12BIT;
    }
}

xmedia_s32 hal_vi_start_viproc(xmedia_s32 fe_id, xmedia_vi_pipe_config *pipe_config)
{
    xmedia_u32 bit_deepth;
    xmedia_u32 viproc_addr = g_viproc_all_reg[0];

    // viproc 中断掩码0x20
    vi_reg_write_32(viproc_addr + 0x34, 0x20, 0xffffffff);

    // viproc clear int
    vi_reg_write_32(viproc_addr + 0x50, 0xffffffff, 0xffffffff);

    // inch0_path_sel
    vi_reg_write_32(viproc_addr + 0x26c, 0 << 1, 0x3 << 1);

    // list_mode_enable false
    vi_reg_write_bit(viproc_addr + 0x14, 0, 0x8);

    // early line/location
    vi_reg_write_32(viproc_addr + 0x2c0, (pipe_config->height * 4 / 5) << 16, 0x3fff << 16);
    vi_reg_write_32(viproc_addr + 0x2bc, 1 << 4, 0x3 << 4);

    // inch0_en
    vi_reg_write_bit(viproc_addr + 0x26c, 1, 0);

    // inch0_bit_deepth
    bit_deepth = vi_viproc_get_bit_deepth(pipe_config->bit_width, pipe_config->wdr_mode);
    vi_reg_write_32(viproc_addr + 0x26c, bit_deepth << 16, 0x1f << 16);

    // input_data_mode
    vi_reg_write_bit(viproc_addr + 0x264, 0, 7);

    // valid_in_width/height
    vi_reg_write_32(viproc_addr + 0x288, pipe_config->width, 0x3fff);
    vi_reg_write_32(viproc_addr + 0x288, pipe_config->height << 16, 0x3fff << 16);

    // early mask
    vi_reg_write_32(viproc_addr + 0x2c8, 0x6, 0x7);
    // todo:node id

    // ctl_up_finish_enable/filter_up_finish_enable
    hal_vi_viproc_reg_start(0);

    return XMEDIA_SUCCESS;
}

xmedia_void hal_vi_stop_viproc(xmedia_s32 fe_id)
{
}

xmedia_void hal_vi_stop_vicap(xmedia_s32 fe_id)
{
    xmedia_u32 vicap_addr = g_vicap_all_reg[0];

    // disable fe fe_timing_en
    vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000), 0, 2);
    vi_reg_write_bit(vicap_addr, 0, fe_id + 5);

    // ck_dyn_gt_en_enable
    vi_reg_write_bit(vicap_addr + ((fe_id + 6) * 0x1000 + 0xa0), 0, 0);

    // int none mask
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x3c), 0xffff, 0xffff);

    // clear int
    vi_reg_write_32(vicap_addr + ((fe_id + 6) * 0x1000 + 0x40), 0xffff, 0xffff);
}