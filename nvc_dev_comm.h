#ifndef __NVC_DEV_COMM_H__
#define __NVC_DEV_COMM_H__
#include "inc/device_comm_dat.h"
int vcm_mcu_flash_w_with_one_packet(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err);
	
int vcm_fpga_reg_r_with_one_packet(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err);
	
int vcm_gige_port_w(unsigned int gige_port,
	void *p_data, unsigned short len,
	unsigned char *err);

int vcm_gige_port_r(unsigned int gige_port,
	void *p_data, unsigned short len,
	unsigned char *err);

int vcm_fpga_reg_w(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err);

int vcm_fpga_reg_r(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err);


int vcs_dat_r(unsigned int ul_gig_idx
	, unsigned int ul_vcs_number
	, unsigned int ul_dat_addr
	, void *p_dat
	, unsigned int ul_len
	, unsigned char uc_vcs_type);


int vcs_dat_w(unsigned int ul_gig_idx
	, unsigned int ul_vcs_number
	, unsigned int ul_dat_addr
	, void *p_dat
	, unsigned int ul_len
	, unsigned char uc_vcs_type
	, unsigned short packetIntervalMs /*= 10*/);


int get_vcm_gig_count();
//return the count for receivecard
int probe_vcs_connect_cnt(vcs_connect_topology *p_vcs_cascade);

int mcu_flash_w(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err);

#endif
