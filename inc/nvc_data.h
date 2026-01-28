
#ifndef __NVC_DATA_H__
#define __NVC_DATA_H__

/*
  通讯数据数据定义,忽略通讯接口.
*/

#pragma pack(push)
#pragma pack(1) 
// Communication data management package header
typedef struct __attribute__((aligned(1),packed)) _nvc_cdm_header
{
	/*
	控制码
	bit0: 数据校验方式,0表示CHECKSUMB , 1表示crc8校验.
	bit1: 包头校验方式,0表示CHECKSUMB , 1表示crc8校验.

	bit4~7: Ah正常数据通讯标识; 
			9h表示协商数据协议方式,此时校验必须采用校验和的方式,响应端需要给出支持的数据格式码及数据校验方式.
	*/
	unsigned char	ctlcode;	

	/*
	通讯码
	bit0~3: 表示解析数据错误码.
	bit6  : 0表示请求包,1表示应答包.
	bit7  : 表示是否强制应答管理数据包,1表示强制,0表示根据数据协议由接收端决定.
	*/
	unsigned char	commcode;		

	/*
	格式码: 
	bit0~3: 数据协议,数据格式1表示json.
	bit4~7: 

	*/
	unsigned char	fmtcode;	
	unsigned char	pktsequence;	// 标记数据包使用
	unsigned short	datalen;		// 数据长度
	unsigned char	datacheck;		// 数据校验,根据校验方式确定哪种校验.
	unsigned char	headercheck;	// 包头校验,根据校验方式确定哪种校验.
}nvc_cdm_header;
// 协商数据头
typedef struct __attribute__((aligned(1),packed)) _nvc_cdm_talk_header
{
	/*
	控制码,标记数据包使用 , 校验强制使用checksum-b
	协商查询指令: 
				请求: 99 AA AA AA , 获取默认通讯方式,根据包长度应答填充数据
				应答: 99 EE EE EE
	协商配置指令: 
				请求: 99 BB BB BB , 配置默认通讯方式,根据包长度应答填充数据
				应答: 99 EE EE EE
	*/
	unsigned char	ctlcode[4];	    // 标记数据包使用
	unsigned short	datalen;		// 数据长度
	unsigned char	datacheck;		// 数据校验,根据校验方式确定哪种校验.
	unsigned char	headercheck;	// 包头校验,根据校验方式确定哪种校验.
}nvc_cdm_talk_header;

// 协商数据
typedef struct __attribute__((aligned(1),packed)) _nvc_cdm_talk_data
{
	unsigned char fmtver;					// 固定A0h;
	/*
	数据头
	bit7: 解析模式,0表示自动模式,根据请求自动完成数据解析及应答. 1: 表示手动模式 .
	bit0: 表示是否需要数据头,仅手动模式,1表示需要,0表示不需要.
	*/
	unsigned char default_data_header;		
	unsigned char default_comm_data_fmt;	// 默认的通讯数据格式
	unsigned char default_data_check_mode;  // 默认的数据头校验方式 
	unsigned char comm_data_fmt_count;		// 支持的通讯数据格式数量
	unsigned char array_comm_data_fmt[1];	// 支持的通讯数据格式
}nvc_cdm_talk_data;


#pragma pack(pop)

#define nvc_talk_header_size (8)

//////////////////////////////////////////////////////////////////////////
// 控制码标记
enum enum_nvc_ctrl_code_flag
{
	nvc_ctrl_code_flag_comm_talk = 0x9, // 协商数据通讯
	nvc_ctrl_code_flag_comm_data = 0xA, // 正常数据通讯
};
// 校验类型
enum enum_nvc_ctrl_code_check
{
	nvc_ctrl_code_check_chksum_b = 0, // 校验和
	nvc_ctrl_code_check_crc8 = 1	// crc8
};
/*
组合控制码
*/
#define nvc_make_ctl_code(flag,data_check,header_check) ((flag<<4) | (data_check<<0) | (header_check<<1))

//////////////////////////////////////////////////////////////////////////
#define nvc_comm_code_err(commcode) (commcode&0xf)
#define nvc_enable_comm_code_ack (1<<6)
#define nvc_en_is_comm_code_ack(commcode) (commcode&enable_comm_code_ack)

#define nvc_enable_comm_code_forced_reply (1<<7)
/*
数据包类型
*/
enum enum_nvc_comm_code_cmd_type
{
	nvc_comm_code_cmd_type_request = 0, // 请求类型
	nvc_comm_code_cmd_type_response = 1	// 响应类型
};

/*
数据包应答模式
*/
enum enum_nvc_comm_code_ack_mode
{
	nvc_comm_code_ack_mode_auto_ack = 0, // 自动根据协议是否应答
	nvc_comm_code_ack_mode_forced_ack = 1,	// 强制应答
};

/*
组合通讯码
*/
#define nvc_make_comm_code(cmdtype,ackmode) ((cmdtype<<6)|(ackmode<<7))


