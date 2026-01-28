#include "stdafx.h"
#include "nvc_dev_comm.h"
#include "inc/nvc_data.h"
#include "inc/commonutils.h"
#include "inc/nvc_usb_comm_data.h"
#include "inc/nvc_oc_vcm_data.h"
#include "inc/device_comm_dat.h"
#include "inc/ltcp2_def.h"
#include "vcm_attributes.h"
#include "nvc_usb_access.h"
#include <string.h>
#include "mc_utils.h"
#include <unistd.h>
//#ifndef Sleep
//#define Sleep(a) usleep(a*1000)
//#endif
void Sleep(int time)
{
	usleep(time*1000);//ms
}
int vcm_mcu_flash_w_with_one_packet(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int errcode = nvc_access(service_code_with_ack_wd,
		0,
		0,
		object_class_with_system_service,
		0x80,
		0,
		reg_addr,
		p_data,
		len,
		nullptr,
		err);
	return errcode;
}
int vcm_fpga_reg_w_with_one_packet(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int errcode = nvc_access(service_code_with_ack_wd,
		0,
		0,
		object_class_with_vcm,
		enum_oc_vcm_dc_basic,
		enum_oc_vcm_dc_basic_rc_proxy,
		reg_addr,
		p_data,
		len,
		nullptr,
		err);
	return errcode;
}

int vcm_fpga_reg_r_with_one_packet(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int errcode = nvc_access(service_code_with_rd,
		0,
		0,
		object_class_with_vcm,
		enum_oc_vcm_dc_basic,
		enum_oc_vcm_dc_basic_rc_proxy,
		reg_addr,
		p_data,
		len,
		nullptr,
		err);
	return errcode;
}

int vcm_gige_port_w(unsigned int gige_port,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int ret = -1;
	int iunit = 1536;
	int icount = len / iunit;
	int imod = len % iunit;
	unsigned int reg_addr = vm_get_fpga_gige_send_addr(gige_port);

	for (int i = 0; i < icount; i++)
	{
		ret = vcm_fpga_reg_w_with_one_packet(reg_addr + i*iunit, (char *)p_data + i*iunit, iunit, err);
		if (0 != ret)
		    return ret;
		if (err)
		{
			if (*err)
			{
				break;
			}
		}
	}
	if (imod)
		ret = vcm_fpga_reg_w_with_one_packet(reg_addr + icount*iunit, (char *)p_data + icount*iunit, imod, err);

	return ret;
}

int vcm_gige_port_r(unsigned int gige_port,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int ret = -1;
	//int iunit = 1024;
	int iunit = 256;
	int icount = len / iunit;
	int imod = len % iunit;
	unsigned int reg_addr = vm_get_fpga_gige_recv_addr(gige_port);

	for (int i = 0; i < icount; i++)
	{
		ret = vcm_fpga_reg_r_with_one_packet(reg_addr + i*iunit, (char *)p_data + i*iunit, iunit, err);
		if (0 != ret)
			return ret;
		if (err)
		{
			if (*err)
			{
				break;
			}
		}
	}
	if (imod)
		ret = vcm_fpga_reg_r_with_one_packet(reg_addr + icount*iunit, (char *)p_data + icount*iunit, imod, err);

	return ret;
}

int vcm_fpga_reg_w(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int ret = -1;
	int iunit = 1536;
	int icount = len / iunit;
	int imod = len % iunit;
	
	for (int i = 0; i < icount; i++)
	{
		ret = vcm_fpga_reg_w_with_one_packet(reg_addr + i*iunit, (char *)p_data + i*iunit, iunit, err);
		if (0 != ret)
			return ret;
		if (err)
		{
			if (*err)
			{
				break;
			}
		}
	}
	if (imod)
		ret = vcm_fpga_reg_w_with_one_packet(reg_addr + icount*iunit, (char *)p_data + icount*iunit, imod, err);

	return ret;
}

