#ifndef __INS_DAT_H__
#define __INS_DAT_H__

#define INS_DAT_HEADER_BGN_ADDR 0x280
#define INS_DAT_MAX_SECTOR_CNT 384

#define FPGA_MIRROR_CMD1_MASK	(0x01)
#define FPGA_MIRROR_CMD2_MASK	(0x02)

#pragma pack(push)
#pragma pack(1)

typedef struct tag_ins_io_data
{
	unsigned int addr;
	unsigned int size;
	void *p_data;
} ins_io_data;

// 接收卡数据包
typedef struct tag_ins_vcs_io_dat_item
{
	unsigned int vcm_io_dat_fls_addr;
	unsigned int vcs_io_dat_addr;
	unsigned int vcs_io_dat_len;
} ins_vcs_io_dat_item;

// 网口连接信息索引
typedef struct tag_ins_gige_io_dat_header
{
	unsigned short vcs_cnts;
	unsigned char gige_port;
	unsigned char hub; // 若>=1表示使用HUB.

	unsigned char hub_port;
	unsigned char type;
	unsigned short dat_index_unit_size;

	unsigned int dat_index_bgn_addr;
} ins_gige_io_dat_header;

// 接收卡地址索引
typedef struct tag_ins_vcs_dat_index
{
	unsigned short vcs;
	unsigned short vcm_box_chk_dat_idx;
	unsigned short vcm_box_cfg_dat_idx;
	unsigned short vcm_box_gamma_dat_idx;
	unsigned short vcm_box_xy_dat_idx;
	unsigned short vcm_box_save_dat_idx;
} ins_vcs_dat_index;

// 压缩参数头
typedef struct tag_ins_compress_paras
{
	unsigned int ver; // 固定 0xAAAAAA01
	unsigned int header_size; // 包头数据大小

	unsigned char cfg_dat_property_size; // 属性大小固定为5
	unsigned char cfg_dat_uncompress_property[5]; // 解压属性
	unsigned char cfg_dat_type;
	unsigned char pad1;

	unsigned int cfg_dat_src_len; // 解压前数据长度 单位为字节
	unsigned int cfg_dat_dst_len; // 压缩后数据长度 单位为字节
	unsigned int cfg_dat_dst_crc; // 压缩后数据CRC

	unsigned int vcm_cfg_dat_addr; // 相对数据地址
	unsigned int vcm_cfg_dat_size; // 相对数据大小

	unsigned int cfg_dat_dst_chksum; // 后数据校验和
} ins_compress_paras;

typedef struct tag_ins_vcs_cmd_index
{
	unsigned int vcm_cmd_pkt_addr;
	unsigned int cmd_pkt_cnt;
	unsigned int cmd_pkt_unit_size;
} ins_vcs_cmd_index;

// 原始箱体参数索引数据头
typedef struct tag_ins_vcs_cfg_dat_paras
{
	unsigned int ver; // 固定 0xAAAAAA01
	unsigned int header_size; // 包头数据大小

	unsigned int box_dat_type; // 箱体数据类型
	// 0Ch
	unsigned int vcm_gige_access_dat_bgn_addr;
	unsigned int gige_access_addr_cnt; //	千兆网访问地址数量
	unsigned int gige_access_item_unit_size;

	unsigned int vcm_box_chk_dat_bgn_addr;
	unsigned int box_chk_dat_cnts;
	unsigned int box_chk_dat_index_unit_size;

	unsigned int vcm_box_cfg_dat_bgn_addr;
	unsigned int box_cfg_dat_cnts;
	unsigned int box_cfg_dat_index_unit_size;

	unsigned int vcm_box_gamma_dat_bgn_addr;
	unsigned int box_gamma_dat_cnts;
	unsigned int box_gamma_dat_index_unit_size;

	unsigned int enable_broardcast_save_xy; // 是否支持广播固化数据,若支持则忽略执行vcs_save_xy_dat_addr逻辑固化接收卡位置
	unsigned int vcs_save_xy_dat_addr; // 如果不支持广播固化,则需要使用当前地址替换vcs_send_xy_dat_addr发送地址进行数据写入
	unsigned int vcs_send_xy_dat_addr;

	unsigned int vcs_gamma_save_mode; // 若为1表示使用60套gamma逻辑固化

	unsigned int vcm_box_xy_dat_bgn_addr;
	unsigned int box_xy_dat_cnts;
	unsigned int box_xy_dat_unit_size;

	unsigned int vcm_box_save_dat_bgn_addr;
	unsigned int box_save_dat_item_cnts;
	unsigned int box_save_dat_item_unit_size;

	unsigned int vcs_cfg_dat_paras_chksum;
} ins_vcs_cfg_dat_paras;


