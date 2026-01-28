
#define MSG_QUE_KEY_ID 28015 
#define VENDOR_ID 0x0471// 0x0471
#define PRODUCT_ID 0x2387 //0x2387
#include "stdafx.h"
#include "libusb.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/msg.h>
#include <math.h>
#include "inc/ltcp2_def.h"
#include "nvc_dev_comm.h"
#include <pthread.h>
#include "nvc_usb_access.h"
#include "inc/commonutils.h"
#include "mc_utils.h"
#include <unistd.h>
#include <fcntl.h>
#include "msg_que.h"
#include "detection.h"
#include "sockets.h"
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h> 
#include "lightsensor.h"
#include "serial.h"
#include "auth_crypt.h"
#include "msg_udp.h"
#include "nvc_ins_service.h"
#include "ntp.h"
#include "sqlite3.h"
#include "sqliteComm.h"
#include "smartModule.h"
#include "get_ntp_info.h"

#define PERM S_IRUSR|S_IWUSR
#define PRINT_BINARY(val, bits) do {         \
		for (int i = bits - 1; i >= 0; i--) {	 \
			printf("%c", ((val) >> i) & 1 ? '1' : '0'); \
		}										 \
		printf("\\n");							 \
	} while(0)
#define GPIO_NUM 98
#define GPIO_PATH "/sys/class/gpio/gpio98/value"
#define EXPORT_PATH "/sys/class/gpio/export"
#define DIRECTION_PATH "/sys/class/gpio/gpio98/direction"
	
