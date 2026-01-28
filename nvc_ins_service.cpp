/*
"screen.ins"
fread(file,buffer,len);
/*
fnmask
Bit0: 接收卡配置巡检 （芯片配置参数）
Bit1: 接收卡gamma巡检 （灰度）
Bit2: 接收卡控制参数巡检 (包含亮度等控制参数)
Bit3: 发送卡参数巡检 （每个网口的配置参数）
Bit4: 处理器巡检
do_ins_params(0xf,buffer,len,false); // 发送数据到RAM
do_ins_params(0xf,buffer,len,true); // 保存数据到FLASH
*/
#include "stdafx.h"
#include "nvc_ins_dat.h"
#include "nvc_ins_service.h"
#include "nvc_dev_comm.h"
#include "inc/nvc_data.h"
#include "inc/commonutils.h"
#include "inc/nvc_usb_comm_data.h"
#include "inc/nvc_oc_vcm_data.h"
#include "inc/device_comm_dat.h"
#include "inc/ltcp2_def.h"
#include "vcm_attributes.h"
#include "nvc_usb_access.h"
#include "mc_utils.h"
#include <string.h>
#include <stdio.h>
#include <unistd.h>
unsigned char *g_ins_data;
unsigned int g_ins_data_size;

unsigned char *p_static_buff, *p_dynamic_buff, *p_ram_buff;

unsigned char g_ins_dat_autosave = 0;  //g_ins_dat_source:  0 表示外挂flash 1 表示外挂sd卡 ; g_ins_dat_autosave: 1表示自动保存,否则仅发送
#define DEF_PKT_INTERVAL_MS 1000
#define MAX_VCS_PKT_DAT_UNIT_SIZE (256)

void ins_delay_ms(int ms)
{
	usleep(ms*1000);
}

void wait_vcs_fpga_mirror_cmd_done(int time_out, unsigned char mask);

bool check_insdata_access_params(unsigned int addr, unsigned int len)
{
	bool envalid = false;
	if ((addr + len) <= g_ins_data_size)
	{
		envalid = true;
	}
	return envalid;
}
int r_ins_data(unsigned int addr, void *pDat, unsigned int len)
{
	int err = 1;
	if (check_insdata_access_params(addr, len))
	{
		memcpy(pDat, g_ins_data+addr,len);
		err = 0;
	}
	return err;
}


void enable_autosave(unsigned char enable)
{
	g_ins_dat_autosave = enable;
}

unsigned char is_enable_autosave(void)
{
	return g_ins_dat_autosave;
}

int ins_dat_read(unsigned int addr, void *pDat, unsigned int len)
{
	int err = 1;
	if (check_insdata_access_params(addr, len))
	{
		memcpy(pDat, g_ins_data + addr, len);
		err = 0;
	}
	return err;
}

// 判断数据包头是否有效
int _chk_ins_dat_header(ins_header *p_ins_header)
{
	int ret = 0;

	do
	{
		if (p_ins_header->version != 0xAA || p_ins_header->header_size != sizeof(ins_header))
		{
			ret = 0x201;
			break;
		}

		unsigned int header_calc_crc = calc_crc32(p_ins_header, p_ins_header->header_size - 8);

		if (p_ins_header->header_crc != header_calc_crc)
		{
			ret = 0x202;
			break;
		}
		if ((p_ins_header->storage_mask & (1 << 1)) == 0)
		{
			ret = 0x400; // 不支持巡检
			break;
		}
	} while (0);

	return ret;
}

int _chk_vcs_ctl_params_ins_dat_header(vcs_ctl_params_header *p_vcsctlparams)
{
	int ret = 0;
	if ((p_vcsctlparams->ver & 0xBBBBBB00) == 0xBBBBBB00 && p_vcsctlparams->datitemcnt > 0
		&& p_vcsctlparams->regdatcnt > 0)
	{
		return 0;
	}
	return ret;
}

int _chk_ins_vcs_cfg_dat_paras_dat_header(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_paras_header)
{
	int ret = 0;

	do
	{
		if (p_ins_vcs_cfg_dat_paras_header->ver != 0xAAAAAA01)
		{
			ret = 0x300;
			break;
		}
		if (p_ins_vcs_cfg_dat_paras_header->header_size != sizeof(ins_vcs_cfg_dat_paras))
		{
			ret = 0x301;
			break;
		}
		if (p_ins_vcs_cfg_dat_paras_header->vcs_cfg_dat_paras_chksum != calc_chksum(p_ins_vcs_cfg_dat_paras_header, p_ins_vcs_cfg_dat_paras_header->header_size - 4))
		{
			ret = 0x302; // 包头校验错误
			break;
		}

	} while (0);

	return ret;
}

int _mc_dck_gama_scale_by_brightness(unsigned short * aui_gama_tbl, unsigned int ui_tbl_size, unsigned short * aui_out_gama_tbl, unsigned int ui_brightness_percent)
{
	if (100 <= ui_brightness_percent)
	{
		return 0;
	}
	unsigned int idx_gama;
	char b_continuous_inc = 1;
	for (idx_gama = 1; idx_gama < ui_tbl_size; idx_gama++)
	{
		if (aui_gama_tbl[idx_gama] < aui_gama_tbl[idx_gama - 1])
		{
			b_continuous_inc = 0;
			break;
		}
	}

	if (b_continuous_inc)
	{
		if (0 < ui_brightness_percent && 0 < ui_tbl_size)
		{
			unsigned int u32_pos_idx = ui_tbl_size - 1;
			double df_max_gama = ui_brightness_percent * aui_gama_tbl[ui_tbl_size - 1] / 100.0;
			for (size_t idx = 0; idx < ui_tbl_size; idx++)
			{
				if (aui_gama_tbl[idx] > df_max_gama)
				{
					u32_pos_idx = idx;
					if (0 < idx)
					{
						double df_gap_1 = aui_gama_tbl[idx] - df_max_gama;
						double df_gap_2 = df_max_gama - aui_gama_tbl[idx - 1];
						if (df_gap_1 > df_gap_2)
						{
							u32_pos_idx = idx - 1;
						}
					}
					break;
				}
			}
			double df_slope_value = u32_pos_idx * 1.0 / (ui_tbl_size - 1);
			for (size_t idx = 0; idx < ui_tbl_size; idx++)
			{
				unsigned int i_new_idx = (unsigned int)((double)(idx * df_slope_value) + 0.5);
				if (i_new_idx >= ui_tbl_size)
				{
					i_new_idx = ui_tbl_size - 1;
				}
				aui_out_gama_tbl[idx] = aui_gama_tbl[i_new_idx];
			}
		}
	}
	else
	{
		double df_scal_percent = ui_brightness_percent / 100.0;
		for (idx_gama = 0; idx_gama < ui_tbl_size; idx_gama++)
		{
			aui_gama_tbl[idx_gama] = (unsigned short)(((double)aui_gama_tbl[idx_gama] * df_scal_percent) + 0.5);
		}
	}

	return 0;
}

unsigned int _get_gamma_value_with_t6(unsigned char *p_gamma_dat, unsigned short *p_out_gamma_value)
{
	unsigned int _cur_gamma_value;
	unsigned char *p_temp_gamma_dat = p_gamma_dat;
	unsigned int same_group_gamma_cnts = 0;
	unsigned int ul_gamma_item_idx = 0;

	for (ul_gamma_item_idx = 0; ul_gamma_item_idx < 256; ul_gamma_item_idx++)
	{
		unsigned char bSame = 1;
		for (unsigned int gamma_group_item_idx = 1; gamma_group_item_idx < 4; gamma_group_item_idx++)
		{
			if (memcmp(p_temp_gamma_dat, p_temp_gamma_dat + gamma_group_item_idx * 3, 3) != 0)
			{
				bSame = 0;
				break;
			}
		}
		if (bSame)
		{
			same_group_gamma_cnts++;
		}
		p_temp_gamma_dat += 12;
	}
	p_temp_gamma_dat = p_gamma_dat;

	if (same_group_gamma_cnts >= 128) // 8bit
	{
		for (ul_gamma_item_idx = 0; ul_gamma_item_idx < 256; ul_gamma_item_idx++)
		{
			_cur_gamma_value = (unsigned int)((unsigned int)p_temp_gamma_dat[0]) | (unsigned int)((unsigned int)p_temp_gamma_dat[1] << 8) | (unsigned int)((unsigned int)p_temp_gamma_dat[2] << 16);
			_cur_gamma_value >>= 4;

			p_out_gamma_value[ul_gamma_item_idx] = _cur_gamma_value & 0xffff;

			p_temp_gamma_dat += 12;
		}
		same_group_gamma_cnts = 256;
	}
	else // 10 bit
	{
		for (ul_gamma_item_idx = 0; ul_gamma_item_idx < 1024; ul_gamma_item_idx++)
		{
			_cur_gamma_value = (unsigned int)((unsigned int)p_temp_gamma_dat[0]) | (unsigned int)((unsigned int)p_temp_gamma_dat[1] << 8) | (unsigned int)((unsigned int)p_temp_gamma_dat[2] << 16);
			_cur_gamma_value >>= 4;

			p_out_gamma_value[ul_gamma_item_idx] = _cur_gamma_value & 0xffff;

			p_temp_gamma_dat += 3;
		}
		same_group_gamma_cnts = 1024;
	}

	return same_group_gamma_cnts;
}


