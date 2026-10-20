// SPDX-License-Identifier: GPL-2.0
/*
 * Sony IMX900 CMOS image sensor driver
 *
 * Copyright (c) 2024 Framos. All rights reserved.
 * Copyright (C) 2026 UAB Kurokesu
 *
 * Based on Framos fr_imx900 driver
 */

//#define DEBUG 1

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>

#include <media/v4l2-cci.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-event.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-mediabus.h>

#define IMX900_REG_STANDBY CCI_REG8(0x3000)
#define IMX900_REG_XMSTA CCI_REG8(0x3010)
#define IMX900_REG_INCKSEL_ST0 CCI_REG8(0x3014)
#define IMX900_REG_INCKSEL_ST1 CCI_REG8(0x3015)
#define IMX900_REG_INCKSEL_ST2 CCI_REG8(0x3016)
#define IMX900_REG_INCKSEL_ST3 CCI_REG8(0x3017)
#define IMX900_REG_INCKSEL_ST4 CCI_REG8(0x3018)
#define IMX900_REG_INCKSEL_ST5 CCI_REG8(0x3019)
#define IMX900_REG_INCKSEL_ST6 CCI_REG8(0x301C)
#define IMX900_REG_INCKSEL_ST7 CCI_REG8(0x301D)
#define IMX900_REG_I2CSPICK CCI_REG8(0x303A)
#define IMX900_REG_HVMODE CCI_REG8(0x303C)
#define IMX900_REG_FDG_SEL CCI_REG8(0x30B4)
#define IMX900_REG_VOPB_VBLK_HWIDTH CCI_REG16_LE(0x30D0)
#define IMX900_REG_FINFO_HWIDTH CCI_REG16_LE(0x30D2)
#define IMX900_REG_VMAX CCI_REG24_LE(0x30D4)
#define IMX900_REG_HMAX CCI_REG16_LE(0x30D8)
#define IMX900_REG_GMRWT CCI_REG8(0x30E2)
#define IMX900_REG_GMTWT CCI_REG8(0x30E3)
#define IMX900_REG_GAINDLY CCI_REG8(0x30E5)
#define IMX900_REG_GSDLY CCI_REG8(0x30E6)
#define IMX900_REG_REGHOLD CCI_REG8(0x30F8)
#define IMX900_REG_ROI_MODE CCI_REG8(0x3100)
#define IMX900_REG_FID0_ROI CCI_REG8(0x3104)
#define IMX900_REG_FID0_ROIPH1 CCI_REG16_LE(0x3120)
#define IMX900_REG_FID0_ROIPV1 CCI_REG16_LE(0x3122)
#define IMX900_REG_FID0_ROIWH1 CCI_REG16_LE(0x3124)
#define IMX900_REG_FID0_ROIWV1 CCI_REG16_LE(0x3126)
#define IMX900_REG_ADBIT_MONOSEL CCI_REG8(0x3200)
#define IMX900_REG_HREVERSE_VREVERSE CCI_REG8(0x3204)
#define IMX900_REG_LLBLANK CCI_REG16_LE(0x323C)
#define IMX900_REG_VINT_EN CCI_REG8(0x323E)
#define IMX900_REG_SHS CCI_REG24_LE(0x3240)
#define IMX900_REG_TRIGMODE CCI_REG8(0x3400)
#define IMX900_REG_ODBIT CCI_REG8(0x3430)
#define IMX900_REG_GPO0EXPSSEL_GPO1EXPSSEL CCI_REG8(0x3436)
#define IMX900_REG_GPO2EXPSSEL CCI_REG8(0x3437)
#define IMX900_REG_GAIN_RTS CCI_REG8(0x3502)
#define IMX900_REG_GAIN CCI_REG16_LE(0x3514)
#define IMX900_REG_PGREGEN_PGTHRU_PGCLKEN CCI_REG8(0x3550)
#define IMX900_REG_PGMODE CCI_REG8(0x3551)
#define IMX900_REG_BLKLEVEL CCI_REG16_LE(0x35B4)
#define IMX900_REG_36A8 CCI_REG8(0x36A8)
#define IMX900_REG_36A9 CCI_REG8(0x36A9)
#define IMX900_REG_GMRWT2 CCI_REG8(0x36E2)
#define IMX900_REG_GMRWT3 CCI_REG8(0x36E3)
#define IMX900_REG_SENSOR_INFO CCI_REG16_LE(0x3816)
#define IMX900_REG_LANESEL CCI_REG8(0x3904)
#define IMX900_REG_EAV_SEL_MIPI CCI_REG8(0x3942)
#define IMX900_REG_RD_REGHOLD CCI_REG8(0x3B3E)
#define IMX900_REG_BASECK_FREQ CCI_REG16_LE(0x3C98)
#define IMX900_REG_SCAL_INIT_EN CCI_REG8(0x3CA3)
#define IMX900_REG_THS_PREPARE CCI_REG16_LE(0x3CA8)
#define IMX900_REG_TCLK_POST CCI_REG16_LE(0x3CAA)
#define IMX900_REG_THS_TRAIL CCI_REG16_LE(0x3CAC)
#define IMX900_REG_THS_ZERO CCI_REG16_LE(0x3CAE)
#define IMX900_REG_TCLK_PREPARE CCI_REG16_LE(0x3CB0)
#define IMX900_REG_TCLK_TRAIL CCI_REG16_LE(0x3CB2)
#define IMX900_REG_TLPX CCI_REG16_LE(0x3CB4)
#define IMX900_REG_TCLK_ZERO CCI_REG16_LE(0x3CB6)
#define IMX900_REG_TCLK_PRE CCI_REG16_LE(0x3CB8)
#define IMX900_REG_THS_EXIT CCI_REG16_LE(0x3CBA)
#define IMX900_REG_INCKSEL_N0 CCI_REG8(0x4100)
#define IMX900_REG_INCKSEL_N1 CCI_REG8(0x4101)
#define IMX900_REG_INCKSEL_D0 CCI_REG8(0x4110)
#define IMX900_REG_INCKSEL_D1 CCI_REG8(0x4111)
#define IMX900_REG_INCKSEL_D2 CCI_REG8(0x4112)
#define IMX900_REG_INCKSEL_D3 CCI_REG8(0x4116)
#define IMX900_REG_INCKSEL_STB0 CCI_REG8(0x505C)
#define IMX900_REG_INCKSEL_STB1 CCI_REG8(0x505D)
#define IMX900_REG_INCKSEL_STB2 CCI_REG8(0x505E)
#define IMX900_REG_INCKSEL_STB3 CCI_REG8(0x505F)
#define IMX900_REG_INCKSEL_STB4 CCI_REG8(0x54D0)
#define IMX900_REG_INCKSEL_STB5 CCI_REG8(0x54D1)
#define IMX900_REG_INCKSEL_STB6 CCI_REG8(0x54D2)
#define IMX900_REG_INCKSEL_STB7 CCI_REG8(0x54D3)
#define IMX900_REG_INCKSEL_STB8 CCI_REG8(0x54D4)
#define IMX900_REG_INCKSEL_STB9 CCI_REG8(0x54D5)
#define IMX900_REG_INCKSEL_STB10 CCI_REG8(0x54D6)
#define IMX900_REG_INCKSEL_STB11 CCI_REG8(0x5934)
#define IMX900_REG_INCKSEL_STB12 CCI_REG8(0x5935)
#define IMX900_REG_INCKSEL_STB13 CCI_REG8(0x5936)
#define IMX900_REG_INCKSEL_STB14 CCI_REG8(0x5937)
#define IMX900_REG_INCKSEL_STB15 CCI_REG8(0x59AC)
#define IMX900_REG_INCKSEL_STB16 CCI_REG8(0x59AE)
#define IMX900_REG_INCKSEL_STB17 CCI_REG8(0x59AF)
#define IMX900_REG_INCKSEL_STB18 CCI_REG8(0x5BB8)
#define IMX900_REG_INCKSEL_STB19 CCI_REG8(0x5BBA)
#define IMX900_REG_INCKSEL_STB20 CCI_REG8(0x5BBC)
#define IMX900_REG_INCKSEL_STB21 CCI_REG8(0x5BBD)
#define IMX900_REG_INCKSEL_STB22 CCI_REG8(0x5BBE)
#define IMX900_REG_INCKSEL_STB23 CCI_REG8(0x5BBF)
#define IMX900_REG_INCKSEL_STB24 CCI_REG8(0x5BC0)
#define IMX900_REG_INCKSEL_STB25 CCI_REG8(0x5BC1)
#define IMX900_REG_INCKSEL_STB26 CCI_REG8(0x5BC2)
#define IMX900_REG_INCKSEL_STB27 CCI_REG8(0x5BC3)
#define IMX900_REG_INCKSEL_STB28 CCI_REG8(0x5BCC)

#define IMX900_STANDBY_OFF 0x00
#define IMX900_STANDBY_ON 0x01

#define IMX900_HVMODE_ALL 0x00
#define IMX900_HVMODE_SUB2 0x08
#define IMX900_HVMODE_AVG2X2 0x10
#define IMX900_HVMODE_SUB10 0x18

#define IMX900_FID0_ROIH1ON BIT(0)
#define IMX900_FID0_ROIV1ON BIT(1)

#define IMX900_ADBIT_MONOSEL_RSVD BIT(0)
#define IMX900_MONOSEL_MONO BIT(2)
#define IMX900_ADBIT_8BIT 0x20
#define IMX900_ADBIT_10BIT 0x00
#define IMX900_ADBIT_12BIT 0x10

#define IMX900_VINT_EN BIT(0)
#define IMX900_VINT_EN_NOR BIT(1)
#define IMX900_VINT_EN_READOUT(x) ((x) << 2)

#define IMX900_TRIGMODE_NORMAL 0x00
#define IMX900_TRIGMODE_SEQUENTIAL 0x01
#define IMX900_TRIGMODE_FAST 0x02
#define IMX900_TRIGTIMING_TRIGGER 0x08

#define IMX900_ODBIT_8BIT 0x02
#define IMX900_ODBIT_10BIT 0x00
#define IMX900_ODBIT_12BIT 0x01

#define IMX900_SENSOR_INFO_MONO BIT(15)

#define IMX900_LANESEL_2LANE 0x03
#define IMX900_LANESEL_4LANE 0x02

#define IMX900_K_FACTOR 1000LL
#define IMX900_M_FACTOR 1000000LL
#define IMX900_G_FACTOR 1000000000LL

#define IMX900_FREQ_INCK 24000000
/* Datasheet rounds this to 74.14 MHz */
#define IMX900_FREQ_HMAX_CLK 74142857
#define IMX900_FREQ_LINK_1485 (1485000000 / 2)
#define IMX900_FREQ_LINK_1188 (1188000000 / 2)
#define IMX900_FREQ_LINK_891 (891000000 / 2)

#define IMX900_NUM_SUPPLIES ARRAY_SIZE(imx900_supply_names)

#define IMX900_MIN_INTEGRATION_LINES 1

#define IMX900_ANA_GAIN_MIN 0
#define IMX900_ANA_GAIN_MAX 480
#define IMX900_ANA_GAIN_STEP 1
#define IMX900_ANA_GAIN_DEFAULT 0

#define IMX900_BLACK_LEVEL_MIN 0
#define IMX900_CONVERSION_ANA_GAIN_MIN 30
#define IMX900_BLACK_LEVEL_STEP 1
#define IMX900_MAX_BLACK_LEVEL_8BPP 255
#define IMX900_MAX_BLACK_LEVEL_10BPP 1023
#define IMX900_MAX_BLACK_LEVEL_12BPP 4095
#define IMX900_DEFAULT_BLACK_LEVEL_8BPP 15
#define IMX900_DEFAULT_BLACK_LEVEL_10BPP 60
#define IMX900_DEFAULT_BLACK_LEVEL_12BPP 240
#define IMX900_CONVERSION_ANA_GAIN_DEFAULT 30

#define IMX900_EMBEDDED_LINE_WIDTH 16384
#define IMX900_NUM_EMBEDDED_LINES 1

#define IMX900_NATIVE_WIDTH 2064U
#define IMX900_NATIVE_HEIGHT 1552U
#define IMX900_PIXEL_ARRAY_LEFT 0U
#define IMX900_PIXEL_ARRAY_TOP 0U
#define IMX900_PIXEL_ARRAY_WIDTH 2064U
#define IMX900_PIXEL_ARRAY_HEIGHT 1552U

#define IMX900_DEFAULT_WIDTH 2064
#define IMX900_DEFAULT_HEIGHT 1552
#define IMX900_ROI_MODE_LEFT 72
#define IMX900_ROI_MODE_TOP 240
#define IMX900_ROI_MODE_WIDTH 1920
#define IMX900_ROI_MODE_HEIGHT 1080
#define IMX900_SUBSAMPLING2_MODE_WIDTH 1032
#define IMX900_SUBSAMPLING2_MODE_HEIGHT 776
#define IMX900_SUBSAMPLING10_MODE_WIDTH 2064
#define IMX900_SUBSAMPLING10_MODE_HEIGHT 154
#define IMX900_BINNING_CROP_MODE_LEFT 8
#define IMX900_BINNING_CROP_MODE_TOP 32
#define IMX900_BINNING_CROP_MODE_WIDTH 1024
#define IMX900_BINNING_CROP_MODE_HEIGHT 720

#define V4L2_CID_FRAME_RATE (V4L2_CID_USER_IMX_BASE + 1)
#define V4L2_CID_OPERATION_MODE (V4L2_CID_USER_IMX_BASE + 2)
#define V4L2_CID_GLOBAL_SHUTTER_MODE (V4L2_CID_USER_IMX_BASE + 3)
#define V4L2_CID_CONVERSION_GAIN (V4L2_CID_USER_IMX_BASE + 4)

enum imx900_bit_depth_id {
	IMX900_BIT_DEPTH_ID_8,
	IMX900_BIT_DEPTH_ID_10,
	IMX900_BIT_DEPTH_ID_12,
	IMX900_NUM_BIT_DEPTHS,
};

enum imx900_lane_mode_id {
	IMX900_LANE_MODE_ID_2, /* 2 data lanes */
	IMX900_LANE_MODE_ID_4, /* 4 data lanes */
	IMX900_NUM_LANE_MODES,
};

