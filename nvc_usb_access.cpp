//#define DEBUG_OLIVER
//#define LOG_PRINTF
#include "stdafx.h"
#include "libusb.h"
#include "inc/nvc_data.h"
#include "inc/commonutils.h"
#include "inc/nvc_usb_comm_data.h"
#include "nvc_usb_access.h"
#include "mc_utils.h"
#include <string.h>
#include <signal.h>
#include <semaphore.h>
#include <unistd.h>
#include <sys/time.h>

typedef unsigned char uchar;
typedef unsigned int  uint;
#define BULK_RECV_EP    0x82//输入端点02
#define BULK_SEND_EP    0x02//输出端点02
#define INT_RECV_EP     0x81//输入断点01
#define INT_SEND_EP     0x01//输出端点01
#define SEND_BUFF_LEN   512
#define RECV_BUFF_LEN   512
#if USE_STL_MUTEX_LOCK
std::recursive_mutex m_mutex_lock ;
#define access_lock() m_mutex_lock.lock()
#define access_unloack() m_mutex_lock.unlock()
#else
#define access_lock() 
#define access_unloack()
#endif
char hex_buf[10000];
struct timeval time_; 

void hex2str(char *dest, unsigned char *src, ushort nLen)
{
    int i;
    for (i=0; i<nLen; i++)
    {
        sprintf(dest+5*i, "0x%02x ",src[i]);    //string
    }
    dest[nLen*5] = '\0';
}

int g_send_flag = 0; 
extern libusb_device_handle *handle;
uchar rev_buf[SEND_BUFF_LEN];   //usb 接收缓冲区
uchar send_buf[SEND_BUFF_LEN];  //usb发送缓冲区 
sem_t print_sem; //信号量
/*

*/
//#define mc_usb_interrupt_endpoint_w(p_data,len) (true)
//#define mc_usb_interrupt_endpoint_r(p_data,len) (true)
//#define mc_usb_bulk_endpoint_w(p_data,len)		(true)
//#define mc_usb_bulk_endpoint_r(p_data,len)		(true)
bool mc_usb_interrupt_endpoint_w(unsigned char * buf,unsigned short len)
{
	int size;
    int rec;
#ifdef DEBUG_OLIVER	
	memset(hex_buf, 0, 10000);
	hex2str(hex_buf, buf, len);
	printf("mc_usb_interrupt_endpoint_w data 0x%02x: \n%s\n",len, hex_buf);	
#endif	
    rec = libusb_interrupt_transfer(handle, INT_SEND_EP, buf, len, &size, 1000);  
    if(rec == 0) {
       // printf("interrupt send sucess, length: %d bytes\n", size);     
    }
    else{
        printf("interrupt send faild, err: %s\n", libusb_error_name(rec));
    }  
	return true;
}
char test[120];
bool mc_usb_interrupt_endpoint_r(unsigned char * p_data,unsigned short len)
{
	int size=16;
	int rec,i;;
	rec = libusb_interrupt_transfer(handle, INT_RECV_EP, rev_buf, size, &size, 1000); 
	if(rec == 0) 
    {  
	//	memset(hex_buf, 0, 10000);
	//	hex2str(hex_buf, rev_buf, size);		
	//	printf("mc_usb_interrupt_endpoint_r data: \n%s\n",hex_buf);
		len=size; 
		for(i=0;i<size;i++)
		{
			p_data[i]=rev_buf[i];
		}		
	//	return true;
    }
    else
    {
        printf("interrupt ep rev faild, err: %s\n", libusb_error_name(rec)); 
		return false;		
    }	
	return true;
}
bool mc_usb_bulk_endpoint_w(unsigned char * buf,unsigned short len)
{
	
	int size;
    int rec=0;
    g_send_flag = 1;
#ifdef DEBUG_OLIVER
	memset(hex_buf, 0, 10000);
	hex2str(hex_buf, buf, len);
	printf("mc_usb_bulk_endpoint_w 0x%02x: \n%s\n", len,hex_buf);
#endif
	rec = libusb_bulk_transfer(handle, 0x02, buf, len, &size, 5000);  
    if(rec == 0) {
#ifdef DEBUG_OLIVER       
	 //  printf("bulk send sucess,length: %d bytes\n", size);
#endif
    }
    else{
        printf("bulk send faild, err: %s\n", libusb_error_name(rec));
    }
	return true;
}
bool mc_usb_bulk_endpoint_r(unsigned char * p_data,unsigned short len)
{
	usleep(1000);
	int size,rec,i=0;	
	memset(rev_buf, 0, RECV_BUFF_LEN);
    rec = libusb_bulk_transfer(handle, BULK_RECV_EP, rev_buf, RECV_BUFF_LEN, &size, 5000);  
    if(rec == 0) 
    {
#ifdef DEBUG_OLIVER
	memset(hex_buf, 0, 10000);
	hex2str(hex_buf, rev_buf, size);
	printf("mc_usb_bulk_endpoint_r 0x%02x: \n%s\n", BULK_SEND_EP,hex_buf);
#endif
		for(i=0;i<size;i++)
		{
			p_data[i]=rev_buf[i];
		}
		//printf("time:%d bulk rev sucess,length: %d bytes\n%s\n",(time_.tv_usec/1000), size,hex_buf);
    }
    else
    {
        printf("bulk ep rev faild, err: %s\n", libusb_error_name(rec));     
    }
	return true;
}
void make_cmd_header(nvc_cdm_header *p_cmd_header, unsigned char fmtcode, unsigned char *p_data, unsigned short datalen)
{
	static unsigned char pktsequence = 0;
	p_cmd_header->ctlcode = 0xA0;
	p_cmd_header->commcode = nvc_enable_comm_code_forced_reply;
	p_cmd_header->fmtcode = fmtcode;
	p_cmd_header->pktsequence = pktsequence++;
	p_cmd_header->datalen = hton_s(datalen);
	if (p_data && datalen > 0)
	{
		p_cmd_header->datacheck = calc_chksum_b(p_data, datalen);
	}
	else
	{
		p_cmd_header->datacheck = 0;
	}
	p_cmd_header->headercheck = calc_chksum_b(p_cmd_header, nvc_talk_header_size - 1);
}