int enable_vcs_write_cmd_with_tcard(unsigned int ul_gig_idx
	, unsigned char *pauc_arr_vcs_write_enable
	, unsigned int ul_timeout)
{

	unsigned int dat_crc, dat_len;
	unsigned short dw_dat_len = 129;
	unsigned char buffer[1024];
	ltcp2_header *p_header = (ltcp2_header *)buffer;
	p_header->ver = 0x9A;
	p_header->srv = 0x3d;
	p_header->len = hton_s(dw_dat_len);
	p_header->addr_dst = hton_l(ltcp_make_address(ul_gig_idx >> 16, vcs_t6_type, vcs_broadcast_address));
	p_header->addr_src = hton_l(ltcp_make_address(0xf0, 0, 0x55));
	p_header->addr_dat = 0x35000CEE;
	p_header->addr_dat = hton_l(p_header->addr_dat);
	p_header->option = 0;
	p_header->crc = hton_l(calc_crc32((unsigned char*)p_header, ltcp_pket_size - ltcp_dat_crc_bytes));

	for (int i = 0; i < 4096; i++)
	{
		if (pauc_arr_vcs_write_enable[i])
		{
			buffer[(i / 8) + ltcp_pket_size] |= 1 << (i % 8);
		}
	}
	unsigned int *p_32bit_dat = (unsigned int*)&buffer[ltcp_pket_size];
	for (int i = 0; i < 128; i++)
	{
		p_32bit_dat[i] = hton_l(p_32bit_dat[i]);
	}
	p_32bit_dat[128] = ul_timeout;
	p_32bit_dat[128] = hton_l(p_32bit_dat[128]);

	dat_crc = hton_l(calc_crc32(&buffer[ltcp_pket_size], dw_dat_len * 4));
	*(unsigned int*)&buffer[ltcp_pket_size + dw_dat_len * 4] = dat_crc;

	dat_len = ltcp_pket_size + dw_dat_len * 4 + ltcp_dat_crc_bytes;

	unsigned char err = 0;
	vcm_gige_port_w(ul_gig_idx, buffer, dat_len&0xffff,&err);

	return 0;
}

int enable_vcs_write_cmd_with_fcard(unsigned int ul_gig_idx
	, unsigned int vcs_number
	, char enable)
{
	bit_fpga_ctl_cmd cmd;

	unsigned int ul_reg_ctl_cmd_address = make_vcs_io_address(io_type_reg, 0x03);

	cmd.value = 0;
	cmd.cb.srm_pw_low512k = enable & 0x01;
	cmd.value = hton_l(cmd.value);

	return vcs_dat_w(ul_gig_idx
		, vcs_number
		, ul_reg_ctl_cmd_address
		, &cmd.value
		, 1
		, vcs_fpga_type
		, DEF_PKT_INTERVAL_MS);
}

void _ins_enable_all_vcs_data_write(unsigned char vcs_type, char enable)
{
	if (vcs_type == vcs_t6_type)
	{
		memset(p_ram_buff, enable ? 0x0 : 0x1, 4096);
		enable_vcs_write_cmd_with_tcard(vcm_port_broadcast_address, p_ram_buff, enable ? 0 : MAX_LOCK_WRITE_TIME_MS);
	}
	else
	{
		enable_vcs_write_cmd_with_fcard(vcm_port_broadcast_address, fcard_broadcast_address, enable);
	}
}

void _ins_enable_vcs_data_write(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr, char dat_type, unsigned int ul_dat_idx, char enable)
{
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;

	_ins_enable_all_vcs_data_write(p_ins_vcs_cfg_dat_header->box_dat_type, 0); // 禁用写

	// 打开仅允许的写
	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_dynamic_buff;

		unsigned int _cur_gige_combine_addr = make_gige_address(p_gige_header->gige_port, p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0,
			p_gige_header->hub_port,0);
		if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
		{
			memset(p_ram_buff, 0, 4096);
			enable_vcs_write_cmd_with_tcard(_cur_gige_combine_addr, p_ram_buff, 0); // 解除当前网口串联的接收卡写访问
			memset(p_ram_buff, 1, 4096);
		}

		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_dynamic_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					p_ram_buff[p_ins_vcs_dat_index->vcs] = 0;
				}
				if (dat_type == 0x1 && p_ins_vcs_dat_index->vcm_box_cfg_dat_idx == ul_dat_idx) // box cfg cmd idx
				{
					p_ram_buff[p_ins_vcs_dat_index->vcs] = 0;
				}
			}
			else
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					enable_vcs_write_cmd_with_fcard(_cur_gige_combine_addr, vcs_combine_addr, 1);
				}
				if (dat_type == 0x1 && p_ins_vcs_dat_index->vcm_box_cfg_dat_idx == ul_dat_idx) // box cfg cmd idx
				{
					enable_vcs_write_cmd_with_fcard(_cur_gige_combine_addr, vcs_combine_addr, 1);
				}
			}
		}
		if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
		{
			enable_vcs_write_cmd_with_tcard(_cur_gige_combine_addr, p_ram_buff, MAX_LOCK_WRITE_TIME_MS); // 网口串联的接收卡写访问
		}
	}
}

void _ins_vcs_data_write_with_type(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr, char dat_type, unsigned int ul_dat_idx, unsigned int ul_vcs_dat_io_addr, unsigned char*p_dat, unsigned int dat_size)
{
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;
	printf("ins_update_vcs_gamma>_ins_vcs_data_write_with_type>gige_access_addr_cnt %d\n",p_ins_vcs_cfg_dat_header->gige_access_addr_cnt);
	
	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_dynamic_buff;

		unsigned int _cur_gige_combine_addr = make_gige_address(p_gige_header->gige_port, p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0,
			p_gige_header->hub_port,0);

		printf("ins_update_vcs_gamma>_ins_vcs_data_write_with_type >vcs_cnts %d\n", p_gige_header->vcs_cnts);
		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_dynamic_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_fpga_type)
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					vcs_dat_w(_cur_gige_combine_addr, vcs_combine_addr, ul_vcs_dat_io_addr, p_dat, dat_size, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
				}
				if (dat_type == 0x1 && p_ins_vcs_dat_index->vcm_box_cfg_dat_idx == ul_dat_idx) // box cfg cmd idx
				{
					vcs_dat_w(_cur_gige_combine_addr, vcs_combine_addr, ul_vcs_dat_io_addr, p_dat, dat_size, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
				}
			}
		}
	}
	//printf("ins_update_vcs_gamma>_ins_vcs_data_write_with_type end %d\n",__LINE__);
}