int vcm_fpga_reg_r(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int ret = -1;
	//int iunit = 1536;
	int iunit = 256;
	int icount = len / iunit;
	int imod = len % iunit;
	for (int i = 0; i < icount; i++)
	{
		ret = vcm_fpga_reg_r_with_one_packet(reg_addr + i*iunit, (char *)p_data + i*iunit, iunit, err);
		if (0 != ret)
			return ret;
		if (err)
		{
			if (*err)
			{
				break;
			}
		}
	}
	if (imod){
		
		ret = vcm_fpga_reg_r_with_one_packet(reg_addr + icount*iunit, (char *)p_data + icount*iunit, imod, err);
	//	printf("--------------in vcm_fpga_reg_r_with_one_packet[%d]-------[%s]----------\n",ret,err);
	}
	return ret;
}


int vcs_w(unsigned int px
	, unsigned int vcs_number
	, unsigned int vcs_dat_addr
	, void *pData
	, unsigned short len
	, unsigned char vcsType)
{
	unsigned char err = 0;
	unsigned int dat_crc, dat_len, data_byte_size ;
	unsigned char buffer[4096];
	ltcp2_header header;
	memset(&header, 0, sizeof(header));
	data_byte_size = len * 4;

	header.ver = 0x9a;
	header.srv = 0x3d;
	header.len = hton_s(len);
	header.addr_dst = hton_l(ltcp_make_address(vcs_number >> 16, vcsType, (unsigned short)(vcs_number&vcs_broadcast_address)));
	header.addr_src = hton_l(ltcp_make_address(0xf0, 0, 0x55));
	header.addr_dat = hton_l(vcs_dat_addr);
	header.option = 0;
	header.crc = hton_l(calc_crc32(&header, 18));

	dat_crc = hton_l(calc_crc32(pData, data_byte_size));
	dat_len = data_byte_size + sizeof(dat_crc)+sizeof(header);

	memcpy(&buffer[0], &header, sizeof(header));
	memcpy(&buffer[sizeof(header)], pData, data_byte_size);
	memcpy(&buffer[sizeof(header)+data_byte_size], &dat_crc, sizeof(dat_crc));

	int errcode = vcm_gige_port_w(px, buffer, dat_len&0xffff, &err);
	if (errcode == 0){
		errcode = err;
	}
	return errcode;
}

unsigned int get_gig_port_status(int mask)
{
//	printf("--------------in get_gig_port_status[%d]-----------------\n",mask);
	unsigned char dat[64];
	unsigned int bit_status = 0;
	unsigned char ac_addr_offset = 0;
	unsigned char err = 0 ;
	int res=vcm_fpga_reg_r(0x710000, dat, sizeof(dat), &err);
	//printf("vcm_fpga_reg_r res = %d \n",res);
	if (0 == vcm_fpga_reg_r(0x710000, dat, sizeof(dat), &err))
	{
	//	printf("vcm_fpga_reg_r\n");
		if (err)
		{
			printf("get_gig_port_status1 0 %s\n",err);
			return 0;
		}
		int i_gig_count = 12 ;
	/*	printf("data : ");
		for (int i = 0; i < 64; i++)
		{
			printf("%x ",dat[i]);
		}
		printf("\n");*/
		for (int i = 0; i < i_gig_count; i++)
		{
			if (i >= 8)
			{
				ac_addr_offset = 4;
			}
			if (mask & PORT_IS_CONNECT)
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 0))
				{
					bit_status |= (1 << i);
				}
			}
			if (mask & PORT_IS_BASY)
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 1))
				{
					bit_status |= (1 << i);
				}
			}
			if (mask & PORT_HAVE_NEW_PACK)
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 2))
				{
					bit_status |= (1 << i);
				}
			}
			if (mask & PORT_IS_BACKUP)
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 4))
				{
					bit_status |= (1 << i);
				}
			}
		}
	}else{
		printf("111vcm_fpga_reg_r error %s\n",err);
	}
	return bit_status;
}


int get_gig_port_status_ex(vcm_eps_status *sta)
{
	int error_code = -1;

	memset(sta, 0, sizeof(vcm_eps_status));
	unsigned int ac_addr_offset = 0;

	unsigned char dat[64];
	error_code = vcm_fpga_reg_r(0x710000, dat, sizeof(dat),nullptr);
	if (0 == error_code)
	{
		int i_gig_count = get_vcm_gig_count();
		for (int i = 0; i < i_gig_count; i++)
		{
			if (i >= 8)
			{
				ac_addr_offset = 4;
			}
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 0))
				{
					sta->connect_status |= (1 << i);
				}
			}

			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 1))
				{
					sta->busy_status |= (1 << i);
				}
			}

			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 2))
				{
					sta->have_vcs_pkt_status |= (1 << i);
				}
			}
			{
				if (dat[(i * 2) + 1 + ac_addr_offset] & (0x01 << 4))
				{
					sta->backup_status |= (1 << i);
				}
			}

		}
	}
	return error_code;
}