bool nvc_usb_r_with_binary(unsigned char *p_dat, unsigned short *p_len, unsigned char *err)
{
	bool en_rd_done = false;
	nvc_bin_comm_header *p_header;
	int i=0;
	do
	{
		unsigned char ac_recv_dat_buffer[4096];
		bool abort_recv = false;
		bool en_iodone = mc_usb_bulk_endpoint_r(ac_recv_dat_buffer, *p_len);
		if (!en_iodone)
		{
		//	printf("%d\n",1);
			abort_recv = true;
			break;
		}
		p_header = (nvc_bin_comm_header *)ac_recv_dat_buffer;	
		if (p_header->checkval != calc_chksum_b(p_header, nvc_bin_comm_header_size - 1))
		{
		//	printf("%d\n",2);
			//abort_recv = true;
			//break;
		}
		if (p_header->pre != 0xBE) // 标识
		{
		//	printf("%d p_header->pre=%02x\n",3,p_header->pre);
			abort_recv = true;
			break;
		}
		if (err)
		{
		//	printf("%d  p_header->pre[%2x]\n",4,p_header->pre);
			*err = p_header->err;
		}		
		unsigned short len = hton_s(p_header->reg_data_len);
		if (len > 3072)
		{
		//	printf("%d\n",5);
			abort_recv = true;
			break;
		}
		if (len > 0)
		{
			if (*p_len >= (nvc_bin_comm_header_size + len + 4))
			{
				unsigned int crc = hton_l(calc_crc32(&ac_recv_dat_buffer[nvc_bin_comm_header_size], len));
				if (crc != *(unsigned int*)&ac_recv_dat_buffer[nvc_bin_comm_header_size + len])
				{
			//		printf("%d\n",6);
					abort_recv = true;
					break;
				}
				*p_len = len;
				memcpy(p_dat, &ac_recv_dat_buffer[nvc_bin_comm_header_size], *p_len);
				en_rd_done = true;
				abort_recv = true;
			//	printf("%d\n",7);
				break;
			}
		}
		else
		{
			*p_len = 0;
			en_rd_done = true;
			abort_recv = true;
			//printf("%d\n",8);
			break;
		}
	} while (0);

	if (!en_rd_done)
	{
		//printf("%d\n",9);
#ifdef LOG_PRINTF
		printf("nvc_tcp_r_with_binary comm error[timeout]");
#endif
	}
	//printf("%d\n",10);
	return en_rd_done;
}

