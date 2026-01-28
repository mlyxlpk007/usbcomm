#pragma once

#define MC_DEV_ID unsigned __int64
#include <string.h>

typedef  struct __attribute__((aligned(1),packed)) _vcm_program_ver
{
	unsigned char ver[8] ;
}vcm_program_ver;


/************************************************************************/
/*                发送卡数据定义                                        */
/************************************************************************/
#define max_gige_port_count 32


/************************************************************************/
/*                接收卡数据定义                                         */
/************************************************************************/

#define io_type_srm 0xd0000000
#define io_type_reg 0xda000000
#define io_type_fls 0xdf000000
#define make_vcs_io_address(io_type,addr) (io_type+addr)

#define make_t6_w2_io_address(slave ,reg ,mem_offset) ((((unsigned int)(slave&0xff))<<18) | (((unsigned int)(reg&0xff))<<10) | (((unsigned int)(mem_offset&0x3ff)) << 0) )

#define make_gige_address(gige_idx,hub_idx,hub_port,slot) ((((unsigned int)(hub_port&0xff))<<24) | (((unsigned int)(hub_idx&0xff)) << 16) | (((unsigned int)(slot&0xff)) << 8)  | (((unsigned int)(gige_idx&0xff)) << 0)  )
#define gige_at_hub_idx(addr) (((unsigned int)(((unsigned int)addr) >> 16) ) & 0xff)
#define gige_at_hub_port(addr) (((unsigned int)(((unsigned int)addr) >> 24) ) & 0xff)
#define gige_at_port(addr) (((unsigned int)(((unsigned int)addr) >> 0) ) & 0xff)
#define gige_at_slot(addr) (((unsigned int)(((unsigned int)addr) >> 8) ) & 0xff)

#define make_gige_vcs_address(hub_idx,hub_port_idx,vcs_type,vcs_idx) ((((unsigned int)(hub_idx&0xff))<<16) | (((unsigned int)(hub_port_idx&0xff))<<24) | (((unsigned int)(vcs_type&0xf)) << 12) | (((unsigned int)(vcs_idx&0xfff)) << 0))
#define at_vcs_hub_port(vcs) (((unsigned int)vcs >> 24) & 0xff)
#define at_vcs_hub_item(vcs) (((unsigned int)vcs >> 16) & 0xff)
#define at_vcs_type(vcs) (((unsigned int)vcs >> 12) & 0xf)
#define at_vcs_addr(vcs) (((unsigned int)vcs >> 0) & 0xfff)

#define bool_vcm_broadcast_address(gig_port_idx) ( ((unsigned int)(gig_port_idx) & 0xff) >= max_gige_port_count ) 


#define vcm_hub_port_brocast_address 0x10
#define vcm_hub_item_brocast_address 0xff

#define hub_broadcast_address 0x10ff0000

#define vcs_broadcast_address 0xfff

#define all_vcs_broadcast_address 0x10ff0fff
#define tcard_broadcast_address 0x10ff0fff
#define fcard_broadcast_address 0x10ff2fff

#define vcs_broadcast_type 0xf
#define vcs_muti_card_type 0x1
#define vcs_t6_type 0x0
#define vcs_fpga_type 0x2

#define vcm_port_broadcast_address -1


/************************************************************************/
/*    发送卡状态寄存器BIT定义                                           */
/************************************************************************/
#define PORT_IS_BASY 0x1
#define PORT_HAVE_NEW_PACK 0x2
#define PORT_IS_CONNECT 0x4
#define PORT_IS_BACKUP 0x10

 /*T6千兆网写屏蔽最大超时*/
#define MAX_LOCK_WRITE_TIME_MS 0xFFFF



/************************************************************************/
/*                                                                      */
/************************************************************************/

#define mc_fpga_box_template_dat_offset_1k_n 42 
#define mc_fpga_box_cfg_dat_offset_1k_n 0xEF
#define mc_fpga_box_crc_dat_offset_1k_n 0xF7

#pragma pack(1)

