
#ifndef __NVC_COMM_DATA_H__
#define __NVC_COMM_DATA_H__

/*
  通讯数据定义.
*/

#pragma pack(push)
#pragma pack(1) 

enum enum_usb_access_endpoint
{
	enum_usb_access_with_usb_interrupt_endpoint_r = 0 ,
	enum_usb_access_with_usb_interrupt_endpoint_w ,
	enum_usb_access_with_usb_bulk_endpoint_r,
	enum_usb_access_with_usb_bulk_endpoint_w,
};

#define usb_interrupt_endpoint_compatibility_size 16

#pragma pack(pop)

#endif /* __NVC_COMM_DATA_H__. */