int ins_update_vcs_gamma(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	int errorcode = 0;

	_ins_enable_all_vcs_data_write(p_ins_vcs_cfg_dat_header->box_dat_type, 1); // 开启写

	ins_delay_ms(1);
	//printf("ins_update_vcs_gamma %d\n",__LINE__);
	if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
	{
		memset(p_ram_buff, 0xA5, 4);
		vcs_dat_w(vcm_port_broadcast_address, tcard_broadcast_address, make_vcs_io_address(io_type_reg, 0x103), p_ram_buff, 1, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);

		ins_delay_ms(1);

		memset(p_ram_buff, 0, 4);
		p_ram_buff[0] = 0xA5; // 关闭
		p_ram_buff[3] = 0x07;

		vcs_dat_w(vcm_port_broadcast_address, tcard_broadcast_address, make_vcs_io_address(io_type_reg, 0x104), p_ram_buff, 1, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);

		ins_delay_ms(50);
	}
	//printf("ins_update_vcs_gamma %d\n",__LINE__);
	//printf("ins_update_vcs_gamma>box_gamma_dat_cnts %d\n",p_ins_vcs_cfg_dat_header->box_gamma_dat_cnts);
	for (unsigned int ul_gamma_item_idx = 0; ul_gamma_item_idx < p_ins_vcs_cfg_dat_header->box_gamma_dat_cnts; ul_gamma_item_idx++)
	{
		// 屏蔽不需要发送的接收卡 , 同时打开需要写入的接收卡
		_ins_enable_vcs_data_write(p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0x0, ul_gamma_item_idx, 1);

		unsigned int ul_dat_index_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_gamma_dat_bgn_addr + ul_gamma_item_idx * p_ins_vcs_cfg_dat_header->box_gamma_dat_index_unit_size;
		ins_dat_read(ul_dat_index_addr, p_static_buff, p_ins_vcs_cfg_dat_header->box_gamma_dat_index_unit_size);
		ins_vcs_cmd_index *p_vcs_data_index = (ins_vcs_cmd_index *)p_static_buff;

		unsigned int ul_gamma_dat_fls_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_gamma_dat_bgn_addr + p_vcs_data_index->vcm_cmd_pkt_addr;

		if (p_vcs_data_index->cmd_pkt_unit_size < 4096)
		{
			continue;
		}
		if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
		{
			unsigned int ul_gamma_count = 60, ul_brightness;
			unsigned int ul_dat_addr = (894 - ul_gamma_count) * 0x400;

			for (unsigned int gamma_idx = 0; gamma_idx < ul_gamma_count; gamma_idx++)
			{
				unsigned short *p_src_gamma_value = (unsigned short *)p_dynamic_buff;
				unsigned short *p_dst_gamma_value = (unsigned short *)p_ram_buff;

				ins_dat_read(ul_gamma_dat_fls_addr, p_ram_buff, 4096);
				unsigned int ul_gamma_bit_levels = _get_gamma_value_with_t6(p_ram_buff, p_src_gamma_value);

				if (gamma_idx <= 50)
				{
					ul_brightness = gamma_idx;
				}
				else
				{
					ul_brightness = (gamma_idx - 50) * 5 + 50;
				}
				_mc_dck_gama_scale_by_brightness(p_src_gamma_value, ul_gamma_bit_levels, p_dst_gamma_value, ul_brightness);

				memcpy(p_src_gamma_value, p_dst_gamma_value, ul_gamma_bit_levels*sizeof(unsigned short));

				// 组合gamma
				if (ul_gamma_bit_levels == 256)
				{
					for (unsigned int idx = 0; idx < ul_gamma_bit_levels; idx++)
					{
						unsigned int tmp_val = p_src_gamma_value[idx];
						tmp_val <<= 4;

						for (unsigned int grp_gmma_idx = 0; grp_gmma_idx < 4; grp_gmma_idx++)
						{
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 0] = (tmp_val >> 0) & 0xff;
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 1] = (tmp_val >> 8) & 0xff;
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 2] = (tmp_val >> 16) & 0x0f;
						}
					}
				}
				else
				{
					for (unsigned int idx = 0; idx < ul_gamma_bit_levels; idx++)
					{
						unsigned int tmp_val = p_src_gamma_value[idx];
						tmp_val <<= 4;
						p_ram_buff[idx * 3 + 0] = (tmp_val >> 0) & 0xff;
						p_ram_buff[idx * 3 + 1] = (tmp_val >> 8) & 0xff;
						p_ram_buff[idx * 3 + 2] = (tmp_val >> 16) & 0x0f;
					}
				}

				unsigned int gamma_id = 0x9A + ul_brightness;
				memcpy(&p_ram_buff[4096 - 8], &gamma_id, 4);
				unsigned int gamma_crc32 = calc_crc32(&p_ram_buff[0], 4092);
				gamma_crc32 = hton_l(gamma_crc32);
				memcpy(&p_ram_buff[4092], &gamma_crc32, 4);

				// 下发gamma

				vcs_dat_w(vcm_port_broadcast_address, tcard_broadcast_address, make_vcs_io_address(io_type_srm, ul_dat_addr + gamma_idx * 0x400)
					, p_ram_buff, 0x400, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
			}

			// 固化gamma数据
			unsigned int mapSdmBgnAddr = (894 - ul_gamma_count);
			unsigned int mapFlsBgnAddr = 0x82400 / 0x400;
			char bWrite = 1;
			unsigned int mapCount = ul_gamma_count;

			memset(p_ram_buff, 0, 12);

			p_ram_buff[0 + 0] = (mapSdmBgnAddr >> 8) & 0xff;
			p_ram_buff[0 + 1] = (mapSdmBgnAddr >> 0) & 0xff;
			p_ram_buff[0 + 2] = (mapFlsBgnAddr >> 8) & 0xff;
			p_ram_buff[0 + 3] = (mapFlsBgnAddr >> 0) & 0xff;
			p_ram_buff[4 + 0] = 0xCA;
			p_ram_buff[4 + 1] = bWrite ? 0x4E : 0x00;
			p_ram_buff[4 + 2] = (mapCount >> 8) & 0xff;
			p_ram_buff[4 + 3] = (mapCount >> 0) & 0xff;

			unsigned short byteSum = calc_chksum(p_ram_buff, 8);

			p_ram_buff[8 + 0] = 0xCA;
			p_ram_buff[8 + 1] = 0xA1;
			p_ram_buff[8 + 2] = (byteSum >> 8) & 0xff;
			p_ram_buff[8 + 3] = (byteSum >> 0) & 0xff;

			vcs_dat_w(vcm_port_broadcast_address, tcard_broadcast_address, make_vcs_io_address(io_type_reg, 0x2F2)
				, p_ram_buff, 3, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
		}
		else
		{
			unsigned int ul_srm_dat_sector_a0 = 0xD1;
			unsigned int ul_fls_dat_sector_a0 = 0x1f0;
			unsigned int ul_dat_sector_n = 3;

			/*镜像FLASH数据到SDRAM*/
			bit_fpga_mirror_cmd fpga_mirr_cmd;
			fpga_mirr_cmd.value = 0;

#if 0
			fpga_mirr_cmd.cb.fls_a0 = ul_fls_dat_sector_a0;
			fpga_mirr_cmd.cb.srm_a0 = ul_srm_dat_sector_a0;
			fpga_mirr_cmd.cb.sector_n = ul_dat_sector_n;
			fpga_mirr_cmd.cb.op_flag = 1;
			fpga_mirr_cmd.cb.rw = 0;
			fpga_mirr_cmd.value = hton_l(fpga_mirr_cmd.value);

			// 镜像flash到sdram
			vcs_dat_w(vcm_port_broadcast_address, fcard_vcs_broadcast_address, make_vcs_io_address(io_type_reg, 0x02), &fpga_mirr_cmd.value, 1, p_ins_header->box_dat_type, DEF_PKT_INTERVAL_MS);
			ins_delay_ms(500); // 等待flash->sdram加载完成
#endif
			// 写数据到sdram
		//	printf("ins_update_vcs_gamma %d\n",__LINE__);

			if (p_vcs_data_index->cmd_pkt_unit_size == 4096)
			{
				ins_dat_read(ul_gamma_dat_fls_addr, p_ram_buff, 4096);

				for (unsigned int _dat_item_idx = 0; _dat_item_idx < ul_dat_sector_n; _dat_item_idx++)
				{
					vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_srm, (ul_srm_dat_sector_a0 + _dat_item_idx) * 0x400), p_ram_buff,
						0x400, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
				}
			}
			else
			{
				for (unsigned int _dat_item_idx = 0; _dat_item_idx < ul_dat_sector_n; _dat_item_idx++)
				{
					ins_dat_read(ul_gamma_dat_fls_addr + _dat_item_idx * 4096, p_ram_buff, 4096);
					vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_srm, (ul_srm_dat_sector_a0 + _dat_item_idx) * 0x400), p_ram_buff,
						0x400, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
				}
			}
		//	printf("ins_update_vcs_gamma %d\n",__LINE__);
			/*镜像SDRAM数据到FLASH*/
			fpga_mirr_cmd.value = 0;
			fpga_mirr_cmd.cb.fls_a0 = ul_fls_dat_sector_a0;
			fpga_mirr_cmd.cb.srm_a0 = ul_srm_dat_sector_a0;
			fpga_mirr_cmd.cb.sector_n = ul_dat_sector_n;
			fpga_mirr_cmd.cb.op_flag = 1;
			fpga_mirr_cmd.cb.rw = 1;
			fpga_mirr_cmd.value = hton_l(fpga_mirr_cmd.value);

			_ins_vcs_data_write_with_type(p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0x0, ul_gamma_item_idx, make_vcs_io_address(io_type_reg, 0x02), (unsigned char*)&fpga_mirr_cmd.value, 1);
		//	printf("ins_update_vcs_gamma %d\n",__LINE__);
		}
	}
//	printf("ins_update_vcs_gamma %d\n",__LINE__);
	// 等待数据固化完成
	_ins_enable_all_vcs_data_write(p_ins_vcs_cfg_dat_header->box_dat_type, 1); // 允许写

	if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
	{
		ins_delay_ms(60 * 300); // 固化等待gamma数据执行完成
	}
	else
	{
		//printf("ins_update_vcs_gamma %d\n",__LINE__);
		//		ins_delay_ms(1500); // 等待sdram->flash镜像完成
		wait_vcs_fpga_mirror_cmd_done(1500, FPGA_MIRROR_CMD1_MASK);
		//printf("ins_update_vcs_gamma %d\n",__LINE__);
		// 加载gamma数据
		unsigned char dat[4] = { 0 };
		dat[0] = 0x80;
		dat[1] = 0x37;
		dat[2] = 0xC3;
		dat[3] = 0xFD;

		vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_reg, 0x02), dat, 1, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);

		ins_delay_ms(500); // 等待sdram->flash镜像完成
	}
//	printf("ins_update_vcs_gamma %d\n",__LINE__);
	return errorcode;
}

int _ins_broardcast_vcs_write_dat(unsigned int dat_fls_addr, unsigned int dat_len, unsigned char vcs_type, unsigned int vcs_dat_io_addr)
{
	int i_ret = 0;

	unsigned int div_unit = MAX_VCS_PKT_DAT_UNIT_SIZE * 4;
	unsigned int iCount = dat_len / div_unit;
	unsigned int iMod = dat_len % div_unit;

	for (unsigned int i = 0; i < iCount; i++)
	{
		ins_dat_read(dat_fls_addr + i*div_unit, p_ram_buff, div_unit);
		i_ret = vcs_dat_w(vcm_port_broadcast_address
			, tcard_broadcast_address
			, vcs_dat_io_addr + i*MAX_VCS_PKT_DAT_UNIT_SIZE
			, p_ram_buff
			, MAX_VCS_PKT_DAT_UNIT_SIZE
			, vcs_type
			, DEF_PKT_INTERVAL_MS
			);
		if (0 != i_ret)
		{
			return i_ret;
		}
	}
	if (iMod && (iMod % 4) == 0)
	{
		ins_dat_read(dat_fls_addr + iCount*div_unit, p_ram_buff, iMod);
		i_ret = vcs_dat_w(vcm_port_broadcast_address
			, tcard_broadcast_address
			, vcs_dat_io_addr + iCount*MAX_VCS_PKT_DAT_UNIT_SIZE
			, p_ram_buff
			, iMod / 4
			, vcs_type
			, DEF_PKT_INTERVAL_MS
			);

		if (0 != i_ret)
		{
			return i_ret;
		}
	}
	return i_ret;
}

