// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) LOTUS. All rights reserved.
 */
#include <asm/arch/platform.h>
#include <dm.h>
#include <linux/lotus/usb.h>
#include <usb.h>
#include <usb/xhci.h>
#include "phy-usb.h"

#ifdef __USB_DEBUG
#define USB_DEBUG(...) printf(__VA_ARGS__)
#else
#define USB_DEBUG(...)
#endif

/* CRG PERI_CRG80: usb clk & reset, offset 0x140 */
#define USB2_CTRL			0x140
#define OUTER_PHY_CRG_DEF_VAL		0x130d
#define LOTUS_PHY_CRG_DEF_VAL		0x3130d
#define LOTUS_PHY_REF_CKEN		(0x1 << 17)
#define LOTUS_PHY_APB_CKEN		(0x1 << 16)
#define USB2_UTMI_CKEN			(0x1 << 12)
#define USB2_PHY_APB_CKEN		(0x1 << 11)
#define USB2_REF_CKEN			(0x1 << 9)
#define USB2_BUS_CKEN			(0x1 << 8)
#define USB2_PHY_PLL_CKEN		(0x1 << 4)
#define USB2_PHY_XTAL_CKEN		(0x1 << 2)
#define USB2_FREECLK_CKSEL		(0x1 << 13)
#define USB2_PHY_APB_RST		(0x1 << 10)
#define USB2_VCC_SRST_REQ		(0x1 << 3)
#define USB2_PHY_REQ			(0x1 << 0)
#define USB2_PHY_PORT_TREQ		(0x1 << 1)

#define GTXTHRCFG			0xc108
#define GRXTHRCFG			0xc10c
#define REG_GCTL			0xc110
#define GUSB2PHYCFG			0xc200
#define REG_GUSB3PIPECTL0		0xc2c0
#define PCS_SSP_SOFT_RESET		(0x1 << 31)
#define USBTRDTIM_MASK			0x00003c00
#define USBTRDTIM_16BIT			(0x5 << 10)
#define USBTRDTIM_8BIT			(0x9 << 10)
#define PHYIF				(0x1 << 3)
#define SUSPENDUSB20			(0x1 << 6)
#define ENBLSLPM			(0x1 << 8)
#define LSIPD_MASK				(0x7 << 19)
#define LSIPD_3_BIT				(0x2 << 19)
#define U2_FREECLK_EXISTS		(0x1 << 30)

#define PORT_CAP_DIR			(0x3 << 12)
#define PORT_SET_HOST			(0x1 << 12)
#define PORT_DISABLE_SUSPEND		(0x1 << 17)

#define USB2_G_TXTHRCFG			0x23100000
#define USB2_G_RXTHRCFG			0x23100000

/* PHY base register */
#define USB2_PHY_BASE_REG		0x100D0000

/* Lotus phy use reg, reg's misc_base=0x12028000 */
#define MISC_LOTUS_PHY2_CTRL_REG	0x28	/* select lotus phy */
#define USB2_PHY_SEL_LOTUS		(0x1 << 0)
#define USB2_UTMI_REG_PROTECT1		(0x1 << 8)
#define USB2_UTMI_REG_PROTECT2		(0x1 << 9)
#define USB2_UTMI_REG_PROTECT3		(0x1 << 10)
#define USB2_HW_CHIRP			(0x1 << 14)
#define USB2_UTMI_IDPULLUP		(0x1 << 15)

/* lotus HS/FS/LS phy regs, regs' phy_base=0x100d0000 */
#define USB2_PHY_XCVR			0x200	/* 0x80 << 2 */
#define PDN_OVERRIDE			(0x1 << 0)
#define REF_PDN				(0x1 << 2)
#define HS_DM_PDN			(0x1 << 8)
#define PLL_PDN				(0x1 << 9)
#define HS_TED_PDN			(0x1 << 10)
#define HS_PREAMP_PDN			(0x1 << 11)
#define FL_XCVR_PDN			(0x1 << 12)
#define VBUSDET_PDN			(0x1 << 13)
#define IREF_PDN			(0x1 << 14)
#define REG_PDN				(0x1 << 15)

#define USB2_PHY_UTMI_TX_CTRL		0x208	/* 0x82 << 2 */
#define DUMMY_MASK			0xFC
#define DUMMY_VAL			(0x3 << 5)
#define UTMI_TX_WAIT_CNT_MASK		0xF000
#define UTMI_TX_WAIT_CNT_VAL		(0x3 << 12)

#define PHY_CTRL			0x20C	/* 0x83 << 2 */
#define TX_HS_CURRENT_ENABLE		(0x1 << 2)
#define HS_STAGE_SELECT_MASK		0x60
#define HS_STAGE_SELECT_VAL		(0x1 << 5)
#define CID_OVER_DIS			(0x1 << 12)
#define VBUS_OVER_DIS			(0x1 << 13)

#define USB2_PHY_CLK_CFG		0x210	/* 0x84 << 2 */
#define UTMI_CLK_EN			(0x1 << 0)
#define UTMI_CLK120_EN			(0x1 << 1)
#define XTAL_EN				(0x1 << 2)
#define CLK120_EN_PH_SEL		(0x1 << 3)
#define CLK120_240_SEL1			(0x1 << 5)
#define CLK_TEST_EN			(0x1 << 6)
#define CLK_CTL_OVERRIDE		(0x1 << 10)

