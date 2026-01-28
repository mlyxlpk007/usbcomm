/*
 * libwebsockets-test-server - libwebsockets test implementation
 *
 * Written in 2010-2019 by Andy Green <andy@warmcat.com>
 *
 * This file is made available under the Creative Commons CC0 1.0
 * Universal Public Domain Dedication.
 *
 * The person who associated a work with this deed has dedicated
 * the work to the public domain by waiving all of his or her rights
 * to the work worldwide under copyright law, including all related
 * and neighboring rights, to the extent allowed by law. You can copy,
 * modify, distribute and perform the work, even for commercial purposes,
 * all without asking permission.
 *
 * The test apps are intended to be adapted for use in your code, which
 * may be proprietary.	So unlike the library itself, they are licensed
 * Public Domain.
 */
#include <pthread.h>
#include <string.h>
#include <fcntl.h>  
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdbool.h>
#include "ntp.h"
// 判断是否为IP地址
int is_vaild_ip(const char *str) {
    int a,b,c,d;
	char temp[100];
	printf("%s\n",str);
	if((sscanf(str,"%d.%d.%d.%d",&a,&b,&c,&d))!=4)
	{
		return -1;
	}
	sprintf(temp,"%d.%d.%d.%d",a,b,c,d);
	
	if(strcmp(temp,str) != 0)
	{
		return -1;
	}
	printf("start%s\n",temp);
	if(!((a <= 255 && a >= 0)&&(b <= 255 && b >= 0)&&(c <= 255 && c >= 0)))
	{
		return -1;
	}
	printf("end%s\n",temp);
	return 0;
}
int main(int argc, char **argv)
{
//	dictionary  *ini = NULL;
//	ini = iniparser_load(SYS_CFG_INI);
//	char *ntp_ip1= (char *)malloc(20 * sizeof(char));
//	char *ntp_ip2= (char *)malloc(20 * sizeof(char));
//	char *tmp= (char *)malloc(50 * sizeof(char));
//	if(ini == NULL)
  //  {
    /*    fprintf(stderr, "cannot parse file: %s\n", SYS_CFG_INI);
        return -1;
    }
    	tmp = iniparser_getstring(ini, "NTP_IP:NTPIP1", "");
    if(tmp != NULL)
    {
		strcpy(ntp_ip1, tmp);
    }
 	tmp = iniparser_getstring(ini, "NTP_IP:NTPIP2", "");
    if(tmp != NULL)
    {
        strcpy(ntp_ip2, tmp);
    }
 	iniparser_freedict(ini);i*/
	
	start_ntp_timing_task("192.168.2.11","192.168.2.11");
	// 将共享内存连接到当前的进程地址空间
	while(1)
	{
		sleep(5);
	}
//	free(ntp_ip1);
//	free(ntp_ip2);
//	free(tmp);
	return 0;
}