enum imx900_link_freq_id {
	IMX900_LINK_FREQ_ID_1485,
	IMX900_LINK_FREQ_ID_1188,
	IMX900_LINK_FREQ_ID_891,
};

enum imx900_operation_mode {
	IMX900_OPERATION_MODE_MASTER,
	IMX900_OPERATION_MODE_SLAVE,
};

enum imx900_shutter_mode {
	IMX900_SHUTTER_MODE_NORMAL,
	IMX900_SHUTTER_MODE_SEQUENTIAL_TRIGGER,
	IMX900_SHUTTER_MODE_FAST_TRIGGER,
};

enum {
	IMX900_LOW_CONVERSION_GAIN,
	IMX900_HIGH_CONVERSION_GAIN,
};

enum imx900_pad { IMX900_PAD_IMAGE, IMX900_PAD_METADATA, IMX900_NUM_PADS };

struct imx900_reg_sequence {
	unsigned int num_regs;
	const struct cci_reg_sequence *regs;
};

struct imx900_timing {
	u16 hmax;
	u16 min_vblank;
	u8 link_freq_id;
	u8 gmrwt;
	u8 gmtwt;
	u8 gaindly;
	u8 gsdly;
	u8 reg_36a9;
	u8 gmrwt2;
	u8 gmrwt3;
};

struct imx900_readout {
	struct imx900_reg_sequence regs;
	u8 vint_en;
	struct imx900_timing timing[IMX900_NUM_LANE_MODES]
				   [IMX900_NUM_BIT_DEPTHS];
};

struct imx900_mode {
	unsigned int width;
	unsigned int height;
	unsigned int min_fps;
	struct v4l2_rect crop;
	u32 bayer_codes[IMX900_NUM_BIT_DEPTHS];
	const struct imx900_readout *readout_color;
	const struct imx900_readout *readout_mono;
	struct imx900_reg_sequence regs;
};

static const char *const imx900_supply_names[] = {
	"vana", /* Analog */
	"vdig", /* Digital core */
	"vddl", /* Interface */
};

struct imx900_hw_config {
	struct clk *inck;
	struct regulator_bulk_data supplies[IMX900_NUM_SUPPLIES];
	struct gpio_desc *reset_gpio;
	struct gpio_desc *xmaster;
	enum imx900_lane_mode_id lane_mode;
};

struct imx900 {
	struct v4l2_subdev sd;
	struct media_pad pad[IMX900_NUM_PADS];
	struct regmap *regmap;
	struct imx900_hw_config hw_config;

	struct v4l2_ctrl_handler ctrl_handler;
	struct v4l2_ctrl *pixel_rate;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *gain;
	struct v4l2_ctrl *framerate;
	struct v4l2_ctrl *operation_mode;
	struct v4l2_ctrl *shutter_mode;
	struct v4l2_ctrl *vflip;
	struct v4l2_ctrl *hflip;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *blklvl;
	struct v4l2_ctrl *conversion_gain;

	bool mono;
	u64 line_time;
	u32 frame_length;

	const struct imx900_mode *mode;
	const struct imx900_timing *timing;
};

static inline struct imx900 *to_imx900(struct v4l2_subdev *_sd)
{
	return container_of(_sd, struct imx900, sd);
}

static const struct cci_reg_sequence imx900_regs_common[] = {
	{ IMX900_REG_INCKSEL_ST0, 0x13 },   { IMX900_REG_INCKSEL_ST1, 0x5E },
	{ IMX900_REG_INCKSEL_ST2, 0x30 },   { IMX900_REG_INCKSEL_ST3, 0x01 },
	{ IMX900_REG_INCKSEL_ST4, 0x76 },   { IMX900_REG_INCKSEL_ST5, 0x00 },
	{ IMX900_REG_INCKSEL_ST6, 0x76 },   { IMX900_REG_INCKSEL_ST7, 0x00 },
	{ IMX900_REG_I2CSPICK, 0x14 },	    { IMX900_REG_BASECK_FREQ, 0x0600 },
	{ IMX900_REG_INCKSEL_N0, 0xA4 },    { IMX900_REG_INCKSEL_N1, 0x15 },
	{ IMX900_REG_INCKSEL_STB0, 0xAC },  { IMX900_REG_INCKSEL_STB1, 0x01 },
	{ IMX900_REG_INCKSEL_STB2, 0xAC },  { IMX900_REG_INCKSEL_STB3, 0x01 },
	{ IMX900_REG_INCKSEL_STB4, 0xCF },  { IMX900_REG_INCKSEL_STB5, 0x00 },
	{ IMX900_REG_INCKSEL_STB6, 0xF9 },  { IMX900_REG_INCKSEL_STB7, 0x00 },
	{ IMX900_REG_INCKSEL_STB8, 0xB3 },  { IMX900_REG_INCKSEL_STB9, 0x00 },
	{ IMX900_REG_INCKSEL_STB10, 0x00 }, { IMX900_REG_INCKSEL_STB11, 0xAC },
	{ IMX900_REG_INCKSEL_STB12, 0x01 }, { IMX900_REG_INCKSEL_STB13, 0xAC },
	{ IMX900_REG_INCKSEL_STB14, 0x01 }, { IMX900_REG_INCKSEL_STB15, 0x00 },
	{ IMX900_REG_INCKSEL_STB16, 0xDD }, { IMX900_REG_INCKSEL_STB17, 0x00 },
	{ IMX900_REG_INCKSEL_STB18, 0x3B }, { IMX900_REG_INCKSEL_STB19, 0x25 },
	{ IMX900_REG_INCKSEL_STB20, 0x7F }, { IMX900_REG_INCKSEL_STB21, 0x00 },
	{ IMX900_REG_INCKSEL_STB22, 0x52 }, { IMX900_REG_INCKSEL_STB23, 0x01 },
	{ IMX900_REG_INCKSEL_STB24, 0x96 }, { IMX900_REG_INCKSEL_STB25, 0x01 },
	{ IMX900_REG_INCKSEL_STB26, 0x02 }, { IMX900_REG_INCKSEL_STB27, 0x01 },
	{ IMX900_REG_INCKSEL_STB28, 0x00 }, { IMX900_REG_TCLK_PRE, 0x000F },
	{ IMX900_REG_EAV_SEL_MIPI, 0x03 },  { IMX900_REG_GAIN_RTS, 0x09 },
	{ CCI_REG8(0x32B6), 0x3A },	    { CCI_REG8(0x3312), 0x39 },
	{ CCI_REG8(0x34D4), 0x78 },	    { CCI_REG8(0x34D5), 0x27 },
	{ CCI_REG8(0x34D8), 0xA9 },	    { CCI_REG8(0x34D9), 0x5A },
	{ CCI_REG8(0x34F9), 0x12 },	    { CCI_REG8(0x3528), 0x00 },
	{ CCI_REG8(0x352A), 0x00 },	    { CCI_REG8(0x352C), 0x00 },
	{ CCI_REG8(0x352E), 0x00 },	    { CCI_REG8(0x3542), 0x03 },
	{ CCI_REG8(0x3549), 0x2A },	    { CCI_REG8(0x354A), 0x20 },
	{ CCI_REG8(0x354B), 0x0C },	    { CCI_REG8(0x359C), 0x19 },
	{ CCI_REG8(0x359E), 0x3F },	    { CCI_REG8(0x35EA), 0xF0 },
	{ CCI_REG8(0x35F4), 0x03 },	    { CCI_REG8(0x35F8), 0x01 },
	{ CCI_REG8(0x3600), 0x00 },	    { CCI_REG8(0x3614), 0x00 },
	{ CCI_REG8(0x362A), 0xEC },	    { CCI_REG8(0x362B), 0x1F },
	{ CCI_REG8(0x362E), 0xF8 },	    { CCI_REG8(0x362F), 0x1F },
	{ CCI_REG8(0x3630), 0x5C },	    { CCI_REG8(0x3648), 0xC6 },
	{ CCI_REG8(0x364A), 0xEC },	    { CCI_REG8(0x364B), 0x1F },
	{ CCI_REG8(0x364C), 0xDE },	    { CCI_REG8(0x364E), 0xF8 },
	{ CCI_REG8(0x364F), 0x1F },	    { CCI_REG8(0x3652), 0xEC },
	{ CCI_REG8(0x3653), 0x1F },	    { CCI_REG8(0x3656), 0xF8 },
	{ CCI_REG8(0x3657), 0x1F },	    { CCI_REG8(0x3658), 0x5C },
	{ CCI_REG8(0x3670), 0xC6 },	    { CCI_REG8(0x3672), 0xEC },
	{ CCI_REG8(0x3673), 0x1F },	    { CCI_REG8(0x3674), 0xDE },
	{ CCI_REG8(0x3676), 0xF8 },	    { CCI_REG8(0x3677), 0x1F },
	{ CCI_REG8(0x367A), 0xEC },	    { CCI_REG8(0x367B), 0x1F },
	{ CCI_REG8(0x367E), 0xF8 },	    { CCI_REG8(0x367F), 0x1F },
	{ CCI_REG8(0x3698), 0xC6 },	    { CCI_REG8(0x369A), 0xEC },
	{ CCI_REG8(0x369B), 0x1F },	    { CCI_REG8(0x369C), 0xDE },
	{ CCI_REG8(0x369E), 0xF8 },	    { CCI_REG8(0x369F), 0x1F },
	{ CCI_REG8(0x36B0), 0x28 },	    { CCI_REG8(0x36B1), 0x00 },
	{ CCI_REG8(0x36B2), 0xF8 },	    { CCI_REG8(0x36B3), 0x1F },
	{ CCI_REG8(0x36BC), 0x28 },	    { CCI_REG8(0x36BD), 0x00 },
	{ CCI_REG8(0x36BE), 0xF8 },	    { CCI_REG8(0x36BF), 0x1F },
	{ CCI_REG8(0x36D4), 0xEF },	    { CCI_REG8(0x36D5), 0x01 },
	{ CCI_REG8(0x36D6), 0x94 },	    { CCI_REG8(0x36D7), 0x03 },
	{ CCI_REG8(0x36D8), 0xEF },	    { CCI_REG8(0x36D9), 0x01 },
	{ CCI_REG8(0x36DA), 0x94 },	    { CCI_REG8(0x36DB), 0x03 },
	{ CCI_REG8(0x36DC), 0x9B },	    { CCI_REG8(0x36DD), 0x09 },
	{ CCI_REG8(0x36DE), 0x57 },	    { CCI_REG8(0x36DF), 0x11 },
	{ CCI_REG8(0x36E0), 0xEB },	    { CCI_REG8(0x36E1), 0x17 },
	{ CCI_REG8(0x37AC), 0x0E },	    { CCI_REG8(0x37AE), 0x14 },
	{ CCI_REG8(0x38E8), 0x82 },	    { CCI_REG8(0x5032), 0xFF },
	{ CCI_REG8(0x5038), 0x00 },	    { CCI_REG8(0x5039), 0x00 },
	{ CCI_REG8(0x503A), 0xF6 },	    { CCI_REG8(0x5078), 0x09 },
	{ CCI_REG8(0x507B), 0x11 },	    { CCI_REG8(0x507C), 0xFF },
	{ CCI_REG8(0x531C), 0x48 },	    { CCI_REG8(0x531E), 0x52 },
	{ CCI_REG8(0x5320), 0x48 },	    { CCI_REG8(0x5322), 0x52 },
	{ CCI_REG8(0x5324), 0x48 },	    { CCI_REG8(0x5326), 0x52 },
	{ CCI_REG8(0x5328), 0x48 },	    { CCI_REG8(0x532A), 0x52 },
	{ CCI_REG8(0x532C), 0x48 },	    { CCI_REG8(0x532E), 0x52 },
	{ CCI_REG8(0x5330), 0x48 },	    { CCI_REG8(0x5332), 0x52 },
	{ CCI_REG8(0x5334), 0x48 },	    { CCI_REG8(0x5336), 0x52 },
	{ CCI_REG8(0x5338), 0x48 },	    { CCI_REG8(0x533A), 0x52 },
	{ CCI_REG8(0x54D6), 0x00 },	    { CCI_REG8(0x5545), 0xA7 },
	{ CCI_REG8(0x5546), 0x14 },	    { CCI_REG8(0x5547), 0x14 },
	{ CCI_REG8(0x5548), 0x14 },	    { CCI_REG8(0x5550), 0x0A },
	{ CCI_REG8(0x5551), 0x0A },	    { CCI_REG8(0x5552), 0x0A },
	{ CCI_REG8(0x5553), 0x6A },	    { CCI_REG8(0x5589), 0x0E },
	{ CCI_REG8(0x5704), 0x0E },	    { CCI_REG8(0x5705), 0x14 },
	{ CCI_REG8(0x5832), 0x54 },	    { CCI_REG8(0x5836), 0x54 },
	{ CCI_REG8(0x583A), 0x54 },	    { CCI_REG8(0x583E), 0x54 },
	{ CCI_REG8(0x5842), 0x54 },	    { CCI_REG8(0x5846), 0x54 },
	{ CCI_REG8(0x584A), 0x54 },	    { CCI_REG8(0x584E), 0x54 },
	{ CCI_REG8(0x5852), 0x54 },	    { CCI_REG8(0x5856), 0x54 },
	{ CCI_REG8(0x585A), 0x54 },	    { CCI_REG8(0x585E), 0x54 },
	{ CCI_REG8(0x5862), 0x54 },	    { CCI_REG8(0x5866), 0x54 },
	{ CCI_REG8(0x586A), 0x54 },	    { CCI_REG8(0x586E), 0x54 },
	{ CCI_REG8(0x5872), 0x54 },	    { CCI_REG8(0x5876), 0x54 },
	{ CCI_REG8(0x587A), 0x54 },	    { CCI_REG8(0x587E), 0x54 },
	{ CCI_REG8(0x5882), 0x54 },	    { CCI_REG8(0x5886), 0x54 },
	{ CCI_REG8(0x588A), 0x54 },	    { CCI_REG8(0x588E), 0x54 },
	{ CCI_REG8(0x5902), 0xB0 },	    { CCI_REG8(0x5903), 0x04 },
	{ CCI_REG8(0x590A), 0xB0 },	    { CCI_REG8(0x590B), 0x04 },
	{ CCI_REG8(0x590C), 0xB0 },	    { CCI_REG8(0x590D), 0x09 },
	{ CCI_REG8(0x590E), 0xC4 },	    { CCI_REG8(0x590F), 0x09 },
	{ CCI_REG8(0x5939), 0x08 },	    { CCI_REG8(0x59AC), 0x00 },
	{ CCI_REG8(0x59C1), 0x00 },	    { CCI_REG8(0x59D4), 0x00 },
	{ CCI_REG8(0x5B4D), 0x24 },	    { CCI_REG8(0x5B81), 0x36 },
	{ CCI_REG8(0x5BB5), 0x09 },	    { CCI_REG8(0x5BC9), 0x11 },
	{ CCI_REG8(0x5BCC), 0x00 },	    { CCI_REG8(0x5BD8), 0x00 },
	{ CCI_REG8(0x5BD9), 0x00 },	    { CCI_REG8(0x5BDC), 0x1D },
	{ CCI_REG8(0x5BDD), 0x00 },	    { CCI_REG8(0x5BE0), 0x1E },
	{ CCI_REG8(0x5BE1), 0x00 },	    { CCI_REG8(0x5BE4), 0x3B },
	{ CCI_REG8(0x5BE5), 0x00 },	    { CCI_REG8(0x5BE8), 0x3C },
	{ CCI_REG8(0x5BE9), 0x00 },	    { CCI_REG8(0x5BEC), 0x59 },
	{ CCI_REG8(0x5BED), 0x00 },	    { CCI_REG8(0x5BF0), 0x5A },
	{ CCI_REG8(0x5BF1), 0x00 },	    { CCI_REG8(0x5BF4), 0x77 },
	{ CCI_REG8(0x5BF5), 0x00 },	    { CCI_REG8(0x5C00), 0x00 },
	{ CCI_REG8(0x5E04), 0x13 },	    { CCI_REG8(0x5E05), 0x05 },
	{ CCI_REG8(0x5E06), 0x02 },	    { CCI_REG8(0x5E07), 0x00 },
	{ CCI_REG8(0x5E14), 0x14 },	    { CCI_REG8(0x5E15), 0x05 },
	{ CCI_REG8(0x5E16), 0x01 },	    { CCI_REG8(0x5E17), 0x00 },
	{ CCI_REG8(0x5E34), 0x08 },	    { CCI_REG8(0x5E35), 0x05 },
	{ CCI_REG8(0x5E36), 0x02 },	    { CCI_REG8(0x5E37), 0x00 },
	{ CCI_REG8(0x5E44), 0x09 },	    { CCI_REG8(0x5E45), 0x05 },
	{ CCI_REG8(0x5E46), 0x01 },	    { CCI_REG8(0x5E47), 0x00 },
	{ CCI_REG8(0x5E98), 0x7C },	    { CCI_REG8(0x5E99), 0x09 },
	{ CCI_REG8(0x5EB8), 0x7E },	    { CCI_REG8(0x5EB9), 0x09 },
	{ CCI_REG8(0x5EC8), 0x18 },	    { CCI_REG8(0x5EC9), 0x09 },
	{ CCI_REG8(0x5ECA), 0xE8 },	    { CCI_REG8(0x5ECB), 0x03 },
	{ CCI_REG8(0x5ED8), 0x1A },	    { CCI_REG8(0x5ED9), 0x09 },
	{ CCI_REG8(0x5EDA), 0xE6 },	    { CCI_REG8(0x5EDB), 0x03 },
	{ CCI_REG8(0x5F08), 0x18 },	    { CCI_REG8(0x5F09), 0x09 },
	{ CCI_REG8(0x5F0A), 0xE8 },	    { CCI_REG8(0x5F0B), 0x03 },
	{ CCI_REG8(0x5F18), 0x1A },	    { CCI_REG8(0x5F19), 0x09 },
	{ CCI_REG8(0x5F1A), 0xE6 },	    { CCI_REG8(0x5F1B), 0x03 },
	{ CCI_REG8(0x5F38), 0x18 },	    { CCI_REG8(0x5F39), 0x09 },
	{ CCI_REG8(0x5F3A), 0xE8 },	    { CCI_REG8(0x5F3B), 0x03 },
	{ CCI_REG8(0x5F48), 0x1A },	    { CCI_REG8(0x5F49), 0x09 },
	{ CCI_REG8(0x5F4A), 0xE6 },	    { CCI_REG8(0x5F4B), 0x03 },
	{ CCI_REG8(0x5F68), 0x18 },	    { CCI_REG8(0x5F69), 0x09 },
	{ CCI_REG8(0x5F6A), 0xE8 },	    { CCI_REG8(0x5F6B), 0x03 },
	{ CCI_REG8(0x5F78), 0x1A },	    { CCI_REG8(0x5F79), 0x09 },
	{ CCI_REG8(0x5F7A), 0xE6 },	    { CCI_REG8(0x5F7B), 0x03 },
	{ CCI_REG8(0x60B4), 0x1E },	    { CCI_REG8(0x60C0), 0x1F },
	{ CCI_REG8(0x6178), 0x7C },	    { CCI_REG8(0x6179), 0x09 },
	{ CCI_REG8(0x6198), 0x7E },	    { CCI_REG8(0x6199), 0x09 },
	{ CCI_REG8(0x6278), 0x18 },	    { CCI_REG8(0x6279), 0x09 },
	{ CCI_REG8(0x627A), 0xE8 },	    { CCI_REG8(0x627B), 0x03 },
	{ CCI_REG8(0x6288), 0x1A },	    { CCI_REG8(0x6289), 0x09 },
	{ CCI_REG8(0x628A), 0xE6 },	    { CCI_REG8(0x628B), 0x03 },
	{ CCI_REG8(0x62A8), 0x18 },	    { CCI_REG8(0x62A9), 0x09 },
	{ CCI_REG8(0x62AA), 0xE8 },	    { CCI_REG8(0x62AB), 0x03 },
	{ CCI_REG8(0x62B8), 0x1A },	    { CCI_REG8(0x62B9), 0x09 },
	{ CCI_REG8(0x62BA), 0xE6 },	    { CCI_REG8(0x62BB), 0x03 },
	{ CCI_REG8(0x62D8), 0x18 },	    { CCI_REG8(0x62D9), 0x09 },
	{ CCI_REG8(0x62DA), 0xE8 },	    { CCI_REG8(0x62DB), 0x03 },
	{ CCI_REG8(0x62E8), 0x1A },	    { CCI_REG8(0x62E9), 0x09 },
	{ CCI_REG8(0x62EA), 0xE6 },	    { CCI_REG8(0x62EB), 0x03 },
	{ CCI_REG8(0x6318), 0x18 },	    { CCI_REG8(0x6319), 0x09 },
	{ CCI_REG8(0x631A), 0xE8 },	    { CCI_REG8(0x631B), 0x03 },
	{ CCI_REG8(0x6328), 0x1A },	    { CCI_REG8(0x6329), 0x09 },
	{ CCI_REG8(0x632A), 0xE6 },	    { CCI_REG8(0x632B), 0x03 },
	{ CCI_REG8(0x6398), 0x1E },	    { CCI_REG8(0x63A4), 0x1F },
	{ CCI_REG8(0x6501), 0x01 },	    { CCI_REG8(0x6505), 0x00 },
	{ CCI_REG8(0x6508), 0x00 },	    { CCI_REG8(0x650C), 0x01 },
	{ CCI_REG8(0x6510), 0x00 },	    { CCI_REG8(0x6514), 0x01 },
	{ CCI_REG8(0x6519), 0x01 },	    { CCI_REG8(0x651D), 0x00 },
	{ CCI_REG8(0x6528), 0x00 },	    { CCI_REG8(0x652C), 0x01 },
	{ CCI_REG8(0x6531), 0x01 },	    { CCI_REG8(0x6535), 0x00 },
	{ CCI_REG8(0x6538), 0x00 },	    { CCI_REG8(0x653C), 0x01 },
	{ CCI_REG8(0x6541), 0x01 },	    { CCI_REG8(0x6545), 0x00 },
	{ CCI_REG8(0x6549), 0x01 },	    { CCI_REG8(0x654D), 0x00 },
	{ CCI_REG8(0x6558), 0x00 },	    { CCI_REG8(0x655C), 0x01 },
	{ CCI_REG8(0x6560), 0x00 },	    { CCI_REG8(0x6564), 0x01 },
	{ CCI_REG8(0x6571), 0x01 },	    { CCI_REG8(0x6575), 0x00 },
	{ CCI_REG8(0x6579), 0x01 },	    { CCI_REG8(0x657D), 0x00 },
	{ CCI_REG8(0x6588), 0x00 },	    { CCI_REG8(0x658C), 0x01 },
	{ CCI_REG8(0x6590), 0x00 },	    { CCI_REG8(0x6594), 0x01 },
	{ CCI_REG8(0x6598), 0x00 },	    { CCI_REG8(0x659C), 0x01 },
	{ CCI_REG8(0x65A0), 0x00 },	    { CCI_REG8(0x65A4), 0x01 },
	{ CCI_REG8(0x65B0), 0x00 },	    { CCI_REG8(0x65B4), 0x01 },
	{ CCI_REG8(0x65B9), 0x00 },	    { CCI_REG8(0x65BD), 0x00 },
	{ CCI_REG8(0x65C1), 0x00 },	    { CCI_REG8(0x65C9), 0x00 },
	{ CCI_REG8(0x65CC), 0x00 },	    { CCI_REG8(0x65D0), 0x00 },
	{ CCI_REG8(0x65D4), 0x00 },	    { CCI_REG8(0x65DC), 0x00 },
};