#define USB2_PHY_CLK_CFG2		0x214	/* 0x85 << 2 */
#define CLKTEST_INV			(0x1 << 6)
#define CK_INV_RESERVED_BIT15		(0x1 << 15)

#define USB2_PHY_CLK_CFG3		0x218	/* 0x86 << 2 */
#define TEST_CLOCK_SELECT_MASK		0x3F
#define TEST_CLOCK_SELECT_VAL		(0x1 << 4)
#define MAC_CLK_SELECT_MASK		0xC0
#define MAC_CLK_SELECT_VAL		(0x3 << 6)

#define USB2_PHY_UTMI_TX_CTRL2		0x220	/* 0x88 << 2 */
#define UTMI_INT_CLR			(0x1 << 6)
#define SE0_HS_RESISTOR_ON		(0x1 << 7)

#define USB2_PHY_MAC_CTRL		0x228	/* 0x8A << 2 */
#define VBUSVALID_VAL			(0x1 << 0)
#define AVALID				(0x1 << 1)
#define IDDIG				(0x1 << 3)

#define USB2_PHY_UPLL_CTRL		0x2C0	/* 0xB0 << 2 */
#define PD_UPLL				(0x1 << 0)
#define PD_CLKO_UPLL_320M		(0x1 << 5)
#define PD_CLKO_UPLL_20M		(0x1 << 4)

#define USB2_PHY_UPLL_CTRL2		0x2C4	/* 0xB1 << 2 */
#define EN_OV_UPLL_CP_SW		(0x1 << 0)
#define EN_UPLL_PRDT			(0x1 << 2)
#define EN_UPLL_PRDT2			(0x1 << 3)
#define EN_UPLL_TEST			(0x1 << 4)
#define EN_CLKO_UPLL_384M		(0x1 << 5)
#define UPLL_LOCK_FLAG			(0x1 << 6)
#define CLOCK_READY_FLAG		(0x1 << 7)
/* end of usb2_utmi_phy register */

/* Outer phy use reg, reg's misc_base=0x12028000 */
#define MISC_OUT_PHY2_CTRL_REG		0x2C
#define USB2_OSCOUTEN			(0x1 << 8)
#define USB2_PLL_EN			(0x1 << 12)
#define USB2_UTMI_DATABUS16_8		(0x1 << 16)
#define MISC_OUT_PHY2_XCFGI_63TO32	0x988
#define CFG_OUT_PHY2_EYE_VAL		(0x1 << 5)

/* lotus PHY eye high config */
#define CFG_LOTUS_EYE_OFFSET		0x258
#define CFG_LOTUS_EYE_HIGH_MASK		(0x7 << 4)
#define CFG_LOTUS_EYE_HIGH_400MV	(0x0 << 4)
#define CFG_LOTUS_EYE_HIGH_420MV	(0x1 << 4)
#define CFG_LOTUS_EYE_HIGH_440MV	(0x2 << 4)
#define CFG_LOTUS_EYE_HIGH_460MV	(0x3 << 4)
#define CFG_LOTUS_EYE_HIGH_320MV	(0x4 << 4)
#define CFG_LOTUS_EYE_HIGH_340MV	(0x5 << 4)
#define CFG_LOTUS_EYE_HIGH_360MV	(0x6 << 4)
#define CFG_LOTUS_EYE_HIGH_380MV	(0x7 << 4)

/* lotus PHY eye slope(TX current) config */
#define CFG_LOTUS_EYE_SLOPE_MASK	(0x3 << 0)
#define CFG_LOTUS_EYE_SLOPE_MAX		(0x2 << 0)
#define CFG_LOTUS_EYE_SLOPE_MID		(0x0 << 0)
#define CFG_LOTUS_EYE_SLOPE_LOW		(0x1 << 0)
#define CFG_LOTUS_EYE_SLOPE_MIN		(0x3 << 0)

/* lotus PHY eye ref voltage(TX) config */
#define CFG_LOTUS_REF_VOLTAGE_OFFSET	0x254
#define CFG_LOTUS_REF_VOLTAGE_MASK	(0x3 << 8)
#define CFG_LOTUS_REF_VOLTAGE_400MV	(0x0 << 8)
#define CFG_LOTUS_REF_VOLTAGE_375MV	(0x1 << 8)
#define CFG_LOTUS_REF_VOLTAGE_425MV	(0x2 << 8)
#define CFG_LOTUS_REF_VOLTAGE_450MV	(0x3 << 8)

/* lotus phy trim config */
#define LOTUS_PHY_MISC_TRIM_OFFSET			0x400
#define LOTUS_PHY_MISC_TRIM_MASK			0xf
#define PHY_TRIM_OFFSET			0x250
#define PHY_TRIM_MASK			0xfffffe1f
#define PHY_TRIM_VAL(a)			((a) << 5)

#ifndef CONFIG_LOTUS_FPGA
/* reg base(misc_base): 0x12028000 */
#define MISC_USB2_CTRL_REG		0x24
#define PWREN_MODE_MASK	(0x1 << 4)
#define PWREN_MODE_MISC	(0x0 << 4)
#define PWREN_MODE_CTRL	(0x1 << 4)
#define PWREN_MASK	(0x1 << 6)
#define PWREN_ON	(0x0 << 6)
#define PWREN_OFF	(0x1 << 6)

