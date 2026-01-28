#ifndef __MC_UTILS_H__
#define __MC_UTILS_H__

#include <stdbool.h>


unsigned short calc_crc16(unsigned char *pd, int len);

unsigned int calc_crc32(void *pDat, unsigned int length);

unsigned int append_calc_crc32(void *pd,int len,unsigned int prevcrc );

unsigned char calc_crc8(void *p_dat, unsigned int length);

unsigned int calc_chksum(void *pDat,unsigned int length) ;

unsigned char calc_chksum_a(void *pDat, unsigned int length);

unsigned char calc_chksum_b(void *pDat, unsigned int length);


unsigned char calc_chksum_bcd(void *pDat, unsigned int length);

unsigned int random(unsigned int modnum);

void random_data(void *pDat,unsigned int length);

bool compare_value(void *pDat,unsigned int length,unsigned char c);
/*
mode: 校验方式
0: (0x100 - 校验和)
1: (crc8)
*/

#define CALC_CHECK_WITH_CHECK_B_MODE 0
#define CALC_CHECK_WITH_CRC_8_MODE 1

unsigned char calc_check(unsigned char mode,void *pDat, unsigned int length);


#endif
///////////////////////////////////////