static const struct cci_reg_sequence imx900_regs_raw8[] = {
	{ IMX900_REG_ODBIT, IMX900_ODBIT_8BIT },
	{ CCI_REG8(0x5572), 0x5F },
	{ CCI_REG8(0x5613), 0xAF },
};

static const struct cci_reg_sequence imx900_regs_raw10[] = {
	{ IMX900_REG_ODBIT, IMX900_ODBIT_10BIT },
	{ CCI_REG8(0x5572), 0x5F },
	{ CCI_REG8(0x5613), 0xAF },
};

static const struct cci_reg_sequence imx900_regs_raw12[] = {
	{ IMX900_REG_ODBIT, IMX900_ODBIT_12BIT },
	{ CCI_REG8(0x5572), 0x1F },
	{ CCI_REG8(0x5613), 0x8F },
};

/* All-pixel mode */
static const struct cci_reg_sequence imx900_regs_2064x1552[] = {
	{ IMX900_REG_HVMODE, IMX900_HVMODE_ALL },
	{ IMX900_REG_VOPB_VBLK_HWIDTH, IMX900_DEFAULT_WIDTH },
	{ IMX900_REG_FINFO_HWIDTH, IMX900_DEFAULT_WIDTH },
	{ IMX900_REG_FID0_ROI, 0x00 },
};

/* ROI mode */
static const struct cci_reg_sequence imx900_regs_1920x1080[] = {
	{ IMX900_REG_HVMODE, IMX900_HVMODE_ALL },
	{ IMX900_REG_VOPB_VBLK_HWIDTH, IMX900_ROI_MODE_WIDTH },
	{ IMX900_REG_FINFO_HWIDTH, IMX900_ROI_MODE_WIDTH },
	{ IMX900_REG_FID0_ROI, IMX900_FID0_ROIH1ON | IMX900_FID0_ROIV1ON },
	{ IMX900_REG_FID0_ROIPH1, IMX900_ROI_MODE_LEFT },
	{ IMX900_REG_FID0_ROIPV1, IMX900_ROI_MODE_TOP },
	{ IMX900_REG_FID0_ROIWH1, IMX900_ROI_MODE_WIDTH },
	{ IMX900_REG_FID0_ROIWV1, IMX900_ROI_MODE_HEIGHT },
};

/* Subsampling 1/2 mode */
static const struct cci_reg_sequence imx900_regs_1032x776[] = {
	{ IMX900_REG_HVMODE, IMX900_HVMODE_SUB2 },
	{ IMX900_REG_VOPB_VBLK_HWIDTH, IMX900_SUBSAMPLING2_MODE_WIDTH },
	{ IMX900_REG_FINFO_HWIDTH, IMX900_SUBSAMPLING2_MODE_WIDTH },
	{ IMX900_REG_FID0_ROI, 0x00 },
};

/* Subsampling 1/10 mode */
static const struct cci_reg_sequence imx900_regs_2064x154[] = {
	{ IMX900_REG_HVMODE, IMX900_HVMODE_SUB10 },
	{ IMX900_REG_VOPB_VBLK_HWIDTH, IMX900_SUBSAMPLING10_MODE_WIDTH },
	{ IMX900_REG_FINFO_HWIDTH, IMX900_SUBSAMPLING10_MODE_WIDTH },
	{ IMX900_REG_FID0_ROI, 0x00 },
};

/* Binning-crop mode */
static const struct cci_reg_sequence imx900_regs_1024x720[] = {
	{ IMX900_REG_HVMODE, IMX900_HVMODE_AVG2X2 },
	{ IMX900_REG_VOPB_VBLK_HWIDTH, IMX900_BINNING_CROP_MODE_WIDTH },
	{ IMX900_REG_FINFO_HWIDTH, IMX900_BINNING_CROP_MODE_WIDTH },
	{ IMX900_REG_FID0_ROI, IMX900_FID0_ROIH1ON | IMX900_FID0_ROIV1ON },
	{ IMX900_REG_FID0_ROIPH1, IMX900_BINNING_CROP_MODE_LEFT },
	{ IMX900_REG_FID0_ROIPV1, IMX900_BINNING_CROP_MODE_TOP },
	{ IMX900_REG_FID0_ROIWH1, IMX900_BINNING_CROP_MODE_WIDTH },
	{ IMX900_REG_FID0_ROIWV1, IMX900_BINNING_CROP_MODE_HEIGHT },
};

static const struct cci_reg_sequence imx900_regs_mipi_1485[] = {
	{ IMX900_REG_SCAL_INIT_EN, 0x01 }, { IMX900_REG_THS_PREPARE, 0x005F },
	{ IMX900_REG_TCLK_POST, 0x00AF },  { IMX900_REG_THS_TRAIL, 0x005F },
	{ IMX900_REG_THS_ZERO, 0x00AF },   { IMX900_REG_TCLK_PREPARE, 0x005F },
	{ IMX900_REG_TCLK_TRAIL, 0x005F }, { IMX900_REG_TLPX, 0x004F },
	{ IMX900_REG_TCLK_ZERO, 0x019F },  { IMX900_REG_THS_EXIT, 0x009F },
	{ IMX900_REG_INCKSEL_D0, 0xF4 },   { IMX900_REG_INCKSEL_D1, 0x9E },
	{ IMX900_REG_INCKSEL_D2, 0x0C },   { IMX900_REG_INCKSEL_D3, 0xD8 },
};