/* OTP_PO_BIT0[18:18]: 0-outer phy, 1-lotus phy */
#define USB2_PHY_SEL_STATUS_REG		0x12020080
#define USB2_PHY_SEL_STATUS_MASK	0x40000
#define USE_LOTUS_PHY			1
#define USE_OUTER_PHY			0

#define HS_LOTUS_PHY			0x0
#define FS_LOTUS_PHY			0x1
#define LS_LOTUS_PHY			0x2
#define ERR_SPEED_LOTUS_PHY		0x3
#endif

static uintptr_t xhci_base;

int xhci_hcd_init(int index, struct xhci_hccr **hccr, struct xhci_hcor **hcor)
{
	if ((hccr == NULL) || (hcor == NULL))
		return -EINVAL;

	xhci_base = USB3_CTRL_REG_BASE;

	*hccr = (struct xhci_hccr *)(xhci_base);
	*hcor = (struct xhci_hcor *)((uintptr_t) *hccr +
				HC_LENGTH(xhci_readl(&(*hccr)->cr_capbase)));

	return 0;
}

#ifndef CONFIG_LOTUS_FPGA
static void get_phy_type_and_speed(int *type, int *speed)
{
	unsigned int reg;

	/* We get phy type config from OTP_PO_BIT0[18:18] */
	reg = readl(USB2_PHY_SEL_STATUS_REG);

	/* 1-lotus phy, 0-outer phy */
	if (reg & USB2_PHY_SEL_STATUS_MASK) {
		*type = USE_LOTUS_PHY;
		printf("use [lotus usb phy]!\n");

		/* HS is lotus phy default speed */
		*speed = HS_LOTUS_PHY;
	} else {
		/* outer phy do not need config speed */
		*type = USE_OUTER_PHY;
		printf("use [outer usb phy]!\n");
		*speed = ERR_SPEED_LOTUS_PHY;	/* init a valid value */
	}
}

static void lotus_wait_clock_ready(void)
{
	unsigned int reg;
	unsigned int retry = 20;

	/* wait UPLL_LOCK & CLOCK_READY equal 1 */
	do {
		reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
		reg &= (UPLL_LOCK_FLAG | CLOCK_READY_FLAG);
		if (reg == (UPLL_LOCK_FLAG | CLOCK_READY_FLAG))
			return;

		udelay(50);
		retry--;
	} while (retry > 0);
	printf("err! %s timeout!\n", __func__);
}

static void usb_phy_select(int phy_type)
{
	unsigned int reg;

	reg = 0;

	if (phy_type) {
		/* lotus phy */
		reg |= USB2_PHY_SEL_LOTUS;
		writel(reg, MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
		USB_DEBUG("select lotus phy.\n");
	} else {
		/* outer phy */
		reg &= ~USB2_PHY_SEL_LOTUS;
		writel(reg, MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
		USB_DEBUG("select outer phy.\n");
	}

#ifdef __USB_DEBUG
	reg = readl(MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
	USB_DEBUG("MISC_LOTUS_PHY2_CTRL_REG:0x%X\n", reg);
#endif
}

static void lotus_phy_hs_config(void)
{
	unsigned int reg;

	/* hs phy configure */

	/* USB2_PHY_XCVR register: config val 0x0 according to IC.
	 *
	 * PDN_OVERRIDE: 0 disable USB_XCVR power-down control, 1 enable
	 * REF_PDN: 0 enable USB XCVR reference block, 1 disable
	 * HS_DM_PDN: 0 enable USB_XCVR HS de-serializer block, 1 disable
	 * PLL_PDN: 0 enable USB_XCVR PLL block, 1 disable
	 * HS_TED_PDN: 0 enable USB_XCVR HS TED block, 1 disable
	 * HS_PREAMP_PDN: 0 enable USB_XCVR HS pre-amplifier block, 1 disable
	 * FL_XCVR_PDN: 0 enable USB XCVR FS/LS transceiver block, 1 disable
	 * VBUSDET_PDN: 0 enable USB XCVR vBUs detector, 1 disable
	 * IREF_PDN: 0 enable USB XCVR Hs current, 1 disable
	 * REG_PDN: 0 enable USB XCVR built-in, 1 disable
	 *
	 * PS: FS/LS not need config.
	 */
	reg = 0;
	/* bit default val 1, need clear */
	reg &= ~(PDN_OVERRIDE | REF_PDN | HS_DM_PDN | PLL_PDN |
		HS_TED_PDN | HS_PREAMP_PDN | FL_XCVR_PDN | VBUSDET_PDN |
		IREF_PDN | REG_PDN);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_XCVR);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_XCVR);
	USB_DEBUG("USB2_PHY_XCVR:0x%X\n", reg);
#endif
	/* USB2_PHY_MAC_CTRL register: config val 0x000B according to IC.
	 *
	 * VBUSVALID_VAL: set VBUS VALID value(UTMI to MAC)
	 * AVALID: default 1
	 * IDDIG: value to set IDDIG value (UTMI to MAC).
	 *
	 * PS: FS/LS not need config.
	 */
	reg = 0;
	reg = (VBUSVALID_VAL | AVALID | IDDIG);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_MAC_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_MAC_CTRL);
	USB_DEBUG("USB2_PHY_MAC_CTRL:0x%X\n", reg);
#endif
	/* PHY_CTRL register: config val 0x3024 according to IC.
	 *
	 * TX_HS_CURRENT_ENABLE: Force Hs Tx current source enable
	 * HS_STAGE_SELECT: RX HS datarecovery reference stage control
	 * CID_OVER_DIS: cid over dis (Default is 1)
	 * VBUS_OVER_DIS: vbus over dis (Default is 1)
	 */
	reg = 0;
	reg |= (TX_HS_CURRENT_ENABLE | HS_STAGE_SELECT_VAL |
			CID_OVER_DIS | VBUS_OVER_DIS);
	writel(reg, USB2_PHY_BASE_REG + PHY_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + PHY_CTRL);
	USB_DEBUG("PHY_CTRL:0x%X\n", reg);
#endif
	/* USB2_PHY_UTMI_TX_CTRL2 register: config val 0x00c0 according to IC.
	 *
	 * UTMI_INT_CLR: 1 Register control for high speed Tx serializer
	 * enable in term resistor override mode, 0 disable
	 * SE0_HS_RESISTOR_ON: Enable HS 45 ohm resistor on
	 *
	 * PS: FS/LS not need config.
	 */
	reg = 0;
	reg |= (UTMI_INT_CLR | SE0_HS_RESISTOR_ON);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL2);
	USB_DEBUG("USB2_PHY_UTMI_TX_CTRL2:0x%X\n", reg);