int vcs_r(unsigned int px,unsigned int vcs_number,unsigned int vcs_dat_addr,void *pData,unsigned short len,unsigned char vcsType)
{
	//printf("vcs_r in\n");
	unsigned char buffer[2048];
	unsigned char err = 0;
	unsigned int gig_port_n = gige_at_port(px);
	unsigned int dat_crc, dat_len ;
	ltcp2_header header;
	unsigned short data_byte_size = len * 4;
	
	memset(&header, 0, sizeof(header));
	header.ver = 0x9a;//15
	header.srv = 0x0d;
	header.len = hton_s((unsigned short)(len));
	header.addr_dst = hton_l(ltcp_make_address(vcs_number >> 16, vcsType, (unsigned short)(vcs_number&vcs_broadcast_address)));
	header.addr_src = hton_l(ltcp_make_address(0xf0, 0, 0x55));
	header.addr_dat = hton_l(vcs_dat_addr);
	header.option = 0;
	header.crc = hton_l(calc_crc32(&header, 18));
	dat_len = data_byte_size + sizeof(dat_crc)+sizeof(header);

	memcpy(&buffer[0], &header, sizeof(header));
	memcpy(&buffer[sizeof(header)], pData, data_byte_size);
	memcpy(&buffer[sizeof(header)+data_byte_size], &dat_crc, sizeof(dat_crc));
	if ((vcs_number&vcs_broadcast_address) >= 0xfff)
	{
		return 20;
	}
	int errorcode = vcm_gige_port_w(px, &header, sizeof(header), &err);
	if (errorcode == 0)
	{
		errorcode = err;
	}
	if (errorcode)
	{
		printf("vcs_r in func time out\n");
		return errorcode;
	}
	errorcode = 3; // 超时
	int i_timeout_nums = 1;
	while (i_timeout_nums--)
	{
		unsigned int ul_port_state = get_gig_port_status(PORT_HAVE_NEW_PACK);
		//printf("ul_port_state = %d\n",ul_port_state);
		if ((ul_port_state & (1 << gig_port_n)) == (1 << gig_port_n))
		{
			errorcode = 0;
			break;
		}
	}
	if (errorcode)
	{
		printf("vcs_r in func get_gig_port_status %d\n",errorcode);
		return errorcode;
	}
	errorcode = vcm_gige_port_r(px, buffer, (unsigned short)(ltcp_pre_bytes + ltcp_pket_size + data_byte_size + ltcp_dat_crc_bytes + ltcp_ext_bytes), &err);
	if (errorcode == 0)
	{
		errorcode = err;
	}
	if (errorcode)
	{
		printf("vcs_r in func vcm_gige_port_r %d\n",errorcode);
		return errorcode;
	}

	unsigned int ul_dat_calc_crc = calc_crc32(&buffer[ltcp_pre_bytes + ltcp_pket_size], data_byte_size);
	unsigned int ul_read_dat_crc = *(unsigned int*)&buffer[ltcp_pre_bytes + ltcp_pket_size + data_byte_size];
	if (ul_dat_calc_crc != hton_l(ul_read_dat_crc))
	{
		return 5;
	}
	memcpy(pData, &buffer[ltcp_pre_bytes + ltcp_pket_size], data_byte_size);
	return 0;
}