static const struct cci_reg_sequence imx900_regs_mipi_1188[] = {
	{ IMX900_REG_SCAL_INIT_EN, 0x00 }, { IMX900_REG_THS_PREPARE, 0x004F },
	{ IMX900_REG_TCLK_POST, 0x009F },  { IMX900_REG_THS_TRAIL, 0x004F },
	{ IMX900_REG_THS_ZERO, 0x009F },   { IMX900_REG_TCLK_PREPARE, 0x004F },
	{ IMX900_REG_TCLK_TRAIL, 0x004F }, { IMX900_REG_TLPX, 0x003F },
	{ IMX900_REG_TCLK_ZERO, 0x014F },  { IMX900_REG_THS_EXIT, 0x007F },
	{ IMX900_REG_INCKSEL_D0, 0xC4 },   { IMX900_REG_INCKSEL_D1, 0x98 },
	{ IMX900_REG_INCKSEL_D2, 0x0C },   { IMX900_REG_INCKSEL_D3, 0xD8 },
};

static const struct cci_reg_sequence imx900_regs_mipi_891[] = {
	{ IMX900_REG_SCAL_INIT_EN, 0x00 }, { IMX900_REG_THS_PREPARE, 0x003F },
	{ IMX900_REG_TCLK_POST, 0x007F },  { IMX900_REG_THS_TRAIL, 0x003F },
	{ IMX900_REG_THS_ZERO, 0x007F },   { IMX900_REG_TCLK_PREPARE, 0x003F },
	{ IMX900_REG_TCLK_TRAIL, 0x003F }, { IMX900_REG_TLPX, 0x003F },
	{ IMX900_REG_TCLK_ZERO, 0x010F },  { IMX900_REG_THS_EXIT, 0x006F },
	{ IMX900_REG_INCKSEL_D0, 0x24 },   { IMX900_REG_INCKSEL_D1, 0x25 },
	{ IMX900_REG_INCKSEL_D2, 0x0D },   { IMX900_REG_INCKSEL_D3, 0xC8 },
};

/* all pixel and roi mode common for color and mono */
static const struct cci_reg_sequence imx900_regs_readout_all_roi[] = {
	{ IMX900_REG_LLBLANK, 0x000F },
	{ CCI_REG8(0x3521), 0x1A },
	{ CCI_REG8(0x3546), 0x06 },
};

static const struct cci_reg_sequence imx900_regs_readout_sub2_color[] = {
	{ IMX900_REG_LLBLANK, 0x000B },
	{ CCI_REG8(0x3521), 0x0E },
	{ CCI_REG8(0x3546), 0x03 },
};

/* 1/2 subsampling for mono and binning for mono settings are common */
static const struct cci_reg_sequence imx900_regs_readout_sub2_bin_mono[] = {
	{ IMX900_REG_LLBLANK, 0x000D },
	{ CCI_REG8(0x3521), 0x0E },
	{ CCI_REG8(0x3546), 0x03 },
};

/* 1/10 subsampling settings common for color and mono */
static const struct cci_reg_sequence imx900_regs_readout_sub10[] = {
	{ IMX900_REG_LLBLANK, 0x000B },
	{ CCI_REG8(0x3521), 0x1A },
	{ CCI_REG8(0x3546), 0x06 },
};

static const s64 imx900_link_freqs[] = {
	[IMX900_LINK_FREQ_ID_1485] = IMX900_FREQ_LINK_1485,
	[IMX900_LINK_FREQ_ID_1188] = IMX900_FREQ_LINK_1188,
	[IMX900_LINK_FREQ_ID_891] = IMX900_FREQ_LINK_891,
};

static const u8 imx900_lanesel[] = {
	[IMX900_LANE_MODE_ID_2] = IMX900_LANESEL_2LANE,
	[IMX900_LANE_MODE_ID_4] = IMX900_LANESEL_4LANE,
};

static const u8 imx900_adbit[] = {
	[IMX900_BIT_DEPTH_ID_8] = IMX900_ADBIT_8BIT,
	[IMX900_BIT_DEPTH_ID_10] = IMX900_ADBIT_10BIT,
	[IMX900_BIT_DEPTH_ID_12] = IMX900_ADBIT_12BIT,
};

static const struct imx900_reg_sequence imx900_regs_mipi[] = {
	[IMX900_LINK_FREQ_ID_1485] = {
		.regs = imx900_regs_mipi_1485,
		.num_regs = ARRAY_SIZE(imx900_regs_mipi_1485),
	},
	[IMX900_LINK_FREQ_ID_1188] = {
		.regs = imx900_regs_mipi_1188,
		.num_regs = ARRAY_SIZE(imx900_regs_mipi_1188),
	},
	[IMX900_LINK_FREQ_ID_891] = {
		.regs = imx900_regs_mipi_891,
		.num_regs = ARRAY_SIZE(imx900_regs_mipi_891),
	},
};

static const struct imx900_reg_sequence imx900_regs_format[] = {
	[IMX900_BIT_DEPTH_ID_8] = {
		.regs = imx900_regs_raw8,
		.num_regs = ARRAY_SIZE(imx900_regs_raw8),
	},
	[IMX900_BIT_DEPTH_ID_10] = {
		.regs = imx900_regs_raw10,
		.num_regs = ARRAY_SIZE(imx900_regs_raw10),
	},
	[IMX900_BIT_DEPTH_ID_12] = {
		.regs = imx900_regs_raw12,
		.num_regs = ARRAY_SIZE(imx900_regs_raw12),
	},
};

/* All-pixel scan */
static const struct imx900_readout imx900_readout_all = {
	.regs = {
		.regs = imx900_regs_readout_all_roi,
		.num_regs = ARRAY_SIZE(imx900_regs_readout_all_roi),
	},
	.vint_en = IMX900_VINT_EN_READOUT(7),
	.timing = {
		[IMX900_LANE_MODE_ID_2] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x1CC,
				.min_vblank = 164,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x16,
				.gmtwt = 0x33,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x27,
				.gmrwt2 = 0x11,
				.gmrwt3 = 0x1F,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x233,
				.min_vblank = 145,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x12,
				.gmtwt = 0x2A,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x20,
				.gmrwt2 = 0x0E,
				.gmrwt3 = 0x1A,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x29A,
				.min_vblank = 129,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x10,
				.gmtwt = 0x23,
				.gaindly = 0x01,
				.gsdly = 0x01,
				.reg_36a9 = 0x1B,
				.gmrwt2 = 0x0B,
				.gmrwt3 = 0x15,
			},
		},
		[IMX900_LANE_MODE_ID_4] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x19C,
				.min_vblank = 175,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x19,
				.gmtwt = 0x39,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x2B,
				.gmrwt2 = 0x12,
				.gmrwt3 = 0x23,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x1F2,
				.min_vblank = 155,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x15,
				.gmtwt = 0x2F,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x24,
				.gmrwt2 = 0x0F,
				.gmrwt3 = 0x1C,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x262,
				.min_vblank = 136,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x11,
				.gmtwt = 0x26,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x1D,
				.gmrwt2 = 0x0C,
				.gmrwt3 = 0x17,
			},
		},
	},
};

/* ROI */
static const struct imx900_readout imx900_readout_roi = {
	.regs = {
		.regs = imx900_regs_readout_all_roi,
		.num_regs = ARRAY_SIZE(imx900_regs_readout_all_roi),
	},
	.vint_en = IMX900_VINT_EN_READOUT(7),
	.timing = {
		[IMX900_LANE_MODE_ID_2] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x1CC,
				.min_vblank = 164,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x16,
				.gmtwt = 0x33,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x27,
				.gmrwt2 = 0x11,
				.gmrwt3 = 0x1F,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x233,
				.min_vblank = 145,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x12,
				.gmtwt = 0x2A,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x20,
				.gmrwt2 = 0x0E,
				.gmrwt3 = 0x1A,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x29A,
				.min_vblank = 130,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x10,
				.gmtwt = 0x23,
				.gaindly = 0x01,
				.gsdly = 0x01,
				.reg_36a9 = 0x1B,
				.gmrwt2 = 0x0B,
				.gmrwt3 = 0x15,
			},
		},
		[IMX900_LANE_MODE_ID_4] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x19C,
				.min_vblank = 175,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x19,
				.gmtwt = 0x39,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x2B,
				.gmrwt2 = 0x12,
				.gmrwt3 = 0x23,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x17A,
				.min_vblank = 186,
				.link_freq_id = IMX900_LINK_FREQ_ID_1188,
				.gmrwt = 0x1B,
				.gmtwt = 0x3E,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x2F,
				.gmrwt2 = 0x14,
				.gmrwt3 = 0x26,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x262,
				.min_vblank = 136,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x11,
				.gmtwt = 0x26,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x1D,
				.gmrwt2 = 0x0C,
				.gmrwt3 = 0x17,
			},
		},
	},
};

/* 1/2 subsampling on the color variant */
static const struct imx900_readout imx900_readout_sub2_color = {
	.regs = {
		.regs = imx900_regs_readout_sub2_color,
		.num_regs = ARRAY_SIZE(imx900_regs_readout_sub2_color),
	},
	.vint_en = IMX900_VINT_EN_READOUT(5),
	.timing = {
		[IMX900_LANE_MODE_ID_2] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x152,
				.min_vblank = 181,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x1E,
				.gmtwt = 0x45,
				.gaindly = 0x02,
				.gsdly = 0x02,
				.reg_36a9 = 0x35,
				.gmrwt2 = 0x17,
				.gmrwt3 = 0x2B,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x16C,
				.min_vblank = 169,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x1C,
				.gmtwt = 0x40,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x31,
				.gmrwt2 = 0x15,
				.gmrwt3 = 0x27,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x262,
				.min_vblank = 114,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x11,
				.gmtwt = 0x26,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x1D,
				.gmrwt2 = 0x0C,
				.gmrwt3 = 0x17,
			},
		},
		[IMX900_LANE_MODE_ID_4] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x152,
				.min_vblank = 181,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x1E,
				.gmtwt = 0x45,
				.gaindly = 0x02,
				.gsdly = 0x02,
				.reg_36a9 = 0x35,
				.gmrwt2 = 0x17,
				.gmrwt3 = 0x2B,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x16C,
				.min_vblank = 169,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x1C,
				.gmtwt = 0x40,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x31,
				.gmrwt2 = 0x15,
				.gmrwt3 = 0x27,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x262,
				.min_vblank = 114,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x11,
				.gmtwt = 0x26,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x1D,
				.gmrwt2 = 0x0C,
				.gmrwt3 = 0x17,
			},
		},
	},
};

/* 1/2 subsampling and binning crop on the mono variant */
static const struct imx900_readout imx900_readout_sub2_bin_mono = {
	.regs = {
		.regs = imx900_regs_readout_sub2_bin_mono,
		.num_regs = ARRAY_SIZE(imx900_regs_readout_sub2_bin_mono),
	},
	.vint_en = IMX900_VINT_EN_READOUT(6),
	.timing = {
		[IMX900_LANE_MODE_ID_2] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0xFE,
				.min_vblank = 232,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x28,
				.gmtwt = 0x5C,
				.gaindly = 0x04,
				.gsdly = 0x02,
				.reg_36a9 = 0x46,
				.gmrwt2 = 0x1E,
				.gmrwt3 = 0x38,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x131,
				.min_vblank = 198,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x22,
				.gmtwt = 0x4C,
				.gaindly = 0x04,
				.gsdly = 0x02,
				.reg_36a9 = 0x3A,
				.gmrwt2 = 0x18,
				.gmrwt3 = 0x2E,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x165,
				.min_vblank = 174,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x1E,
				.gmtwt = 0x42,
				.gaindly = 0x02,
				.gsdly = 0x02,
				.reg_36a9 = 0x32,
				.gmrwt2 = 0x14,
				.gmrwt3 = 0x28,
			},
		},
		[IMX900_LANE_MODE_ID_4] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0xF0,
				.min_vblank = 242,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x2C,
				.gmtwt = 0x62,
				.gaindly = 0x04,
				.gsdly = 0x02,
				.reg_36a9 = 0x4A,
				.gmrwt2 = 0x1E,
				.gmrwt3 = 0x3A,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0xD8,
				.min_vblank = 264,
				.link_freq_id = IMX900_LINK_FREQ_ID_1188,
				.gmrwt = 0x30,
				.gmtwt = 0x6C,
				.gaindly = 0x04,
				.gsdly = 0x02,
				.reg_36a9 = 0x52,
				.gmrwt2 = 0x22,
				.gmrwt3 = 0x42,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x131,
				.min_vblank = 198,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x22,
				.gmtwt = 0x4C,
				.gaindly = 0x04,
				.gsdly = 0x02,
				.reg_36a9 = 0x3A,
				.gmrwt2 = 0x18,
				.gmrwt3 = 0x2E,
			},
		},
	},
};

