/* SPDX-License-Identifier: GPL-2.0 */
#ifndef USB_INCLUDE_DWC3_LOTUS_H
#define USB_INCLUDE_DWC3_LOTUS_H

struct dwc3_host {
	struct device *dev;
	struct clk **clks;
	int num_clocks;
	void __iomem *ctrl_base;
	void __iomem *crg_base;
	void __iomem *misc_base;
	/* usb2 ctrl or usb3 ctrl? */
	int usb_ctrl_type;
	/* host or device mode? */
	int is_usb_host;
	/*
	 * usb_scene: 0-scene2, 1-scene1.
	 * scene1:U3 only + U2.
	 * scene2:U3(compatible to U2).
	 */
	int usb_scene;
	struct reset_control *port_rst;
	u32 crg_offset;
	u32 crg_ctrl_def_mask;
	u32 crg_ctrl_def_val;
};

enum usb_scenes {
	/* U3 CTRL connect U3/U2 PHY */
	LOTUS_USB_SCENE2 = 0,
	/* U3 CTRL connect U3 PHY, U2 CTRL connect U2 PHY */
	LOTUS_USB_SCENE1 = 1,
};

enum usb_ctrl_types {
	LOTUS_DWC_USB2 = 0,			/* usb2 controller */
	LOTUS_DWC_USB3 = 1,			/* usb3 controller */
	LOTUS_USB_CTRL_UNKNOWN = 2,	/* unknown controller */
};

static const char *const usb_ctrl_names[] = {
	[LOTUS_DWC_USB2] = "lotus,dwcusb2",
	[LOTUS_DWC_USB3] = "lotus,dwcusb3",
};

#define DEV_NODE_FLAG0	0
#define DEV_NODE_FLAG1	1
#define DEV_NODE_FLAG2	2

void lotus_u2_ctrl_clk_init(void __iomem *crg_base);
void lotus_u2_ctrl_clk_exit(void __iomem *crg_base);
int lotus_u3_ctrl_clk_resume(void __iomem *crg_base);
void lotus_u2_ctrl_clk_resume(void __iomem *crg_base);
void lotus_u2_ctrl_misc_config(struct dwc3_host *host);
void lotus_u3_ctrl_clk_init(void __iomem *crg_base);
void lotus_u3_ctrl_clk_exit(void __iomem *crg_base);
void lotus_u3_ctrl_misc_config(struct dwc3_host *host);
void lotus_usb_scene_select(struct dwc3_host *host);
unsigned int get_chipid(void);

#endif	/* end of USB_INCLUDE_DWC3_LOTUS_H */