int nvc_access(
	unsigned char srv,
	unsigned char device_index,
	unsigned char oc_index,
	unsigned char oc,
	unsigned char dc,
	unsigned char rc,
	unsigned int reg_data_address,
	void *p_data,
	unsigned short reg_data_len,
	unsigned short *ack_data_len,
	unsigned char *err)
{
	int errcode = 0;
	access_lock();
	do
	{
		int send_dat_pkt_size = nvc_bin_comm_header_size;
		unsigned int *p_data_crc = nullptr;
		unsigned char ac_temp_buf[4096];
		nvc_bin_comm_header *p_header = (nvc_bin_comm_header *)ac_temp_buf;
		if (reg_data_len > 2560)
		{
			errcode = 0x401;
			break;
		}
		memset(ac_temp_buf, 0, sizeof(ac_temp_buf));
		p_header->pre = 0xBB;
		p_header->srv = srv;
		p_header->device_index = device_index;
		p_header->oc_index = oc_index;
		p_header->oc = oc;
		p_header->dc = dc;
		p_header->rc = rc;
		p_header->reg_data_address = hton_l(reg_data_address);
		p_header->reg_data_len = hton_s(reg_data_len);
		p_header->option = 0;
		p_header->checkval = calc_chksum_b(p_header, nvc_bin_comm_header_size - 1);

		if (srv_is_wd(srv) || srv_is_endata(srv))
		{
			memcpy(ac_temp_buf + nvc_bin_comm_header_size, p_data, reg_data_len);
			send_dat_pkt_size += (reg_data_len);

			p_data_crc = (unsigned int *)(ac_temp_buf + send_dat_pkt_size);
			*p_data_crc = hton_l(calc_crc32(ac_temp_buf + nvc_bin_comm_header_size, reg_data_len));

			send_dat_pkt_size += 4;
		}

		unsigned char ac_cdm_header_data[usb_interrupt_endpoint_compatibility_size];
		memset(&ac_cdm_header_data, 0, sizeof(ac_cdm_header_data));
		
		nvc_cdm_header *p_cmd_header = (nvc_cdm_header*)ac_cdm_header_data;
		make_cmd_header(p_cmd_header, nvc_comm_data_format_with_binary, ac_temp_buf, send_dat_pkt_size);
		
		bool en_iodone = mc_usb_interrupt_endpoint_w(ac_cdm_header_data, usb_interrupt_endpoint_compatibility_size);
		if (!en_iodone)
		{
			errcode = -1;
			break;
		}
				
		en_iodone = mc_usb_bulk_endpoint_w(ac_temp_buf, send_dat_pkt_size); // 写入数据
		if (!en_iodone)
		{
			errcode = -2;
			break;
		}

		en_iodone = mc_usb_interrupt_endpoint_r(ac_cdm_header_data, usb_interrupt_endpoint_compatibility_size);
		if (!en_iodone)
		{
			errcode = -3;
			break;
		}
		if (p_cmd_header->headercheck != calc_chksum_b(p_cmd_header, nvc_talk_header_size - 1))
		{
			errcode = 0x100;
			break;
		}
		if (p_cmd_header->commcode & 0x0f)
		{
			if (err)
			{
				*err = ((p_cmd_header->commcode & 0x0f) | 0xf0);
			}
			else
			{
				errcode = ((p_cmd_header->commcode & 0x0f) | 0xf0);
#ifdef LOG_PRINTF
				printf("nvc_access: talkheader err %x \n", (p_cmd_header->commcode & 0x0f));
#endif // LOG_PRINTF
			}
			break;
		}

		unsigned short recv_dat_pkt_size = hton_s(p_cmd_header->datalen);
		if (!srv_is_wd(srv) || (srv_is_wd(srv) && srv_is_ack_wd(srv))) // 读取数据或者写应答
		{
			recv_dat_pkt_size = hton_s(p_cmd_header->datalen);
			if (recv_dat_pkt_size > 0 && nvc_comm_code_err(p_cmd_header->commcode) == 0)
			{
				unsigned char ucerr = 0;
				unsigned char * p_err = &ucerr;
				if (err)
				{
					p_err = err;
				}
				if (!nvc_usb_r_with_binary(ac_temp_buf, &recv_dat_pkt_size, p_err))
				{
					printf("nvc_usb_r_with_binary error\n");
					errcode = -3;
					break;
				}
				if (!err)
				{
					errcode = ucerr;
				}
			}
			else
			{
				errcode = 0x103; // 
				break;
			}

			if (ack_data_len)
			{
				if (*ack_data_len >= recv_dat_pkt_size)
				{
					*ack_data_len = (unsigned short)recv_dat_pkt_size;
					memcpy(p_data, ac_temp_buf, recv_dat_pkt_size);
				}
				else
				{
					*ack_data_len = (unsigned short)recv_dat_pkt_size;
					errcode = 0x402; // 数据缓存过小
					break;
				}
			}
			else
			{
				if (!srv_is_wd(srv))  // 读数据
				{
					if (reg_data_len >= recv_dat_pkt_size)
					{
						memcpy(p_data, ac_temp_buf, reg_data_len);
					}
					else
					{
						errcode = 0x403; // 数据缓存过小
						break;
					}
				}
			}
		}
		else
		{
			if (ack_data_len)
			{
				*ack_data_len = (unsigned short)recv_dat_pkt_size;
			}
		}
	} while (0);
	access_unloack();
#ifdef LOG_PRINTF
	if ((err && *err) || errcode)
	{
		printf("usb nvc_access comm error[errcode>%d err>%x]\n",errcode, err);
		/*
		printf("usb nvc_access comm error[errcode>%d-err>%d];paras:[srv>%x][device>%x][oc_index>%x][oc>%x][dc>%x][rc>%x][address>%x][len>%d] \n"
		,errcode
		,*err
		,srv,
		device_index,
		oc_index,
		oc,
		dc,
		rc,
		reg_data_address,
		reg_data_len);*/
	}
#endif
	return errcode;
}