int vcs_dat_r(unsigned int ul_gig_idx
	, unsigned int ul_vcs_number
	, unsigned int ul_dat_addr
	, void *p_dat
	, unsigned int ul_len
	, unsigned char uc_vcs_type)
{
	int iRet = 0;
	int iDoduleWordUnit = 256;

	int iCount = ul_len / iDoduleWordUnit;
	int iMod = ul_len % iDoduleWordUnit;
	for (int i = 0; i < iCount; i++)
	{
		iRet = vcs_r(ul_gig_idx
			, ul_vcs_number
			, ul_dat_addr + i*iDoduleWordUnit
			, (char *)p_dat + i*iDoduleWordUnit * 4
			, iDoduleWordUnit
			, uc_vcs_type
			);
		if (0 != iRet)
		{
			return iRet;
		}
	}
	if (iMod)
	{
		iRet = vcs_r(ul_gig_idx
			, ul_vcs_number
			, ul_dat_addr + iCount*iDoduleWordUnit
			, (char *)p_dat + iCount*iDoduleWordUnit * 4
			, iMod
			, uc_vcs_type
			);
		if (0 != iRet)
		{
			return iRet;
		}
	}
	return iRet;
}

int vcs_dat_w(unsigned int ul_gig_idx
	, unsigned int ul_vcs_number
	, unsigned int ul_dat_addr
	, void *p_dat
	, unsigned int ul_len
	, unsigned char uc_vcs_type
	, unsigned short packetIntervalMs /*= 10*/)
{
	int iRet = 0;
	int iDoduleWordUnit = 256;

	int iCount = ul_len / iDoduleWordUnit;
	int iMod = ul_len % iDoduleWordUnit;
	for (int i = 0; i < iCount; i++)
	{
		iRet = vcs_w(ul_gig_idx
			, ul_vcs_number
			, ul_dat_addr + i*iDoduleWordUnit
			, (char *)p_dat + i*iDoduleWordUnit * 4
			, iDoduleWordUnit
			, uc_vcs_type);
		if (0 != iRet)
		{
			return iRet;
		}
		if ((ul_dat_addr & io_type_fls) == io_type_fls)
		{
			if (packetIntervalMs != 0xffff)
			{
				Sleep(200); // 等待200ms
			}
		}
	}
	if (iMod)
	{
		iRet = vcs_w(ul_gig_idx
			, ul_vcs_number
			, ul_dat_addr + iCount*iDoduleWordUnit
			, (char *)p_dat + iCount*iDoduleWordUnit * 4
			, iMod
			, uc_vcs_type);
		if (0 != iRet)
		{
			return iRet;
		}
		if ((ul_dat_addr & io_type_fls) == io_type_fls)
		{
			if (packetIntervalMs != 0xffff)
			{
				Sleep(200); // 等待200ms
			}
		}
	}
	return iRet;
}

int get_vcm_gig_count()
{
	return 2 ;
}


bool broadcast_probe_hub_packet()
{
	unsigned int datalen_withdword = 256;
	unsigned int bytes_size = datalen_withdword * 4;
	unsigned int ul_port_state = 0;
	ltcp2_header header;
	memset(&header, 0, sizeof(header));
	header.ver = 0x6C;
	header.srv = 0x84;
	header.len = hton_s(datalen_withdword);
	header.addr_dst = hton_l(0);
	header.addr_src = 0;
	header.addr_dat = hton_l(0x35000CCC);//10//byte
	header.option = 0;
	header.crc = hton_l(calc_crc32(&header, 18));

	unsigned char data[2048];
	memset(data, 0, sizeof(data));

	unsigned int crc = hton_l(calc_crc32(&data[sizeof(header)], datalen_withdword * 4));
	memcpy(&data[0], &header, sizeof(header));
	//mc_usb_bulk_endpoint_w(data,30);
	
	memcpy(&data[datalen_withdword * 4 + sizeof(header)], &crc, 4);

	return (vcm_gige_port_w(vcm_port_broadcast_address, data, 1024 + 4 + 22,nullptr)) == 0 ? true : false ;
}


