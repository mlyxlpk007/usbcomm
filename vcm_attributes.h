#ifndef __VCM_ATTRIBUTES_H__
#define __VCM_ATTRIBUTES_H__


/* 发送卡地址定义函数 */


// fpga 
unsigned int vm_get_fpga_gige_cfg_addr(unsigned int gige_port_idx);

unsigned int vm_get_fpga_gige_cfg_unit_size();


unsigned int vm_get_fpga_control_reg_addr();

unsigned int vm_get_fpga_control_reg_size();


unsigned int vm_get_gig_port_offset_cfg_reg_address(unsigned int gige_port_idx, bool ret_absolute = true);


unsigned int vm_get_fpga_gige_send_addr(unsigned int gige_port_idx);

unsigned int vm_get_fpga_gige_broardcast_send_addr();

unsigned int vm_get_fpga_gige_recv_addr(unsigned int gige_port_idx);


unsigned int vm_get_fpga_gige_idx_from_gige_send_addr(unsigned int addr);

unsigned int vm_get_fpga_status_reg_addr();

// fls

unsigned int vm_get_fls_gige_dat_addr(unsigned int gige_port_idx);

unsigned int vm_get_fls_control_reg_dat_addr();

#endif