#define SHM_SIZE 23004
#define SHM_KEY  55668
	int HadReceive=0;
	unsigned char *share_memery_addr;
	int shmid; 
	extern void* socketReadData(void*);
	extern int	 udp_init(int, void(*)(const void*,size_t,int,void*), void*);
	extern void* initudp(void* arg);
	extern void  init_server(void);
	extern void* sensor_polling_task(void*);
	extern int BOX_ROWS;
	extern int BOX_COLS;
	int isBusyNow=0;
	int msgid=-1;
	int verbose = 0;
	libusb_device_handle *handle;
	// 导出 GPIO 并设置方向
	int setup_gpio()
	{
		int fd;
		char buffer[8];
		FILE *fp = fopen("/sys/class/gpio/export", "w");
		if (fp == NULL) {
				perror("Cannot open /sys/class/gpio/export");
				return -1;
		}
		fprintf(fp, "%d", GPIO_NUM);
		fclose(fp);
		//等待文件生成
		usleep(100000);
		char path[64];
		snprintf(path, sizeof(path), "/sys/class/gpio/gpio%d/direction", GPIO_NUM);
		fp = fopen(path, "w");
		if (fp == NULL) {
			perror("Cannot open direction file");
			return -1;
		}
		fprintf(fp, "%s", "in");
		fclose(fp);
		return 0;
	}
	void* monitor_button_and_reboot(void*)
	{
		int fd;
		char value_str[3];
		time_t press_start = 0;
	
		// 配置 GPIO
		if (setup_gpio() < 0) {
			fprintf(stderr, "GPIO setup failed\n");
			return 0;
		}
	
		// 打开 value 文件
		fd = open(GPIO_PATH, O_RDONLY);
		if (fd < 0) {
			perror("Failed to open gpio value");
			return 0;
		}
	
		while (1) {
			lseek(fd, 0, SEEK_SET);
			if (read(fd, value_str, sizeof(value_str)) < 0) {
				perror("Failed to read gpio value");
				break;
			}
			// GPIO 低电平（0）表示按下（视具体硬件逻辑而定）
			if (value_str[0] == '0') {
				if (press_start == 0) {
					press_start = time(NULL);
				} else if (time(NULL) - press_start >= 6) {
					printf("Button held for >= 6 seconds, rebooting...\n");
					close(fd);
					system("/home/default_config/factory.sh");
					 usleep(20000 * 1000);
					system("reboot");
					break;
				}
			} else {
				// 松开时，重置计时
				//printf("Button up, reset counter...\n");
				press_start = 0;
			}
			usleep(100 * 1000); // 100 ms 轮询
		}
	
		close(fd);
		return 0;
	}
	static void print_endpoint_comp(const struct libusb_ss_endpoint_companion_descriptor *ep_comp)
	{
		printf("USB 3.0 Endpoint Companion:\n");
		printf("bMaxBurst: %u\n", ep_comp->bMaxBurst);
		printf("bmAttributes: %02xh\n", ep_comp->bmAttributes);
		printf("wBytesPerInterval: %u\n", ep_comp->wBytesPerInterval);
	}
	static void print_endpoint(const struct libusb_endpoint_descriptor *endpoint)
	{
		int i, ret;
		printf("Endpoint:\n");
		printf("bEndpointAddress: %02xh\n", endpoint->bEndpointAddress);
		printf("bmAttributes:	  %02xh\n", endpoint->bmAttributes);
		printf("wMaxPacketSize:   %u\n", endpoint->wMaxPacketSize);
		printf("bInterval:		  %u\n", endpoint->bInterval);
		printf("bRefresh:		  %u\n", endpoint->bRefresh);
		printf("bSynchAddress:	  %u\n", endpoint->bSynchAddress);
		printf("extra_length:	  %u\n", endpoint->extra_length);
		for (i = 0; i < endpoint->extra_length;) {
			if (LIBUSB_DT_SS_ENDPOINT_COMPANION == endpoint->extra[i + 1]) {
				struct libusb_ss_endpoint_companion_descriptor *ep_comp;
				ret = libusb_get_ss_endpoint_companion_descriptor(NULL, endpoint, &ep_comp);
				if (LIBUSB_SUCCESS != ret)
					continue;
				print_endpoint_comp(ep_comp);
	
				libusb_free_ss_endpoint_companion_descriptor(ep_comp);
			}
			i += endpoint->extra[i];
		}
	}
	static void print_altsetting(const struct libusb_interface_descriptor *interface)
	{
		uint8_t i;
		printf("Interface:\n");
		printf("bInterfaceNumber:	   %u\n", interface->bInterfaceNumber);
		printf("bAlternateSetting:	   %u\n", interface->bAlternateSetting);
		printf("bNumEndpoints:		   %u\n", interface->bNumEndpoints);
		printf("bInterfaceClass:	   %u\n", interface->bInterfaceClass);
		printf("bInterfaceSubClass:    %u\n", interface->bInterfaceSubClass);
		printf("bInterfaceProtocol:    %u\n", interface->bInterfaceProtocol);
		printf("iInterface: 		   %u\n", interface->iInterface);
		for (i = 0; i < interface->bNumEndpoints; i++)
			print_endpoint(&interface->endpoint[i]);
	}
	
	static void print_2_0_ext_cap(struct libusb_usb_2_0_extension_descriptor *usb_2_0_ext_cap)
	{
		printf("USB 2.0 Extension Capabilities:\n");
		printf("bDevCapabilityType: %u\n", usb_2_0_ext_cap->bDevCapabilityType);
		printf("bmAttributes:		%08xh\n", usb_2_0_ext_cap->bmAttributes);
	}
	
	static void print_ss_usb_cap(struct libusb_ss_usb_device_capability_descriptor *ss_usb_cap)
	{
		printf("USB 3.0 Capabilities:\n");
		printf("bDevCapabilityType:    %u\n", ss_usb_cap->bDevCapabilityType);
		printf("bmAttributes:		   %02xh\n", ss_usb_cap->bmAttributes);
		printf("wSpeedSupported:	   %u\n", ss_usb_cap->wSpeedSupported);
		printf("bFunctionalitySupport: %u\n", ss_usb_cap->bFunctionalitySupport);
		printf("bU1devExitLat:		   %u\n", ss_usb_cap->bU1DevExitLat);
		printf("bU2devExitLat:		   %u\n", ss_usb_cap->bU2DevExitLat);
	}
	static void print_interface(const struct libusb_interface *interface)
	{
		int i;
		for (i = 0; i < interface->num_altsetting; i++)
			print_altsetting(&interface->altsetting[i]);
	}
	static void print_bos(libusb_device_handle *handle)
	{
		struct libusb_bos_descriptor *bos;
		uint8_t i;
		int ret;
	
		ret = libusb_get_bos_descriptor(handle, &bos);
		if (ret < 0)
			return;
		printf("Binary Object Store (BOS):\n");
		printf("wTotalLength:  %u\n", bos->wTotalLength);
		printf("bNumDeviceCaps:  %u\n", bos->bNumDeviceCaps);
		for (i = 0; i < bos->bNumDeviceCaps; i++) {
			struct libusb_bos_dev_capability_descriptor *dev_cap = bos->dev_capability[i];
	
			if (dev_cap->bDevCapabilityType == LIBUSB_BT_USB_2_0_EXTENSION) {
				struct libusb_usb_2_0_extension_descriptor *usb_2_0_extension;
	
				ret = libusb_get_usb_2_0_extension_descriptor(NULL, dev_cap, &usb_2_0_extension);
				if (ret < 0)
					return;
	
				print_2_0_ext_cap(usb_2_0_extension);
				libusb_free_usb_2_0_extension_descriptor(usb_2_0_extension);
			} else if (dev_cap->bDevCapabilityType == LIBUSB_BT_SS_USB_DEVICE_CAPABILITY) {
				struct libusb_ss_usb_device_capability_descriptor *ss_dev_cap;
	
				ret = libusb_get_ss_usb_device_capability_descriptor(NULL, dev_cap, &ss_dev_cap);
				if (ret < 0)
					return;
	
				print_ss_usb_cap(ss_dev_cap);
				libusb_free_ss_usb_device_capability_descriptor(ss_dev_cap);
			}
		}
	
		libusb_free_bos_descriptor(bos);
	}
	static void print_configuration(struct libusb_config_descriptor *config)
	{
		uint8_t i;
		printf("Configuration:\n");
		printf("wTotalLength:		   %u\n", config->wTotalLength);
		printf("bNumInterfaces: 	   %u\n", config->bNumInterfaces);
		printf("bConfigurationValue:   %u\n", config->bConfigurationValue);
		printf("iConfiguration: 	   %u\n", config->iConfiguration);
		printf("bmAttributes:		   %02xh\n", config->bmAttributes);
		printf("MaxPower:			   %u\n", config->MaxPower);
		for (i = 0; i < config->bNumInterfaces; i++)
			print_interface(&config->interface[i]);
	}
	
	static void print_devs(libusb_device **devs)
	{
		unsigned char string[256];
		libusb_device *dev;
		
		int i = 0, j = 0;
		int index=0;
		int ret=0;
		uint8_t path[8]; 
		const char *speed;
		while ((dev = devs[index++]) != NULL) {
			struct libusb_device_descriptor desc;
			int r = libusb_get_device_descriptor(dev, &desc);
			if (r < 0) {
				fprintf(stderr, "failed to get device descriptor");
				return;
			}
			switch (libusb_get_device_speed(dev)) {
				case LIBUSB_SPEED_LOW:			speed = "1.5M"; break;
				case LIBUSB_SPEED_FULL: 		speed = "12M"; break;
				case LIBUSB_SPEED_HIGH: 		speed = "480M"; break;
				case LIBUSB_SPEED_SUPER:		speed = "5G"; break;
				case LIBUSB_SPEED_SUPER_PLUS:	speed = "10G"; break;
				default: speed = "Unknown";
			}
			if(desc.idVendor !=VENDOR_ID && desc.idProduct != PRODUCT_ID)
			{
				continue;
			}			
			printf("Dev [%d](bus %u, device %u): %04X - %04X speed: %s\n",index,
			libusb_get_bus_number(dev), libusb_get_device_address(dev),
			desc.idVendor, desc.idProduct, speed);
			r = libusb_get_port_numbers(dev, path, sizeof(path));
			if (r > 0) {
				printf(" path: %d", path[0]);
				for (j = 1; j < r; j++){
					printf(".%d", path[j]);
				}			
				if(libusb_open(dev, &handle)==LIBUSB_SUCCESS)
				{
					printf("libusb_openning success\n");
				}			
				printf("libusb_kernel_driver_active,%d\n",libusb_kernel_driver_active(handle, 0));
				//libusb_claim_interface(handle, 0);
				int iface=0;
				libusb_set_auto_detach_kernel_driver(handle, 1);
				for (iface = 0; iface < 4; iface++)
				{
					int ret = libusb_kernel_driver_active(handle, iface);
					printf("\nKernel driver attached for interface %d: %d\n", iface, ret);
					printf("\nClaiming interface %d...\n", iface);
					r = libusb_claim_interface(handle, iface);
					if (r != LIBUSB_SUCCESS) {
					}
				}
				if (handle) {
					if (desc.iManufacturer) {
						ret = libusb_get_string_descriptor_ascii(handle, desc.iManufacturer, string, sizeof(string));
						if (ret > 0)
							printf("Manufacturer: %s\n", (char *)string);
					}
					if (desc.iProduct) {
						ret = libusb_get_string_descriptor_ascii(handle, desc.iProduct, string, sizeof(string));
						if (ret > 0)
							printf("Product:  %s\n", (char *)string);
					}
					if (desc.idProduct) {
						ret = libusb_get_string_descriptor_ascii(handle, desc.idVendor, string, sizeof(string));
						if (ret > 0)
							printf("idVendor:  %s\n", (char *)string);
					}
					if (desc.iSerialNumber && verbose) {
						ret = libusb_get_string_descriptor_ascii(handle, desc.iSerialNumber, string, sizeof(string));
						if (ret > 0)
							printf("Serial Number:	%s\n", (char *)string);
					}
					/*if (verbose) {
						for (i = 0; i < desc.bNumConfigurations; i++) {
							struct libusb_config_descriptor *config;
	
							ret = libusb_get_config_descriptor(dev, i, &config);
							if (LIBUSB_SUCCESS != ret) {
								printf("Couldn't retrieve descriptors\n");
								continue;
							}
							printf("config\n");
							print_configuration(config);
							libusb_free_config_descriptor(config);
						}
						if (handle && desc.bcdUSB >= 0x0201)
							print_bos(handle);
					}	*/		
				//	libusb_close(handle);
				}else{
					printf("open failed\n");
				}	
				}else{		
				printf("\n");//0951 1666
				continue;
			}
		}
	}
	
	//interrupt  ? 	? ?
	void *interrupt_rev_thread(void *arg)
	{
		int i=0;
		int size;
		int rec;  
		int save_bytes;
		unsigned char rev_buf[64*5];
		printf("interrupt_rev_thread started.\n");	
		while(1)
		{		
			memset(rev_buf, 0, 64);
			rec = libusb_interrupt_transfer(handle, 0x81, rev_buf, 64, &size, 0);  
			if(rec == 0) 
			{  
				printf("\ninterrupt ep rev sucess, length: %d bytes. \n", size);
			}
			else
			{
				printf("interrupt ep rev faild, err: %s\n", libusb_error_name(rec));
			}
		}	 
	}
	vcs_connect_topology vcsconns;
	//	  bulk ??	  
	int bulk_send(unsigned char *buf, int num)
	{
	
		int size;
		int rec; 
	  //  g_send_flag = 1;
		rec = libusb_bulk_transfer(handle, 0x02, buf, num, &size, 1000);  
		if(rec == 0) {
			printf("bulk send sucess,length: %d bytes\n", size);
		}
		else{
			printf("bulk send faild, err: %s\n", libusb_error_name(rec));
		}
	
		return 0;	
		
	}
	void hex2str1(char *dest, unsigned char *src, ushort nLen)
	{
		int i;
		for (i=0; i<nLen; i++)
		{
			sprintf(dest+5*i, "0x%02x ",src[i]);	//string
		}
		dest[nLen*5] = '\0';
	}
	struct __attribute__((aligned(1),packed))  test_data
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
	};
	int set_bright(int bright)
	{
		if(bright == 0)
		{
			
		}
		//printf("FPGA set_brightv1:%d\n", bright);
		bright=(int)floor(bright * 128)/255;
		unsigned char ac_data[4];
		unsigned int _port = vcm_port_broadcast_address;// ?	 ? 	
		unsigned int _vcs = fcard_broadcast_address;// ?	 ? 
		unsigned int _vcs_io_address = make_vcs_io_address(io_type_reg, fpga_sys_reg_with_brightness);
		
		ac_data[0] = 0;
		ac_data[1] = bright; // B	  100%
		ac_data[2] = bright; // G	  50%
		ac_data[3] = bright; // R	  25%	
		int errcode = vcs_dat_w(_port, _vcs, _vcs_io_address, ac_data, 1, vcs_fpga_type,0); // д	   
	}
	int get_bright()
	{
		unsigned char ac_data[4];
		unsigned int _port = vcm_port_broadcast_address;// ?	 ? 	
		unsigned int _vcs = fcard_broadcast_address;// ?	 ? 
		unsigned int _vcs_io_address = make_vcs_io_address(io_type_reg, fpga_sys_reg_with_brightness);		
		unsigned int port_idx=0,errcode;
		errcode = vcs_dat_r(0, 0, _vcs_io_address, ac_data, 1, vcs_fpga_type);
		printf("receive card : %d , result: %d ", 0, errcode);
		if (errcode != 0)
		{
			printf("vcs_dat_r error \n");
		}
		printf("data: %.2X B: %.2X G: %.2X R: %.2X\n", ac_data[0], ac_data[1], ac_data[2], ac_data[3]);
		return 0;
		for (port_idx = 0; port_idx < vcsconns.get_valid_vcm_port_cnt();port_idx ++) // 	 ?  ? 	  
		{
			vcs_connect_topology_with_port *p_port = &vcsconns.arr_vcscnt_with_valid_port[port_idx];
			if (p_port->get_fcard_cnt() > 0) // fpga	?	   
			{
				//	 ?   ?	 
				printf("F Card bright : S:%d:P:%d:H:%d:A:%d , receive card count\n", p_port->slot, p_port->vcm_port, p_port->hub, p_port->hub_port, p_port->get_fcard_cnt());
				for (int vcsidx = 0; vcsidx <p_port->get_fcard_cnt();vcsidx ++)
				{
					_vcs = vcsidx;
					errcode = vcs_dat_r(0, 0, _vcs_io_address, ac_data, 1, vcs_fpga_type);
					printf("receive card : %d , result: %d ", vcsidx, errcode);
					if (errcode != 0)
					{
						printf("vcs_dat_r error \n");
						break;
					}
					printf("data: %.2X B: %.2X G: %.2X R: %.2X\n", ac_data[0], ac_data[1], ac_data[2], ac_data[3]);
				}
			}
		}
	}
	int  my_strncpy(char* dest, const char* src, size_t n)
	{	
		int i = 0;
		for (i = 0;(src[i] != '\0' && i < n); i++)
		{
			dest[i] = src[i];
		}
		dest[i] = '\0';
		return 0;
	}
	int xMultitags(char* tags)
	{//[gn], [gn,x,y], [gn,x,y,cccc]
		int i = 0, k = 0;
		int startIndex = 0;
		bool start = false;
		bool end = false;
		int pcnt = 0;
		int image_nb = -1;
		int px = 0;
		int py = 0;
		int tt = 0;
		char temp[30];
		int len = 0;
		len=strlen(tags);
		for (i = 0; i < len; i++)
		{
			if (tags[i] == '[' && len > (i + 3) && tags[i + 1] == 'g')
			{
				start = true;
				startIndex = i + 2;
				i = startIndex;
				pcnt = 0;
				if (tags[i] >= 0x30 && tags[i] <= 0x39)
				{
					for (k = i; k < len; k++) {
						if (tags[k] == ',' || tags[k] == ']')
						{
							tt = k - startIndex;						
							my_strncpy(temp, &tags[startIndex], k - startIndex);						
							if (pcnt == 0)
							{
								printf("nb=%d ",atoi(temp));
							}
							else if (pcnt == 1)
							{
								printf("point x= %d ", atoi(temp));
							}
							else if (pcnt == 2)
							{
								printf("point y= %d ", atoi(temp));
							}
							else if (pcnt ==3)
							{
								printf("CCCC= %d ", atol(temp));
							}
							pcnt++;
							i = k+1;
							startIndex = k+1;
						}
						else if (tags[k] < 0x30 || tags[k] > 0x39) {
							if (pcnt == 3)
							{
								if ((tags[k] > 0x40 && tags[k] < 0x47) || (tags[k] > 0x60 && tags[k] < 0x67)) {
									continue;
								}
							}
							printf("error:tags error in [%d]\n",k);
							return -1;
						}
					}
				}
				else {
					printf("error:tags error in [%d]\n", i);
					return -1;
				}
			}
		}
	}
	
	void getCheckPixels()
	{
		isBusyNow=1;
		unsigned char buffer[3456];// box size;
		unsigned int _port = vcm_port_broadcast_address;//
		unsigned int _vcs = fcard_broadcast_address;//
		unsigned int _vcs_io_address =make_vcs_io_address(io_type_srm, 0x30400);
		int errcode = vcs_dat_r(0,0,_vcs_io_address,buffer,864,vcs_fpga_type);
		if (errcode != 0)
		{
			printf("getCheckPixelsError [vcs_dat_r error]\n");
			char test[10];
			sndMsgQue(msgid,GET_DETECTION_DATA, test, 10);
		}
		
	//	char dts[2048];
	/*	int bads=0;
		for(errcode=0;errcode<864;errcode++)
		{//调试打印
			if(buffer[errcode]!=0)
			{
				bads++;
				printf("[%.2x],",buffer[errcode]);
			}else{
				printf("0x%.2x,",buffer[errcode]);
			}
			if((errcode+1)%16==0)
			{
				printf("\n");
			}
		}
		printf("getCheckPixelsOk[%d]\n",bads);*/
		checkBox(buffer,0);
		
		isBusyNow=0;
		return;
	}
	
	unsigned char buf_tty[128];
	unsigned char buf_temp[128];
	int isStart=0;
	char rec[1];
	char ask[7]={0x02,0,0,0,0,0,3};
	unsigned char endf[]={0xA5,0x01,0xFF,0xFF,0x01,0x00,0x74,0x18,0xFF,0xFC,0xFF,0xFF};
	unsigned int mindex=0,start=0,end=0,idx=0;
	void* function_card_read(void*)
	{	
		int len_tty=0,datalenth=0;
		mindex=0;
		WriteComPort(endf,12);
		while(1)
		{
			len_tty = ReadComPort(rec, 1);				
			if (len_tty >= 1) { 
				printf("data:%x \n",rec[0]);
				if(rec[0]==0x02)
				{
					mindex=0;
					ask[0]=0x02;
					buf_temp[mindex++]=rec[0];	  
				}else if(rec[0]==0x03)
				{
					buf_temp[mindex++]=rec[0];
					buf_temp[mindex]='\0';
					end=mindex;
					isStart=0;
					for(idx=3;idx<=end-4;idx++)
					{
						buf_tty[isStart++]= buf_temp[idx];
					}				
				}else{
					buf_temp[mindex++]=rec[0];
				}		
			}
			usleep(1 * 10);  
		}
	}
	char* LASSY_SN;//贴箱子上
	char* LASSY_KEY;//密码信封
	void convert_to_8byte_string(unsigned int value, char *output) {
		// 使用十六进制表示，并以零填充至8字节
		snprintf(output, 9, "%08x", value);  // 转换为 8 字符十六进制字符串
	}
	// 函数：查找并提取包含指定关键字的行
	void extract_line_by_keyword(const char *filename, const char *keyword) {
		FILE *file = fopen(filename, "r");	// 打开文件以只读模式
		if (file == NULL) {
			perror("Failed to open file");
			exit(EXIT_FAILURE);
		}
		char line[128];  // 用于存储每一行的缓冲区
		// 按行读取文件
		while (fgets(line, sizeof(line), file)) {
			// 如果行中包含关键字，则提取并打印该行
			if (strstr(line, keyword)){ 		   
				char *colon_pos = strchr(line, ':');
				if (colon_pos) {
					colon_pos++;  // 跳过冒号
					while (*colon_pos == ' ' || *colon_pos == '\t') colon_pos++;  // 跳过空格或制表符
				 //   printf("Found %s with value:%s\n", keyword, colon_pos);  // 打印冒号后面的值	
					strcpy(line, colon_pos);
				}
				break;
			}
		}
		fclose(file);  // 关闭文件
		unsigned int hash_value = mHash(&line[0]);
		convert_to_8byte_string(hash_value,&line[8]);
		LASSY_SN = (char *)malloc(24 * sizeof(char));	
		memcpy(LASSY_SN, &line[0], 16 + 1);
		LASSY_SN[16]='\0';
		//printf("hash_SN:%s bit:%08x\n",LASSY_SN,hash_value);
	}
	void get_cpu_info()
	{
		extract_line_by_keyword("/sys/class/sunxi_info/sys_info", "sunxi_serial");	
		return;
	}