int get_gige_serie_cnts_with_board(unsigned int slot, unsigned int gige_port, unsigned int hub_idx, unsigned int hub_gige_port, unsigned int *p_arr_vcs_cnts_with_type, unsigned char type)
{
	unsigned int arr_vcs_type_cnt[16];
	memset(arr_vcs_type_cnt,0,sizeof(arr_vcs_type_cnt));
	ltcp2_header header;
	header.ver = 0x9a;
	header.srv = 0x3d;
	header.len = hton_s(16);
	header.addr_dst = hton_l(ltcp_make_address(makeword(hub_idx, hub_gige_port), type, vcs_broadcast_address)); // 发布地址时忽略
	header.addr_src = hton_l(ltcp_make_address(0xfff, type, 0x55));// 发布地址时忽略
	header.addr_dat = hton_l(0x35000CDD);
	header.option = 0;
	header.crc = hton_l(calc_crc32((unsigned char*)&header, 18));

	unsigned char szData[64];
	memset(szData, 0,sizeof(szData));

	unsigned int dat_crc = hton_l(calc_crc32(szData, sizeof(szData)));

	int len = sizeof(szData)+sizeof(dat_crc)+sizeof(header);

	unsigned char pSend[2048];
	memcpy(&pSend[0], &header, sizeof(header));
	memcpy(&pSend[sizeof(header)], szData, sizeof(szData));
	memcpy(&pSend[sizeof(header)+sizeof(szData)], &dat_crc, sizeof(dat_crc));

	int errcode = vcm_gige_port_w(make_gige_address(gige_port, 0, 0, 0), pSend, len,nullptr);
	if (errcode)
	{
		return 0;
	}

	Sleep(1);
	vcm_eps_status sta;
	if (0 != get_gig_port_status_ex(&sta))
	{
		return 0;
	}
	if (sta.backup_status != 0)
	{
		Sleep(20);
		get_gig_port_status_ex(&sta);
	}
	unsigned int ul_port_state = sta.have_vcs_pkt_status;
	if (ul_port_state == 0)
	{
		return 0;
	}
	do
	{
		unsigned int i_gig_port_idx = gige_port & 0xff;
		unsigned char ac_dat[96];

		if ((ul_port_state & (1 << i_gig_port_idx)) == (1 << i_gig_port_idx))
		{
			if (vcm_gige_port_r(make_gige_address(i_gig_port_idx, 0, 0, 0), ac_dat, 96,nullptr) != 0)
			{
				break;
			}
			unsigned int calc_crc = calc_crc32(&ac_dat[2], 18);
			unsigned int dest_crc;
			memcpy(&dest_crc, &ac_dat[20], sizeof(dest_crc));
			dest_crc = hton_l(dest_crc);

			unsigned int ulDatCrc, ulCalcDatCrc;

			memcpy(&ulDatCrc, &ac_dat[24 + 64], 4);
			ulCalcDatCrc = hton_l(calc_crc32(&ac_dat[24], 64));

			if (dest_crc != calc_crc)
			{
				break;
			}
			if (ulCalcDatCrc != ulDatCrc)
			{
				break;
			}
			memcpy(arr_vcs_type_cnt, &ac_dat[24], 64);
			for (int i_vcs_type = 0; i_vcs_type < 16; i_vcs_type++)
			{
				arr_vcs_type_cnt[i_vcs_type] = hton_l(arr_vcs_type_cnt[i_vcs_type]);
			}
		}
	} while (0);
	if (p_arr_vcs_cnts_with_type)
	{
		memcpy(p_arr_vcs_cnts_with_type, arr_vcs_type_cnt, sizeof(arr_vcs_type_cnt));
	}
	return arr_vcs_type_cnt[type];
}