int ins_update_vcs_box_cfg(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	int errorcode = 0;

	if (is_enable_autosave() == 0)
	{
		for (unsigned int ul_box_cfg_item_idx = 0; ul_box_cfg_item_idx < p_ins_vcs_cfg_dat_header->box_cfg_dat_cnts; ul_box_cfg_item_idx++)
		{
			// 屏蔽不需要发送的接收卡 , 同时打开需要写入的接收卡
			_ins_enable_vcs_data_write(p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0x1, ul_box_cfg_item_idx, 1);

			//        os_dealy_ms(1);
			ins_delay_ms(1);

			unsigned int ul_dat_index_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + ul_box_cfg_item_idx * p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size;

			ins_dat_read(ul_dat_index_addr, p_static_buff, p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size);

			ins_vcs_cmd_index *p_vcs_data_index = (ins_vcs_cmd_index *)p_static_buff;

			int kill_cross = 0, low_gray_dat_to_ic = 0, cfgdone = 0;
			bit_fpga_ctl_cmd cmd;

			for (unsigned int pkt_dat_index_item = 0; pkt_dat_index_item < p_vcs_data_index->cmd_pkt_cnt; pkt_dat_index_item++)
			{
				unsigned int ul_cur_cfg_dat_header_idx_adr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + p_vcs_data_index->vcm_cmd_pkt_addr + pkt_dat_index_item * p_vcs_data_index->cmd_pkt_unit_size;

				ins_dat_read(ul_cur_cfg_dat_header_idx_adr, p_static_buff + p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size, p_vcs_data_index->cmd_pkt_unit_size);

				ins_vcs_io_dat_item *p_vcs_io_dat_header = (ins_vcs_io_dat_item *)(p_static_buff + p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size);

				unsigned int ul_cmd_dat_fls_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + p_vcs_io_dat_header->vcm_io_dat_fls_addr;

				if (p_vcs_io_dat_header->vcs_io_dat_addr == make_vcs_io_address(io_type_reg, 0x03)
					&& p_ins_vcs_cfg_dat_header->box_dat_type == vcs_fpga_type
					&& p_vcs_io_dat_header->vcs_io_dat_len == 4)
				{
					ins_dat_read(ul_cmd_dat_fls_addr, &cmd.value, p_vcs_io_dat_header->vcs_io_dat_len);

					cmd.value = hton_l(cmd.value);
					if (cmd.cb.kill_cross == 1)
					{
						kill_cross = 1;
					}
					if (cmd.cb.low_gray_dat_to_ic == 1)
					{
						low_gray_dat_to_ic = 1;
					}
					if (cmd.cb.box_cfg_done == 1)
					{
						cfgdone = 1;
					}
					continue;
				}
				_ins_broardcast_vcs_write_dat(ul_cmd_dat_fls_addr, p_vcs_io_dat_header->vcs_io_dat_len, p_ins_vcs_cfg_dat_header->box_dat_type, p_vcs_io_dat_header->vcs_io_dat_addr);

				if (p_vcs_io_dat_header->vcs_io_dat_addr == make_vcs_io_address(io_type_reg, 0x104)
					&& p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
				{
					ins_delay_ms(200);
				}
			}

			if (kill_cross == 1 || low_gray_dat_to_ic == 1 || cfgdone == 1)
			{
				cmd.value = 0;
				cmd.cb.kill_cross = kill_cross;
				cmd.cb.low_gray_dat_to_ic = low_gray_dat_to_ic;
				cmd.cb.box_cfg_done = cfgdone;
				cmd.value = hton_l(cmd.value);

				vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_reg, 0x03), &cmd.value, 1, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);
			}
		}
	}

	if (p_ins_vcs_cfg_dat_header->box_cfg_dat_cnts > 0 && is_enable_autosave())
	{
		_ins_enable_all_vcs_data_write(p_ins_vcs_cfg_dat_header->box_dat_type, 1); // 开启写

		ins_delay_ms(1);

		unsigned int ul_dat_index_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_save_dat_bgn_addr;
		ins_dat_read(ul_dat_index_addr, p_static_buff, p_ins_vcs_cfg_dat_header->box_save_dat_item_unit_size);

		ins_vcs_cmd_index *p_vcs_data_index = (ins_vcs_cmd_index *)p_static_buff;

		for (unsigned int ul_pkt_idx = 0; ul_pkt_idx < p_vcs_data_index->cmd_pkt_cnt; ul_pkt_idx++)
		{
			unsigned int ul_cur_cfg_dat_header_idx_adr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_save_dat_bgn_addr + p_vcs_data_index->vcm_cmd_pkt_addr + ul_pkt_idx * p_vcs_data_index->cmd_pkt_unit_size;

			ins_dat_read(ul_cur_cfg_dat_header_idx_adr, p_static_buff + p_ins_vcs_cfg_dat_header->box_save_dat_item_unit_size, p_vcs_data_index->cmd_pkt_unit_size);

			ins_vcs_io_dat_item *p_vcs_io_dat_header = (ins_vcs_io_dat_item *)(p_static_buff + p_ins_vcs_cfg_dat_header->box_save_dat_item_unit_size);

			if (p_vcs_io_dat_header->vcs_io_dat_len > 0)
			{
				// 写数据
				ins_dat_read(basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_save_dat_bgn_addr + p_vcs_io_dat_header->vcm_io_dat_fls_addr
					, p_ram_buff, p_vcs_io_dat_header->vcs_io_dat_len);

				vcs_dat_w(vcm_port_broadcast_address, p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type ? tcard_broadcast_address : fcard_broadcast_address
					, p_vcs_io_dat_header->vcs_io_dat_addr, p_ram_buff, p_vcs_io_dat_header->vcs_io_dat_len / 4, p_ins_vcs_cfg_dat_header->box_dat_type
					, DEF_PKT_INTERVAL_MS);
			}
			else
			{
				if ((p_vcs_io_dat_header->vcs_io_dat_addr >> 24) == 0xff)
				{
					//ins_delay_ms(p_vcs_io_dat_header->vcs_io_dat_addr & 0xffffff);
					wait_vcs_fpga_mirror_cmd_done(p_vcs_io_dat_header->vcs_io_dat_addr & 0xffffff, FPGA_MIRROR_CMD1_MASK);
				}
			}
		}
	}
	return errorcode;
}

int ins_update_vcs_offset(ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	int errorcode = 0;
	unsigned int ul_temp_dat_addr, ul_temp_dat_size, ul_gige_addr_idx;

	_ins_enable_all_vcs_data_write(p_ins_vcs_cfg_dat_header->box_dat_type, 1); // 开启写

	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_static_buff;

		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_static_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_xy_dat_bgn_addr + p_ins_vcs_dat_index->vcm_box_xy_dat_idx * p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;
			ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size);

			ul_temp_dat_size = p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
			{
				memset((void*)(p_dynamic_buff + p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size), 0, p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size);
				ul_temp_dat_size = p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;
			}

			//vcs_dat_w(p_gige_header->gige_port, vcs_combine_addr, p_ins_vcs_cfg_dat_header->vcs_send_xy_dat_addr, p_dynamic_buff, ul_temp_dat_size / 4, p_ins_vcs_cfg_dat_header->box_dat_type & 0xf,NO_PKT_INTERVAL_MS);
			if (is_enable_autosave())
			{
				if (p_ins_vcs_cfg_dat_header->box_dat_type != vcs_t6_type)
				{
					vcs_dat_w(p_gige_header->gige_port, vcs_combine_addr, p_ins_vcs_cfg_dat_header->vcs_save_xy_dat_addr, p_dynamic_buff, ul_temp_dat_size / 4, p_ins_vcs_cfg_dat_header->box_dat_type & 0xf, DEF_PKT_INTERVAL_MS);
				}
			}
			else
			{
				vcs_dat_w(p_gige_header->gige_port, vcs_combine_addr, p_ins_vcs_cfg_dat_header->vcs_send_xy_dat_addr, p_dynamic_buff, ul_temp_dat_size / 4, p_ins_vcs_cfg_dat_header->box_dat_type & 0xf, DEF_PKT_INTERVAL_MS);
			}
		}
	}
	return errorcode;
}
bool vcs_is_valid_connect(vcs_connect_topology *p_vcs_conns,unsigned int cport,unsigned int cvcs)
{
	unsigned char slot = gige_at_slot(cport);
	unsigned char port = gige_at_port(cport);
	unsigned char hub = at_vcs_hub_item(cvcs);
	unsigned char hubport = at_vcs_hub_port(cvcs);
	unsigned char vcstype = at_vcs_type(cvcs);
	unsigned int vcs = at_vcs_addr(cvcs);

	for (unsigned int port_idx = 0; port_idx < p_vcs_conns->get_valid_vcm_port_cnt(); port_idx++) // 连接了接收卡的网口
	{
		vcs_connect_topology_with_port *p_port = &p_vcs_conns->arr_vcscnt_with_valid_port[port_idx];

		if (p_port->vcm_port == port || port == vcm_port_broadcast_address) // 网口是否匹配
		{
			if (p_port->hub == hub || hub == 0xff) // 判断hub是否匹配
			{
				if (p_port->hub_port == hubport ||
					hubport == 0x10) // 判断hubport是否匹配
				{
					if (vcstype == vcs_fpga_type)
					{
						if (p_port->get_fcard_cnt() > vcs ||
							vcs == vcs_broadcast_address) // 判断vcs是否在范围
						{
							return true;
						}
					}
					if (vcstype == vcs_t6_type)
					{
						if (p_port->get_tcard_cnt() > vcs ||
							vcs == vcs_broadcast_address) // 判断vcs是否在范围
						{
							return true;
						}
					}
				}
			}
		}
	}
	return false;
}

