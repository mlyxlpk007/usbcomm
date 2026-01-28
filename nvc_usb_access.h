#ifndef __NVC_USB_ACCESS_H__
#define __NVC_USB_ACCESS_H__

//#define USE_STL_MUTEX_LOCK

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
	unsigned char *err);

bool mc_usb_interrupt_endpoint_w(unsigned char * p_data,unsigned short len);
bool mc_usb_interrupt_endpoint_r(unsigned char * p_data,unsigned short len);
bool mc_usb_bulk_endpoint_w(unsigned char * buf,unsigned short len);
bool mc_usb_bulk_endpoint_r(unsigned char * buf,unsigned short len);
void hex2str(char *dest, unsigned char *src, unsigned short nLen);
#endif