/* Vertical 1/10 subsampling */
static const struct imx900_readout imx900_readout_sub10 = {
	.regs = {
		.regs = imx900_regs_readout_sub10,
		.num_regs = ARRAY_SIZE(imx900_regs_readout_sub10),
	},
	.vint_en = IMX900_VINT_EN_READOUT(5),
	.timing = {
		[IMX900_LANE_MODE_ID_2] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x1CC,
				.min_vblank = 142,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x16,
				.gmtwt = 0x33,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x27,
				.gmrwt2 = 0x11,
				.gmrwt3 = 0x1F,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x233,
				.min_vblank = 123,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x12,
				.gmtwt = 0x2A,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x20,
				.gmrwt2 = 0x0E,
				.gmrwt3 = 0x1A,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x29A,
				.min_vblank = 107,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x10,
				.gmtwt = 0x23,
				.gaindly = 0x01,
				.gsdly = 0x01,
				.reg_36a9 = 0x1B,
				.gmrwt2 = 0x0B,
				.gmrwt3 = 0x15,
			},
		},
		[IMX900_LANE_MODE_ID_4] = {
			[IMX900_BIT_DEPTH_ID_8] = {
				.hmax = 0x19C,
				.min_vblank = 153,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x19,
				.gmtwt = 0x39,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x2B,
				.gmrwt2 = 0x12,
				.gmrwt3 = 0x23,
			},
			[IMX900_BIT_DEPTH_ID_10] = {
				.hmax = 0x1F2,
				.min_vblank = 133,
				.link_freq_id = IMX900_LINK_FREQ_ID_891,
				.gmrwt = 0x15,
				.gmtwt = 0x2F,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x24,
				.gmrwt2 = 0x0F,
				.gmrwt3 = 0x1C,
			},
			[IMX900_BIT_DEPTH_ID_12] = {
				.hmax = 0x262,
				.min_vblank = 114,
				.link_freq_id = IMX900_LINK_FREQ_ID_1485,
				.gmrwt = 0x11,
				.gmtwt = 0x26,
				.gaindly = 0x02,
				.gsdly = 0x01,
				.reg_36a9 = 0x1D,
				.gmrwt2 = 0x0C,
				.gmrwt3 = 0x17,
			},
		},
	},
};

static const struct imx900_mode imx900_modes[] = {
	{
		/* All-pixel scan */
		.width = IMX900_DEFAULT_WIDTH,
		.height = IMX900_DEFAULT_HEIGHT,
		.min_fps = 1000000,
		.crop = {
			.left = 0,
			.top = 0,
			.width = IMX900_DEFAULT_WIDTH,
			.height = IMX900_DEFAULT_HEIGHT,
		},
		.bayer_codes = {
			[IMX900_BIT_DEPTH_ID_8] = MEDIA_BUS_FMT_SRGGB8_1X8,
			[IMX900_BIT_DEPTH_ID_10] = MEDIA_BUS_FMT_SRGGB10_1X10,
			[IMX900_BIT_DEPTH_ID_12] = MEDIA_BUS_FMT_SRGGB12_1X12,
		},
		.readout_color = &imx900_readout_all,
		.readout_mono = &imx900_readout_all,
		.regs = {
			.regs = imx900_regs_2064x1552,
			.num_regs = ARRAY_SIZE(imx900_regs_2064x1552),
		},
	},
	{
		/* ROI */
		.width = IMX900_ROI_MODE_WIDTH,
		.height = IMX900_ROI_MODE_HEIGHT,
		.min_fps = 1000000,
		.crop = {
			.left = IMX900_ROI_MODE_LEFT,
			.top = IMX900_ROI_MODE_TOP,
			.width = IMX900_ROI_MODE_WIDTH,
			.height = IMX900_ROI_MODE_HEIGHT,
		},
		.bayer_codes = {
			[IMX900_BIT_DEPTH_ID_8] = MEDIA_BUS_FMT_SRGGB8_1X8,
			[IMX900_BIT_DEPTH_ID_10] = MEDIA_BUS_FMT_SRGGB10_1X10,
			[IMX900_BIT_DEPTH_ID_12] = MEDIA_BUS_FMT_SRGGB12_1X12,
		},
		.readout_color = &imx900_readout_roi,
		.readout_mono = &imx900_readout_roi,
		.regs = {
			.regs = imx900_regs_1920x1080,
			.num_regs = ARRAY_SIZE(imx900_regs_1920x1080),
		},
	},
	{
		/* 1/2 subsampling */
		.width = IMX900_SUBSAMPLING2_MODE_WIDTH,
		.height = IMX900_SUBSAMPLING2_MODE_HEIGHT,
		.min_fps = 1000000,
		.crop = {
			.left = 0,
			.top = 0,
			.width = IMX900_SUBSAMPLING2_MODE_WIDTH,
			.height = IMX900_SUBSAMPLING2_MODE_HEIGHT,
		},
		.bayer_codes = {
			[IMX900_BIT_DEPTH_ID_8] = MEDIA_BUS_FMT_SGBRG8_1X8,
			[IMX900_BIT_DEPTH_ID_10] = MEDIA_BUS_FMT_SGBRG10_1X10,
			[IMX900_BIT_DEPTH_ID_12] = MEDIA_BUS_FMT_SGBRG12_1X12,
		},
		.readout_color = &imx900_readout_sub2_color,
		.readout_mono = &imx900_readout_sub2_bin_mono,
		.regs = {
			.regs = imx900_regs_1032x776,
			.num_regs = ARRAY_SIZE(imx900_regs_1032x776),
		},
	},
	{
		/* Vertical 1/10 subsampling */
		.width = IMX900_SUBSAMPLING10_MODE_WIDTH,
		.height = IMX900_SUBSAMPLING10_MODE_HEIGHT,
		.min_fps = 1000000,
		.crop = {
			.left = 0,
			.top = 0,
			.width = IMX900_SUBSAMPLING10_MODE_WIDTH,
			.height = IMX900_SUBSAMPLING10_MODE_HEIGHT,
		},
		.bayer_codes = {
			[IMX900_BIT_DEPTH_ID_8] = MEDIA_BUS_FMT_SGBRG8_1X8,
			[IMX900_BIT_DEPTH_ID_10] = MEDIA_BUS_FMT_SGBRG10_1X10,
			[IMX900_BIT_DEPTH_ID_12] = MEDIA_BUS_FMT_SGBRG12_1X12,
		},
		.readout_color = &imx900_readout_sub10,
		.readout_mono = &imx900_readout_sub10,
		.regs = {
			.regs = imx900_regs_2064x154,
			.num_regs = ARRAY_SIZE(imx900_regs_2064x154),
		},
	},
	{
		/* Binning crop, 2x2 average is mono only */
		.width = IMX900_BINNING_CROP_MODE_WIDTH,
		.height = IMX900_BINNING_CROP_MODE_HEIGHT,
		.min_fps = 1000000,
		.crop = {
			.left = 0,
			.top = 0,
			.width = IMX900_BINNING_CROP_MODE_WIDTH,
			.height = IMX900_BINNING_CROP_MODE_HEIGHT,
		},
		.readout_color = &imx900_readout_sub2_bin_mono,
		.readout_mono = &imx900_readout_sub2_bin_mono,
		.regs = {
			.regs = imx900_regs_1024x720,
			.num_regs = ARRAY_SIZE(imx900_regs_1024x720),
		},
	},
};

static const u32 imx900_bayer_codes[] = {
	MEDIA_BUS_FMT_SGBRG8_1X8,   MEDIA_BUS_FMT_SRGGB8_1X8,
	MEDIA_BUS_FMT_SGBRG10_1X10, MEDIA_BUS_FMT_SRGGB10_1X10,
	MEDIA_BUS_FMT_SGBRG12_1X12, MEDIA_BUS_FMT_SRGGB12_1X12,
};

static const u32 imx900_mono_codes[] = {
	MEDIA_BUS_FMT_Y8_1X8,
	MEDIA_BUS_FMT_Y10_1X10,
	MEDIA_BUS_FMT_Y12_1X12,
};

static const char *const imx900_test_pattern_menu[] = {
	[0] = "Disabled",
	[1] = "Sequence Pattern 1",
	[2] = "Sequence Pattern 2",
	[3] = "Gradation Pattern",
	[4] = "Color Bar Horizontally",
	[5] = "Color Bar Vertically",
};

static const char *const imx900_operation_mode_menu[] = {
	[IMX900_OPERATION_MODE_MASTER] = "Master Mode",
	[IMX900_OPERATION_MODE_SLAVE] = "Slave Mode",
};

static const char *const imx900_global_shutter_menu[] = {
	[IMX900_SHUTTER_MODE_NORMAL] = "Normal Mode",
	[IMX900_SHUTTER_MODE_SEQUENTIAL_TRIGGER] = "Sequential Trigger Mode",
	[IMX900_SHUTTER_MODE_FAST_TRIGGER] = "Fast Trigger Mode",
};

static const char *const imx900_conversion_gain_menu[] = {
	[IMX900_LOW_CONVERSION_GAIN] = "Low conversion gain",
	[IMX900_HIGH_CONVERSION_GAIN] = "High conversion gain",
};

static unsigned int imx900_bit_depth_id(u32 code)
{
	switch (code) {
	case MEDIA_BUS_FMT_SRGGB8_1X8:
	case MEDIA_BUS_FMT_SGBRG8_1X8:
	case MEDIA_BUS_FMT_Y8_1X8:
		return IMX900_BIT_DEPTH_ID_8;
	case MEDIA_BUS_FMT_SRGGB10_1X10:
	case MEDIA_BUS_FMT_SGBRG10_1X10:
	case MEDIA_BUS_FMT_Y10_1X10:
		return IMX900_BIT_DEPTH_ID_10;
	case MEDIA_BUS_FMT_SRGGB12_1X12:
	case MEDIA_BUS_FMT_SGBRG12_1X12:
	case MEDIA_BUS_FMT_Y12_1X12:
	default:
		return IMX900_BIT_DEPTH_ID_12;
	}
}

static bool imx900_mode_supports(struct imx900 *imx900,
				 const struct imx900_mode *mode, u32 code)
{
	if (imx900->mono)
		return true;

	return mode->bayer_codes[imx900_bit_depth_id(code)] == code;
}

static const struct imx900_mode *
imx900_find_mode(struct imx900 *imx900, u32 code, u32 width, u32 height)
{
	const struct imx900_mode *best = NULL;
	unsigned int best_error = UINT_MAX;

	for (unsigned int i = 0; i < ARRAY_SIZE(imx900_modes); i++) {
		const struct imx900_mode *mode = &imx900_modes[i];
		unsigned int error;

		if (!imx900_mode_supports(imx900, mode, code))
			continue;

		error = abs((int)mode->width - (int)width) +
			abs((int)mode->height - (int)height);
		if (error > best_error)
			continue;

		best_error = error;
		best = mode;
		if (!error)
			break;
	}

	return best;
}

static const struct imx900_readout *imx900_get_readout(struct imx900 *imx900)
{
	return imx900->mono ? imx900->mode->readout_mono :
			      imx900->mode->readout_color;
}

static int imx900_reg_seq_write(struct imx900 *imx900,
				const struct imx900_reg_sequence *seq)
{
	return cci_multi_reg_write(imx900->regmap, seq->regs, seq->num_regs,
				   NULL);
}

static int imx900_write_hold_reg(struct imx900 *imx900, u32 reg, u64 val)
{
	int ret, hold_ret;

	ret = cci_write(imx900->regmap, IMX900_REG_REGHOLD, 0x01, NULL);
	if (ret)
		return ret;

	ret = cci_write(imx900->regmap, reg, val, NULL);
	hold_ret = cci_write(imx900->regmap, IMX900_REG_REGHOLD, 0x00, NULL);

	return ret ?: hold_ret;
}

static u32 imx900_default_code(struct imx900 *imx900)
{
	return imx900->mono ? MEDIA_BUS_FMT_Y12_1X12 :
			      MEDIA_BUS_FMT_SRGGB12_1X12;
}

static u32 imx900_get_format_code(struct imx900 *imx900, u32 code)
{
	unsigned int i;

	if (!imx900->mono) {
		for (i = 0; i < ARRAY_SIZE(imx900_bayer_codes); i++)
			if (imx900_bayer_codes[i] == code)
				break;

		if (i >= ARRAY_SIZE(imx900_bayer_codes))
			return imx900_default_code(imx900);

		return imx900_bayer_codes[i];
	}

	for (i = 0; i < ARRAY_SIZE(imx900_mono_codes); i++)
		if (imx900_mono_codes[i] == code)
			break;

	if (i >= ARRAY_SIZE(imx900_mono_codes))
		return imx900_default_code(imx900);

	return imx900_mono_codes[i];
}

static int imx900_detect_mono(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;
	u64 info;

	ret = cci_write(imx900->regmap, IMX900_REG_STANDBY, 0x00, NULL);
	if (ret) {
		dev_err(dev, "%s: error canceling standby mode\n", __func__);
		return ret;
	}

	usleep_range(15000, 20000);

	ret = cci_read(imx900->regmap, IMX900_REG_SENSOR_INFO, &info, NULL);
	if (ret) {
		dev_err(dev, "%s: error reading sensor info register\n",
			__func__);
		return ret;
	}

	ret = cci_write(imx900->regmap, IMX900_REG_STANDBY, 0x01, NULL);
	if (ret) {
		dev_err(dev, "%s: error setting standby mode\n", __func__);
		return ret;
	}

	imx900->mono = info & IMX900_SENSOR_INFO_MONO;

	dev_dbg(dev, "%s: sensor is color(0)/monochrome(1): %d\n", __func__,
		imx900->mono);

	return ret;
}

static int imx900_set_exposure(struct imx900 *imx900, u64 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	const struct imx900_mode *mode = imx900->mode;
	u64 exposure;
	int ret;

	exposure = imx900->vblank->val + mode->height - val;

	ret = imx900_write_hold_reg(imx900, IMX900_REG_SHS, exposure);
	if (ret) {
		dev_err(dev, "%s failed to set exposure\n", __func__);
		return ret;
	}

	return ret;
}

static void imx900_adjust_exposure_range(struct imx900 *imx900)
{
	const struct imx900_mode *mode = imx900->mode;
	const struct imx900_timing *timing = imx900->timing;
	u32 min_shs = timing->gmtwt + timing->gmrwt2;
	u64 exposure_max;

	exposure_max = imx900->vblank->val + mode->height - min_shs;

	__v4l2_ctrl_modify_range(imx900->exposure, IMX900_MIN_INTEGRATION_LINES,
				 exposure_max, 1, exposure_max);
}

static int imx900_set_frame_rate(struct imx900 *imx900, u64 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;

	ret = imx900_write_hold_reg(imx900, IMX900_REG_VMAX,
				    imx900->frame_length);

	if (ret) {
		dev_err(dev, "%s failed to set frame rate\n", __func__);
		return ret;
	}

	return ret;
}

static void imx900_update_frame_rate(struct imx900 *imx900, u64 val)
{
	const struct imx900_mode *mode = imx900->mode;
	u32 update_vblank;

	imx900->frame_length =
		(IMX900_M_FACTOR * IMX900_G_FACTOR) / (val * imx900->line_time);

	update_vblank = imx900->frame_length - mode->height;

	__v4l2_ctrl_modify_range(imx900->vblank, update_vblank, update_vblank,
				 1, update_vblank);

	__v4l2_ctrl_s_ctrl(imx900->vblank, update_vblank);
}

