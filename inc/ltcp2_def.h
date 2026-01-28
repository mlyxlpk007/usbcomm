#pragma once

#pragma pack(push)
#pragma pack(1)

#ifndef makeint
#define makeint(a, b)      ((unsigned int)(((unsigned short)(((unsigned int)(a)) & 0xffff)) | ((unsigned int)((unsigned short)(((unsigned int)(b)) & 0xffff))) << 16))
#endif
typedef struct __attribute__((aligned(1),packed)) _ltcp2_header
{
  //unsigned char pre[2];
	unsigned char ver;
	unsigned char srv;
	unsigned short len;
	unsigned int addr_dst;
	unsigned int addr_src;
	unsigned int addr_dat;
	unsigned short option;
	unsigned int crc;
  //unsigned char suf[2] ;
}ltcp2_header;
//typedef struct __attribute__((aligned(1),packed)) _nvc_cdm_header
#define ltcp_make_address(ha,type,la) (unsigned int)(makeint((type<<12) | la , ha))

#define ltcp_pket_size 22
#define ltcp_pre_bytes 2
#define ltcp_ext_bytes 2
#define ltcp_dat_crc_bytes 4



#define ltcp_packet_ext_size 2
#define ltcp_packet_header_size 22

#define ltcp_packet_crc_size 4

#define ltcp_pket_size 22
#define ltcp_pre_bytes 2
#define ltcp_ext_bytes 2
#define ltcp_dat_crc_bytes 4

#define ltcp_pkt_header_size 22
#define ltcp_pkt_header_no_crc_size 18

#define ltcp_make_packet_size(datasize) (datasize==0?(ltcp_packet_header_size+ltcp_packet_ext_size):((ltcp_packet_header_size+ltcp_packet_ext_size)+datasize+ltcp_packet_crc_size))


#pragma pack(pop)