int main(int argc, char* argv[])
{	
	
//	get_cpu_info();
//	LASSY_KEY = (char *)malloc(256 * sizeof(char));
//	generate_authorization_string(LASSY_SN,LASSY_KEY);	
	//printf("LASSY_KEY:%s\n",LASSY_KEY);
	//verify_authorization_string(LASSY_SN,"JRmuIj8g$WhfrhpE8!5C7tFs9r2F2083");
	initialize();
	int shmid = shmget(55668, 1024, IPC_CREAT | 0666);
    if (shmid == -1) {
        perror("shmget");
        return 1;
    }
    share_memery_addr = (unsigned char *)shmat(shmid, NULL, 0);
    if (share_memery_addr == (unsigned char *)-1) {
        perror("shmat");
    }
	sqlite3* dataPtr;
	char *errmsg;
	char *NTPIP1,*NTPIP2;
	NTPIP1 = (char *)malloc(24 * sizeof(char));
	NTPIP2 = (char *)malloc(24 * sizeof(char));
	int dbs;
	int databaseRst=sqlite3_open("/home/key2val.db",&dataPtr);
	getStrKeyDb(dataPtr,"NTPIP1",NTPIP1);	
	getStrKeyDb(dataPtr,"NTPIP2",NTPIP2);		
	set_ntp_conf_server_ip(NTP_CONF_PATH, NTPIP1, NTPIP2);
	int window_height = getIntKeyDb(dataPtr,"vmsSignHeightPixels");
	int window_width =  getIntKeyDb(dataPtr,"vmsSignWidthPixels");
	int mode=getIntKeyDb(dataPtr,"dmsIllumControl");
	set_bright_mode(mode);
	if (databaseRst == SQLITE_OK)
	{
		sqlite3_close(dataPtr);
	}
	BOX_ROWS=window_height/8;
	BOX_COLS=window_width/16;
	char send_buf[10];  
	unsigned char read_module_buf[]={0xA5,0x00,0x00,0x01,0x02,0x00,0xA0,0x74,0xFF,0xFC,0xFF,0xFF }; 
	char rcvBuff[256]={0};
	libusb_device **devs;
	libusb_context *ctx = NULL;
	pthread_t rev_thread_id,server_thread_id,sensor_thread_id,rs485_thread_id,user_btn_server,ntp_info_thread_id;
	int r;	
	int ret=pthread_create(&server_thread_id,NULL,init_server,NULL);
	pthread_create(&rev_thread_id,NULL,initudp,NULL);
	OpenComPort(1,9600, 8, "1", 'N');
	ret=pthread_create(&rs485_thread_id,NULL,function_card_read,NULL);
	//////////////
	ret=pthread_create(&user_btn_server,NULL,monitor_button_and_reboot,NULL);
	ret=pthread_create(&ntp_info_thread_id,NULL,get_ntp_info_task,NULL);
	/////////////
	r = libusb_init(NULL);	
	handle = libusb_open_device_with_vid_pid(NULL, 0x0471, 0x2378);
	if(handle == NULL){
		HadReceive=0;
		printf("can not find mooncell %d\n",handle);
		//瑕佽Е鍙慛TCIP绯荤粺閿欒銆傚彂閫佸崱閫氫俊杩欏潡锛?	}else{
	
	}	
	memset(&vcsconns, 0, sizeof(vcs_connect_topology));
	if (handle != NULL && probe_vcs_connect_cnt(&vcsconns) == 0)
	{
		printf("Ethernet port count: %d\n", vcsconns.get_valid_vcm_port_cnt());
		if(vcsconns.get_allcard_cnt()>0)
		{
			HadReceive=1;
			pthread_create(&sensor_thread_id,NULL,sensor_polling_task,NULL);
		}
		printf("Received card count: %d\n", vcsconns.get_allcard_cnt());
		printf("T6 card: %d\n", vcsconns.get_tcard_cnt());
		printf("Multi function card: %d\n", vcsconns.get_mcard_cnt());
		printf("Fpga card: %d\n", vcsconns.get_fcard_cnt());			
	}
	else{
			//logs.write("");
	}	
	
	
	//*************************************
	char *buffer;
	long filesize=0;
	if(HadReceive==1)
	{
		FILE *fp = fopen("test.ins", "rb");
		if (!fp) {
			perror("fopen");
		//	return 1;
		}else{
			fseek(fp, 0, SEEK_END);
			filesize = ftell(fp);
			rewind(fp);
			buffer = (char *)malloc(filesize);
			if (!buffer) {
				perror("malloc");
				fclose(fp);
			}
			size_t read_size = fread(buffer, 1, filesize, fp);
			if (read_size != filesize) {
				perror("fread");
				free(buffer);
				fclose(fp);
			}
			printf("debug:%d\n", 1);
			//do_ins_params(0xf,buffer,filesize,false);
			//do_ins_params(0xf,buffer,filesize,true);
			printf("debug:%d\n", 2);		
			fclose(fp);
		}
	}
	unsigned short box_w=0;
	unsigned short box_h=0;
	unsigned int _port = 0;//vcm_port_broadcast_address;//
	unsigned char _vcs = 0;//fcard_broadcast_address;//
	vcs_get_size(0,0,vcs_fpga_type,&box_w,&box_h);
	printf("Fpga card size:[ %d x %d]\n", box_w,box_h);	
	unsigned int res = do_check_ins_params(0x09,buffer,filesize);
	printf("res : %d\n",res);
		if (res)
	{
		
		 if (res & (1<<0)) // 绠变綋鍙傛暟閿欒
		 {
			 res |= (1<<1); // 杩藉姞涓奼mma
		 }
		// do_ins_params(res,xxx,xxx);
	}
	free(buffer);
	//*************************************
	int send_length =0; 
	char c;
	int pixelsService=0;
	msgid = creatMsgQue(MSG_QUE_KEY_ID);	
	printf("**********************************read ntp server %s , %s\n",NTPIP1,NTPIP2);
	start_ntp_timing_task(NTPIP1,NTPIP2);
	int fd;
	char *processed_data =NULL;
    // 鎺ユ敹缂撳啿鍖?    char *processed_data =NULL;
    size_t result_len = 0;
    // 鍒濆鍖?RS-485锛岃缃ā缁処D
    if (rs485_init(&fd) != 0)
    {
        return EXIT_FAILURE;
    }
	while(1)
    {
		if (gainStatusFromRS485(fd, &processed_data, &result_len) == 0)
		{
			printf("smart module");
			for (size_t i = 0; i < result_len; i++)
			{
				printf(" 0x%02X",processed_data[i]);
			}
			printf("\n");
		}
		if(pixelsService>2)
		{
			getCheckPixels();
			pixelsService=0;
		}
		pixelsService++;		
		memset(rcvBuff, 0, sizeof(rcvBuff) );
		if(noBlockRcvMsgQue(msgid, SET_BRIGHT_MSG, rcvBuff, sizeof(rcvBuff)) > 0)
		{
			printf("debug:%d [%d][%d]\n", rcvBuff[0],rcvBuff[1],rcvBuff[2]);			
		}
		if(noBlockRcvMsgQue(msgid, SET_DETECTION_DATA, rcvBuff,256) > 0)
		{	
			printf("RcvMsgQue SET_DETECTION_DATA\n");
			if(isBusyNow==0){
			  // getCheckPixels();
			  // pixelsService=0;
			}	
		}
		sleep(5);
    }
	if(handle != NULL){
		libusb_close(handle);
	}
	  if (msgctl(msgid, IPC_RMID, NULL) == -1) {
        perror("msgctl - IPC_RMID");
    } else {
        printf("finished clean msg_que\n");
    }
	shmdt(share_memery_addr);
	return 0;
}