static void imx900_adjust_gain_range(struct imx900 *imx900, u8 val)
{
	if (val) {
		__v4l2_ctrl_modify_range(imx900->gain,
					 IMX900_CONVERSION_ANA_GAIN_MIN,
					 IMX900_ANA_GAIN_MAX, 1,
					 IMX900_CONVERSION_ANA_GAIN_DEFAULT);

		__v4l2_ctrl_s_ctrl(imx900->gain,
				   IMX900_CONVERSION_ANA_GAIN_DEFAULT);
	} else {
		__v4l2_ctrl_modify_range(imx900->gain, IMX900_ANA_GAIN_MIN,
					 IMX900_ANA_GAIN_MAX, 1,
					 IMX900_ANA_GAIN_DEFAULT);

		__v4l2_ctrl_s_ctrl(imx900->gain, IMX900_ANA_GAIN_DEFAULT);
	}
}

static void imx900_adjust_pixel_rate(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	const struct imx900_mode *mode = imx900->mode;
	struct device *dev = &client->dev;
	u64 pixel_rate = (u64)mode->width * IMX900_FREQ_HMAX_CLK;

	do_div(pixel_rate, imx900->timing->hmax);

	__v4l2_ctrl_modify_range(imx900->pixel_rate, pixel_rate, pixel_rate, 1,
				 pixel_rate);

	dev_dbg(dev, "%s: pixel rate: %llu\n", __func__, pixel_rate);
}

static int imx900_set_hmax_register(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;

	ret = imx900_write_hold_reg(imx900, IMX900_REG_HMAX,
				    imx900->timing->hmax);
	if (ret)
		dev_err(dev, "%s failed to write HMAX register\n", __func__);

	dev_dbg(dev, "%s: hmax: 0x%x\n", __func__, imx900->timing->hmax);

	return ret;
}

static int imx900_set_gm_registers(struct imx900 *imx900)
{
	const struct imx900_timing *timing = imx900->timing;
	int ret = 0;

	cci_write(imx900->regmap, IMX900_REG_GMRWT, timing->gmrwt, &ret);
	cci_write(imx900->regmap, IMX900_REG_GMTWT, timing->gmtwt, &ret);
	cci_write(imx900->regmap, IMX900_REG_GAINDLY, timing->gaindly, &ret);
	cci_write(imx900->regmap, IMX900_REG_GSDLY, timing->gsdly, &ret);
	/* 0x36A8 equals GMRWT in every register list */
	cci_write(imx900->regmap, IMX900_REG_36A8, timing->gmrwt, &ret);
	cci_write(imx900->regmap, IMX900_REG_36A9, timing->reg_36a9, &ret);
	cci_write(imx900->regmap, IMX900_REG_GMRWT2, timing->gmrwt2, &ret);
	cci_write(imx900->regmap, IMX900_REG_GMRWT3, timing->gmrwt3, &ret);

	return ret;
}

static void imx900_adjust_link_frequency(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	u8 link_freq_id = imx900->timing->link_freq_id;

	__v4l2_ctrl_s_ctrl(imx900->link_freq, link_freq_id);

	dev_dbg(dev, "%s: link_freq: %lld\n", __func__,
		imx900_link_freqs[link_freq_id]);
}

static int imx900_set_data_rate(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	u8 link_freq_id = imx900->timing->link_freq_id;
	int ret;

	ret = imx900_reg_seq_write(imx900, &imx900_regs_mipi[link_freq_id]);
	if (ret)
		dev_err(dev, "%s failed to write datarate reg.\n", __func__);

	return ret;
}

static void imx900_adjust_min_frame_length_delta(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	u16 min_vblank = imx900->timing->min_vblank;

	__v4l2_ctrl_modify_range(imx900->vblank, min_vblank, min_vblank, 1,
				 min_vblank);

	dev_dbg(dev, "%s: vblank: %d\n", __func__, min_vblank);
}

static int imx900_set_test_pattern(struct imx900 *imx900, u32 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;

	if (val) {
		ret = cci_write(imx900->regmap,
				IMX900_REG_PGREGEN_PGTHRU_PGCLKEN, 0x07, NULL);
		if (ret)
			goto fail;
		if (val == 4) {
			ret = cci_write(imx900->regmap, IMX900_REG_PGMODE, 0x0A,
					NULL);
			if (ret)
				goto fail;
		} else if (val == 5) {
			ret = cci_write(imx900->regmap, IMX900_REG_PGMODE, 0x0B,
					NULL);
			if (ret)
				goto fail;
		} else {
			ret = cci_write(imx900->regmap, IMX900_REG_PGMODE,
					(u8)(val), NULL);
			if (ret)
				goto fail;
		}
	} else {
		ret = cci_write(imx900->regmap,
				IMX900_REG_PGREGEN_PGTHRU_PGCLKEN, 0x06, NULL);
		if (ret)
			goto fail;
	}

	return 0;

fail:
	dev_err(dev, "%s: error setting test pattern\n", __func__);
	return ret;
}

static void imx900_update_blklvl_range(struct imx900 *imx900, u32 code)
{
	switch (code) {
	case MEDIA_BUS_FMT_SRGGB8_1X8:
	case MEDIA_BUS_FMT_SGBRG8_1X8:
	case MEDIA_BUS_FMT_Y8_1X8:
		__v4l2_ctrl_modify_range(imx900->blklvl, IMX900_BLACK_LEVEL_MIN,
					 IMX900_MAX_BLACK_LEVEL_8BPP,
					 IMX900_BLACK_LEVEL_STEP,
					 IMX900_DEFAULT_BLACK_LEVEL_8BPP);
		__v4l2_ctrl_s_ctrl(imx900->blklvl,
				   IMX900_DEFAULT_BLACK_LEVEL_8BPP);
		break;
	case MEDIA_BUS_FMT_SRGGB10_1X10:
	case MEDIA_BUS_FMT_SGBRG10_1X10:
	case MEDIA_BUS_FMT_Y10_1X10:
		__v4l2_ctrl_modify_range(imx900->blklvl, IMX900_BLACK_LEVEL_MIN,
					 IMX900_MAX_BLACK_LEVEL_10BPP,
					 IMX900_BLACK_LEVEL_STEP,
					 IMX900_DEFAULT_BLACK_LEVEL_10BPP);
		__v4l2_ctrl_s_ctrl(imx900->blklvl,
				   IMX900_DEFAULT_BLACK_LEVEL_10BPP);
		break;
	case MEDIA_BUS_FMT_SRGGB12_1X12:
	case MEDIA_BUS_FMT_SGBRG12_1X12:
	case MEDIA_BUS_FMT_Y12_1X12:
		__v4l2_ctrl_modify_range(imx900->blklvl, IMX900_BLACK_LEVEL_MIN,
					 IMX900_MAX_BLACK_LEVEL_12BPP,
					 IMX900_BLACK_LEVEL_STEP,
					 IMX900_DEFAULT_BLACK_LEVEL_12BPP);
		__v4l2_ctrl_s_ctrl(imx900->blklvl,
				   IMX900_DEFAULT_BLACK_LEVEL_12BPP);
		break;
	}
}

static int imx900_set_blklvl(struct imx900 *imx900, u64 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;

	ret = imx900_write_hold_reg(imx900, IMX900_REG_BLKLEVEL, val);

	if (ret)
		dev_err(dev, "%s failed to adjust blklvl register\n", __func__);

	dev_dbg(dev, "%s: blklvl value: %lld\n", __func__, val);

	return ret;
}

static int imx900_set_operation_mode(struct imx900 *imx900, u32 val)
{
	gpiod_set_raw_value_cansleep(imx900->hw_config.xmaster, val);

	return 0;
}

static int imx900_set_pixel_format(struct imx900 *imx900, u32 code)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	u8 adbit_monosel = IMX900_ADBIT_MONOSEL_RSVD |
			   imx900_adbit[imx900_bit_depth_id(code)];
	int ret;

	if (imx900->mono)
		adbit_monosel |= IMX900_MONOSEL_MONO;

	ret = cci_write(imx900->regmap, IMX900_REG_ADBIT_MONOSEL, adbit_monosel,
			NULL);
	if (ret) {
		dev_err(dev, "%s: error setting pixel format\n", __func__);
		return ret;
	}

	dev_dbg(dev, "%s: Sensor pixel format value: 0x%x\n", __func__,
		adbit_monosel);

	return 0;
}

static int imx900_set_shutter_mode(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret = 0;
	u8 trigmode = IMX900_TRIGMODE_NORMAL;
	u8 vint_en = 0;

	switch (imx900->operation_mode->val) {
	case IMX900_OPERATION_MODE_MASTER:
		if (imx900->shutter_mode->val == IMX900_SHUTTER_MODE_NORMAL) {
			trigmode = IMX900_TRIGMODE_NORMAL;
			vint_en = IMX900_VINT_EN_NOR;
			dev_dbg(dev, "%s: Sensor is in Normal Exposure Mode\n",
				__func__);
		} else if (imx900->shutter_mode->val ==
			   IMX900_SHUTTER_MODE_FAST_TRIGGER) {
			trigmode = IMX900_TRIGMODE_FAST |
				   IMX900_TRIGTIMING_TRIGGER;
			dev_dbg(dev, "%s: Sensor is in Fast Trigger Mode\n",
				__func__);
		} else {
			dev_warn(dev, "Sequential trigger needs slave mode\n");
			imx900->shutter_mode->cur.val =
				IMX900_SHUTTER_MODE_NORMAL;
		}
		break;
	case IMX900_OPERATION_MODE_SLAVE:
		if (imx900->shutter_mode->val == IMX900_SHUTTER_MODE_NORMAL) {
			trigmode = IMX900_TRIGMODE_NORMAL;
			vint_en = IMX900_VINT_EN_NOR;
			dev_dbg(dev, "%s: Sensor is in Normal Exposure Mode\n",
				__func__);
		} else if (imx900->shutter_mode->val ==
			   IMX900_SHUTTER_MODE_SEQUENTIAL_TRIGGER) {
			trigmode = IMX900_TRIGMODE_SEQUENTIAL |
				   IMX900_TRIGTIMING_TRIGGER;
			vint_en = IMX900_VINT_EN;
			dev_dbg(dev,
				"%s: Sensor is in Sequential Trigger Mode\n",
				__func__);
		} else {
			dev_warn(dev, "Fast trigger needs master mode\n");
			imx900->shutter_mode->cur.val =
				IMX900_SHUTTER_MODE_NORMAL;
		}
		break;
	default:
		dev_err(dev, "%s: unknown Shutter mode.\n", __func__);
		return -EINVAL;
	}

	vint_en |= imx900_get_readout(imx900)->vint_en;

	ret = cci_write(imx900->regmap, IMX900_REG_TRIGMODE, trigmode, NULL);
	cci_write(imx900->regmap, IMX900_REG_VINT_EN, vint_en, &ret);
	if (ret) {
		dev_err(dev, "%s: error setting Shutter mode\n", __func__);
		return ret;
	}

	return 0;
}

static int imx900_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct imx900 *imx900 =
		container_of(ctrl->handler, struct imx900, ctrl_handler);
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	int ret = 0;

	switch (ctrl->id) {
	case V4L2_CID_FRAME_RATE:
		imx900_update_frame_rate(imx900, ctrl->val);
		break;
	case V4L2_CID_VBLANK:
		imx900_adjust_exposure_range(imx900);
		break;
	case V4L2_CID_CONVERSION_GAIN:
		imx900_adjust_gain_range(imx900, ctrl->val);
		break;
	}

	if (pm_runtime_get_if_in_use(&client->dev) == 0)
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_CONVERSION_GAIN:
		ret = imx900_write_hold_reg(imx900, IMX900_REG_FDG_SEL,
					    ctrl->val);
		break;
	case V4L2_CID_ANALOGUE_GAIN:
		ret = imx900_write_hold_reg(imx900, IMX900_REG_GAIN, ctrl->val);
		break;
	case V4L2_CID_EXPOSURE:
		ret = imx900_set_exposure(imx900, ctrl->val);
		break;
	case V4L2_CID_TEST_PATTERN:
		imx900_set_test_pattern(imx900, ctrl->val);
		break;
	case V4L2_CID_FRAME_RATE:
		ret = imx900_set_frame_rate(imx900, ctrl->val);
		break;
	case V4L2_CID_BLACK_LEVEL:
		ret = imx900_set_blklvl(imx900, ctrl->val);
		break;
	case V4L2_CID_OPERATION_MODE:
		ret = imx900_set_operation_mode(imx900, ctrl->val);
		break;
	}

	pm_runtime_put(&client->dev);

	return ret;
}

static const struct v4l2_ctrl_ops imx900_ctrl_ops = {
	.s_ctrl = imx900_set_ctrl,
};

static int imx900_enum_mbus_code(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	struct imx900 *imx900 = to_imx900(sd);

	if (code->pad >= IMX900_NUM_PADS)
		return -EINVAL;

	if (code->pad == IMX900_PAD_IMAGE) {
		if (!imx900->mono) {
			if (code->index >= (ARRAY_SIZE(imx900_bayer_codes)))
				return -EINVAL;

			code->code = imx900_bayer_codes[code->index];
		} else {
			if (code->index >= (ARRAY_SIZE(imx900_mono_codes)))
				return -EINVAL;

			code->code = imx900_mono_codes[code->index];
		}
	} else {
		if (code->index > 0)
			return -EINVAL;

		code->code = MEDIA_BUS_FMT_SENSOR_DATA;
	}

	return 0;
}

static int imx900_enum_frame_size(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_frame_size_enum *fse)
{
	struct imx900 *imx900 = to_imx900(sd);

	if (fse->pad >= IMX900_NUM_PADS)
		return -EINVAL;

	if (fse->pad == IMX900_PAD_IMAGE) {
		const struct imx900_mode *mode = NULL;
		unsigned int index = fse->index;

		if (fse->code != imx900_get_format_code(imx900, fse->code))
			return -EINVAL;

		for (unsigned int i = 0; i < ARRAY_SIZE(imx900_modes); i++) {
			if (!imx900_mode_supports(imx900, &imx900_modes[i],
						  fse->code))
				continue;

			if (!index--) {
				mode = &imx900_modes[i];
				break;
			}
		}

		if (!mode)
			return -EINVAL;

		fse->min_width = mode->width;
		fse->max_width = fse->min_width;
		fse->min_height = mode->height;
		fse->max_height = fse->min_height;
	} else {
		if (fse->code != MEDIA_BUS_FMT_SENSOR_DATA || fse->index > 0)
			return -EINVAL;

		fse->min_width = IMX900_EMBEDDED_LINE_WIDTH;
		fse->max_width = fse->min_width;
		fse->min_height = IMX900_NUM_EMBEDDED_LINES;
		fse->max_height = fse->min_height;
	}

	return 0;
}