int ins_check_vcs_offset(vcs_connect_topology *p_vcs_conns,ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	unsigned int ul_temp_dat_addr, ul_temp_dat_size, ul_gige_addr_idx;

	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_static_buff;

		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_static_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_xy_dat_bgn_addr + p_ins_vcs_dat_index->vcm_box_xy_dat_idx * p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;
			ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size);

			ul_temp_dat_size = p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
			{
				memset((void*)(p_dynamic_buff + p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size), 0, p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size);
				ul_temp_dat_size = p_ins_vcs_cfg_dat_header->box_xy_dat_unit_size;
			}

			if (vcs_is_valid_connect(p_vcs_conns, p_gige_header->gige_port, vcs_combine_addr))
			{
				unsigned char ac_rdbuff[1024];
				if (0 == vcs_dat_r(p_gige_header->gige_port, vcs_combine_addr
					, p_ins_vcs_cfg_dat_header->vcs_send_xy_dat_addr
					, ac_rdbuff
					, ul_temp_dat_size / 4
					, p_ins_vcs_cfg_dat_header->box_dat_type & 0xf))
				{
					if (0 != memcmp(ac_rdbuff, p_dynamic_buff, ul_temp_dat_size))
					{
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

int _ins_compare_vcs_read_dat(unsigned int cport, unsigned int cvcs, unsigned int src_dat_fls_addr, unsigned int src_dat_len, unsigned char vcs_type, unsigned int src_vcs_dat_io_addr)
{
	int i_ret = 0;

	unsigned char ac_memdata[1024];
	unsigned char ac_vcsdata[1024];

	unsigned int div_unit = MAX_VCS_PKT_DAT_UNIT_SIZE * 4;
	unsigned int iCount = src_dat_len / div_unit;
	unsigned int iMod = src_dat_len % div_unit;

	for (unsigned int i = 0; i < iCount; i++)
	{
		ins_dat_read(src_dat_fls_addr + i*div_unit, ac_memdata, div_unit);
		i_ret = vcs_dat_r(cport
			, cvcs
			, src_vcs_dat_io_addr + i*MAX_VCS_PKT_DAT_UNIT_SIZE
			, ac_vcsdata
			, MAX_VCS_PKT_DAT_UNIT_SIZE
			, vcs_type
			);
		if (0 == i_ret)
		{
			if (0 != memcmp(ac_memdata, ac_vcsdata, div_unit))
			{
				return 1;
			}
		}
	}
	if (iMod && (iMod % 4) == 0)
	{
		ins_dat_read(src_dat_fls_addr + iCount*div_unit, ac_memdata, iMod);
		i_ret = vcs_dat_r(cport
			, cvcs
			, src_vcs_dat_io_addr + iCount*MAX_VCS_PKT_DAT_UNIT_SIZE
			, ac_vcsdata
			, iMod / 4
			, vcs_type
			);

		if (0 == i_ret)
		{
			if (0 != memcmp(ac_memdata, ac_vcsdata, iMod))
			{
				return 1;
			}
		}
	}
	return 0;
}

bool _ins_compare_vcs_data(vcs_connect_topology *p_vcs_conns, ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr, char dat_type, unsigned int ul_dat_idx
	, unsigned int src_dat_fls_addr, unsigned int src_dat_len, unsigned char vcs_type, unsigned int src_vcs_dat_io_addr)
{
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;

	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_dynamic_buff;

		unsigned int _cur_gige_combine_addr = make_gige_address(p_gige_header->gige_port, p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0,
			p_gige_header->hub_port, 0);

		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_dynamic_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_read_dat(_cur_gige_combine_addr, vcs_combine_addr, src_dat_fls_addr, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
				}
				if (dat_type == 0x1 && p_ins_vcs_dat_index->vcm_box_cfg_dat_idx == ul_dat_idx) // box cfg cmd idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_read_dat(_cur_gige_combine_addr, vcs_combine_addr, src_dat_fls_addr, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
					
				}
			}
			else
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_read_dat(_cur_gige_combine_addr, vcs_combine_addr, src_dat_fls_addr, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
				}
				if (dat_type == 0x1 && p_ins_vcs_dat_index->vcm_box_cfg_dat_idx == ul_dat_idx) // box cfg cmd idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_read_dat(_cur_gige_combine_addr, vcs_combine_addr, src_dat_fls_addr, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
				}
			}
		}
	}
	return true ;
}

int _ins_compare_vcs_memery_dat(unsigned int cport, unsigned int cvcs, unsigned char *p_memdata , unsigned int src_dat_len, unsigned char vcs_type, unsigned int src_vcs_dat_io_addr)
{
	int i_ret = 0;

	unsigned char ac_vcsdata[1024];

	unsigned int div_unit = MAX_VCS_PKT_DAT_UNIT_SIZE * 4;
	unsigned int iCount = src_dat_len / div_unit;
	unsigned int iMod = src_dat_len % div_unit;

	for (unsigned int i = 0; i < iCount; i++)
	{
		//ins_dat_read(src_dat_fls_addr + i*div_unit, ac_memdata, div_unit);
		i_ret = vcs_dat_r(cport
			, cvcs
			, src_vcs_dat_io_addr + i*MAX_VCS_PKT_DAT_UNIT_SIZE
			, ac_vcsdata
			, MAX_VCS_PKT_DAT_UNIT_SIZE
			, vcs_type
			);
		if (0 == i_ret)
		{
			if (0 != memcmp(p_memdata + i*div_unit, ac_vcsdata, div_unit))
			{
				return 1;
			}
		}
	}
	if (iMod && (iMod % 4) == 0)
	{
		//ins_dat_read(src_dat_fls_addr + iCount*div_unit, ac_memdata, iMod);
		i_ret = vcs_dat_r(cport
			, cvcs
			, src_vcs_dat_io_addr + iCount*MAX_VCS_PKT_DAT_UNIT_SIZE
			, ac_vcsdata
			, iMod / 4
			, vcs_type
			);

		if (0 == i_ret)
		{
			if (0 != memcmp(p_memdata + iCount*div_unit, ac_vcsdata, iMod))
			{
				return 1;
			}
		}
	}
	return 0;
}

bool _ins_compare_memery_data(vcs_connect_topology *p_vcs_conns, ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr, char dat_type, unsigned int ul_dat_idx
	, unsigned char * p_memerydata, unsigned int src_dat_len, unsigned char vcs_type, unsigned int src_vcs_dat_io_addr)
{
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;

	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcs_cfg_dat_header->gige_access_addr_cnt; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + ul_gige_addr_idx * p_ins_vcs_cfg_dat_header->gige_access_item_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_dynamic_buff, sizeof(ins_gige_io_dat_header));

		ins_gige_io_dat_header *p_gige_header = (ins_gige_io_dat_header *)p_dynamic_buff;

		unsigned int _cur_gige_combine_addr = make_gige_address(p_gige_header->gige_port, p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0,
			p_gige_header->hub_port, 0);

		for (unsigned int vcs_idx = 0; vcs_idx < p_gige_header->vcs_cnts; vcs_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_gige_access_dat_bgn_addr + p_gige_header->dat_index_bgn_addr
				+ vcs_idx * p_gige_header->dat_index_unit_size;

			ins_vcs_dat_index *p_ins_vcs_dat_index = (ins_vcs_dat_index *)(p_dynamic_buff + sizeof(ins_gige_io_dat_header));
			ins_dat_read(ul_temp_dat_addr, p_ins_vcs_dat_index, sizeof(ins_vcs_dat_index));

			unsigned int vcs_combine_addr = make_gige_vcs_address(p_gige_header->hub >= 1 ? (p_gige_header->hub - 1) : 0, p_gige_header->hub_port, p_ins_vcs_cfg_dat_header->box_dat_type, p_ins_vcs_dat_index->vcs);

			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_memery_dat(_cur_gige_combine_addr, vcs_combine_addr, p_memerydata, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
				}
			
			}
			else
			{
				if (dat_type == 0x0 && p_ins_vcs_dat_index->vcm_box_gamma_dat_idx == ul_dat_idx) // gamma dat idx
				{
					if (vcs_is_valid_connect(p_vcs_conns, _cur_gige_combine_addr, vcs_combine_addr))
					{
						if (_ins_compare_vcs_memery_dat(_cur_gige_combine_addr, vcs_combine_addr, p_memerydata, src_dat_len, vcs_type, src_vcs_dat_io_addr))
						{
							return false;
						}
					}
				}
				
			}
		}
	}
	return true;
}

