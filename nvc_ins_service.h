#ifndef __NVC_INS_SERVICE_H__
#define __NVC_INS_SERVICE_H__


/************************************************************************/
/* 函数名	： do_ins_params									*/
/* 描述		： 巡检数据											*/
/* 参数		： fnmask: 巡检功能掩码

			Bit0: 接收卡配置巡检
			Bit1: 接收卡gamma巡检
			Bit2: 接收卡控制参数巡检
			Bit3: 发送卡参数巡检
			Bit4: 处理器巡检

p_ins_dat	: .ins文件数据
ins_dat_len : .ins文件大小
ensave		: 是否固化数据

*/
/* 返回		： 0表示正确,其他表示错误
*/
/************************************************************************/
/*
fnmask
Bit0: 接收卡配置巡检
Bit1: 接收卡gamma巡检
Bit2: 接收卡控制参数巡检
Bit3: 发送卡参数巡检
Bit4: 处理器巡检

p_ins_dat 
.ins文件数据

ins_dat_len
.ins文件大小

ensave
是否固化数据
*/

int do_ins_params(unsigned int fnmask,void *p_ins_dat,unsigned int ins_dat_len,bool ensave);

int do_ins_params(unsigned int fnmask,void *p_ins_dat,unsigned int ins_dat_len,bool ensave);

/************************************************************************/
/* 函数名	： do_check_ins_params									*/
/* 描述		： 检测巡检数据											*/
/* 参数		： fnmask: 功能检测掩码										
				
				Bit0: 接收卡配置巡检
				Bit1: 接收卡gamma巡检
				Bit2: 接收卡控制参数巡检
				Bit3: 发送卡参数巡检
				Bit4: 处理器巡检

				p_ins_dat: 巡检数据
				ins_dat_len : 巡检数据大小

*/
/* 返回		： 每个bit表示一个功能检测结果,1表示错误需要更新,0表示正确不需要更新
				Bit0: 接收卡配置巡检
				Bit1: 接收卡gamma巡检
				Bit2: 接收卡控制参数巡检
				Bit3: 发送卡参数巡检
				Bit4: 处理器巡检
*/
/************************************************************************/
unsigned int do_check_ins_params(unsigned int fnmask, void *p_ins_dat, unsigned int ins_dat_len);

int vcs_get_size(unsigned int cport
	, unsigned int cvcs
	, unsigned char vcstype
	, unsigned short *w
	, unsigned short *h);
#endif