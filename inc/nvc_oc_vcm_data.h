
#ifndef __NVC_OC_VCM_REG_DATA_H__
#define __NVC_OC_VCM_REG_DATA_H__

#pragma pack(push)
#pragma pack(1) 
/*
发送卡数据类
*/

typedef enum _enum_oc_vcm_dc
{
	enum_oc_vcm_dc_basic = 0x0,
	enum_oc_vcm_dc_upgrade = 0xE0,
} enum_oc_vcm_dc;

/*
基本寄存器类
*/

typedef enum _enum_oc_vcm_dc_basic_rc
{
	enum_oc_vcm_dc_basic_rc_status = 0x0,
	enum_oc_vcm_dc_basic_rc_control = 0x1,
	enum_oc_vcm_dc_basic_rc_proxy = 0x2,
	enum_oc_vcm_dc_basic_rc_srx_processor = 0x3,
	enum_oc_vcm_dc_basic_rc_config = 0x4,
	enum_oc_vcm_dc_basic_rc_method = 0xA0, // 通用方法
} enum_oc_vcm_dc_basic_rc;

/*
升级寄存器类
*/
typedef enum _enum_oc_vcm_dc_upgrade_rc
{
	enum_oc_vcm_dc_upgrade_rc_status = 0x0,
	enum_oc_vcm_dc_upgrade_rc_control = 0x1,
	enum_oc_vcm_dc_upgrade_rc_config = 0x2,
	enum_oc_vcm_dc_upgrade_rc_data = 0x3,
	enum_oc_vcm_dc_upgrade_rc_method = 0xA0,
} enum_oc_vcm_dc_upgrade_rc;



typedef enum _enum_oc_vcm_dc_status_type
{
	enum_oc_vcm_dc_status_type_with_common = 0x0, // 0: 表示传统发送卡
	enum_oc_vcm_dc_status_type_with_android = 0x1, // 1: 安卓模拟发送卡.
	enum_oc_vcm_dc_status_type_with_srx = 0x2, // 2: 视睿讯二合一.
	enum_oc_vcm_dc_status_type_with_vcm_and_processor = 0x3, // 3: 二合一(发送卡+处理器)
	enum_oc_vcm_dc_status_type_with_srx_splicer = 0x4, // 0x4: 视睿讯大拼接
	enum_oc_vcm_dc_status_type_with_unknown = 0xff, // 0xff: 未知
} enum_oc_vcm_dc_status_type;

/*状态寄存器*/
typedef  struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_status_reg
{
	unsigned char type;
	unsigned char idx;
	unsigned char portcnt;
	unsigned char runstatus;
	unsigned char version[8];
} oc_vcm_dc_status_reg;

/*控制寄存器*/
typedef  struct __attribute__((aligned(1),packed))_tag_oc_vcm_dc_control_reg
{
	unsigned int cmd;
} oc_vcm_dc_control_reg;


/*配置寄存器*/
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_config_reg_with_gigecnt
{
	unsigned char enable;
	unsigned char gigcnt;
	unsigned char pad[2];
} oc_vcm_dc_config_reg_with_gigecnt;


typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_config_reg
{
	oc_vcm_dc_config_reg_with_gigecnt gigcntcfg;
} oc_vcm_dc_config_reg;


/************************************************************************/
/*方法-数据结构*/
/************************************************************************/
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_header
{
	unsigned char ctl_flag; // 控制标识 固定C0h
	unsigned char cmd;
	unsigned char pad;
	unsigned char result;
} oc_vcm_dc_basic_cmd_header;

typedef enum _enum_oc_vcm_dc_basic_cmd
{
	enum_oc_vcm_dc_basic_cmd_with_io_paras = 0xA1,	// A1h : 发送卡参数保存与加载.
	enum_oc_vcm_dc_basic_cmd_with_rd_all_commands = 0xff, // FFh 枚举所有支持的指令
} enum_oc_vcm_dc_basic_cmd;

/************************************************************************/
/*方法-A1H: 发送卡参数保存与加载 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_io_paras_req_data
{
	unsigned char pad[3];
	unsigned char iomode; // 保存加载模式 0: 表示加载.1 : 表示保存.
} oc_vcm_dc_basic_cmd_io_paras_req_data;

typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_io_paras_req
{
	oc_vcm_dc_basic_cmd_header header;
	oc_vcm_dc_basic_cmd_io_paras_req_data req_paras;
} oc_vcm_dc_basic_cmd_io_paras_req;

typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_io_paras_ack
{
	oc_vcm_dc_basic_cmd_header header;
} oc_vcm_dc_basic_cmd_io_paras_ack;

/************************************************************************/
/*方法-FFH: 枚举支持的命令列表  */
/************************************************************************/

// 请求参数
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_rd_command_list_paras_req_data
{
	unsigned char pad[4];
} oc_vcm_dc_basic_cmd_rd_command_list_paras_req_data;

/*请求命令*/
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_rd_command_list_req
{
	oc_vcm_dc_basic_cmd_header header;
	oc_vcm_dc_basic_cmd_rd_command_list_paras_req_data paras;
} oc_vcm_dc_basic_cmd_rd_command_list_req;