int ins_check_vcs_box_cfg(vcs_connect_topology *p_vcs_conns, ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	for (unsigned int ul_box_cfg_item_idx = 0; ul_box_cfg_item_idx < p_ins_vcs_cfg_dat_header->box_cfg_dat_cnts; ul_box_cfg_item_idx++)
	{
		unsigned int ul_dat_index_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + ul_box_cfg_item_idx * p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size;

		ins_dat_read(ul_dat_index_addr, p_static_buff, p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size);

		ins_vcs_cmd_index *p_vcs_data_index = (ins_vcs_cmd_index *)p_static_buff;

		for (unsigned int pkt_dat_index_item = 0; pkt_dat_index_item < p_vcs_data_index->cmd_pkt_cnt; pkt_dat_index_item++)
		{
			unsigned int ul_cur_cfg_dat_header_idx_adr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + p_vcs_data_index->vcm_cmd_pkt_addr + pkt_dat_index_item * p_vcs_data_index->cmd_pkt_unit_size;

			ins_dat_read(ul_cur_cfg_dat_header_idx_adr, p_static_buff + p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size, p_vcs_data_index->cmd_pkt_unit_size);

			ins_vcs_io_dat_item *p_vcs_io_dat_header = (ins_vcs_io_dat_item *)(p_static_buff + p_ins_vcs_cfg_dat_header->box_cfg_dat_index_unit_size);

			unsigned int ul_cmd_dat_fls_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_cfg_dat_bgn_addr + p_vcs_io_dat_header->vcm_io_dat_fls_addr;


			if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_fpga_type)
			{
				if (p_vcs_io_dat_header->vcs_io_dat_addr == make_vcs_io_address(io_type_srm, 0x3DC00))
				{
					if (!_ins_compare_vcs_data(p_vcs_conns, p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0x1, ul_box_cfg_item_idx, ul_cmd_dat_fls_addr, p_vcs_io_dat_header->vcs_io_dat_len, p_ins_vcs_cfg_dat_header->box_dat_type, p_vcs_io_dat_header->vcs_io_dat_addr))
					{
						return 1;
					}
				}
			}
			else
			{
				if (p_vcs_io_dat_header->vcs_io_dat_addr == make_vcs_io_address(io_type_reg, 0x000140))
				{
					if (!_ins_compare_vcs_data(p_vcs_conns, p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 1, ul_box_cfg_item_idx, ul_cmd_dat_fls_addr, p_vcs_io_dat_header->vcs_io_dat_len, p_ins_vcs_cfg_dat_header->box_dat_type, p_vcs_io_dat_header->vcs_io_dat_addr))
					{
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

int ins_check_vcs_gamma(vcs_connect_topology *p_vcs_conns, ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_header, unsigned int basic_fls_dat_adr)
{
	for (unsigned int ul_gamma_item_idx = 0; ul_gamma_item_idx < p_ins_vcs_cfg_dat_header->box_gamma_dat_cnts; ul_gamma_item_idx++)
	{
		unsigned int ul_dat_index_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_gamma_dat_bgn_addr + ul_gamma_item_idx * p_ins_vcs_cfg_dat_header->box_gamma_dat_index_unit_size;
		ins_dat_read(ul_dat_index_addr, p_static_buff, p_ins_vcs_cfg_dat_header->box_gamma_dat_index_unit_size);
		ins_vcs_cmd_index *p_vcs_data_index = (ins_vcs_cmd_index *)p_static_buff;

		unsigned int ul_gamma_dat_fls_addr = basic_fls_dat_adr + p_ins_vcs_cfg_dat_header->vcm_box_gamma_dat_bgn_addr + p_vcs_data_index->vcm_cmd_pkt_addr;

		if (p_vcs_data_index->cmd_pkt_unit_size < 4096)
		{
			continue;
		}
		if (p_ins_vcs_cfg_dat_header->box_dat_type == vcs_t6_type)
		{
			unsigned int ul_gamma_count = 60, ul_brightness;
	
			for (unsigned int gamma_idx = 0; gamma_idx < ul_gamma_count; gamma_idx++)
			{
				unsigned short *p_src_gamma_value = (unsigned short *)p_dynamic_buff;
				unsigned short *p_dst_gamma_value = (unsigned short *)p_ram_buff;

				ins_dat_read(ul_gamma_dat_fls_addr, p_ram_buff, 4096);
				unsigned int ul_gamma_bit_levels = _get_gamma_value_with_t6(p_ram_buff, p_src_gamma_value);

				if (gamma_idx <= 50)
				{
					ul_brightness = gamma_idx;
				}
				else
				{
					ul_brightness = (gamma_idx - 50) * 5 + 50;
				}
				_mc_dck_gama_scale_by_brightness(p_src_gamma_value, ul_gamma_bit_levels, p_dst_gamma_value, ul_brightness);

				memcpy(p_src_gamma_value, p_dst_gamma_value, ul_gamma_bit_levels*sizeof(unsigned short));

				// 组合gamma
				if (ul_gamma_bit_levels == 256)
				{
					for (unsigned int idx = 0; idx < ul_gamma_bit_levels; idx++)
					{
						unsigned int tmp_val = p_src_gamma_value[idx];
						tmp_val <<= 4;

						for (unsigned int grp_gmma_idx = 0; grp_gmma_idx < 4; grp_gmma_idx++)
						{
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 0] = (tmp_val >> 0) & 0xff;
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 1] = (tmp_val >> 8) & 0xff;
							p_ram_buff[idx * 12 + grp_gmma_idx * 3 + 2] = (tmp_val >> 16) & 0x0f;
						}
					}
				}
				else
				{
					for (unsigned int idx = 0; idx < ul_gamma_bit_levels; idx++)
					{
						unsigned int tmp_val = p_src_gamma_value[idx];
						tmp_val <<= 4;
						p_ram_buff[idx * 3 + 0] = (tmp_val >> 0) & 0xff;
						p_ram_buff[idx * 3 + 1] = (tmp_val >> 8) & 0xff;
						p_ram_buff[idx * 3 + 2] = (tmp_val >> 16) & 0x0f;
					}
				}

				unsigned int gamma_id = 0x9A + ul_brightness;
				memcpy(&p_ram_buff[4096 - 8], &gamma_id, 4);
				unsigned int gamma_crc32 = calc_crc32(&p_ram_buff[0], 4092);
				gamma_crc32 = hton_l(gamma_crc32);
				memcpy(&p_ram_buff[4092], &gamma_crc32, 4);

				if (!_ins_compare_memery_data(p_vcs_conns, p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0, ul_gamma_item_idx, p_ram_buff, 0x400*4, p_ins_vcs_cfg_dat_header->box_dat_type, make_vcs_io_address(io_type_fls, (0x82400 + gamma_idx * 0x400))))
				{
					return 1;
				}
			}
		}
		else
		{
			unsigned int ul_fls_dat_sector_a0 = 0x1f0;
			unsigned int ul_dat_sector_n = 3;

			if (p_vcs_data_index->cmd_pkt_unit_size == 4096)
			{
				ins_dat_read(ul_gamma_dat_fls_addr, p_ram_buff, 4096);

				for (unsigned int _dat_item_idx = 0; _dat_item_idx < ul_dat_sector_n; _dat_item_idx++)
				{
// 					vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_srm, (ul_srm_dat_sector_a0 + _dat_item_idx) * 0x400), p_ram_buff,
// 						0x400, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);

					if (!_ins_compare_memery_data(p_vcs_conns, p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0, ul_gamma_item_idx, p_ram_buff, 0x400 * 4, p_ins_vcs_cfg_dat_header->box_dat_type, make_vcs_io_address(io_type_fls, ((ul_fls_dat_sector_a0 + _dat_item_idx) * 0x400))))
					{
						return 1;
					}
				}
			}
			else
			{
				for (unsigned int _dat_item_idx = 0; _dat_item_idx < ul_dat_sector_n; _dat_item_idx++)
				{
					ins_dat_read(ul_gamma_dat_fls_addr + _dat_item_idx * 4096, p_ram_buff, 4096);
// 					vcs_dat_w(vcm_port_broadcast_address, fcard_broadcast_address, make_vcs_io_address(io_type_srm, (ul_srm_dat_sector_a0 + _dat_item_idx) * 0x400), p_ram_buff,
// 						0x400, p_ins_vcs_cfg_dat_header->box_dat_type, DEF_PKT_INTERVAL_MS);

					if (!_ins_compare_memery_data(p_vcs_conns, p_ins_vcs_cfg_dat_header, basic_fls_dat_adr, 0, ul_gamma_item_idx, p_ram_buff, 0x400 * 4, p_ins_vcs_cfg_dat_header->box_dat_type, make_vcs_io_address(io_type_fls, ((ul_fls_dat_sector_a0 + _dat_item_idx) * 0x400))))
					{
						return 1;
					}
				}
			}
		}
	}
	
	return 0;
}


int ins_check_vcm_dat_cfg(ins_vcm_cfg_dat_paras *p_ins_vcm_cfg_dat_paras_header, unsigned int basic_fls_dat_adr)
{
	unsigned char ac_vcmdata[4096];
	memset(ac_vcmdata,0,0x88);
	
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;
	unsigned char err = 0;
	
	for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcm_cfg_dat_paras_header->gige_port_count; ul_gige_addr_idx++)
	{
		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_gige_port_cfg_addr + ul_gige_addr_idx * p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);

		vcm_fpga_reg_r(vm_get_fpga_gige_cfg_addr(ul_gige_addr_idx), &ac_vcmdata[0], p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size, &err);
		
		if (memcmp(ac_vcmdata, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size))
		{
			/*printf("read dat \n ");
			for (unsigned int idx = 0;idx < p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size;idx ++)
			{
				if ((idx % 16) == 0)
				{
					printf("\n");
					printf("0x%.8x : ",idx);
					
				}
				printf("%.2X ",ac_vcmdata[idx]);
			}
			printf("ins dat \n ");
			for (unsigned int idx = 0;idx < p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size;idx ++)
			{
				if ((idx % 16) == 0)
				{
					printf("\n");
					printf("0x%.8x : ",idx);
					
				}
				printf("%.2X ",p_static_buff[idx]);
			}*/
			printf("ins_check_vcm_dat_cfg: %d details  %.8X %.8X \n",__LINE__,vm_get_fpga_gige_cfg_addr(ul_gige_addr_idx),p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);
			return 1;
		}
	}
	ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_img_ctl_dat_addr;
	ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->img_ctl_dat_size);

	/* 回读确定是否一致 */
	unsigned int max_compare_size = 64;
	vcm_fpga_reg_r(vm_get_fpga_control_reg_addr(), ac_vcmdata, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size,&err);
	if (memcmp(ac_vcmdata, p_static_buff, max_compare_size/*p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size*/))
	{
		printf("ins_check_vcm_dat_cfg: %d\n",__LINE__);
		return 1;
	}
	return 0;
}
int ins_update_vcm_dat_cfg(ins_vcm_cfg_dat_paras *p_ins_vcm_cfg_dat_paras_header, unsigned int basic_fls_dat_adr)
{
	int errorcode = 0;
	unsigned int ul_temp_dat_addr, ul_gige_addr_idx;
	unsigned char err = 0;
	if (is_enable_autosave() == 0)
	{
		for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcm_cfg_dat_paras_header->gige_port_count; ul_gige_addr_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_gige_port_cfg_addr + ul_gige_addr_idx * p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size;
			ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);

			/* 回读确定是否一致，不一致再更新 */
			//			vcm_ram_r(vm_get_gig_port_cfg_reg_address(ul_gige_addr_idx), gIOBuffer3, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);
			//			if(memcmp(gIOBuffer3, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size))
			{
				printf("ins_update_vcm_dat_cfg: %d details  %.8X %.8X \n",__LINE__,vm_get_fpga_gige_cfg_addr(ul_gige_addr_idx),p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);
				vcm_fpga_reg_w(vm_get_fpga_gige_cfg_addr(ul_gige_addr_idx), p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size, &err);
			}
		}

		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_img_ctl_dat_addr;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->img_ctl_dat_size);

		/* 回读确定是否一致，不一致再更新 */
		//		vcm_ram_w(vm_get_fpga_control_reg_addr(),gIOBuffer3,p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);
		//		if(memcmp(gIOBuffer3, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size))
		{
			vcm_fpga_reg_w(vm_get_fpga_control_reg_addr(), p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size, &err);
		}
	}

	if (is_enable_autosave()) // 保存FLASH
	{
		for (ul_gige_addr_idx = 0; ul_gige_addr_idx < p_ins_vcm_cfg_dat_paras_header->gige_port_count; ul_gige_addr_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_gige_port_cfg_addr + ul_gige_addr_idx * p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size;
			ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size);

			ul_temp_dat_addr = vm_get_fls_gige_dat_addr(ul_gige_addr_idx);

// 			if ((ul_temp_dat_addr & 0xfff) == 0)
// 			{
// 				mcu_flash_e(ul_temp_dat_addr >> 12, 1);
// 			}
			mcu_flash_w(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->gige_port_cfg_unit_size, &err);
		}

		ul_temp_dat_addr = basic_fls_dat_adr + p_ins_vcm_cfg_dat_paras_header->vcm_img_ctl_dat_addr;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->img_ctl_dat_size);

		ul_temp_dat_addr = vm_get_fls_control_reg_dat_addr();
		//vcm_fls_e(ul_temp_dat_addr >> 12, 1);

		mcu_flash_w(ul_temp_dat_addr, p_static_buff, p_ins_vcm_cfg_dat_paras_header->img_ctl_dat_size, &err);
	}

	return errorcode;
}
int ins_check_vcs_ctl_params(vcs_connect_topology *p_vcs_conns, vcs_ctl_params_header *p_vcsctlparams, unsigned int basic_fls_dat_adr)
{
	unsigned char ac_readdata[1024];

	vcs_ctl_params_data_index *p_data_index;
	vcs_ctl_params_data_fmt *p_data_item = (vcs_ctl_params_data_fmt *)p_static_buff;

	unsigned int vcs_combine_addr, ul_temp_dat_addr;

	unsigned int reg_item_idx, vcs_params_item_idx;
	for (reg_item_idx = 0; reg_item_idx < p_vcsctlparams->regdatcnt; reg_item_idx++)
	{
		p_data_index = &p_vcsctlparams->datparams[reg_item_idx];
		for (vcs_params_item_idx = 0; vcs_params_item_idx < p_vcsctlparams->datitemcnt; vcs_params_item_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + vcs_params_item_idx * p_vcsctlparams->datunit;
			ins_dat_read(ul_temp_dat_addr, p_static_buff, p_vcsctlparams->datunit);

			vcs_combine_addr = make_gige_vcs_address(p_data_item->hub >= 1 ? (p_data_item->hub - 1) : 0, p_data_item->hubport, at_vcs_type(p_data_item->vcs), p_data_item->vcs);

			if (vcs_is_valid_connect(p_vcs_conns, p_data_item->vcmport, vcs_combine_addr))
			{
				if (0 == vcs_dat_r(p_data_item->vcmport, vcs_combine_addr, p_data_index->vcs_ram_addr, ac_readdata, p_data_index->mem_size / 4, at_vcs_type(p_data_item->vcs)))
				{
					if (memcmp(ac_readdata, &p_data_item->dat[p_data_index->mem_offset], p_data_index->mem_size))
					{
						return 1;
					}
				}
			}
		}
	}
	return 0;
}
int ins_update_vcs_ctl_params(vcs_ctl_params_header *p_vcsctlparams, unsigned int basic_fls_dat_adr)
{
	int errorcode = 0;

	vcs_ctl_params_data_index *p_data_index;
	vcs_ctl_params_data_fmt *p_data_item = (vcs_ctl_params_data_fmt *)p_static_buff;

	unsigned int vcs_combine_addr, ul_temp_dat_addr;

	unsigned int reg_item_idx, vcs_params_item_idx;
	for (reg_item_idx = 0; reg_item_idx < p_vcsctlparams->regdatcnt; reg_item_idx++)
	{
		p_data_index = &p_vcsctlparams->datparams[reg_item_idx];
		for (vcs_params_item_idx = 0; vcs_params_item_idx < p_vcsctlparams->datitemcnt; vcs_params_item_idx++)
		{
			ul_temp_dat_addr = basic_fls_dat_adr + vcs_params_item_idx * p_vcsctlparams->datunit;
			ins_dat_read(ul_temp_dat_addr, p_static_buff, p_vcsctlparams->datunit);

			vcs_combine_addr = make_gige_vcs_address(p_data_item->hub >= 1 ? (p_data_item->hub - 1) : 0, p_data_item->hubport, at_vcs_type(p_data_item->vcs), p_data_item->vcs);

			//vcs_dat_w(p_data_item->vcmport, vcs_combine_addr, p_data_index->vcs_ram_addr, &p_data_item->dat[p_data_index->mem_offset], p_data_index->mem_size / 4, vcs_at_type(p_data_item->vcs), NO_PKT_INTERVAL_MS);
			if (is_enable_autosave())
			{
				vcs_dat_w(p_data_item->vcmport, vcs_combine_addr, p_vcsctlparams->flsioaddr, p_vcsctlparams->flsiodata, p_vcsctlparams->flsiosize / 4, at_vcs_type(p_data_item->vcs), DEF_PKT_INTERVAL_MS);
			}
			else
			{
				vcs_dat_w(p_data_item->vcmport, vcs_combine_addr, p_data_index->vcs_ram_addr, &p_data_item->dat[p_data_index->mem_offset], p_data_index->mem_size / 4, at_vcs_type(p_data_item->vcs), DEF_PKT_INTERVAL_MS);
			}
		}
	}
	if (is_enable_autosave())
	{
		ins_delay_ms(200); // 等待镜像命令执行完成
	}
	return errorcode;
}