#endif
	/* USB2_PHY_CLK_CFG2 register: 1st config val 0x8000,
	 * 2st config val 0x8040 according to IC.
	 * CK_INV_RESERVED_BIT15: select the latch on HS data transfer interface
	 * CLKTEST_INV: Register control for UPLL divider reset
	 *
	 * PS: FS/LS not need config.
	 */
	reg = 0;
	reg |= CK_INV_RESERVED_BIT15;
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG2);
	USB_DEBUG("USB2_PHY_CLK_CFG2:0x%X\n", reg);
#endif

	reg |= CLKTEST_INV;
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG2);
	USB_DEBUG("USB2_PHY_CLK_CFG2:0x%X\n", reg);
#endif
	/* USB2_PHY_CLK_CFG register: config val 0x046F according to IC.
	 *
	 * UTMI_CLK_EN: enable UTMI 30MHz and 60MHz clock source.
	 * UTMI_CLK120_EN: enable UTMI 120M clock source.
	 * XTAL_EN: gate's enable.
	 * CLK120_EN_PH_SEL: delay phase select of 240MHz of clk120 en.
	 * CLK120_240_SEL1: clk's freq to MAC.
	 * CLK_TEST_EN: Test mode enable including UPLL reset control.
	 * CLK_CTL_OVERRIDE: Override enable to enable clock source by register.
	 *
	 * PS: FS/LS not need config.
	 */
	reg = 0;
	reg |= (UTMI_CLK_EN | UTMI_CLK120_EN | XTAL_EN | CLK120_EN_PH_SEL |
			CLK120_240_SEL1 | CLK_TEST_EN | CLK_CTL_OVERRIDE);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG);
	USB_DEBUG("USB2_PHY_CLK_CFG:0x%X\n", reg);