typedef struct tag_ins_vcm_cfg_dat_paras
{
	unsigned int ver; // 固定 0xAAAAAA01
	unsigned int header_size; // 包头数据大小

	// 0Ch
	unsigned int gige_port_count;
	unsigned int gige_port_cfg_unit_size;
	unsigned int vcm_gige_port_cfg_addr;

	unsigned int img_ctl_dat_size;
	unsigned int vcm_img_ctl_dat_addr;

	unsigned int vcm_cfg_dat_paras_chksum;
} ins_vcm_cfg_dat_paras;

// 巡检数据头
typedef struct tag_ins_header
{
	// 00h
	unsigned char version;      // 固定为AAh
	unsigned char storage_mask; // 数据存储掩码 bit0: 有无显示屏压缩数据 bit1: 有无原始箱体配置指令数据 bit2: 表示有无压缩箱体配置指令数据 bit4: 有无发送卡fpga配置数据
	unsigned short header_size;

	// 01h
	unsigned int vcm_basic_dat_addr;			// 数据基地址

	// 显示屏文件压缩回读参数
	// 02h
	unsigned int vcm_display_cfg_dat_addr;			// flash中显示屏数据的地址
	unsigned int vcm_display_cfg_dat_size;


	// 原始箱体参数(上/下位机巡检使用)
	// 08h
	unsigned int vcm_box_cfg_dat_addr;			// flash中显示屏数据的地址
	unsigned int vcm_box_cfg_dat_size;


	// 压缩箱体参数(上位机巡检使用)
	// 0Bh
	unsigned int vcm_compress_box_cfg_dat_addr;		// flash中显示屏数据的地址
	unsigned int vcm_compress_box_cfg_dat_size;        //

	// 发送卡数据 (云端或本地巡检使用)
	// 11h
	unsigned int vcm_cfg_dat_addr;
	unsigned int vcm_cfg_dat_size;
	// 16h
	unsigned int header_crc; // 包头32位crc
	unsigned int header_chksum; // 包头32位校验和
} ins_header;


//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
// 控制参数巡检
typedef struct _tag_vcs_ctl_params_data_index
{
	unsigned int vcs_ram_addr;
	unsigned short mem_offset;
	unsigned short mem_size;
}vcs_ctl_params_data_index;

typedef struct _tag_vcs_ctl_params_header
{
	unsigned int ver; // 固定 0xBBBBBB01
	unsigned int header_size; // 包头数据大小

	unsigned int dataddr; // 数据相对地址
	unsigned int datitemcnt; // 数据条目数量

	unsigned char datunit; // 数据单元大小
	unsigned char regdatcnt;
	unsigned char pad[2];
	vcs_ctl_params_data_index datparams[16]; // 最大存放16个独立寄存器

	unsigned int flsioaddr;
	unsigned int flsiosize;
	unsigned char flsiodata[8];

	unsigned int chksumval;
}vcs_ctl_params_header;

typedef struct _tag_vcs_ctl_params_data_fmt
{
	unsigned char vcmport;
	unsigned char hub;
	unsigned char hubport;
	unsigned char slot;
	unsigned int vcs;
	unsigned char dat[1];
}vcs_ctl_params_data_fmt;

#pragma pack(pop)

#endif
