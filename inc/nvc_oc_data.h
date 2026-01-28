
#ifndef __MC_PARAS_DEFINE_H__
#define __MC_PARAS_DEFINE_H__
#include <vector>





/* 全局数据结构 */

#pragma pack(push)
#pragma pack(1) 



/* 全局对象数量 */

typedef struct struct __attribute__((aligned(1),packed)) _global_object_count
{
	unsigned char pad[3];
	unsigned char cnt;
} global_object_count;

/* 全局对象地址列表 */
typedef struct struct __attribute__((aligned(1),packed)) _global_object_address_list
{
	global_object_count objcnt;
	unsigned char ac_objaddrs[1];
} global_object_address_list;


typedef struct struct __attribute__((aligned(1),packed)) _oc_object_address
{
	unsigned char oc;
	unsigned char idx;
} oc_object_address;

/************************************************************************/
/* 升级                                                                 */
/************************************************************************/

#define  data_class_with_upgrade_address  (0xE0)

typedef enum _enum_oc_dc_upgrade_rc
{
	enum_oc_dc_upgrade_rc_status = 0x0,
	enum_oc_dc_upgrade_rc_control = 0x1,
	enum_oc_dc_upgrade_rc_config = 0x2,
	enum_oc_dc_upgrade_rc_data = 0x3,
} enum_oc_dc_upgrade_rc;


#define enable_upgrade_flag (0xA5)

// 升级模式低4bit
typedef enum _mc_enum_upgrade_mode_l4b
{
	mc_enum_upgrade_mode_only_boot_upgrade = 0x1,
	mc_enum_upgrade_mode_only_app_upgrade = 0x2,
	mc_enum_upgrade_mode_app_and_boot_upgrade = 0x3,
} mc_enum_upgrade_mode_l4b;

typedef enum _mc_enum_upgrade_mode_h4b
{
	enum_upgrade_mode_h4b_cannot_upgrade = 0x0,
	enum_upgrade_mode_h4b_canbe_upgrade = 0xA,
} mc_enum_upgrade_mode_h4b;


#define make_upgrade_mode(l,h) (l|(h<<4))

// 资源类型
typedef enum _mc_enum_upgrade_res_type
{
	mc_enum_upgrade_res_type_parent = 0x01,
	mc_enum_upgrade_res_type_child = 0x02,
} mc_enum_upgrade_res_type;


typedef struct struct __attribute__((aligned(1),packed)) _upgrade_status_reg
{
	unsigned char	enable;	// 支持升级
	unsigned char	mode;	// 升级模式 
	unsigned char	_pad1[2];	// 保留
	unsigned int	data_bgn_address;	// 固定起始地址
	unsigned int	data_max_size;	// 固件数据空间大小
	unsigned short	data_wd_unit;	// 固件数据写入单位
	unsigned char	_pad2[2];	// 保留
	unsigned char	enable_curver;	// 当前版本就绪状态
	unsigned char	enable_orgver;	// 原始版本就绪状态
	unsigned char	curver[8];	// 当前版本
	unsigned char	orgver[8];	// 原始版本
	unsigned char	restype;	// 资源类型
	unsigned char	upgrade_check_result;	// 升级检查结果
	unsigned char	upgrade_status;	// 升级状态
	unsigned char	upgrade_errcode;	// 升级错误码
	unsigned int	cur_data_size;	// 当前数据大小
	unsigned int	cur_data_crc;	// 当前数据crc
}upgrade_status_reg;

typedef struct struct __attribute__((aligned(1),packed)) _upgrade_cfg_reg
{
	unsigned int	data_size;	// 数据大小
	unsigned int	data_crc;	// 数据crc
}upgrade_cfg_reg;

typedef enum _mc_enum_upgrade_ctl_cmd
{
	mc_enum_upgrade_ctl_cmd_into_upgrade_mode = (int)(0xAAAAAA01u),
	mc_enum_upgrade_ctl_cmd_into_app_mode = (int)(0xAAAAAA02u),
	mc_enum_upgrade_ctl_cmd_begin_upgrade = (int)(0xBBBBBBBBu),
	mc_enum_upgrade_ctl_cmd_stop_upgrade = (int)(0x55555555u),
	mc_enum_upgrade_ctl_cmd_check_version = (int)(0xC0000001u),
} mc_enum_upgrade_ctl_cmd;

typedef struct struct __attribute__((aligned(1),packed)) _upgrade_ctl_reg
{
	unsigned int	cmd;	// 升级控制命令
}upgrade_ctl_reg;

/**/


/* 资源版本 */
typedef struct struct __attribute__((aligned(1),packed)) _tag_oc_res_version
{
	unsigned char version[8];
} oc_res_version;


typedef struct struct __attribute__((aligned(1),packed)) _tag_os_time
{
	unsigned short nyear;
	unsigned char nmonth;
	unsigned char nday;
	unsigned char nweek;
	unsigned char nhour;
	unsigned char nminute;
	unsigned char nsecond;
} os_time;




/* 管理服务 */


struct struct __attribute__((aligned(1),packed)) nvc_dc_item // 数据类
{
	unsigned char dc;
	std::vector<unsigned char> rclist;
};

struct struct __attribute__((aligned(1),packed)) nvc_oc_item // 对象item
{
	unsigned char idx;
	unsigned char addr;
	std::vector<nvc_dc_item> dclist;
};

#pragma pack(pop)

#endif /* __MC_PARAS_DEFINE_H__ */