/*
fnmask
Bit0: 接收卡配置巡检
Bit1: 接收卡gamma巡检
Bit2: 接收卡控制参数巡检
Bit3: 发送卡参数巡检
Bit4: 处理器巡检
*/

int do_ins_params(unsigned int fnmask, void *p_ins_dat, unsigned int ins_dat_len, bool ensave)
{
	int i_ret;

	unsigned char acBuffer[4096],acBuffer2[4096];
	p_static_buff = (unsigned char *)&acBuffer[0];
	p_dynamic_buff = (unsigned char *)&acBuffer[2048];
	p_ram_buff = (unsigned char *)&acBuffer2[0];


	unsigned int ul_temp_dat_addr, base_fls_addr, all_insdatsize = 0;

	g_ins_data = (unsigned char*)p_ins_dat ;
	g_ins_data_size = ins_dat_len ;

	enable_autosave(ensave?1:0);

	base_fls_addr = 0;
	ul_temp_dat_addr = base_fls_addr;

	ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_header));

	ins_header *p_ins_header = (ins_header *)p_static_buff;
	ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_paras_header; // 箱体指令数据头索引

	ins_vcm_cfg_dat_paras *p_ins_vcm_cfg_dat_paras_header; // 发送卡参数数据头索引

	do
	{
		i_ret = _chk_ins_dat_header(p_ins_header); // 检测巡检包头是否有效
		if (i_ret != 0)
		{
			break;
		}
		if (p_ins_header->storage_mask & (1 << 6)) // 接收卡控制参数是否存在
		{
			all_insdatsize = p_ins_header->header_size + p_ins_header->vcm_display_cfg_dat_size +
				p_ins_header->vcm_box_cfg_dat_size + p_ins_header->vcm_compress_box_cfg_dat_size +
				p_ins_header->vcm_cfg_dat_size;
		}

		p_static_buff += p_ins_header->header_size;

		// 初始化设备地址
		vcs_connect_topology vcsconns;
		memset(&vcsconns, 0, sizeof(vcs_connect_topology));
		probe_vcs_connect_cnt(&vcsconns);
		printf("probe_vcs_connect_cnt end\n");
		// 箱体指令数据头
		p_ins_vcs_cfg_dat_paras_header = (ins_vcs_cfg_dat_paras*)p_static_buff;

		ul_temp_dat_addr = base_fls_addr + p_ins_header->vcm_box_cfg_dat_addr;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_vcs_cfg_dat_paras));

		// 检测数据头是否有效
		i_ret = _chk_ins_vcs_cfg_dat_paras_dat_header(p_ins_vcs_cfg_dat_paras_header);
		if (i_ret != 0)
		{
			break;
		}
		p_static_buff += p_ins_vcs_cfg_dat_paras_header->header_size;

		/* 更新接收卡参数 */
		if (fnmask &(1 << 0)) // 
		{
			// 更新位置
			i_ret = ins_update_vcs_offset(p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			printf("ins_update_vcs_offset end\n");
			if (i_ret != 0)
			{
				printf("ins_update_vcs_offset abort\n");
				break;
			}
		}
		printf("---\n");
		if (fnmask &(1 << 1) && (is_enable_autosave() == 0))
		{
			// 更新gamma
			printf("ins_update_vcs_gamma bgn\n");
			i_ret = ins_update_vcs_gamma(p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			printf("ins_update_vcs_gamma end\n");
			if (i_ret != 0)
			{
				break;
			}
		}
		if (fnmask &(1 << 0))
		{
			// 更新箱体配置数据
			printf("ins_update_vcs_box_cfg bgn\n");
			i_ret = ins_update_vcs_box_cfg(p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			printf("ins_update_vcs_box_cfg end\n");
			if (i_ret != 0)
			{
				break;
			}
		}

		if (fnmask &(1 << 3))
		{
			/* 更新发送卡参数 */
			if (p_ins_header->vcm_cfg_dat_size > 0 && (p_ins_header->storage_mask & (1 << 3)))
			{
				p_ins_vcm_cfg_dat_paras_header = (ins_vcm_cfg_dat_paras*)p_static_buff;
				ul_temp_dat_addr = base_fls_addr + p_ins_header->vcm_cfg_dat_addr;
				ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_vcm_cfg_dat_paras));
				p_static_buff += p_ins_vcm_cfg_dat_paras_header->header_size;
printf("ins_update_vcm_dat_cfg bgn\n");
				i_ret = ins_update_vcm_dat_cfg(p_ins_vcm_cfg_dat_paras_header, ul_temp_dat_addr);
				printf("ins_update_vcm_dat_cfg end\n");
				if (i_ret != 0)
				{
					break;
				}
			}
		}

		if (all_insdatsize > 0 && (fnmask &(1 << 2))) // 接收卡控制参数
		{
			p_static_buff = (unsigned char *)&acBuffer[0];

			vcs_ctl_params_header *p_vcsctlparams = (vcs_ctl_params_header*)p_static_buff;
			ul_temp_dat_addr = base_fls_addr + all_insdatsize;

			ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(vcs_ctl_params_header));

			if (0 == _chk_vcs_ctl_params_ins_dat_header(p_vcsctlparams))
			{
				p_static_buff += p_vcsctlparams->header_size;
				ul_temp_dat_addr += p_vcsctlparams->dataddr;
				i_ret = ins_update_vcs_ctl_params(p_vcsctlparams, ul_temp_dat_addr);
				printf("ins_update_vcs_ctl_params end\n");
			}
		}
	} while (0);
	return i_ret;
}