// 应答参数
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_rd_command_list_paras_ack_data
{
	unsigned char pad[3];
	unsigned char numsof_command;
	unsigned char arr_cmds[1];
} oc_vcm_dc_basic_cmd_rd_command_list_paras_ack_data;

/*应答命令*/
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_basic_cmd_rd_command_list_ack
{
	oc_vcm_dc_basic_cmd_header header;
	oc_vcm_dc_basic_cmd_rd_command_list_paras_ack_data ack_paras;
} oc_vcm_dc_basic_cmd_rd_command_list_ack;



/************************************************************************/
/*升级方法-数据结构*/
/************************************************************************/
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_upgrade_cmd_header
{
	unsigned char ctl_flag; // 控制标识 固定C0h
	unsigned char cmd;
	unsigned char pad;
	unsigned char result;
} oc_vcm_dc_upgrade_cmd_header;

typedef enum _enum_oc_vcm_dc_upgrade_cmd
{
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_attributes = 0x10,	// 	10h : 查询板卡升级属性寄存器(大拼接).
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_status = 0x11,	// 	11h : 查询板卡升级状态寄存器(大拼接)
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_select_access_slot = 0x12,	// 	12h : 选择访问板卡(大拼接)
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_wd_data = 0x13,	// 	13h : 写入板卡升级数据(大拼接)
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_rd_data = 0x14,	// 	14h : 读取板卡升级数据(大拼接)
	enum_oc_vcm_dc_upgrade_cmd_with_srxspliter_check_data = 0x15,	// 15h : 板卡升级数据校验(大拼接)
	enum_oc_vcm_dc_upgrade_cmd_with_rd_all_commands = 0xff, // FFh 枚举所有支持的指令
} enum_oc_vcm_dc_upgrade_cmd;

/************************************************************************/
/*方法-	10h : 查询板卡升级属性寄存器(大拼接). */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_attributes_req_data
{
	unsigned char devslot;
	unsigned char pad[3];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_query_attributes_req_data;


typedef struct __attribute__((aligned(1),packed)) _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_attributes_ack_data
{
	void doendian()
	{
		res_bgnaddr = hton_l(res_bgnaddr);
		res_maxsize = hton_l(res_maxsize);
		res_rwunit = hton_s(res_rwunit);
	}
	unsigned char enable;
	unsigned char pad[3];
	unsigned int res_bgnaddr;
	unsigned int res_maxsize;
	unsigned short res_rwunit;
	unsigned char cardtype;
	unsigned char version;
} oc_vcm_dc_upgrade_cmd_with_srxspliter_query_attributes_ack_data;

/************************************************************************/
/*方法-	11H: 查询升级状态寄存器 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_status_req_data
{
	unsigned char pad[4];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_query_status_req_data;


typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_query_status_ack_data
{
	void doendian()
	{
		check_crc = hton_l(check_crc);
		check_addr = hton_l(check_addr);
		check_len = hton_l(check_len);
	}
	unsigned char enable;
	unsigned char cmdctl;
	unsigned char cmdval;
	unsigned char result;
	unsigned int check_crc;
	unsigned int check_addr;
	unsigned int check_len;
	unsigned char rdslot;
	unsigned char wdslot_cnt;
	unsigned char arr_wdslots[32];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_query_status_ack_data;

/************************************************************************/
/*方法-	12H: 选择访问板卡 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_select_slot_req_data
{
	unsigned char rd_enable;
	unsigned char rd_slot;
	unsigned char wd_enable;
	unsigned char wd_slot_cnt;
	unsigned char arr_wd_slots[32];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_select_slot_req_data;

/************************************************************************/
/*方法-	13H: 写入板卡升级数据 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_wd_req_data
{
	unsigned char dat[1];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_wd_req_data;

/************************************************************************/
/*方法-	14H: 读取板卡升级数据 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_rd_req_data
{
	unsigned char devslotid;
	unsigned char pad[3];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_rd_req_data;

typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_rd_ack_data
{
	unsigned char dat[1];
} oc_vcm_dc_upgrade_cmd_with_srxspliter_rd_ack_data;


/************************************************************************/
/*方法-	15H:板卡升级数据校验 */
/************************************************************************/
// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_with_srxspliter_check_req_data
{
	void doendian()
	{
		addr = hton_l(addr);
		len = hton_l(len);
	}
	unsigned char devslotid;
	unsigned char pad[3];
	unsigned int addr;
	unsigned int len;
} oc_vcm_dc_upgrade_cmd_with_srxspliter_check_req_data;


/************************************************************************/
/*方法-FFH: 枚举支持的命令列表  */
/************************************************************************/

// 请求参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_rd_command_list_paras_req_data
{
	unsigned char pad[4];
} oc_vcm_dc_upgrade_cmd_rd_command_list_paras_req_data;

// 应答参数
typedef struct __attribute__((aligned(1),packed))  _tag_oc_vcm_dc_upgrade_cmd_rd_command_list_paras_ack_data
{
	unsigned char pad[3];
	unsigned char numsof_command;
	unsigned char arr_cmds[1];
} oc_vcm_dc_upgrade_cmd_rd_command_list_paras_ack_data;


#pragma pack(pop)

#endif /* __NVC_REG_DATA_H__. */