typedef union _bit_fpga_mirror_cmd
{
	struct // bit order -> low to high
	{
		unsigned int srm_a0 : 10; /*操作标识，1：执行，FPGA执行完之后清零*/
		unsigned int fls_a0 : 10;  /*FLASH起始块地址*/
		unsigned int sector_n : 10;	/*1K块长度*/
		unsigned int rw : 1; /* 0：读取FLASH，1：写入FLASH；*/
		unsigned int op_flag : 1; /*操作标识，1：执行，FPGA执行完之后清零*/
	}cb;
	unsigned int value;
}bit_fpga_mirror_cmd;

typedef union _bit_fpga_mirror_reg10_def
{
	struct // bit order -> low to high
	{
		unsigned int fls_a0 : 16; /*FLASH扇区号*/
		unsigned int srm_a0 : 16;  /*SDRAM扇区号*/
	}cb;
	unsigned int value;
}bit_fpga_mirror_reg10_def;

typedef union _bit_fpga_mirror_reg11_def
{
	struct // bit order -> low to high
	{
		unsigned int sector_n : 16;	/*1K块长度*/
		/**
		*Ah: REG 与 FLASH镜像.
		*Bh: 低灰校正数据 与 FLASH镜像. 此时SDM_A0和FLS_A0表示是相对基准地址的偏移地址.不同类型接收卡的基准地址可能不同.
		*0h: SDRAM 与 FLASH镜像.
		*/
		unsigned int type : 4;
		unsigned int rev : 10;
		unsigned int rw : 1; /* 0：读取FLASH，1：写入FLASH；*/
		unsigned int op_flag : 1; /*操作标识，1：执行，FPGA执行完之后清零*/
	}cb;
	unsigned int value;
}bit_fpga_mirror_reg11_def;

typedef struct _fpga_crc_def
{
	unsigned char uc_crc_cfg_valid_flag[4];
	unsigned int ul_srm_a0;
	unsigned int ul_chk_n;
	unsigned int ul_src_crc;
}fpga_crc_def;

/*
typedef union _bit_fpga_ctl_cmd
{
	struct // bit order -> low to high
	{
//		unsigned int upgrade_ctl : 4; /*UPDATE_CTR：在线升级控制，0Ah：进入在线升级状态，其它值：非升级状态*/
//		unsigned int srm_pw_low512k : 1;  /*SDRAM_BANK0_WREN：SDRAM最低512KWORD写保护，1：允许写，0：禁止写，发送箱体参数时需要先写1允许写，写完参数后写0禁止写*/
//		unsigned int kill_cross : 1;	/*KILL_CROSS：消除十字架命令，硬件执行后自动清零*/
//		unsigned int : 4; /* 保留9..6 */
//		unsigned int smartset_en : 1; /* SMARTSET_EN：智能设置使能，1：进入智能设置，0：正常显示*/
//		unsigned int module_to_card : 4; /* MODULE_TO_CARD*/
//		unsigned int flash_sdram_write_ignore : 3; /* FLASH_SDRAM_WRITE_IGNORE*/
//		unsigned int reserve : 2; /* 保留*/
//		unsigned int card_type : 12; /*接收卡型号*/
//	}cb;
//	unsigned int value;
//}bit_fpga_ctl_cmd;*/
typedef union _bit_fpga_ctl_cmd
{
	struct // bit order -> low to high
	{
		unsigned int upgrade_ctl : 4; /*UPDATE_CTR：在线升级控制，0Ah：进入在线升级状态，其它值：非升级状态*/
		unsigned int srm_pw_low512k : 1;  /*SDRAM_BANK0_WREN：SDRAM最低512KWORD写保护，1：允许写，0：禁止写，发送箱体参数时需要先写1允许写，写完参数后写0禁止写*/
		unsigned int kill_cross : 1;	/*KILL_CROSS：消除十字架命令，硬件执行后自动清零*/
		unsigned int low_gray_dat_to_ic : 1; /*发送低灰校正数据给IC命令，FPGA执行完成后自动清零。
											 该命令需要逐点矫正数据（低灰）发送完成后才能下发*/
		unsigned int box_cfg_done : 1; /* 7 箱体参数更新完成, 硬件执行完成后自动清零。*/
		unsigned int : 2; /* 保留8..7 */
		unsigned int smartset_en : 1; /* SMARTSET_EN：智能设置使能，1：进入智能设置，0：正常显示*/
		unsigned int copy_fls_cmd : 4; /* MODULE_TO_CARD：将模组校正数据搬运到接收卡的命令，由按键长按、或者上位机产生命令，CPU来执行命令，0xA为有效，CPU正确执行后改为0x3，执行错误改为0x5；*/
		unsigned int : 5; /*保留19..15*/
		unsigned int card_type : 12; /*CARD_TYPE: 接收卡型号,接收卡需要比对本地卡型号,匹配成功硬件才执行升级.升级时从文件头取出该字段下发,强制升级可以把该字段填入0xFFA.*/
	}cb;
	unsigned int value;
}bit_fpga_ctl_cmd;
typedef union _bit_fpga_correction_ctl
{
	struct // bit order -> low to high
	{
		unsigned int correct_adjust_type:4 ;  /*ADJ_CTR：校正控制，0x8：亮度校正，0x9色度校正，0：不校正*/
		unsigned int gap_adjust_enable :4 ; /*GAP_ADJ_EN：修缝使能，Ah：开启，0h：关闭*/
		unsigned int :24;
	}tb;
	unsigned int correct_parameters;
}bit_fpga_correction_ctl;