#endif
	/* USB2_PHY_UPLL_CTRL register: config val 0x0030,
	 * 2st config val 0x0000 according to IC.
	 *
	 * PD_CLKO_UPLL_20M: CLKO_UPLL_20M normal work
	 * PD_CLKO_UPLL_320M: CLKO_UPLL_320M normal work
	 */
	reg = 0;
	reg |= (PD_CLKO_UPLL_20M | PD_CLKO_UPLL_320M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	reg &= ~(PD_CLKO_UPLL_320M | PD_CLKO_UPLL_20M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	/* USB2_PHY_UPLL_CTRL2 register: config val 0x003D according to IC.
	 *
	 * EN_OV_UPLL_CP_SW: OverWriting the default ICP control
	 * EN_UPLL_PRDT: enable CLKO_UPLL_ANA clock
	 * EN_UPLL_PRDT2: enable CLKO_UPLL_ANA2 clock
	 * EN_UPLL_TEST: enable UPLL test mode
	 * EN_CLKO_UPLL_384M: 384MHz clk enable signal
	 */
	reg = 0;
	reg |= (EN_OV_UPLL_CP_SW | EN_UPLL_PRDT | EN_UPLL_PRDT2 |
			EN_UPLL_TEST | EN_CLKO_UPLL_384M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
	USB_DEBUG("USB2_PHY_UPLL_CTRL2:0x%X\n", reg);
#endif
	/* add because xclk = xclk_tree */
	/* USB2_PHY_CLK_CFG3 register: config val 0x00D0 according to IC.
	 *
	 * TEST_CLOCK_SELECT_VAL: UTMI test clock selection.
	 * MAC_CLK_SELECT_VAL: bit6 Dynamically switch clock for MAC,
						   bit7 Reserved
	 */
	reg = 0;
	reg |= (TEST_CLOCK_SELECT_VAL | MAC_CLK_SELECT_VAL);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
	USB_DEBUG("USB2_PHY_UPLL_CTRL3:0x%X\n", reg);
#endif
	/* USB2_PHY_UTMI_TX_CTRL register: config val 0x3060 according to IC.
	 *
	 * DUMMY_VAL: dummy
	 * UTMI_TX_WAIT_CNT_VAL: TX HS delay for min inter-packet 32 bit-time
	 * wait state (1T =1/120 MHz)
	 */
	reg = 0;
	reg |= (DUMMY_VAL | UTMI_TX_WAIT_CNT_VAL);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL);
	USB_DEBUG("USB2_PHY_UTMI_TX_CTRL:0x%X\n", reg);
#endif

	lotus_wait_clock_ready();
}

static void lotus_phy_fs_config(void)
{
	unsigned int reg;

	/* USB2_PHY_UPLL_CTRL register: config val 0x0030,
	 * 2st config val 0x0000 according to IC.
	 *
	 * PD_CLKO_UPLL_20M: CLKO_UPLL_20M normal work
	 * PD_CLKO_UPLL_320M: CLKO_UPLL_320M normal work
	 */
	reg = 0;
	reg |= (PD_CLKO_UPLL_20M | PD_CLKO_UPLL_320M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	reg &= ~(PD_CLKO_UPLL_320M | PD_CLKO_UPLL_20M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	/* USB2_PHY_UPLL_CTRL2 register: config val 0x003D according to IC.
	 *
	 * EN_OV_UPLL_CP_SW: OverWriting the default ICP control
	 * EN_UPLL_PRDT: enable CLKO_UPLL_ANA clock
	 * EN_UPLL_PRDT2: enable CLKO_UPLL_ANA2 clock
	 * EN_UPLL_TEST: enable UPLL test mode
	 * EN_CLKO_UPLL_384M: 384MHz clk enable signal
	 */
	reg = 0;
	reg |= (EN_OV_UPLL_CP_SW | EN_UPLL_PRDT | EN_UPLL_PRDT2 |
			EN_UPLL_TEST | EN_CLKO_UPLL_384M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
	USB_DEBUG("USB2_PHY_UPLL_CTRL2:0x%X\n", reg);
#endif

	/* add because xclk = xclk_tree */
	/* USB2_PHY_XCVR register: config val 0x0c00 according to IC.
	 *
	 * HS_TED_PDN: 0 enable USB_XCVR HS TED block, 1 disable
	 * HS_PREAMP_PDN: 0 enable USB_XCVR HS pre-amplifier block, 1 disable
	 *
	 * PS: HS not need config
	 */
	reg = (HS_TED_PDN | HS_PREAMP_PDN);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_XCVR);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_XCVR);
	USB_DEBUG("USB2_PHY_XCVR:0x%X\n", reg);
#endif
	/* USB2_PHY_CLK_CFG3 register: config val 0x00D0 according to IC.
	 *
	 * TEST_CLOCK_SELECT_VAL: UTMI test clock selection.
	 * MAC_CLK_SELECT_VAL: bit6 Dynamically switch clock for MAC,
	 * bit7 Reserved
	 */
	reg = 0;
	reg |= (TEST_CLOCK_SELECT_VAL | MAC_CLK_SELECT_VAL);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
	USB_DEBUG("USB2_PHY_UPLL_CTRL3:0x%X\n", reg);
#endif
	/* USB2_PHY_UTMI_TX_CTRL register: config val 0x3060 according to IC.
	 *
	 * DUMMY_VAL: dummy
	 * UTMI_TX_WAIT_CNT_VAL: TX HS delay for min inter-packet 32 bit-time
	 * wait state (1T =1/120 MHz)
	 *
	 * PS: LS not need config
	 */
	reg = 0;
	reg |= (DUMMY_VAL | UTMI_TX_WAIT_CNT_VAL);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UTMI_TX_CTRL);
	USB_DEBUG("USB2_PHY_UTMI_TX_CTRL:0x%X\n", reg);
#endif

	lotus_wait_clock_ready();
}

static void lotus_phy_ls_config(void)
{
	unsigned int reg;

	/* USB2_PHY_UPLL_CTRL register: config val 0x0030,
	 * 2st config val 0x0000 according to IC.
	 *
	 * PD_CLKO_UPLL_20M: CLKO_UPLL_20M normal work
	 * PD_CLKO_UPLL_320M: CLKO_UPLL_320M normal work
	 */
	reg = 0;
	reg |= (PD_CLKO_UPLL_20M | PD_CLKO_UPLL_320M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	reg &= ~(PD_CLKO_UPLL_320M | PD_CLKO_UPLL_20M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL);
	USB_DEBUG("USB2_PHY_UPLL_CTRL:0x%X\n", reg);
#endif
	/* USB2_PHY_UPLL_CTRL2 register: config val 0x003D according to IC.
	 *
	 * EN_OV_UPLL_CP_SW: OverWriting the default ICP control
	 * EN_UPLL_PRDT: enable CLKO_UPLL_ANA clock
	 * EN_UPLL_PRDT2: enable CLKO_UPLL_ANA2 clock
	 * EN_UPLL_TEST: enable UPLL test mode
	 * EN_CLKO_UPLL_384M: 384MHz clk enable signal
	 */
	reg = 0;
	reg |= (EN_OV_UPLL_CP_SW | EN_UPLL_PRDT | EN_UPLL_PRDT2 |
			EN_UPLL_TEST | EN_CLKO_UPLL_384M);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_UPLL_CTRL2);
	USB_DEBUG("USB2_PHY_UPLL_CTRL2:0x%X\n", reg);
#endif

	/* add because xclk = xclk_tree */
	/* USB2_PHY_XCVR register: config val 0x0c00 according to IC.
	 *
	 * HS_TED_PDN: 0 enable USB_XCVR HS TED block, 1 disable
	 * HS_PREAMP_PDN: 0 enable USB_XCVR HS pre-amplifier block, 1 disable
	 *
	 * PS: HS not need config
	 */
	reg = (HS_TED_PDN | HS_PREAMP_PDN);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_XCVR);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_XCVR);
	USB_DEBUG("USB2_PHY_XCVR:0x%X\n", reg);