/*
支持的数据格式
*/
enum enum_nvc_comm_data_format
{
	nvc_comm_data_format_with_old_binary = 0,  // 老的二进制通讯模式,老的usb通讯
	nvc_comm_data_format_with_json = 1,  // json通讯
	nvc_comm_data_format_with_string = 2,  // string 通讯格式
	nvc_comm_data_format_with_binary = 3,  // 二进制通讯新版协议
	nvc_comm_data_format_with_udp_binary = 0x83,  // 二进制通讯新版协议(udp)
} ;

/////////////////////////////////////////////////////////////
#pragma pack(push)
#pragma pack(1) 
struct __attribute__((aligned(1),packed))  nvc_bin_comm_header
{
  // 请求时前导固定 BB , 应答时前导 BE 
  unsigned char pre ;		    

  unsigned char err ; // 错误码 
  unsigned char srv ; // 服务码      
  
  /*
     虚拟设备对象索引(一个完整的物理设备对象)
     此索引作为多卡级联使用,如果仅存在一个设备时此索引为0
  */
  unsigned char device_index ;   
  /*
     虚拟对象类别索引
     当一个主控里面存在多个对象时,需要使用此索引区分访问哪一个,比如存在两个发送卡
  */
  unsigned char oc_index; 
  /*
     虚拟对象类别地址
     如访问发送卡/下位机/拼接器/存储等类别
  */
  unsigned char oc ;      // 虚拟对象类
  /*
     虚拟数据访问类
     对象内部数据的属性或方法类别地址
  */
  unsigned char dc ;        // 虚拟数据类
  unsigned char rc ;        // 虚拟寄存器类
  
  unsigned int   reg_data_address ; // 寄存器地址
  unsigned short reg_data_len ;     // 寄存器长度,必须为4字节整数倍.
  
  unsigned char  option ; // 可选项应答时填充
  unsigned char  checkval; // 校验值 
};


#pragma pack(pop)

#define nvc_bin_comm_header_size (16)



/* 服务类型 */
typedef enum _enum_service_code
{
	service_code_with_rd = 0x00,  // 读取数据
	service_code_with_rd_apend_dat = 0x08,  // 读取数据(带初始化数据)
	service_code_with_wd = 0x09,  // 无应答写
	service_code_with_ack_wd = 0x0B,  // 带应答写
	service_code_with_global_rd = 0x04,  // 全局数据读
	service_code_with_global_wd = 0x0D,  // 全局无应答数据写
	service_code_with_global_ack_wd = 0x0F,  // 全局带应答数据写
} mc_enum_service_code;


#define srv_is_wd(srvcode)		(srvcode&0x1)	// 写数据
#define srv_is_ack_wd(srvcode)	(srvcode&0x2)	// 写应答
#define srv_is_global(srvcode)	(srvcode&0x4)	// 全局操作
#define srv_is_endata(srvcode)	(srvcode&0x8)	// 存在数据

// 虚拟广播值
#define virtual_broadcast_value (0xFF)

/* 错误码 */
enum comm_errorcode
{
	comm_errorcode_ok = 0x0, // 正确执行
	comm_errorcode_access_failed = 0x1, // 操作访问失败
	comm_errorcode_invalid_parameter = 0x2, // 无效参数
	comm_errorcode_unauthorized_access = 0x8, // 没有访问权限
	comm_errorcode_invalid_access_paras = 0xa, // 无效访问参数
	comm_errorcode_invalid_io_paras_access = 0xb, // 无效地址或长度参数
	comm_errorcode_invalid_rc_access = 0xc, // 无效寄存器类访问
	comm_errorcode_invalid_dc_access = 0xd, // 无效数据类访问
	comm_errorcode_invalid_oc_access = 0xe, // 无效对象类访问
	comm_errorcode_invalid_dev_access = 0xf, // 无效设备访问参数
};


/* 全局寄存器虚拟访问地址 */

typedef enum _enum_global_io_reg
{
	global_io_reg_with_query_virtual_device_count = 0x35000000,  // 全局设备数量寄存器
	global_io_reg_with_query_object_class_count = 0x35000001,  // 对象类数量寄存器
	global_io_reg_with_query_object_class_list = 0x35000002,  // 对象类列表寄存器
	global_io_reg_with_query_data_class_list = 0x35000003,  // 数据类列表寄存器
	global_io_reg_with_query_reg_class_list = 0x35000004,  // 寄存器类列表寄存器
	global_io_reg_with_query_upgrade_class_list = 0x35000005,  // 升级资源(对象类)寄存器
	global_io_reg_with_query_netstatus = 0x35000006,  // 查询全局网络通讯状态
} mc_enum_global_io_reg;


/* 虚拟对象类 */

typedef enum _mc_enum_virtual_object_class
{
	object_class_with_vcm = 0x10,  // 发送卡
	object_class_with_storage = 0x11,  // 存储
	object_class_with_signal_source = 0x12,  // 信号源
	object_class_with_slave = 0x13,  // 下位机
	object_class_with_processor = 0x14,  // 处理器
	object_class_with_splicer = 0x15,  // 拼接器
	object_class_with_comm_service = 0x16,  // 通讯服务
	object_class_with_system_service = 0x17,  // 系统服务
	object_class_with_lcd = 0x18,  // 液晶面板
	object_class_with_broadcast = 0xff,
} mc_enum_virtual_object_class;


#endif /* __NVC_DATA_DEF_H__. */