/*  fpga 寄存器地址定义 */
enum en_fpga_sys_reg_addr
{
	fpga_sys_reg_with_brightness = 0x00 ,
	fpga_sys_reg_with_offset  = 0x01 ,
	fpga_sys_reg_with_mirror_ctl = 0x02 ,
	fpga_sys_reg_with_mirror_inner_ctl = 0x03 ,
	fpga_sys_reg_with_offline = 0x04 ,
	fpga_sys_reg_with_calibrate_ctl = 0x05 ,
	fpga_sys_reg_with_mirror_inner_ststus = 0x08 ,
	fpga_sys_reg_with_mirror_ver  = 0x09 ,
};

enum en_fpga_sys_reg_flash_addr
{
	fpga_sys_reg_flash_with_brightness = 0x1E0*0x400 ,
	fpga_sys_reg_flash_with_offset  = 0x1E1*0x400 ,
	fpga_sys_reg_flash_with_mirror_inner_ctl = 0x1E3*0x400 ,
	fpga_sys_reg_flash_with_offline = 0x1E4*0x400 ,
	fpga_sys_reg_flash_with_calibrate_ctl = 0x1E5*0x400 ,
};

#define fpga_flash_io_sdram_bgn_addr 0x39400 /*交换区映射在SDRAM 39400h~3BBFFh的空间（箱体数据239K空间的最后10K空间）*/
#define fpga_flash_io_up_sdram_bgn_addr 0x3B400 /*交换区映射在SDRAM 3B400h~3B400h+400h的空间*/
#define fpga_and_mcu_up_exchange_dat_size 8192 /*下行交换区*/
#define fpga_and_mcu_down_exchange_dat_size 2048 /*上行交换区*/

#define fpga_module_flash_write_cmd 0x02 
#define fpga_module_flash_read_cmd 0x03
#define fpga_module_flash_erase_cmd 0x20

/*下行交换区数据头*/
typedef struct _fpga_dat_exchange_cmd_header
{
	unsigned char uc_req[4] ; /*交换请求：FPGA端写入，MCU执行完清除*/
	unsigned char uc_type[4] ; /*操作类型*/
	unsigned int ul_byte_len ; /*字节长度（4的倍数）*/
	unsigned int ul_byte_addr ; /*操作字节地址（按4对齐）*/
	unsigned int ul_exp[3] ; /*扩展字段*/
	unsigned int ul_chksum ; /*校验和：前7个DWORD按字节计算的校验和*/
}fpga_dat_exchange_cmd_header ;


#define fpga_srm_calibrate_dat_bgn_addr 0x3E000

/************************************************************************/
/* T6                                                                     */
/************************************************************************/

#define t6_dynamic_dat_regiser_addr 0x140

enum en_t6_regiser_dat_addr
{
	en_t6_dynamic_dat_correction_para_addr = (t6_dynamic_dat_regiser_addr + 0x20) ,
	en_t6_reg_and_fls_dat_exchange_addr = (0x109) ,

};