static void imx900_reset_colorspace(struct v4l2_mbus_framefmt *fmt)
{
	fmt->colorspace = V4L2_COLORSPACE_RAW;
	fmt->ycbcr_enc = V4L2_MAP_YCBCR_ENC_DEFAULT(fmt->colorspace);
	fmt->quantization = V4L2_MAP_QUANTIZATION_DEFAULT(true, fmt->colorspace,
							  fmt->ycbcr_enc);
	fmt->xfer_func = V4L2_MAP_XFER_FUNC_DEFAULT(fmt->colorspace);
}

static void imx900_update_image_pad_format(struct imx900 *imx900,
					   const struct imx900_mode *mode,
					   struct v4l2_subdev_format *fmt)
{
	fmt->format.width = mode->width;
	fmt->format.height = mode->height;
	fmt->format.field = V4L2_FIELD_NONE;
	imx900_reset_colorspace(&fmt->format);
}

static void imx900_update_metadata_pad_format(struct v4l2_subdev_format *fmt)
{
	fmt->format.width = IMX900_EMBEDDED_LINE_WIDTH;
	fmt->format.height = IMX900_NUM_EMBEDDED_LINES;
	fmt->format.code = MEDIA_BUS_FMT_SENSOR_DATA;
	fmt->format.field = V4L2_FIELD_NONE;
}

static void imx900_set_framing_limits(struct imx900 *imx900, u32 code)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	const struct imx900_mode *mode = imx900->mode;
	const struct imx900_readout *readout = imx900_get_readout(imx900);
	unsigned int bit_depth_id = imx900_bit_depth_id(code);
	u64 max_framerate;

	dev_dbg(dev, "%s: mode: %dx%d\n", __func__, mode->width, mode->height);

	imx900->timing =
		&readout->timing[imx900->hw_config.lane_mode][bit_depth_id];

	imx900_adjust_min_frame_length_delta(imx900);

	imx900_adjust_pixel_rate(imx900);

	imx900_adjust_link_frequency(imx900);

	imx900->line_time = (imx900->timing->hmax * IMX900_G_FACTOR) /
			    (IMX900_FREQ_HMAX_CLK);
	dev_dbg(dev, "%s: line time: %lld\n", __func__, imx900->line_time);

	imx900->frame_length = mode->height + imx900->timing->min_vblank;
	dev_dbg(dev, "%s: frame length: %d\n", __func__, imx900->frame_length);

	max_framerate = (IMX900_G_FACTOR * IMX900_M_FACTOR) /
			(imx900->frame_length * imx900->line_time);

	__v4l2_ctrl_modify_range(imx900->framerate, mode->min_fps,
				 max_framerate, 1, max_framerate);
	dev_dbg(dev, "%s: max framerate: %lld\n", __func__, max_framerate);

	imx900_update_blklvl_range(imx900, code);

	__v4l2_ctrl_s_ctrl(imx900->framerate, max_framerate);
}

static int imx900_set_pad_format(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_format *fmt)
{
	struct imx900 *imx900 = to_imx900(sd);
	struct v4l2_mbus_framefmt *format;
	const struct imx900_mode *mode;
	bool code_changed;

	if (fmt->pad >= IMX900_NUM_PADS)
		return -EINVAL;

	if (fmt->pad == IMX900_PAD_METADATA) {
		imx900_update_metadata_pad_format(fmt);
		*v4l2_subdev_state_get_format(sd_state, IMX900_PAD_METADATA) =
			fmt->format;

		return 0;
	}

	fmt->format.code = imx900_get_format_code(imx900, fmt->format.code);

	mode = imx900_find_mode(imx900, fmt->format.code, fmt->format.width,
				fmt->format.height);
	imx900_update_image_pad_format(imx900, mode, fmt);

	format = v4l2_subdev_state_get_format(sd_state, IMX900_PAD_IMAGE);
	code_changed = format->code != fmt->format.code;
	*format = fmt->format;
	*v4l2_subdev_state_get_crop(sd_state, IMX900_PAD_IMAGE) = mode->crop;

	if (fmt->which == V4L2_SUBDEV_FORMAT_ACTIVE &&
	    (imx900->mode != mode || code_changed)) {
		imx900->mode = mode;
		imx900_set_framing_limits(imx900, fmt->format.code);
	}

	return 0;
}

static int imx900_get_selection(struct v4l2_subdev *sd,
				struct v4l2_subdev_state *sd_state,
				struct v4l2_subdev_selection *sel)
{
	if (sel->pad != IMX900_PAD_IMAGE)
		return -EINVAL;

	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
		sel->r =
			*v4l2_subdev_state_get_crop(sd_state, IMX900_PAD_IMAGE);

		return 0;

	case V4L2_SEL_TGT_NATIVE_SIZE:
		sel->r.left = 0;
		sel->r.top = 0;
		sel->r.width = IMX900_NATIVE_WIDTH;
		sel->r.height = IMX900_NATIVE_HEIGHT;

		return 0;

	case V4L2_SEL_TGT_CROP_DEFAULT:
	case V4L2_SEL_TGT_CROP_BOUNDS:
		sel->r.left = IMX900_PIXEL_ARRAY_LEFT;
		sel->r.top = IMX900_PIXEL_ARRAY_TOP;
		sel->r.width = IMX900_PIXEL_ARRAY_WIDTH;
		sel->r.height = IMX900_PIXEL_ARRAY_HEIGHT;

		return 0;
	}

	return -EINVAL;
}

static int imx900_mode_select(struct imx900 *imx900, u32 code)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	unsigned int bit_depth_id = imx900_bit_depth_id(code);
	int ret;

	ret = cci_multi_reg_write(imx900->regmap, imx900_regs_common,
				  ARRAY_SIZE(imx900_regs_common), NULL);

	if (ret) {
		dev_err(dev, "%s failed to set common settings\n", __func__);
		return ret;
	}

	ret = cci_write(imx900->regmap, IMX900_REG_LANESEL,
			imx900_lanesel[imx900->hw_config.lane_mode], NULL);
	if (ret) {
		dev_err(dev, "%s failed to set lane count\n", __func__);
		return ret;
	}

	ret = imx900_reg_seq_write(imx900, &imx900->mode->regs);
	if (ret) {
		dev_err(dev, "%s failed to set mode\n", __func__);
		return ret;
	}

	ret = imx900_reg_seq_write(imx900, &imx900_regs_format[bit_depth_id]);
	if (ret) {
		dev_err(dev, "%s failed to set frame format\n", __func__);
		return ret;
	}

	ret = imx900_set_hmax_register(imx900);
	if (ret) {
		dev_err(dev, "%s failed to write hmax register\n", __func__);
		return ret;
	}

	ret = imx900_set_data_rate(imx900);
	if (ret) {
		dev_err(dev, "%s failed to set data rate\n", __func__);
		return ret;
	}

	ret = imx900_reg_seq_write(imx900, &imx900_get_readout(imx900)->regs);
	if (ret) {
		dev_err(dev, "%s failed to write mode additional regs\n",
			__func__);
		return ret;
	}

	ret = imx900_set_gm_registers(imx900);
	if (ret) {
		dev_err(dev, "%s failed to write GM registers\n", __func__);
		return ret;
	}

	ret = imx900_set_pixel_format(imx900, code);
	if (ret) {
		dev_err(dev, "%s: unable to write format to image sensor\n",
			__func__);
		return ret;
	}

	ret = imx900_set_shutter_mode(imx900);
	if (ret) {
		dev_err(dev, "%s: unable to set shutter mode\n", __func__);
		return ret;
	}

	return ret;
}

static int imx900_stream_on(struct imx900 *imx900,
			    struct v4l2_subdev_state *state)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	const struct v4l2_mbus_framefmt *fmt;
	int ret;

	fmt = v4l2_subdev_state_get_format(state, IMX900_PAD_IMAGE);
	ret = imx900_mode_select(imx900, fmt->code);
	if (ret) {
		dev_err(dev, "%s failed to set mode start stream\n", __func__);
		return ret;
	}

	ret = __v4l2_ctrl_handler_setup(imx900->sd.ctrl_handler);
	if (ret)
		return ret;

	ret = cci_write(imx900->regmap, IMX900_REG_STANDBY, IMX900_STANDBY_OFF,
			NULL);

	if (ret) {
		dev_err(dev, "%s failed to set STANDBY start stream\n",
			__func__);
		return ret;
	}

	usleep_range(15000, 20000);

	if (imx900->operation_mode->val == IMX900_OPERATION_MODE_MASTER)
		ret = cci_write(imx900->regmap, IMX900_REG_XMSTA, 0x00, NULL);
	else
		ret = cci_write(imx900->regmap, IMX900_REG_XMSTA, 0x01, NULL);

	if (ret) {
		dev_err(dev, "%s failed to set XMSTA start stream\n", __func__);
		return ret;
	}

	return ret;
}

static void imx900_stream_off(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;

	ret = cci_write(imx900->regmap, IMX900_REG_XMSTA, 0x01, NULL);
	if (ret)
		dev_err(dev, "%s failed to set XMSTA stop stream\n", __func__);

	ret = cci_write(imx900->regmap, IMX900_REG_STANDBY, IMX900_STANDBY_ON,
			NULL);
	if (ret)
		dev_err(dev, "%s failed to set stream\n", __func__);

	usleep_range(imx900->frame_length * imx900->line_time / IMX900_K_FACTOR,
		     imx900->frame_length * imx900->line_time /
				     IMX900_K_FACTOR +
			     1000);
}

static void imx900_grab_controls(struct imx900 *imx900, bool grab)
{
	__v4l2_ctrl_grab(imx900->vflip, grab);
	__v4l2_ctrl_grab(imx900->hflip, grab);
	__v4l2_ctrl_grab(imx900->operation_mode, grab);
	__v4l2_ctrl_grab(imx900->shutter_mode, grab);
}

static int imx900_enable_streams(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *state, u32 pad,
				 u64 streams_mask)
{
	struct imx900 *imx900 = to_imx900(sd);
	struct i2c_client *client = v4l2_get_subdevdata(sd);
	int ret;

	/* Image and metadata pads stream together, start hardware once */
	if (v4l2_subdev_is_streaming(sd))
		return 0;

	ret = pm_runtime_resume_and_get(&client->dev);
	if (ret < 0)
		return ret;

	ret = imx900_stream_on(imx900, state);
	if (ret) {
		pm_runtime_put(&client->dev);
		return ret;
	}

	imx900_grab_controls(imx900, true);

	return 0;
}

static int imx900_disable_streams(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *state, u32 pad,
				  u64 streams_mask)
{
	struct imx900 *imx900 = to_imx900(sd);
	struct i2c_client *client = v4l2_get_subdevdata(sd);

	/* Stop hardware only when the last enabled pad goes */
	if (sd->enabled_pads & ~BIT_ULL(pad))
		return 0;

	imx900_stream_off(imx900);
	imx900_grab_controls(imx900, false);
	pm_runtime_put(&client->dev);

	return 0;
}

static int imx900_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct imx900 *imx900 = to_imx900(sd);
	int ret;

	ret = regulator_bulk_enable(IMX900_NUM_SUPPLIES,
				    imx900->hw_config.supplies);
	if (ret) {
		dev_err(dev, "failed to enable regulators\n");
		return ret;
	}

	ret = clk_prepare_enable(imx900->hw_config.inck);
	if (ret) {
		dev_err(dev, "failed to enable inck\n");
		regulator_bulk_disable(IMX900_NUM_SUPPLIES,
				       imx900->hw_config.supplies);
		return ret;
	}

	gpiod_set_value_cansleep(imx900->hw_config.reset_gpio, 1);
	usleep_range(25000, 30000);

	return 0;
}

static int imx900_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct imx900 *imx900 = to_imx900(sd);

	gpiod_set_value_cansleep(imx900->hw_config.reset_gpio, 0);
	clk_disable_unprepare(imx900->hw_config.inck);
	regulator_bulk_disable(IMX900_NUM_SUPPLIES, imx900->hw_config.supplies);

	return 0;
}

static int imx900_identify_module(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	int ret;
	u64 val;

	ret = cci_read(imx900->regmap, IMX900_REG_VMAX, &val, NULL);

	if (ret) {
		dev_err(dev, "%s unable to communicate with sensor\n",
			__func__);
		return ret;
	}

	ret = imx900_detect_mono(imx900);
	if (ret) {
		dev_err(dev, "%s: unable to get sensor type\n", __func__);
		return ret;
	}

	if (!imx900->mono)
		dev_info(dev, "Detected imx900 sensor - Color\n");
	else
		dev_info(dev, "Detected imx900 sensor - Mono\n");

	return 0;
}

static int imx900_init_state(struct v4l2_subdev *sd,
			     struct v4l2_subdev_state *state)
{
	struct imx900 *imx900 = to_imx900(sd);
	struct v4l2_subdev_format fmt = {
		.which = V4L2_SUBDEV_FORMAT_TRY,
		.pad = IMX900_PAD_IMAGE,
		.format = {
			.code = imx900_default_code(imx900),
			.width = imx900_modes[0].width,
			.height = imx900_modes[0].height,
		},
	};
	struct v4l2_subdev_format meta_fmt = {
		.which = V4L2_SUBDEV_FORMAT_TRY,
		.pad = IMX900_PAD_METADATA,
	};

	imx900_set_pad_format(sd, state, &fmt);
	imx900_set_pad_format(sd, state, &meta_fmt);

	return 0;
}

static const struct v4l2_subdev_core_ops imx900_core_ops = {
	.subscribe_event = v4l2_ctrl_subdev_subscribe_event,
	.unsubscribe_event = v4l2_event_subdev_unsubscribe,
};