#endif
	/* USB2_PHY_CLK_CFG3 register: config val 0x00D0 according to IC.
	 *
	 * TEST_CLOCK_SELECT_VAL: UTMI test clock selection.
	 * MAC_CLK_SELECT_VAL: bit6 Dynamically switch clock for MAC,
	 * bit7 Reserved
	 */
	reg = 0;
	reg |= (TEST_CLOCK_SELECT_VAL | MAC_CLK_SELECT_VAL);
	writel(reg, USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
#ifdef __USB_DEBUG
	reg = readl(USB2_PHY_BASE_REG + USB2_PHY_CLK_CFG3);
	USB_DEBUG("USB2_PHY_UPLL_CTRL3:0x%X\n", reg);
#endif

	lotus_wait_clock_ready();
}

static void lotus_phy_speed_config(int phy_speed)
{
	/* if we find a err speed, config as HS phy */
	if (phy_speed == ERR_SPEED_LOTUS_PHY)
		printf("phy_speed invalid, please check!\n");

	switch (phy_speed) {
	case FS_LOTUS_PHY:
		/* config lotus phy FS speed */
		USB_DEBUG("FS lotus phy is selected.\n");
		lotus_phy_fs_config();
		break;
	case LS_LOTUS_PHY:
		/* config lotus phy LS speed */
		USB_DEBUG("LS lotus phy is selected.\n");
		lotus_phy_ls_config();
		break;
	case HS_LOTUS_PHY:
	default:
		/* config lotus phy HS speed is default */
		USB_DEBUG("HS lotus phy is selected.\n");
		lotus_phy_hs_config();
	}
}

static void usb2_eye_config(int phy_type)
{
	unsigned int reg;

	if (!phy_type) {
		/* outer phy eye diagram config */
		reg = readl(MISC_REG_BASE + MISC_OUT_PHY2_XCFGI_63TO32);
		reg |= CFG_OUT_PHY2_EYE_VAL;
		writel(reg, MISC_REG_BASE + MISC_OUT_PHY2_XCFGI_63TO32);

		return;
	}
	/* lotus phy eye diagram config:
	 *
	 * 1.HS TX output current select
	 */
	reg = readl(USB2_PHY_BASE_REG + CFG_LOTUS_EYE_OFFSET);
	reg &= ~CFG_LOTUS_EYE_HIGH_MASK;
	reg |= CFG_LOTUS_EYE_HIGH_400MV;
	writel(reg, USB2_PHY_BASE_REG + CFG_LOTUS_EYE_OFFSET);

	/* 2.HS TX pervide driving strength select */
	reg = readl(USB2_PHY_BASE_REG + CFG_LOTUS_EYE_OFFSET);
	reg &= ~CFG_LOTUS_EYE_SLOPE_MASK;
	reg |= CFG_LOTUS_EYE_SLOPE_MID;
	writel(reg, USB2_PHY_BASE_REG + CFG_LOTUS_EYE_OFFSET);

	/* 3.HS TX reference voltage select */
	reg = readl(USB2_PHY_BASE_REG + CFG_LOTUS_REF_VOLTAGE_OFFSET);
	reg &= ~CFG_LOTUS_REF_VOLTAGE_MASK;
	reg |= CFG_LOTUS_REF_VOLTAGE_400MV;
	writel(reg, USB2_PHY_BASE_REG + CFG_LOTUS_REF_VOLTAGE_OFFSET);
}

static void usb2_trim_config(int phy_type)
{
	unsigned int reg, trim_otp_val;

	/* outer phy not need config trim */
	if (!phy_type)
		return;

	/* get trim from OTP [3:0] */
	trim_otp_val = readl(MISC_REG_BASE + LOTUS_PHY_MISC_TRIM_OFFSET);
	trim_otp_val &= LOTUS_PHY_MISC_TRIM_MASK;
	/* write trim_otp_val to PHY_TRIM[8:5] */
	reg = readl(USB2_PHY_BASE_REG + PHY_TRIM_OFFSET);
	reg &= PHY_TRIM_MASK;
	reg |= PHY_TRIM_VAL(trim_otp_val);
	writel(reg, USB2_PHY_BASE_REG + PHY_TRIM_OFFSET);
}
#endif

static void usb_phy_width_config(enum usb_phy_width_mode mode)
{
	unsigned int reg;

	/* GUSB2PHYCFG register: config val 0x40001548(HS/FS) or
	 * 0x00381548(LS) according to IC.
	 *
	 * USBTRDTIM: USB 2.0 Turnaround Time in PHY clocks.
	 * PHYIF: 1 UTMI+ PHY is 16-bit, 0 UTMI+ PHY is 8-bit.
	 */
	reg = 0;
	switch (mode) {
	case PHY_WIDTH_8BIT:
		/* 8-bits usb phy configure */
		reg |= USBTRDTIM_8BIT;
		reg &= ~PHYIF;
		break;
	case PHY_WIDTH_16BIT:
		/* 16-bits usb phy configure */
		reg |= (USBTRDTIM_16BIT | PHYIF);
		break;
	default:
		printf("usb phy width config val error.\n");
		return;
	}
	writel(reg, USB3_CTRL_REG_BASE + GUSB2PHYCFG);

#ifdef __USB_DEBUG
	reg = readl(USB3_CTRL_REG_BASE + GUSB2PHYCFG);
	USB_DEBUG("GUSB2PHYCFG:0x%X\n", reg);
#endif
}