enum en_t6_regiser_dat_size
{
	en_t6_dynamic_dat_correction_para_size = 1 ,
	en_t6_reg_and_fls_dat_exchange_size = 1 ,
};


struct t6_reg_and_fls_dat_exchange_cmd
{
	unsigned char dat[4] ;		
};

typedef union _bitCorrectionParameters
{
	struct // bit order -> low to high
	{
		unsigned int adjust_type:2 ;
		unsigned int :6;
		unsigned int enable_low_gray:1 ;
		unsigned int :7;
		unsigned int low_gray_threshold:11 ;
		unsigned int :5;
	}tb;
	unsigned int correct_parameters;
}bitCorrectionParameters;

#pragma pack()


/************************************************************************/
/*                                                                      */
/************************************************************************/

#pragma pack(1)


typedef struct _flashItem{
	unsigned short bus ; 
	unsigned short sub ;
	unsigned short x ;
	unsigned short y ;
	unsigned short w ;
	unsigned short h ;
	unsigned short row ;
	unsigned short col ;
}flashItem;

// 接收卡模组sdram数据访问
struct vcs_module_calibration_io_data
{
	unsigned short x ;
	unsigned short y ;
	unsigned short w ;
	unsigned short h ;
	unsigned int srm_addr ;
	unsigned int srm_size ;
};

struct vcs_calibration_io_data
{
	// 接收卡校正全局配置
	bool en_calibration_cfg ;
	unsigned char calibration_type ; 
	// sdram数据存储与flash数据存储信息
	unsigned int sdm_dat_addr ;
	unsigned int sdm_dat_size;
	unsigned int fls_dat_addr ;
	unsigned int fls_dat_size;
	// 接收卡偏移/大小
	unsigned short x ;
	unsigned short y ;
	unsigned short w ;
	unsigned short h ;
	// 模组校正数据访问配置
	unsigned short virtual_mod_cnt ;
	vcs_module_calibration_io_data virtual_mod_io_list[256];
};

// 接收卡校正配置
typedef struct _vcs_calibration_global_cfg
{
	bool en_calibration_cfg;
	unsigned char calibration_type; // 校正类型 1亮度 2色度 , 其他无效
}vcs_calibration_global_cfg ;

// 接收卡校正存储flash布局配置
typedef struct _vcs_calibration_fls_cfg
{
	bool en_flash_cfg; 
	unsigned char flash_cnt ; 
	flashItem fls_items[64];
}vcs_calibration_fls_cfg ;

// 模组校正数据访问配置
typedef struct _vcs_calibration_mod_io_cfg
{
	unsigned short virtual_mod_cnt ;
	vcs_module_calibration_io_data virtual_mod_io_list[256];
}vcs_calibration_mod_io_cfg ;


struct PixelCalibrationCoe
{
	float crb , crg, crr ;
	float cgb , cgr, cgg ;
	float cbg , cbr, cbb ;
};

union corBitBrightness
{
	struct // bit order -> low to high
	{
		unsigned int crr:10;
		unsigned int cgg:10;
		unsigned int cbb:10;
		unsigned int :2;
	}tb;
	unsigned int value;
};
struct corBitColor
{
	union cr// bit order -> low to high
	{
		struct 
		{
			unsigned int crr:12;
			unsigned int crg:10;
			unsigned int crb:10;
		}bit;
		unsigned int r;
	};
	union cg// bit order -> low to high
	{
		struct 
		{
			unsigned int cgg:12;
			unsigned int cgr:10;
			unsigned int cgb:10;
		}bit;
		unsigned int g;
	};
	union cb// bit order -> low to high
	{
		struct 
		{
			unsigned int cbb:12;
			unsigned int cbr:10;
			unsigned int cbg:10;
		}bit;
		unsigned int b;
	};
	cr r ;
	cg g ;
	cb b ;
};
#pragma pack()

/************************************************************************/
/* 发送卡数据定义	                                                     */
/************************************************************************/

#pragma pack(push)
#pragma pack(1)

/* 网口配置信息 */

typedef struct _vcm_gig_cfg
{
	// 负偏移
	unsigned int negative_x , negative_y ; 
	// 主辅
	unsigned char imgsel ; // 0 表示主 1表示辅
	// 网口发送图像位置
	unsigned int img_x , img_y ,img_w,img_h ;
} vcm_gig_cfg ;