static const struct v4l2_subdev_video_ops imx900_video_ops = {
	.s_stream = v4l2_subdev_s_stream_helper,
};

static const struct v4l2_subdev_pad_ops imx900_pad_ops = {
	.enum_mbus_code = imx900_enum_mbus_code,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = imx900_set_pad_format,
	.get_selection = imx900_get_selection,
	.enum_frame_size = imx900_enum_frame_size,
	.enable_streams = imx900_enable_streams,
	.disable_streams = imx900_disable_streams,
};

static const struct v4l2_subdev_ops imx900_subdev_ops = {
	.core = &imx900_core_ops,
	.video = &imx900_video_ops,
	.pad = &imx900_pad_ops,
};

static const struct v4l2_subdev_internal_ops imx900_internal_ops = {
	.init_state = imx900_init_state,
};

static struct v4l2_ctrl_config imx900_ctrl_framerate[] = {
	{
		.ops = &imx900_ctrl_ops,
		.id = V4L2_CID_FRAME_RATE,
		.name = "Frame rate",
		.type = V4L2_CTRL_TYPE_INTEGER,
		.min = 1,
		.max = 0xFFFF,
		.def = 0xFFFF,
		.step = 1,
	},
};

static struct v4l2_ctrl_config imx900_ctrl_operation_mode[] = {
	{
		.ops = &imx900_ctrl_ops,
		.id = V4L2_CID_OPERATION_MODE,
		.name = "Operation mode",
		.type = V4L2_CTRL_TYPE_MENU,
		.min = IMX900_OPERATION_MODE_MASTER,
		.def = IMX900_OPERATION_MODE_MASTER,
		.max = IMX900_OPERATION_MODE_SLAVE,
		.qmenu = imx900_operation_mode_menu,
	},
};

static struct v4l2_ctrl_config imx900_ctrl_global_shutter_mode[] = {
	{
		.ops = &imx900_ctrl_ops,
		.id = V4L2_CID_GLOBAL_SHUTTER_MODE,
		.name = "Global shutter mode",
		.type = V4L2_CTRL_TYPE_MENU,
		.min = IMX900_SHUTTER_MODE_NORMAL,
		.def = IMX900_SHUTTER_MODE_NORMAL,
		.max = IMX900_SHUTTER_MODE_FAST_TRIGGER,
		.qmenu = imx900_global_shutter_menu,
	},
};

static struct v4l2_ctrl_config imx900_ctrl_conversion_gain[] = {
	{
		.ops = &imx900_ctrl_ops,
		.id = V4L2_CID_CONVERSION_GAIN,
		.name = "Conversion gain",
		.type = V4L2_CTRL_TYPE_MENU,
		.min = IMX900_LOW_CONVERSION_GAIN,
		.def = IMX900_LOW_CONVERSION_GAIN,
		.max = IMX900_HIGH_CONVERSION_GAIN,
		.qmenu = imx900_conversion_gain_menu,
	},
};

static int imx900_init_controls(struct imx900 *imx900)
{
	struct v4l2_ctrl_handler *ctrl_hdlr;
	struct v4l2_ctrl *ctrl;
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	struct v4l2_fwnode_device_properties props;
	int ret;

	ctrl_hdlr = &imx900->ctrl_handler;
	ret = v4l2_ctrl_handler_init(ctrl_hdlr, 16);
	if (ret)
		return ret;

	imx900->pixel_rate = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					       V4L2_CID_PIXEL_RATE, 0, 0, 1, 0);
	if (imx900->pixel_rate)
		imx900->pixel_rate->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	ctrl = v4l2_ctrl_new_int_menu(ctrl_hdlr, &imx900_ctrl_ops,
				      V4L2_CID_LINK_FREQ,
				      ARRAY_SIZE(imx900_link_freqs) - 1, 0,
				      imx900_link_freqs);
	if (ctrl)
		ctrl->flags |= V4L2_CTRL_FLAG_READ_ONLY;
	imx900->link_freq = ctrl;

	imx900->vblank = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					   V4L2_CID_VBLANK, 0, 0, 1, 0);

	imx900->hblank = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					   V4L2_CID_HBLANK, 0, 0, 1, 0);

	if (imx900->hblank)
		imx900->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	imx900->exposure = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					     V4L2_CID_EXPOSURE,
					     IMX900_MIN_INTEGRATION_LINES, 0xFF,
					     1, 0xFF);

	imx900->framerate =
		v4l2_ctrl_new_custom(ctrl_hdlr, imx900_ctrl_framerate, NULL);

	ctrl = v4l2_ctrl_new_custom(ctrl_hdlr, imx900_ctrl_operation_mode,
				    NULL);
	imx900->operation_mode = ctrl;

	ctrl = v4l2_ctrl_new_custom(ctrl_hdlr, imx900_ctrl_global_shutter_mode,
				    NULL);
	imx900->shutter_mode = ctrl;

	imx900->blklvl = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					   V4L2_CID_BLACK_LEVEL,
					   IMX900_BLACK_LEVEL_MIN, 0xFF,
					   IMX900_BLACK_LEVEL_STEP, 0xFF);

	ctrl = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
				 V4L2_CID_ANALOGUE_GAIN, IMX900_ANA_GAIN_MIN,
				 IMX900_ANA_GAIN_MAX, IMX900_ANA_GAIN_STEP,
				 IMX900_ANA_GAIN_DEFAULT);
	imx900->gain = ctrl;

	imx900->hflip = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					  V4L2_CID_HFLIP, 0, 1, 1, 0);

	imx900->vflip = v4l2_ctrl_new_std(ctrl_hdlr, &imx900_ctrl_ops,
					  V4L2_CID_VFLIP, 0, 1, 1, 0);

	if (imx900->vflip)
		imx900->vflip->flags |= V4L2_CTRL_FLAG_MODIFY_LAYOUT;

	ctrl = v4l2_ctrl_new_custom(ctrl_hdlr, imx900_ctrl_conversion_gain,
				    NULL);
	imx900->conversion_gain = ctrl;

	v4l2_ctrl_new_std_menu_items(ctrl_hdlr, &imx900_ctrl_ops,
				     V4L2_CID_TEST_PATTERN,
				     ARRAY_SIZE(imx900_test_pattern_menu) - 1,
				     0, 0, imx900_test_pattern_menu);

	if (ctrl_hdlr->error) {
		ret = ctrl_hdlr->error;
		dev_err(dev, "%s control init failed (%d)\n", __func__, ret);
		goto error;
	}

	ret = v4l2_fwnode_device_parse(&client->dev, &props);
	if (ret)
		goto error;

	ret = v4l2_ctrl_new_fwnode_properties(ctrl_hdlr, &imx900_ctrl_ops,
					      &props);
	if (ret)
		goto error;

	imx900->sd.ctrl_handler = ctrl_hdlr;

	mutex_lock(ctrl_hdlr->lock);
	imx900_set_framing_limits(imx900, imx900_default_code(imx900));
	mutex_unlock(ctrl_hdlr->lock);

	return 0;

error:
	v4l2_ctrl_handler_free(ctrl_hdlr);

	return ret;
}

static void imx900_free_controls(struct imx900 *imx900)
{
	v4l2_ctrl_handler_free(imx900->sd.ctrl_handler);
}

static int imx900_parse_hw_config(struct imx900 *imx900)
{
	struct i2c_client *client = v4l2_get_subdevdata(&imx900->sd);
	struct device *dev = &client->dev;
	struct imx900_hw_config *hw_config = &imx900->hw_config;
	struct fwnode_handle *endpoint;
	struct v4l2_fwnode_endpoint ep_cfg = { .bus_type =
						       V4L2_MBUS_CSI2_DPHY };
	unsigned long inck_rate;
	unsigned int i;
	int ret;

	for (i = 0; i < IMX900_NUM_SUPPLIES; i++)
		hw_config->supplies[i].supply = imx900_supply_names[i];

	ret = devm_regulator_bulk_get(dev, IMX900_NUM_SUPPLIES,
				      hw_config->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "failed to get regulators\n");

	hw_config->inck = devm_clk_get(dev, "inck");
	if (IS_ERR(hw_config->inck))
		return dev_err_probe(dev, PTR_ERR(hw_config->inck),
				     "failed to get inck\n");

	inck_rate = clk_get_rate(hw_config->inck);
	if (inck_rate != IMX900_FREQ_INCK)
		return dev_err_probe(dev, -EINVAL,
				     "inck %lu Hz not supported, need %u Hz\n",
				     inck_rate, IMX900_FREQ_INCK);

	hw_config->reset_gpio =
		devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_LOW);
	if (IS_ERR(hw_config->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(hw_config->reset_gpio),
				     "failed to get reset gpio\n");

	hw_config->xmaster =
		devm_gpiod_get_optional(dev, "xmaster", GPIOD_OUT_HIGH);
	if (IS_ERR(hw_config->xmaster))
		return dev_err_probe(dev, PTR_ERR(hw_config->xmaster),
				     "failed to get xmaster gpio\n");

	endpoint = fwnode_graph_get_next_endpoint(dev_fwnode(dev), NULL);
	if (!endpoint)
		return dev_err_probe(dev, -EINVAL, "endpoint node not found\n");

	ret = v4l2_fwnode_endpoint_alloc_parse(endpoint, &ep_cfg);
	fwnode_handle_put(endpoint);
	if (ret)
		return dev_err_probe(dev, ret, "could not parse endpoint\n");

	switch (ep_cfg.bus.mipi_csi2.num_data_lanes) {
	case 2:
		hw_config->lane_mode = IMX900_LANE_MODE_ID_2;
		break;
	case 4:
		hw_config->lane_mode = IMX900_LANE_MODE_ID_4;
		break;
	default:
		ret = dev_err_probe(dev, -EINVAL,
				    "invalid number of CSI2 data lanes %d\n",
				    ep_cfg.bus.mipi_csi2.num_data_lanes);
		goto error_out;
	}

	if (ep_cfg.nr_of_link_frequencies != ARRAY_SIZE(imx900_link_freqs)) {
		ret = dev_err_probe(dev, -EINVAL,
				    "need %zu link-frequencies, got %u\n",
				    ARRAY_SIZE(imx900_link_freqs),
				    ep_cfg.nr_of_link_frequencies);
		goto error_out;
	}

	for (i = 0; i < ARRAY_SIZE(imx900_link_freqs); i++) {
		if (ep_cfg.link_frequencies[i] != imx900_link_freqs[i])
			break;
	}

	if (i < ARRAY_SIZE(imx900_link_freqs)) {
		ret = dev_err_probe(dev, -EINVAL,
				    "unsupported link frequency %llu Hz\n",
				    ep_cfg.link_frequencies[i]);
		goto error_out;
	}

error_out:
	v4l2_fwnode_endpoint_free(&ep_cfg);

	return ret;
}

static int imx900_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct imx900 *imx900;
	int ret;

	imx900 = devm_kzalloc(dev, sizeof(*imx900), GFP_KERNEL);
	if (!imx900)
		return -ENOMEM;

	v4l2_i2c_subdev_init(&imx900->sd, client, &imx900_subdev_ops);

	imx900->regmap = devm_cci_regmap_init_i2c(client, 16);
	if (IS_ERR(imx900->regmap))
		return dev_err_probe(dev, PTR_ERR(imx900->regmap),
				     "failed to init CCI\n");

	ret = imx900_parse_hw_config(imx900);
	if (ret)
		return ret;

	ret = imx900_power_on(dev);
	if (ret)
		return ret;

	ret = imx900_identify_module(imx900);
	if (ret)
		goto error_power_off;

	imx900->mode = &imx900_modes[0];

	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_idle(dev);

	ret = imx900_init_controls(imx900);
	if (ret)
		goto error_power_off;

	imx900->sd.internal_ops = &imx900_internal_ops;
	imx900->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE |
			    V4L2_SUBDEV_FL_HAS_EVENTS;
	imx900->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;

	imx900->pad[IMX900_PAD_IMAGE].flags = MEDIA_PAD_FL_SOURCE;
	imx900->pad[IMX900_PAD_METADATA].flags = MEDIA_PAD_FL_SOURCE;

	ret = media_entity_pads_init(&imx900->sd.entity, IMX900_NUM_PADS,
				     imx900->pad);
	if (ret) {
		dev_err(dev, "failed to init entity pads: %d\n", ret);
		goto error_handler_free;
	}

	imx900->sd.state_lock = imx900->ctrl_handler.lock;
	ret = v4l2_subdev_init_finalize(&imx900->sd);
	if (ret) {
		dev_err(dev, "failed to finalize subdev init: %d\n", ret);
		goto error_media_entity;
	}

	ret = v4l2_async_register_subdev_sensor(&imx900->sd);
	if (ret < 0) {
		dev_err(dev, "failed to register sensor sub-device: %d\n", ret);
		goto error_subdev_cleanup;
	}

	return 0;

error_subdev_cleanup:
	v4l2_subdev_cleanup(&imx900->sd);

error_media_entity:
	media_entity_cleanup(&imx900->sd.entity);

error_handler_free:
	imx900_free_controls(imx900);

error_power_off:
	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
	imx900_power_off(dev);

	return ret;
}

static void imx900_remove(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct imx900 *imx900 = to_imx900(sd);

	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	imx900_free_controls(imx900);

	pm_runtime_disable(dev);
	if (!pm_runtime_status_suspended(dev))
		imx900_power_off(dev);
	pm_runtime_set_suspended(dev);
}

static const struct of_device_id imx900_dt_ids[] = {
	{ .compatible = "sony,imx900" },
	{ /* sentinel */ },
};
MODULE_DEVICE_TABLE(of, imx900_dt_ids);

static DEFINE_RUNTIME_DEV_PM_OPS(imx900_pm_ops, imx900_power_off,
				 imx900_power_on, NULL);

static struct i2c_driver imx900_i2c_driver = {
	.driver = {
		.name = "imx900",
		.of_match_table	= imx900_dt_ids,
		.pm = pm_ptr(&imx900_pm_ops),
	},
	.probe = imx900_probe,
	.remove = imx900_remove,
};

module_i2c_driver(imx900_i2c_driver);

MODULE_AUTHOR("FRAMOS GmbH");
MODULE_AUTHOR("Danius Kalvaitis <danius@kurokesu.com>");
MODULE_DESCRIPTION("Sony IMX900 sensor driver");
MODULE_LICENSE("GPL v2");
