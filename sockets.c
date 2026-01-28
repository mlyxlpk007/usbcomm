#include <stdio.h>
#include <sys/types.h>          
#include <sys/socket.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include "sockets.h"
struct sockaddr_in  src_addr = {0}; 
int len = sizeof(socklen_t*);	
unsigned char buf[4096] = {0};
unsigned char red_buffer[20240];
static struct timeval tv_timeout;
//control center lan1
int tcp_socket_bing;
int isConnecting=0;
int socket_running=0;
int tcp_socket_clt;
int tcp_socket_rev=0;
int VMSPort = -1;
int OldVMSPort = -1;
int sockfd;
int data_len;
int LENGTH=2048;
struct sockaddr_in src_addr_eth1 = {0};
sem_t sems;
int loop=1;
int dogCunt=0;
pthread_t eth0_thread;	
char send_buffer[1024];
int send_bad_pixels(long number,char *send_data,int datalength)
{
	uint i=0;
	memset((char *)send_buffer, 0,sizeof(send_buffer));
	send_buffer[0] = 0x59;
	send_buffer[1] = 0x48;
	send_buffer[2] = 0x01;                  //地址
	send_buffer[3] = 0x01;                  //地址
	send_buffer[4] = 0x00;          //帧类型
	send_buffer[5] = 0xdf;          //帧类型
	send_buffer[6] = (datalength)/256;    //数据长度
	send_buffer[7] = (datalength)%256;    //数据长度
	for(i=0;i<datalength;i++)
	{
		send_buffer[8+i]=send_data[i];
	}
	//int crc=mECC(send_buffer,datalength+8);
	send_buffer[datalength+8] = 0;
	int var =0;	
	if(tcp_socket_rev>0)
	{
		var=send(tcp_socket_rev,send_buffer,datalength + 9,MSG_NOSIGNAL);
	//	printf("\nsend datalen: %d  result:%d\n",datalength+13,var);
		if(var<0)
		{
			//printf("send fail\n");
			return -1;
		}
		else
		{
		//	printf("result: %d\n",var);
		}
	}else{
	//	printf("send_bad_pixels null\n");
	}
	return (var>0)?0:1;	
}

void* socketReadData(void*)
{		
	static fd_set   fs_read;
	unsigned long sum=0;
	int index=0,ret=0,i=0;
	char * tempmsg;
	while(1)
	{ 		
		usleep(50000);
		if(socket_running==0)
		{			
			continue;
		}
 	    memset((char *)red_buffer, 0,sizeof(red_buffer));
		unsigned int  retval = 0;
		FD_ZERO (&fs_read);//清除文件描述集
		FD_SET (tcp_socket_rev, &fs_read);//将文件描述加入文件描述集
		tv_timeout.tv_sec =20;
		tv_timeout.tv_usec = 0;
		ret = select (tcp_socket_rev + 1, &fs_read, (fd_set *) 0,(fd_set *) 0, &tv_timeout);
		if(ret>1)
		{
			continue;
		}
        if (FD_ISSET(tcp_socket_rev,&fs_read)) {
			sum=0;
			retval = recv(tcp_socket_rev, red_buffer, 2048,MSG_NOSIGNAL);
			if(retval<1)
			{
				sleep(1);
				init_server(NULL);
				//printf("tcp_socket_clt closed:\n");
				sleep(5);
				continue;
			}			
		}
		else {
			sleep(1);
		}
		usleep(1000*1);
	}
}
int inint_client(void)
{     	
	tcp_socket_clt=-1;
    struct timeval timeout={10,0};//3s
    int num;      
	int nSendBuf=1024;	// Counter of received bytes
    char revbuf[LENGTH];               // Receive buffer
    struct sockaddr_in remote_addr;    // Host address information 	
    /*获取嵌套字描述符*/
	int keepalive = 1;
	int keepidle = 60; 
	int keepinterval = 5; 
	int keepcount = 3;
	socket_running=1;
    if ((tcp_socket_clt = socket(AF_INET, SOCK_STREAM, 0)) == -1)
    {
    	//printf("\nAgent ERROR: Failed to obtain Socket Descriptor!\n");
        sleep(1);
        return 0;
    } 
	char illdata[1];	
	char * reomoteIP = (char *)malloc(128);
	//reomoteIP="127.0.0.1";
	reomoteIP="192.168.2.11";
	int PORT=27011;
	setsockopt(tcp_socket_clt,SOL_SOCKET,SO_SNDBUF,(const char*)&nSendBuf,sizeof(int));
    bzero(&remote_addr,sizeof(remote_addr));            // Flush the rest of struct
    remote_addr.sin_family = AF_INET;                   // Protocol Family
    remote_addr.sin_port = htons(PORT);                 // Port number nava 5009
	
    int result = setsockopt(tcp_socket_clt,SOL_SOCKET,SO_RCVTIMEO,(char *)10,sizeof(int));
    if (result < 0)
    {	
      	//printf("\nAgent Socket config\n"); arm-none-linux-gnueabi-gcc -static -o mProxy yProxy.c -lrt -lpthread
    }
con: inet_pton(AF_INET,reomoteIP, &remote_addr.sin_addr); 
   if (connect(tcp_socket_clt, (struct sockaddr *)&remote_addr,sizeof(struct sockaddr)) == -1) 
    {
        //printf ("ERROR: Failed to connect to the server %s:%d !\n",reomoteIP,PORT);
        usleep(1000*1000);
		socket_running=0;
        goto con;
    }  
    else
    { 	
		socket_running=1;
		//printf ("Have connected to the server %s:%d!\n",reomoteIP,PORT); //设置标志，关闭自动连接
    } 	
    return 0;
}
void* init_server(void*)
{
	tcp_socket_bing = socket(AF_INET,SOCK_STREAM,0);	//创建eth1的socket
	if(tcp_socket_bing < 0)
	{
		//printf("create socket fail\n");
		return NULL;
	}
	struct sockaddr_in  local_addr_eth1 = {0};
	struct sockaddr_in socket;
	local_addr_eth1.sin_family  = AF_INET; 
	local_addr_eth1.sin_port	= htons(1333); 
	local_addr_eth1.sin_addr.s_addr = htonl(INADDR_ANY); //绑定本地网口	
	int ret = bind(tcp_socket_bing,(struct sockaddr*)&local_addr_eth1,sizeof(local_addr_eth1));
	if(ret < 0)
	{
	  perror("bind fail:");
	  close(tcp_socket_bing);
	  return NULL;
	}
	//printf("tcp_socket_bing\n");
	listen(tcp_socket_bing, 4);	
 restart:   tcp_socket_rev=accept(tcp_socket_bing,(struct sockaddr*)&socket,(socklen_t* )&len);
	int val=0;
	loop=1;
	while(loop)
	{
		data_len=read(tcp_socket_rev,buf,sizeof(buf));  
		if(data_len>0)
		{			
			memset(buf, 0, sizeof(buf)); 
		}else{
			loop=0;
			sleep(1);
		}		
		usleep(500);
	}
	loop=0;
	close(tcp_socket_rev);
	goto restart;
}