/************************************************************************/
/*         图形控制寄存器                                               */
/************************************************************************/

#define VCM_IMG_REG_BASIC_ADDRESS 0xA72000
#define VCM_IMG_REG_BYTE_SIZE 256

union u_img_cap_offset
{
	struct // bit order -> low to high
	{
		unsigned int x:16;
		unsigned int y:16;
	}cb;
	unsigned int value;
};

/*2	图像存储列数/图像存储行数	01h*/
union u_img_cap_size
{
	struct // bit order -> low to high
	{
		unsigned int cy:16; /*M_YN：图像存储行数。M_YN = 1～4096；*/
		unsigned int cx:16; /*M_XN：图像存储列数。M_XN = 1～4096；*/
	}cb;
	unsigned int value;
};

/*2	DVI像素模式	02h	01h*/
union u_dvi_pix_mode
{
	struct // bit order -> low to high
	{
		unsigned int mode:4; /*PIX_MODE：DVI视频源像素模式，A表示10bit模式，其它表示8bit模式。*/
		unsigned int :28;
	}cb;
	unsigned int value;
};
/*2	4	PX口图像发送偏移量					03h*/
union u_gig_img_offset
{
	struct // bit order -> low to high
	{
		unsigned int y:16; /*T_Y_OS：图像发送行偏移量。取值范围：0～M_YN - 1；*/
		unsigned int x:16; /*T_X_OS：图像发送列偏移量。取值范围：0～M_XN - 1；*/
	}cb;
	unsigned int value;
};

/*2	6.发送卡亮度调试系数*/
union u_brightness_adj_coe
{
	struct // bit order -> low to high
	{
		unsigned int r_coe:10; /*R/G/B_COE：三原色亮度调节系数，取值范围：000h~200h，对应调节范围0%~100%；*/
		unsigned int g_coe:10; /*R/G/B_COE：三原色亮度调节系数，取值范围：000h~200h，对应调节范围0%~100%；*/
		unsigned int b_coe:10; /*R/G/B_COE：三原色亮度调节系数，取值范围：000h~200h，对应调节范围0%~100%；*/
		unsigned int :2;
	}cb;
	unsigned int value;
};
/*2	6.发送卡亮度调节使能*/
union u_brightness_enable
{
	struct // bit order -> low to high
	{
		unsigned int en_brj:8; /*BRT_ADJ_EN[7:0]：A5h使能亮度调试，其他值关闭亮度调节.*/
		unsigned int en_repair_edge:8; /*REPAIR_EN[7:0]：A5h使能发送卡修缝功能，其他值关闭*/
		unsigned int :16; /*保留*/
	}cb;
	unsigned int value;
};


/* DVI控制与信息 */

// edid类型
enum en_edid_type
{
	en_edid_preset,
	en_edid_custom,
};

struct edid_item_index
{
	int idx ;
	int edid_type; 
};

struct edid_desc_item_info 
{
	float fre ;
	int horz_pixs  ;
	int vert_pixs ;
};

struct dvi_status 
{
	bool is_connected;
	float fre ;
	int horz_resolution ;
	int vert_resolution ;
	bool is_dvi_bk;
};

struct VerInfo
{
	unsigned char ver[8];
	struct VerInfo& operator = (struct VerInfo other)
	{
		memcpy(ver, other.ver, sizeof(ver));
		return *this;
	}
};

// BGN 发送卡连接状态信息 [11/25/2020 etern]

struct vcm_eps_status // 发送卡网口状态
{
	unsigned int connect_status;		// 网口连接状态 
	unsigned int busy_status;			// 忙状态
	unsigned int have_vcs_pkt_status;	// 新数据包状态
	unsigned int backup_status;		// 备份状态
};

#define vcm_max_out_gige_port_cnt 32


#define mc_max_hub_ep_cnt		16			// 千兆网HUB最大输出网口数量
#define mc_max_hub_cascade_cnt	255			// HUB最大串联数量

#define mc_max_vcm_ep_cnt		32			// 发送卡最大输出网口数量
#define mc_max_vcs_type_cnt		16			// 最大接收卡类型数量