#ifndef CONFIG_LOTUS_FPGA
static void phy_usb_init_crg_clk(int phy_type)
{
	unsigned int reg;

	/* write CRG default value, including:
	 *
	 * USB2_PHY_REQ: reset PHY UTMI
	 * USB2_PHY_XTAL_CKEN: open phy xtal clk
	 * USB2_VCC_SRST_REQ: reset ctrl VCC
	 * USB2_BUS_CKEN: open bus clk
	 * USB2_REF_CKEN: open ctrl ref clk
	 * USB2_UTMI_CKEN: open UTMI clk
	 * LOTUS_PHY_APB_CKEN: open LOTUS phy apb clk
	 * USB2_UTMI_CKEN: open LOTUS phy ref clk
	 */
	reg = (USB2_PHY_REQ | USB2_PHY_XTAL_CKEN | USB2_VCC_SRST_REQ |
		USB2_BUS_CKEN | USB2_REF_CKEN | USB2_UTMI_CKEN);
	/* lotus phy: 0x3130d, outer phy: 0x130d */
	if (phy_type)
		reg |= (LOTUS_PHY_APB_CKEN | LOTUS_PHY_REF_CKEN);
	writel(reg, CRG_REG_BASE + USB2_CTRL);
	udelay(U_LEVEL6);

#ifdef __USB_DEBUG
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	USB_DEBUG("USB2_CRG_CRTL:0x%X\n", reg);
#endif

}
#else
static void phy_usb_init_crg_clk(void)
{
	unsigned int reg;

	/* set usb2 CRG default val */
	reg = OUTER_PHY_CRG_DEF_VAL;

	writel(reg, CRG_REG_BASE + USB2_CTRL);
	udelay(U_LEVEL6);

	/* open UTMI clk */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg |= USB2_UTMI_CKEN;
	writel(reg, CRG_REG_BASE + USB2_CTRL);

	/* open ctrl ref clk */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg |= USB2_REF_CKEN;
	writel(reg, CRG_REG_BASE + USB2_CTRL);

	/* open bus clk */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg |= USB2_BUS_CKEN;
	writel(reg, CRG_REG_BASE + USB2_CTRL);

	/* freeclk_cksel_free */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg &= ~USB2_FREECLK_CKSEL;
	writel(reg, CRG_REG_BASE + USB2_CTRL);

	udelay(U_LEVEL5);
}
#endif