//根据mask判断大屏下指定所有接收卡的镜像命令是否完成
bool is_fpga_card_mirror_cmd_done(unsigned char mask)
{
	bool mirrordone = true ;
	vcs_connect_topology vcsconns;
	memset(&vcsconns, 0, sizeof(vcs_connect_topology));
	if (probe_vcs_connect_cnt(&vcsconns) == 0)
	{
		for (unsigned int port_idx = 0; port_idx < vcsconns.get_valid_vcm_port_cnt(); port_idx++) // 连接了接收卡的网口
		{
			vcs_connect_topology_with_port *p_port = &vcsconns.arr_vcscnt_with_valid_port[port_idx];
			if (p_port->get_fcard_cnt() > 0) // fpga 接收卡数量
			{
				for (unsigned int vcs_idx = 0; vcs_idx < p_port->get_fcard_cnt();vcs_idx++)
				{
					unsigned int _port = make_gige_address(p_port->vcm_port, 0, 0, p_port->slot);
					unsigned int _vcs = make_gige_vcs_address(p_port->hub, p_port->hub_port, vcs_fpga_type, vcs_idx);

					if (mask & FPGA_MIRROR_CMD1_MASK)
					{
						printf("vcs_dat_r(_port:%.8X, _vcs:%.8X, make_vcs_io_address(io_type_reg, 0x02):%.8X\n",_port, _vcs, make_vcs_io_address(io_type_reg, 0x02));
						bit_fpga_mirror_cmd  mirror_cmd1;
						int result = vcs_dat_r(_port, _vcs, make_vcs_io_address(io_type_reg, 0x02), &mirror_cmd1, 1, vcs_fpga_type);
					//	printf("is_fpga_card_mirror_cmd_done %d\n",__LINE__);
						if (result)
						{
							mirrordone = false;
						//	printf("is_fpga_card_mirror_cmd_done %d\n",__LINE__);
							break;
						}
						//读取成功
						mirror_cmd1.value = hton_l(mirror_cmd1.value);
						if (mirror_cmd1.cb.op_flag)//操作标识还未完成
						{
							mirrordone = false;
						//	printf("is_fpga_card_mirror_cmd_done %d\n",__LINE__);
							break;
						}
					//	printf("is_fpga_card_mirror_cmd_done %d\n",__LINE__);
					}
					if (mask & FPGA_MIRROR_CMD2_MASK)
					{
						bit_fpga_mirror_cmd1 mirror_cmd2;
						int result = vcs_dat_r(_port, _vcs, make_vcs_io_address(io_type_reg, 0x10), &mirror_cmd2, 2, vcs_fpga_type);
						if (result)
						{
							mirrordone = false;
							break;
						}
						mirror_cmd2.reg11.value = hton_l(mirror_cmd2.reg11.value);
						if (mirror_cmd2.reg11.cb.op_flag) // 操作标识还未完成
						{
							mirrordone = false;
							break;
						}
					}
				}
			}
		}
	}
	
	return mirrordone;
}

// 等待fpga卡镜像完成
void wait_vcs_fpga_mirror_cmd_done(int time_out, unsigned char mask)
{
//	printf("wait_vcs_fpga_mirror_cmd_done %d\n",__LINE__);
	while (!is_fpga_card_mirror_cmd_done(mask) && time_out > 0)
	{
		printf("wait_vcs_fpga_mirror_cmd_done %d\n",time_out);
		time_out -= 50;
		ins_delay_ms(50);
	}
//	printf("wait_vcs_fpga_mirror_cmd_done %d\n",__LINE__);
}

/*
fnmask
Bit0: 接收卡配置巡检
Bit1: 接收卡gamma巡检
Bit2: 接收卡控制参数巡检
Bit3: 发送卡参数巡检
Bit4: 处理器巡检
*/
unsigned int do_check_ins_params(unsigned int fnmask, void *p_ins_dat, unsigned int ins_dat_len)
{
	unsigned int check_fn_mask_result = 0;
	int i_ret;
	unsigned char acBuffer[4096], acBuffer2[4096];
	p_static_buff = (unsigned char *)&acBuffer[0];
	p_dynamic_buff = (unsigned char *)&acBuffer[2048];
	p_ram_buff = (unsigned char *)&acBuffer2[0];
	unsigned int ul_temp_dat_addr, base_fls_addr, all_insdatsize = 0;
	g_ins_data = (unsigned char*)p_ins_dat;
	g_ins_data_size = ins_dat_len;
	base_fls_addr = 0;
	ul_temp_dat_addr = base_fls_addr;
	ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_header));
	ins_header *p_ins_header = (ins_header *)p_static_buff;
	ins_vcs_cfg_dat_paras *p_ins_vcs_cfg_dat_paras_header; // 箱体指令数据头索引
	ins_vcm_cfg_dat_paras *p_ins_vcm_cfg_dat_paras_header; // 发送卡参数数据头索引
	do
	{
		i_ret = _chk_ins_dat_header(p_ins_header); // 检测巡检包头是否有效
		if (i_ret != 0)
		{
			break;
		}
		if (p_ins_header->storage_mask & (1 << 6)) // 接收卡控制参数是否存在
		{
			all_insdatsize = p_ins_header->header_size + p_ins_header->vcm_display_cfg_dat_size +
				p_ins_header->vcm_box_cfg_dat_size + p_ins_header->vcm_compress_box_cfg_dat_size +
				p_ins_header->vcm_cfg_dat_size;
		}
		p_static_buff += p_ins_header->header_size;
		// 初始化设备地址
		vcs_connect_topology vcsconns;
		memset(&vcsconns, 0, sizeof(vcs_connect_topology));
		probe_vcs_connect_cnt(&vcsconns);
		// 箱体指令数据头
		p_ins_vcs_cfg_dat_paras_header = (ins_vcs_cfg_dat_paras*)p_static_buff;
		ul_temp_dat_addr = base_fls_addr + p_ins_header->vcm_box_cfg_dat_addr;
		ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_vcs_cfg_dat_paras));
		// 检测数据头是否有效
		i_ret = _chk_ins_vcs_cfg_dat_paras_dat_header(p_ins_vcs_cfg_dat_paras_header);
		if (i_ret != 0)
		{
			break;
		}
		p_static_buff += p_ins_vcs_cfg_dat_paras_header->header_size;
		/* 更新接收卡参数 */
		if (fnmask &(1 << 0)) // 
		{
			// 位置
			i_ret = ins_check_vcs_offset(&vcsconns,p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			if (i_ret != 0)
			{
				check_fn_mask_result |= (1 << 0);
			}
		}
		if (fnmask &(1 << 1))
		{
			// gamma
			i_ret = ins_check_vcs_gamma(&vcsconns, p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			if (i_ret != 0)
			{
				check_fn_mask_result |= (1 << 1);
			}
		}
		if (fnmask &(1 << 0))
		{
			// 箱体配置数据
			i_ret = ins_check_vcs_box_cfg(&vcsconns,p_ins_vcs_cfg_dat_paras_header, ul_temp_dat_addr);
			if (i_ret != 0)
			{
				check_fn_mask_result |= (1 << 0);
			}
		}

		if (fnmask &(1 << 3))
		{
			/* 发送卡参数 */
			if (p_ins_header->vcm_cfg_dat_size > 0 && (p_ins_header->storage_mask & (1 << 3)))
			{
				p_ins_vcm_cfg_dat_paras_header = (ins_vcm_cfg_dat_paras*)p_static_buff;
				ul_temp_dat_addr = base_fls_addr + p_ins_header->vcm_cfg_dat_addr;
				ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(ins_vcm_cfg_dat_paras));
				p_static_buff += p_ins_vcm_cfg_dat_paras_header->header_size;

				i_ret = ins_check_vcm_dat_cfg(p_ins_vcm_cfg_dat_paras_header, ul_temp_dat_addr);
				if (i_ret != 0)
				{
					check_fn_mask_result |= (1 << 3);
				}
			}
		}

		if (all_insdatsize > 0 && (fnmask &(1 << 2))) // 接收卡控制参数
		{
			p_static_buff = (unsigned char *)&acBuffer[0];

			vcs_ctl_params_header *p_vcsctlparams = (vcs_ctl_params_header*)p_static_buff;
			ul_temp_dat_addr = base_fls_addr + all_insdatsize;

			ins_dat_read(ul_temp_dat_addr, p_static_buff, sizeof(vcs_ctl_params_header));

			if (0 == _chk_vcs_ctl_params_ins_dat_header(p_vcsctlparams))
			{
				p_static_buff += p_vcsctlparams->header_size;
				ul_temp_dat_addr += p_vcsctlparams->dataddr;
				i_ret = ins_check_vcs_ctl_params(&vcsconns, p_vcsctlparams, ul_temp_dat_addr);
				if (i_ret != 0)
				{
					check_fn_mask_result |= (1 << 2);
				}
			}
		}
	} while (0);
	return check_fn_mask_result;
}
/*
	for (unsigned int port_idx = 0; port_idx < p_vcs_conns->get_valid_vcm_port_cnt(); port_idx++) // 连接了接收卡的网口
	{
		vcs_connect_topology_with_port *p_port = &p_vcs_conns->arr_vcscnt_with_valid_port[port_idx];


		for (unsigned int vcsidx = 0;vcsidx < p_port->get_fcard_cnt();vcsidx ++)
		{
			unsigned short box_w,box_h;	
			vcs_get_size(p_port->vcm_port,vcsidx,vcs_fpga_type,&box_w,&box_h);
			printf("w,h: %d,%d\n");
			
		}
*/
int vcs_get_size(unsigned int cport
	, unsigned int cvcs
	, unsigned char vcstype
	, unsigned short *w
	, unsigned short *h)
{
	int ret;
	unsigned char dat[4];

	if ((vcstype == vcs_t6_type) || (vcstype == vcs_fpga_type))
	{
		ret = vcs_dat_r(cport,
			cvcs,
			(vcstype ? make_vcs_io_address(io_type_srm, 0x08) : make_vcs_io_address(io_type_srm, 0x400 + 0x09)),
			dat, 1, vcstype);
	}
	if (ret == 0)
	{
		if (vcstype == vcs_t6_type)
		{
			*w = makeword(dat[1], dat[0]);
			*h = makeword(dat[3], dat[2]);

		}
		else if (vcstype == vcs_fpga_type)
		{

			*h = makeword(dat[1], dat[0]);
			*w = makeword(dat[3], dat[2]);
		}
	}
	return ret;
}