// hub网口连接状态
struct hub_ep_conn_status 
{
	unsigned short vcs_cnts[mc_max_hub_ep_cnt][mc_max_vcs_type_cnt]; // 16个转接口每个网口16个类型的接收卡数量
	unsigned short ep_state; // 网口连接状态,每一bit表示一个网口连接状态
	unsigned char hub_type ; // HUB类型 , （1）0x00:8网口千兆网HUB (若SH100在老版本上也返回此值,若要强制检测老卡,则需要通过读寄存器逻辑完成)（2）0x01:8网口百兆网HUB
	unsigned char ver[4] ; // HUB版本
};

// 网口连接信息
struct vcm_ep_conn_status
{
	int ep_conn_type;			// 0: 表示未连接带协议的设备; 1: 表示存在直连接收卡 ; 2: 表示存在连接的HUB
	int dc_vcs_cnts[mc_max_vcs_type_cnt];	// 16个类型的接收卡数量(直连模式)
	int hub_ouput_ep_cnt ;	// HUB输出的网口数量
	int hub_cascade_cnt ;	// HUB级联的数量
	int all_vcs_cnts[mc_max_vcs_type_cnt];	// 不分HUB每个网口串联的接收卡数量含16个类型
	hub_ep_conn_status cascade_hubs[mc_max_hub_cascade_cnt]; // 最大255路级联
};

// 发送卡网口连接信息

struct vcm_eps_conn_info 
{
	int phy_ep_cnt ; // 物理网口数量
	vcm_ep_conn_status ep_items[mc_max_vcm_ep_cnt]; // 最大16个网口
};

// END 发送卡连接状态信息 [11/25/2020 etern]

typedef struct _sys_date_time
{
	unsigned short year ;
	unsigned char month ;
	unsigned char day ;
	unsigned char hour ;
	unsigned char minute ;
	unsigned char second ;
} sys_date_time ;

struct vcs_connect_topology_with_port
{
	unsigned short get_all_vcs_cnt()
	{
		return (arr_vcs_cnt[0] + arr_vcs_cnt[1] + arr_vcs_cnt[2]);
	}
	unsigned short get_tcard_cnt()
	{
		return arr_vcs_cnt[0];
	}
	unsigned short get_fcard_cnt()
	{
		return arr_vcs_cnt[2];
	}
	unsigned short get_mcard_cnt()
	{
		return arr_vcs_cnt[1];
	}
	unsigned char slot;
	unsigned char vcm_port;
	bool enhub;
	unsigned char hub;
	unsigned char hub_port;
	unsigned short arr_vcs_cnt[3]; 
};

struct virtual_slot_attrs
{
	unsigned char slot;
	unsigned char portcnt;
};
//定义发送卡的参数，
struct vcs_connect_topology
{
	unsigned char get_port_cnt()
	{
		return arr_virtual_oslots[0].portcnt ;
	}
	unsigned int get_valid_vcm_port_cnt()
	{
		return all_valid_vcm_port_cnt;
	}

	unsigned int get_allcard_cnt()
	{
		return all_vcs_cnt;
	}
	unsigned int get_tf_card_cnt()
	{
		return all_type_vcs_cnt[0] + all_type_vcs_cnt[2];
	}
	unsigned int get_tcard_cnt()
	{
		return all_type_vcs_cnt[0];
	}
	unsigned int get_fcard_cnt()
	{
		return all_type_vcs_cnt[2];
	}
	unsigned int get_mcard_cnt()
	{
		return all_type_vcs_cnt[1];
	}
	unsigned int all_valid_vcm_port_cnt;
	unsigned int all_vcs_cnt;
	unsigned int all_type_vcs_cnt[3];
	unsigned int virtual_oslot_cnt;
	virtual_slot_attrs arr_virtual_oslots[16];
	vcs_connect_topology_with_port arr_vcscnt_with_valid_port[1024]; // 最大1024个网口
};

typedef struct _bit_fpga_mirror_cmd1
{
	bit_fpga_mirror_reg10_def reg10;
	bit_fpga_mirror_reg11_def reg11;
}bit_fpga_mirror_cmd1;	/*此镜像命令可能旧FPGA卡不支持*/
#pragma pack(pop)