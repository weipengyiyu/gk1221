/*
 * LAN9500A / LAN9512 Register Definitions
 * Based on SMSC LAN9500A Datasheet Rev 2.0+
 * For Linux kernel use (compatible with smsc95xx driver)
 */

#ifndef _LAN9500A_REGS_H
#define _LAN9500A_REGS_H

/*=========================================================
 * Vendor ID / Product ID (USB level)
 *========================================================*/
#define LAN9500A_VENDOR_ID    0x0424
#define LAN9500A_PRODUCT_ID   0x9500
#define LAN9512_PRODUCT_ID    0x9512

/*=========================================================
 * MAC / EEPROM / PHY Access Registers
 *========================================================*/

/* MAC Control / Status Registers */
#define JM_MAC_CR                 0x0100  /* MAC Control Register */
#define JM_MAC_TX                 0x0104  /* Transmit Control */
#define JM_MAC_RX                 0x0108  /* Receive Control */
#define JM_MAC_HASHH             0x0110  /* Multicast Hash High */
#define JM_MAC_HASHL             0x0114  /* Multicast Hash Low */

/*=========================================================
 * Hardware Configuration Register
 *========================================================*/
#define JM_HW_CFG                0x0140

/* JM_HW_CFG bits */
#define JM_HW_CFG_SMDET           (1 << 24)  /* EEPROM Size Detect */
#define JM_HW_CFG_EEM             (1 << 21)  /* EEPROM Mode */
#define JM_HW_CFG_RMIISEL         (1 << 20)  /* RMII Select (1=RMII, 0=MII) */
#define JM_HW_CFG_PSEL            (1 << 18)  /* PHY Select */
#define JM_HW_CFG_BIR             (1 << 17)  /* Burst In Read */
#define JM_HW_CFG_BOR             (1 << 16)  /* Burst Out Read */
#define JM_HW_CFG_LEDB            (1 << 15)  /* LED Blinking */
#define JM_HW_CFG_TX_FIF_SZ       (0xFF << 8) /* TX FIFO Size */
#define JM_HW_CFG_MBO             (1 << 7)   /* Memory Buffer Owner */
#define JM_HW_CFG_LRST           (1 << 6)   /* MAC/LAN Reset */
#define JM_HW_CFG_PHY_RST        (1 << 4)   /* PHY Reset */

/*=========================================================
 * MAC Control Register (MAC_CR)
 *========================================================*/

/* MAC_CR bits */
#define JM_MAC_CR_RXALL           (1 << 31)  /* Receive All */
#define JM_MAC_CR_RCVOWN          (1 << 23)  /* Receive Own Packets */
#define JM_MAC_CR_LOOPBK          (1 << 21)  /* Loopback Mode */
#define JM_MAC_CR_FDPX            (1 << 20)  /* Full Duplex */
#define JM_MAC_CR_MCPAS           (1 << 19)  /* Multicast Pass */
#define JM_MAC_CR_PRMS            (1 << 18)  /* Promiscuous Mode */
#define JM_MAC_CR_INVFILT         (1 << 17)  /* Inverse Filtering */
#define JM_MAC_CR_PASSBAD         (1 << 16)  /* Pass Bad Frames */
#define JM_MAC_CR_HFILT           (1 << 15)  /* Hash Filtering */
#define JM_MAC_CR_HPFILT          (1 << 14)  /* Hash/Perfect Filter */
#define JM_MAC_CR_LCOLL           (1 << 13)  /* Late Collision */
#define JM_MAC_CR_BCAST           (1 << 12)  /* Broadcast Disable */
#define JM_MAC_CR_DISRTY          (1 << 11)  /* Disable Retry */
#define JM_MAC_CR_PADSTR          (1 << 10)  /* Pad Short Frames */
#define JM_MAC_CR_BOLMT           (0x3 << 8) /* Backoff Limit */
#define JM_MAC_CR_DFCHK           (1 << 7)   /* Deferral Check */
#define JM_MAC_CR_TXEN            (1 << 3)   /* Transmit Enable */
#define JM_MAC_CR_RXEN            (1 << 2)   /* Receive Enable */
#define JM_MAC_CR_RMIIMODE        (1 << 15)  /* RMII Mode (1=RMII, 0=MII) */

/*=========================================================
 * PHY Access Registers
 *========================================================*/
#define JM_PHY_ADDR              0x0144  /* PHY Address Register */
#define JM_PHY_DATA              0x0148  /* PHY Data Register */
#define JM_PHY_CMD               0x014C  /* PHY Command Register */

/* PHY_CMD bits */
#define JM_PHY_CMD_READ          0x60000000
#define JM_PHY_CMD_WRITE         0x50000000
#define JM_PHY_CMD_BUSY          0x80000000

/*=========================================================
 * Interrupt / Status Registers
 *========================================================*/
#define JM_INT_STS               0x0080
#define JM_INT_EN                0x0084

/*=========================================================
 * Power Management
 *========================================================*/
#define JM_PM_CTRL               0x0148

#endif /* _LAN9500A_REGS_H */

