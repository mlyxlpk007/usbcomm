#include "stdafx.h"
#include "vcm_attributes.h"


// fpga 
unsigned int vm_get_fpga_gige_cfg_addr(unsigned int gige_port_idx)
{
	unsigned int ul_addr = 0;
	unsigned int ul_gig_port_idx = gige_port_idx & 0xff;
	unsigned int ul_cfg_dat_unit_size = vm_get_fpga_gige_cfg_unit_size();
	if (ul_gig_port_idx >= 0 && ul_gig_port_idx <= 7)
	{
		ul_addr = 0xA70000 + (ul_cfg_dat_unit_size * ul_gig_port_idx);
	}
	else if (ul_gig_port_idx >= 8 && ul_gig_port_idx <= 15)
	{
		ul_addr = 0xA82000 + (ul_cfg_dat_unit_size * (ul_gig_port_idx - 8));
	}
	else if (ul_gig_port_idx >= 16 && ul_gig_port_idx <= 31)
	{
		ul_addr = 0xA84000 + (ul_cfg_dat_unit_size * (ul_gig_port_idx - 16));
	}
	return ul_addr;
}

unsigned int vm_get_fpga_gige_cfg_unit_size()
{
	return 1024;
}

unsigned int vm_get_fpga_control_reg_addr()
{
	return 0xA72000;
}

unsigned int vm_get_fpga_control_reg_size()
{
	return 256;
}

unsigned int vm_get_gig_port_offset_cfg_reg_address(unsigned int gige_port_idx, bool ret_absolute/* = true*/)
{
	unsigned int ul_gig_reg_addr = ret_absolute ? vm_get_fpga_control_reg_addr() : 0;
	unsigned int ul_gig_port_idx = gige_port_idx & 0xff;

	if (ul_gig_port_idx < 8)
		ul_gig_reg_addr += (0x3 + ul_gig_port_idx) * 0x4;
	else if (ul_gig_port_idx >= 8 && ul_gig_port_idx <= 15)
		ul_gig_reg_addr += (0x12 + ul_gig_port_idx - 8) * 0x4;
	else if (ul_gig_port_idx >= 16 && ul_gig_port_idx <= 31)
		ul_gig_reg_addr += (0x26 + ul_gig_port_idx - 16) * 0x4;
	return ul_gig_reg_addr;
}


unsigned int vm_get_fpga_gige_send_addr(unsigned int gige_port_idx)
{
	unsigned int ul_addr = 0;
	unsigned int ul_cur_gige_port = gige_port_idx & 0xff;
	unsigned int ul_dat_unit_size = 0x10000;
	if (ul_cur_gige_port >= 0 && ul_cur_gige_port <= 7)
	{
		ul_addr = 0x600000 + (ul_dat_unit_size * ul_cur_gige_port);
	}
	else if (ul_cur_gige_port >= 8 && ul_cur_gige_port <= 15)
	{
		ul_addr = 0x800000 + (ul_dat_unit_size * (ul_cur_gige_port - 8));
	}
	else if (ul_cur_gige_port >= 16 && ul_cur_gige_port <= 31)
	{
		ul_addr = 0x400000 + (ul_dat_unit_size * (ul_cur_gige_port - 16));
	}
	else
	{
		ul_addr = 0xFF0000;
	}
	return ul_addr;
}

unsigned int vm_get_fpga_gige_broardcast_send_addr()
{
	return 0xFF0000;
}

unsigned int vm_get_fpga_gige_idx_from_gige_send_addr(unsigned int addr)
{
	unsigned int ul_gige_port_idx = 0xfe, ul_addr;
	unsigned int ul_dat_unit_size = 0x10000;
	addr = addr & 0xffffff;
	if (addr != 0xFF0000)
	{
		for (unsigned int gige_port_idx = 0; gige_port_idx < 32; gige_port_idx++)
		{
			if (gige_port_idx >= 0 && gige_port_idx <= 7)
			{
				ul_addr = 0x600000 + (ul_dat_unit_size * gige_port_idx);
			}
			else if (gige_port_idx >= 8 && gige_port_idx <= 15)
			{
				ul_addr = 0x800000 + (ul_dat_unit_size * (gige_port_idx - 8));
			}
			else if (gige_port_idx >= 16 && gige_port_idx <= 31)
			{
				ul_addr = 0x400000 + (ul_dat_unit_size * (gige_port_idx - 16));
			}
			if (ul_addr == addr)
			{
				ul_gige_port_idx = gige_port_idx;
				break;
			}
		}
	}
	else
	{
		ul_gige_port_idx = 0xff;
	}
	return ul_gige_port_idx;
}

unsigned int vm_get_fpga_gige_recv_addr(unsigned int gige_port_idx)
{
	unsigned int ul_addr = 0;
	unsigned int ul_cur_gige_port = gige_port_idx & 0xff;
	unsigned int ul_dat_unit_size = 0x10000;
	if (ul_cur_gige_port >= 0 && ul_cur_gige_port <= 7)
	{
		ul_addr = 0x680000 + (ul_dat_unit_size * ul_cur_gige_port);
	}
	else if (ul_cur_gige_port >= 8 && ul_cur_gige_port <= 15)
	{
		ul_addr = 0x880000 + (ul_dat_unit_size * (ul_cur_gige_port - 8));
	}
	else if (ul_cur_gige_port >= 16 && ul_cur_gige_port <= 31)
	{
		ul_addr = 0x500000 + (ul_dat_unit_size * (ul_cur_gige_port - 16));
	}
	return ul_addr;
}


unsigned int vm_get_fpga_status_reg_addr()
{
	return 0x710000;
}

// fls

unsigned int vm_get_fls_gige_dat_addr(unsigned int gige_port_idx)
{
	unsigned int ul_addr = 0;
	unsigned int ul_dat_unit_size = 1024;
	unsigned int ul_cur_gige_port = gige_port_idx & 0xff;
	if (ul_cur_gige_port >= 0 && ul_cur_gige_port <= 7)
	{
		ul_addr = 0x8C000 + (ul_dat_unit_size * ul_cur_gige_port);
	}
	else if (ul_cur_gige_port >= 8 && ul_cur_gige_port <= 15)
	{
		ul_addr = 0x8F000 + (ul_dat_unit_size * (ul_cur_gige_port - 8));
	}
	else if (ul_cur_gige_port >= 16 && ul_cur_gige_port <= 31)
	{
		ul_addr = 0xA0000 + (ul_dat_unit_size * (ul_cur_gige_port - 16));
	}
	return ul_addr;
}

unsigned int vm_get_fls_control_reg_dat_addr()
{
	return 0x8E000;
}