void phy_usb_init(int index)
{
	unsigned int reg;
#ifndef CONFIG_LOTUS_FPGA
	/* lotus phy or outer phy? */
	int phy_type;
	/* only lotus phy: HS/FS/LS? */
	int phy_speed;

	/* get phy type and speed from reg table */
	get_phy_type_and_speed(&phy_type, &phy_speed);

	/* set MISC reg according to phy type */
	usb_phy_select(phy_type);
#endif

	/* init crg and clk */
#ifndef CONFIG_LOTUS_FPGA
	phy_usb_init_crg_clk(phy_type);
#else
	phy_usb_init_crg_clk();
#endif

#ifdef CONFIG_LOTUS_FPGA
	/* release phy apb */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg &= ~USB2_PHY_APB_RST;
	writel(reg, CRG_REG_BASE + USB2_CTRL);
	udelay(U_LEVEL5);

	/* cancel TPOR */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg &= ~USB2_PHY_PORT_TREQ;
	writel(reg, CRG_REG_BASE + USB2_CTRL);
	udelay(U_LEVEL6);
#endif

	/* por noreset */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg &= ~USB2_PHY_REQ;
	writel(reg, CRG_REG_BASE + USB2_CTRL);

	/* vcc reset */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg &= ~USB2_VCC_SRST_REQ;
	writel(reg, CRG_REG_BASE + USB2_CTRL);
#ifdef __USB_DEBUG
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	USB_DEBUG("USB2_CRG_CRTL:0x%X\n", reg);
#endif


#ifndef CONFIG_LOTUS_FPGA
	if (phy_type) {
		/* MISC_LOTUS_PHY2_CTRL: config 0xC701 according to IC.	*/
		reg = readl(MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
		reg |= (USB2_UTMI_REG_PROTECT1 | USB2_UTMI_REG_PROTECT2 |
			USB2_UTMI_REG_PROTECT3 | USB2_HW_CHIRP |
			USB2_UTMI_IDPULLUP);
		writel(reg, MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
#ifdef __USB_DEBUG
		reg = readl(MISC_REG_BASE + MISC_LOTUS_PHY2_CTRL_REG);
		USB_DEBUG("MISC_LOTUS_PHY2_CTRL_REG:0x%X\n", reg);
#endif

		lotus_phy_speed_config(phy_speed);
	} else {
		/* MISC_OUT_PHY2_CTRL: config 0x11100 according to IC. */
		reg = 0;
		reg |= (USB2_OSCOUTEN | USB2_PLL_EN | USB2_UTMI_DATABUS16_8);
		writel(reg, MISC_REG_BASE + MISC_OUT_PHY2_CTRL_REG);
#ifdef __USB_DEBUG
		reg = readl(MISC_REG_BASE + MISC_OUT_PHY2_CTRL_REG);
		USB_DEBUG("MISC_OUT_PHY2_CTRL_REG:0x%X\n", reg);
#endif  /* end of __USB_DEBUG */
	}
#endif	/* end of CONFIG_LOTUS_FPGA */

	/* USB2 Controller configs */
	reg = readl(USB3_CTRL_REG_BASE + REG_GUSB3PIPECTL0);
	reg |= PCS_SSP_SOFT_RESET;
	writel(reg, USB3_CTRL_REG_BASE + REG_GUSB3PIPECTL0);
	udelay(U_LEVEL2);

	reg = readl(USB3_CTRL_REG_BASE + REG_GCTL);
	reg &= ~PORT_CAP_DIR;
	reg |= PORT_SET_HOST; /* [13:12] 01: Host; 10: Device; 11: OTG */
	writel(reg, USB3_CTRL_REG_BASE + REG_GCTL);
	udelay(U_LEVEL2);

	reg = readl(USB3_CTRL_REG_BASE + REG_GUSB3PIPECTL0);
	reg &= ~PCS_SSP_SOFT_RESET;
	reg &= ~PORT_DISABLE_SUSPEND; /* disable suspend */
	writel(reg, USB3_CTRL_REG_BASE + REG_GUSB3PIPECTL0);
	udelay(U_LEVEL2);

	writel(USB2_G_TXTHRCFG, USB3_CTRL_REG_BASE + GTXTHRCFG);
	writel(USB2_G_RXTHRCFG, USB3_CTRL_REG_BASE + GRXTHRCFG);
	udelay(U_LEVEL2);

	usb_phy_width_config(PHY_WIDTH_16BIT);

#ifndef CONFIG_LOTUS_FPGA
	/* GUSB2PHYCFG register: config val 0x40001548(HS/FS) or
	 * 0x00381548(LS) according to IC.
	 *
	 * U2_FREECLK_EXISTS: close free clock.
	 * LSTRD: LS Inter-Packet Time.
	 * ENBLSLPM: utmi_sleep_n and utmi_l1_suspend_n, recommend 1 but 0 now.
	 * SUSPENDUSB20: suspend USB2.0 HS/FS/LS PHY, recommend 1 but 0 now.
	 */
	reg = readl(USB3_CTRL_REG_BASE + GUSB2PHYCFG);
	reg &= ~SUSPENDUSB20;	/* disable suspend */
	reg &= ~ENBLSLPM;	/* suspend not transfer to external PHY */
	reg &= ~U2_FREECLK_EXISTS;
	reg &= ~LSIPD_MASK;
	reg |= LSIPD_3_BIT;
	writel(reg, USB3_CTRL_REG_BASE + GUSB2PHYCFG);

#ifdef __USB_DEBUG
	reg = readl(USB3_CTRL_REG_BASE + GUSB2PHYCFG);
	USB_DEBUG("GUSB2PHYCFG:0x%X\n", reg);
	reg = readl(USB3_CTRL_REG_BASE + REG_GUSB3PIPECTL0);
	USB_DEBUG("GUSB3PIPECTL0:0x%X\n", reg);
	reg = readl(USB3_CTRL_REG_BASE + REG_GCTL);
	USB_DEBUG("GCTL:0x%X\n", reg);
#endif

	/* lotus phy eye diagram config */
	usb2_eye_config(phy_type);
	/* lotus phy trim config */
	usb2_trim_config(phy_type);
#endif
}
EXPORT_SYMBOL(phy_usb_init);

void xhci_hcd_stop(int index)
{
	unsigned int reg;

	/* por reset */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg |= USB2_PHY_REQ;
	writel(reg, CRG_REG_BASE + USB2_CTRL);
	udelay(U_LEVEL10);

	/* vcc reset */
	reg = readl(CRG_REG_BASE + USB2_CTRL);
	reg |= USB2_VCC_SRST_REQ;
	writel(reg, CRG_REG_BASE + USB2_CTRL);
}
EXPORT_SYMBOL(xhci_hcd_stop);

#ifndef CONFIG_LOTUS_FPGA
/* Some usb device can't be recognize in U-boot because
 * of error state, so we power off them and wait a delay
 * to restart them, similar to unplug and then insert.
 */
void lotus_usb_pwren_control(void)
{
	u32 reg, default_val, delay;

	delay = CONFIG_USB_PWREN_OFF_DELAY ?
		CONFIG_USB_PWREN_OFF_DELAY : 100;

	reg = readl(MISC_REG_BASE + MISC_USB2_CTRL_REG);
	default_val = reg;
	reg &= ~PWREN_MODE_MASK; /* set PWREN_MISC mode */
	reg |= PWREN_OFF; /* turn off PWREN */
	writel(reg, MISC_REG_BASE + MISC_USB2_CTRL_REG);

	mdelay(delay);

	reg = readl(MISC_REG_BASE + MISC_USB2_CTRL_REG);
	reg &= ~PWREN_MASK; /* turn on PWREN */
	writel(reg, MISC_REG_BASE + MISC_USB2_CTRL_REG);

	reg = default_val; /* set PWREN_CTRL mode(default val) */
	writel(reg, MISC_REG_BASE + MISC_USB2_CTRL_REG);
}
#else
void lotus_usb_pwren_control(void)
{
	return;
}
#endif