bool broadcast_probe_vcs_packet()
{
	ltcp2_header header;
	header.ver = 0x9a;
	header.srv = 0x3d;
	header.len = hton_s(16);
	header.addr_dst = hton_l(ltcp_make_address(makeword(0xff, 0x10), vcs_broadcast_type, vcs_broadcast_address)); // 发布地址时忽略
	header.addr_src = hton_l(ltcp_make_address(0xfff, vcs_broadcast_type, 0x55));// 发布地址时忽略
	header.addr_dat = hton_l(0x35000CDD);
	header.option = 0;
	header.crc = hton_l(calc_crc32(&header, 18));

	unsigned char szData[64];
	memset(szData,0, sizeof(szData));

	unsigned int dat_crc = hton_l(calc_crc32(szData, sizeof(szData)));

	int len = sizeof(szData)+sizeof(dat_crc)+sizeof(header);

	unsigned char arrSend[2048];
	memcpy(&arrSend[0], &header, sizeof(header));
	memcpy(&arrSend[sizeof(header)], szData, sizeof(szData));
	memcpy(&arrSend[sizeof(header)+sizeof(szData)], &dat_crc, sizeof(dat_crc));

	return (vcm_gige_port_w(vcm_port_broadcast_address, arrSend, len,nullptr) == 0) ? true : false ;
}
int mcu_flash_w(unsigned int reg_addr,
	void *p_data, unsigned short len,
	unsigned char *err)
{
	int ret = -1;
	int iunit = 1024;
	int icount = len / iunit;
	int imod = len % iunit;

	for (int i = 0; i < icount; i++)
	{
		ret = vcm_mcu_flash_w_with_one_packet(reg_addr + i*iunit, (char *)p_data + i*iunit, iunit, err);
		if (0 != ret)
			return ret;
		if (err)
		{
			if (*err)
			{
				break;
			}
		}
	}
	if (imod)
		ret = vcm_mcu_flash_w_with_one_packet(reg_addr + icount*iunit, (char *)p_data + icount*iunit, imod, err);

	return ret;
}
int probe_vcs_connect_cnt(vcs_connect_topology *p_vcs_cascade)
{
	int errorcode = 0;
	do
	{
		memset(p_vcs_cascade, 0, sizeof(vcs_connect_topology));

		p_vcs_cascade->virtual_oslot_cnt = 1;
		p_vcs_cascade->arr_virtual_oslots[0].slot = 0;
		p_vcs_cascade->arr_virtual_oslots[0].portcnt = get_vcm_gig_count();
		printf("broadcast_probe_hub_packet\n");
		if (broadcast_probe_hub_packet()) // hub 广播数据
		{
			Sleep(1); // 等待包接收完毕
			unsigned int slot = 0;
			unsigned int portcnt = get_vcm_gig_count();

			unsigned int ul_port_state = get_gig_port_status(PORT_HAVE_NEW_PACK);

			for (unsigned int i_gig_port = 0; i_gig_port < portcnt; i_gig_port++)
			{
				if ((ul_port_state & (1 << i_gig_port)) != (1 << i_gig_port))
				{
					continue;
				}

				unsigned char ackdata[2048];
				ltcp2_header *pheader;
				unsigned int header_crc, calc_header_crc, data_crc, calc_data_crc;

				unsigned int ul_reg_addr = vm_get_fpga_gige_recv_addr(i_gig_port); // 每个网口
				if (vcm_fpga_reg_r(ul_reg_addr, ackdata, 1080,nullptr) != 0)
				{
					continue;
				}

				unsigned int datalen_withdword = 256;
				unsigned int bytes_size = datalen_withdword * 4;

				// 判断包头crc是否正确
				calc_header_crc = hton_l(calc_crc32(&ackdata[ltcp_packet_ext_size], ltcp_packet_header_size - ltcp_packet_crc_size));
				memcpy(&header_crc, &ackdata[ltcp_packet_ext_size + ltcp_packet_header_size - ltcp_packet_crc_size], sizeof(header_crc));
				if (calc_header_crc != header_crc)
				{
					continue;
				}
				// 判断数据crc是否正确
				pheader = (ltcp2_header *)&ackdata[ltcp_packet_ext_size];
				if (hton_s(pheader->len) != datalen_withdword || pheader->ver != 0x9A || pheader->srv != 0xE5)
				{
					continue; // 包头格式错误
				}
				// 判断数据crc是否正确
				calc_data_crc = hton_l(calc_crc32(&ackdata[ltcp_packet_ext_size + ltcp_packet_header_size], bytes_size));
				memcpy(&data_crc, &ackdata[ltcp_packet_ext_size + ltcp_packet_header_size + bytes_size], sizeof(header_crc));
				if (calc_data_crc != data_crc)
				{
					continue;
				}
				unsigned int i_hub_gige_cnts = (unsigned int)(ackdata[ltcp_packet_ext_size + ltcp_packet_header_size + 1] & 0xff);	 // HUB的千兆网输出数量
				unsigned int i_gige_cascade_hub_cnts = (unsigned int)(ackdata[ltcp_packet_ext_size + ltcp_packet_header_size] & 0xff); // 串联的HUB数量

				for (unsigned int hub_idx = 0; hub_idx < i_gige_cascade_hub_cnts; hub_idx++)
				{
					unsigned short us_state;
					memcpy(&us_state, &ackdata[ltcp_packet_ext_size + ltcp_packet_header_size + 4 + hub_idx * 2], 2);
					us_state = hton_s(us_state);

					for (unsigned int h_gig_idx = 0; h_gig_idx < i_hub_gige_cnts; h_gig_idx++)
					{
						if ((unsigned short)(1 << h_gig_idx) & us_state)
						{
							unsigned int arr_vcs_cnts[16];
							memset(arr_vcs_cnts, 0, sizeof(arr_vcs_cnts));
							int allcnt = get_gige_serie_cnts_with_board(slot, i_gig_port, hub_idx, h_gig_idx, arr_vcs_cnts, vcs_broadcast_type);

							if (allcnt)
							{
								vcs_connect_topology_with_port &portitem = p_vcs_cascade->arr_vcscnt_with_valid_port[p_vcs_cascade->all_valid_vcm_port_cnt];

								portitem.slot = slot & 0xff;
								portitem.vcm_port = i_gig_port & 0xff;
								portitem.enhub = true;
								portitem.hub = hub_idx;
								portitem.hub_port = h_gig_idx;

								for (int type_n = 0; type_n < 3; type_n++)
								{
									portitem.arr_vcs_cnt[type_n] = arr_vcs_cnts[type_n] & 0xffff;
									p_vcs_cascade->all_vcs_cnt += portitem.arr_vcs_cnt[type_n];
									p_vcs_cascade->all_type_vcs_cnt[type_n] += portitem.arr_vcs_cnt[type_n];
								}
								p_vcs_cascade->all_valid_vcm_port_cnt++;
							}
						}
					}
				}
			}
		}

		// 广播直连数据
		if (broadcast_probe_vcs_packet())
		{
			Sleep(1); // 等待包接收完毕

			unsigned int slot = 0;
			unsigned int portcnt = get_vcm_gig_count();

			vcm_eps_status sta;
			if (0 != get_gig_port_status_ex(&sta))
			{
				break;
			}
			if (sta.backup_status != 0)
			{
				Sleep(20);
				get_gig_port_status_ex(&sta);
			}
			unsigned int ul_port_state = sta.have_vcs_pkt_status;

			for (unsigned int i_gig_port_idx = 0; i_gig_port_idx < portcnt; i_gig_port_idx++)
			{
				unsigned char ac_recv_dat[2048];
				if ((ul_port_state & (1 << i_gig_port_idx)) != (1 << i_gig_port_idx))
				{
					continue;
				}

				if (0 != vcm_gige_port_r(make_gige_address(i_gig_port_idx, 0, 0, 0), ac_recv_dat, 128,nullptr))
				{
					continue;
				}
				unsigned int calc_crc = calc_crc32(&ac_recv_dat[2], 18);
				unsigned int dest_crc;
				memcpy(&dest_crc, &ac_recv_dat[20], sizeof(dest_crc));
				dest_crc = hton_l(dest_crc);

				unsigned int ulDatCrc, ulCalcDatCrc;

				memcpy(&ulDatCrc, &ac_recv_dat[24 + 64], 4);
				ulCalcDatCrc = hton_l(calc_crc32(&ac_recv_dat[24], 64));

				if (dest_crc != calc_crc)
				{
					continue;
				}
				if (ulCalcDatCrc != ulDatCrc)
				{
					continue;
				}

				vcs_connect_topology_with_port &portitem = p_vcs_cascade->arr_vcscnt_with_valid_port[p_vcs_cascade->all_valid_vcm_port_cnt];

				portitem.slot = slot & 0xff;
				portitem.vcm_port = i_gig_port_idx & 0xff;
				portitem.enhub = false;
				portitem.hub = 0;
				portitem.hub_port = 0;

				unsigned int arr_vcs_cnt[16];
				memcpy(arr_vcs_cnt, &ac_recv_dat[24], 64);
				for (int type_n = 0; type_n < 3; type_n++)
				{
					portitem.arr_vcs_cnt[type_n] = hton_l(arr_vcs_cnt[type_n]) & 0xffff;
					p_vcs_cascade->all_vcs_cnt += portitem.arr_vcs_cnt[type_n];
					p_vcs_cascade->all_type_vcs_cnt[type_n] += portitem.arr_vcs_cnt[type_n];
				}
				p_vcs_cascade->all_valid_vcm_port_cnt++;
			}
		}
	} while (0);
	return errorcode;
}


