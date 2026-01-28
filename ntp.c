#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/time.h> 
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <endian.h>
#include <stdbool.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <math.h>
#include "ntp.h"
#include "shm_key_value.h"
#include "msg_udp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hiredis.h"
#include <unistd.h>
#include <time.h>

#define VERSION_3           3
#define VERSION_4           4
#define MODE_CLIENT         3
#define MODE_SERVER         4
#define NTP_LI              0
#define NTP_VN              VERSION_4 //VERSION_3   
#define NTP_MODE            MODE_CLIENT
#define NTP_STRATUM         0
#define NTP_POLL            4
#define NTP_PRECISION       -6
#define NTP_HLEN            48
#define NTP_PORT            123
#define NTP_SERVER          "192.168.2.11"
#define TIMEOUT             10
#define BUFSIZE             1500
#define JAN_1970            0x83aa7e80
#define NTP_CONV_FRAC32(x)  (uint64_t) ((x) * ((uint64_t)1<<32))    
#define NTP_REVE_FRAC32(x)  ((double) ((double) (x) / ((uint64_t)1<<32)))   
#define NTP_CONV_FRAC16(x)  (uint32_t) ((x) * ((uint32_t)1<<16))    
#define NTP_REVE_FRAC16(x)  ((double)((double) (x) / ((uint32_t)1<<16)))    
#define USEC2FRAC(x)        ((uint32_t) NTP_CONV_FRAC32( (x) / 1000000.0 )) 
#define FRAC2USEC(x)        ((uint32_t) NTP_REVE_FRAC32( (x) * 1000000.0 )) 
#define NTP_LFIXED2DOUBLE(x)    ((double) ( ntohl(((struct l_fixedpt *) (x))->intpart) - JAN_1970 + FRAC2USEC(ntohl(((struct l_fixedpt *) (x))->fracpart)) / 1000000.0 ))   

#define REF_NAME "ntp.client.dp"
#define QUEUE_SIZE 8  // 环形队列的固定长度

#define MAX_VAL_LEN 64
char g_front_val[MAX_VAL_LEN] = {0};
char g_back_val[MAX_VAL_LEN] = {0};
/**
 * 环形队列结构体
 */
typedef struct {
    double offsets[QUEUE_SIZE];  // 存储offset值的数组
    int head;                    // 队列头指针（最旧的元素）
    int count;                   // 当前队列中的元素数量
} OffsetRingQueue;
OffsetRingQueue NTPqueue;
ShmKeyValue shm_key_value;
char *g_ntp_ip1 = "";
char *g_ntp_ip2 = "";
pthread_t ntp_thread;
ntp_info_t ntp_info;
struct s_fixedpt 
{
    uint16_t    intpart;
    uint16_t    fracpart;
};

struct l_fixedpt 
{
    uint32_t    intpart;
    uint32_t    fracpart;
};

struct ntphdr 
{
#if __BYTE_ORDER == __BID_ENDIAN
    unsigned int    ntp_li:2;
    unsigned int    ntp_vn:3;
    unsigned int    ntp_mode:3;
#endif
#if __BYTE_ORDER == __LITTLE_ENDIAN
    unsigned int    ntp_mode:3;
    unsigned int    ntp_vn:3;
    unsigned int    ntp_li:2;
#endif
    uint8_t         ntp_stratum;
    uint8_t         ntp_poll;
    int8_t          ntp_precision;
    struct s_fixedpt    ntp_rtdelay;
    struct s_fixedpt    ntp_rtdispersion;
    uint32_t            ntp_refid;
    struct l_fixedpt    ntp_refts;
    struct l_fixedpt    ntp_orits;
    struct l_fixedpt    ntp_recvts;
    struct l_fixedpt    ntp_transts;
};

/**
 * 初始化环形队列
 * 
 * @param queue 指向队列结构体的指针
 */
void initQueue(OffsetRingQueue *queue) {
    if (queue == NULL) return;
    
    queue->head = 0;
    queue->count = 0;
    
    // 初始化所有元素为0
    for (int i = 0; i < QUEUE_SIZE; i++) {
        queue->offsets[i] = 0.0;
    }
}

/**
 * 将新的offset值存入队列（替换最旧的值）
 * 
 * @param queue 指向队列结构体的指针
 * @param offset 新的offset值
 * @return 操作是否成功
 */
bool pushOffset(OffsetRingQueue *queue, double offset) {
    if (queue == NULL) return false;
    
    // 计算新元素应该插入的位置
    int insertPos;
    
    if (queue->count < QUEUE_SIZE) {
        // 队列未满，直接在末尾添加
        insertPos = (queue->head + queue->count) % QUEUE_SIZE;
        queue->count++;
    } else {
        // 队列已满，替换最旧的元素，并移动head指针
        insertPos = queue->head;
        queue->head = (queue->head + 1) % QUEUE_SIZE;
    }
    
    // 存入新值
    queue->offsets[insertPos] = offset;
    
    return true;
}

/**
 * 计算队列中所有offset的均方根(RMS)
 * 
 * 注意：如果队列中元素少于2个，无法计算jitter，将返回0
 * 
 * @param queue 指向队列结构体的指针
 * @return 计算得到的均方根值，如果队列为空或只有一个元素则返回0
 */
double calculateRMS(OffsetRingQueue *queue) {
    if (queue == NULL || queue->count < 2) return 0.0;
    
    double sumSquares = 0.0;
    int validPairs = 0;
    
    // 计算相邻offset差值的平方和
    for (int i = 0; i < queue->count - 1; i++) {
        int idx1 = (queue->head + i) % QUEUE_SIZE;
        int idx2 = (queue->head + i + 1) % QUEUE_SIZE;
        
        double diff = queue->offsets[idx2] - queue->offsets[idx1];
        sumSquares += diff * diff;
        validPairs++;
    }
    
    // 计算均方根
    if (validPairs > 0) {
        return sqrt(sumSquares / validPairs);
    } else {
        return 0.0;
    }
}

/**
 * 打印队列中的所有元素（用于调试）
 * 
 * @param queue 指向队列结构体的指针
 */
void printQueue(OffsetRingQueue *queue) {
    if (queue == NULL) return;
    
    printf("Queue contents (%d elements):\n", queue->count);
    
    for (int i = 0; i < queue->count; i++) {
        int idx = (queue->head + i) % QUEUE_SIZE;
        printf("[%d]: %.6f\n", i, queue->offsets[idx]);
    }
    printf("\n");
}

in_addr_t inet_host(const char *host)
{
    in_addr_t saddr;
    struct hostent *hostent;

    if ((saddr = inet_addr(host)) == INADDR_NONE) {
      if ((hostent = gethostbyname(host)) == NULL)
	      return INADDR_NONE;

      memmove(&saddr, hostent->h_addr, hostent->h_length);
    }

    return saddr;
}
//
 int get_ntp_packet(void *buf, size_t *size)  //构建并发送NTP请求报文
 {
     struct ntphdr *ntp;
     struct timeval tv;
 
 
     if (!size || *size<NTP_HLEN)
         return -1;
 
     memset(buf, 0, *size);
 
     ntp = (struct ntphdr *) buf;
     ntp->ntp_li = NTP_LI;
     ntp->ntp_vn = NTP_VN;
     ntp->ntp_mode = NTP_MODE;
     ntp->ntp_stratum = NTP_STRATUM;
     ntp->ntp_poll = NTP_POLL;
     ntp->ntp_precision = NTP_PRECISION;
 
     gettimeofday(&tv, NULL);  //把目前的时间用tv 结构体返回
     ntp->ntp_transts.intpart = htonl(tv.tv_sec + JAN_1970);
     ntp->ntp_transts.fracpart = htonl(USEC2FRAC(tv.tv_usec));
 
     *size = NTP_HLEN;
 
     return 0;
 }
//
double get_rrt(const struct ntphdr *ntp, const struct timeval *recvtv)  //往返时延
{
     double t1, t2, t3, t4;

     t1 = NTP_LFIXED2DOUBLE(&ntp->ntp_orits);
     t2 = NTP_LFIXED2DOUBLE(&ntp->ntp_recvts);
     t3 = NTP_LFIXED2DOUBLE(&ntp->ntp_transts);
     t4 = recvtv->tv_sec + recvtv->tv_usec / 1000000.0;

     return (t4 - t1) - (t3 - t2);
}
// 
double get_offset(const struct ntphdr *ntp, const struct timeval *recvtv)  //偏移量
{
     double t1, t2, t3, t4;

     t1 = NTP_LFIXED2DOUBLE(&ntp->ntp_orits);
     t2 = NTP_LFIXED2DOUBLE(&ntp->ntp_recvts);
     t3 = NTP_LFIXED2DOUBLE(&ntp->ntp_transts);
     t4 = recvtv->tv_sec + recvtv->tv_usec / 1000000.0;

     return ((t2 - t1) + (t3 - t4)) / 2;
}

void getSystemTime() 
{
    char ntpTimeStr[32];
    time_t tt = time(0);
    //产生“YYYY-MM-DD hh:mm:ss”格式的字符串。
    strftime(ntpTimeStr, sizeof(ntpTimeStr), "%Y-%m-%d %H:%M:%S", localtime(&tt));
    ntpTimeStr[31] = '\n';
    printf("%s\n", ntpTimeStr);
}
// 判断是否为IP地址
int is_vaild_ntp_ip(const char *str) 
{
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
uint32_t mac_to_int(const unsigned char *mac) 
{
    return (mac[0] << 24) | (mac[1] << 16) | (mac[2] << 8) | mac[3];
}
unsigned int get_eth_mac(char *iface)
{
    int ret;
	int fd;
    struct ifreq ifr;
    unsigned char *mac;
 
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    ifr.ifr_addr.sa_family = AF_INET;
    strncpy((char *)ifr.ifr_name, (const char *)iface, IFNAMSIZ-1);
    ret = ioctl(fd, SIOCGIFHWADDR, &ifr);
    if (ret < 0) {
        perror("ioctl");
        close(fd);
        return -1;
    }
    close(fd);
    mac = (unsigned char *)ifr.ifr_hwaddr.sa_data;
    printf("MAC address for %s: %02x:%02x:%02x:%02x:%02x:%02x\n",
           iface, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return mac_to_int(mac);
}
void* ntp_timing_task(void *para)
{    
	int ret;
	struct tm* local; 
	size_t nbytes;
	int sockfd, maxfd1;
	struct sockaddr_in servaddr;
	fd_set readfds;
	long double  offset;
	long long timestamp=0;
	struct timeval timeout, recvtv, tv;
	bool switch_server_flag = true;
    char dateBuf[64] = {0};
    char cmd[128] = {0};
    char buf[BUFSIZE];
    ntp_info_t *info= (ntp_info_t*)para;
	int count=0;	
	while(true)
	{		
		count++;
		if(switch_server_flag)
		{
			servaddr.sin_port = htons(NTP_PORT);
			servaddr.sin_addr.s_addr = inet_host(g_ntp_ip1);
			printf("Use %s Connect Server\n",g_ntp_ip1);
		}
		else
		{
			servaddr.sin_port = htons(NTP_PORT);
			servaddr.sin_addr.s_addr = inet_host(g_ntp_ip2);
			printf("Use %s Connect Server\n",g_ntp_ip2);
		}
		if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) 
		{
			printf("(sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0\n");
			sleep(5);
			switch_server_flag = !switch_server_flag;
			continue;
		}
		if (connect(sockfd, (struct sockaddr *) &servaddr, sizeof(struct sockaddr)) != 0) 
		{  
			printf("can't connect to  %s Connect Server\n",servaddr.sin_addr.s_addr);
			sleep(5);
			switch_server_flag = !switch_server_flag;
			continue;
		}
		printf("while\n");
		while(true)
		{
			sleep(1);
			put_shm_kv(&shm_key_value, "fsensor", g_front_val);
			put_shm_kv(&shm_key_value, "bsensor", g_back_val);
			if(count<30)
			{				
				continue;
			}
			nbytes = BUFSIZE;
			if (get_ntp_packet(buf, &nbytes) != 0) 
			{
				//printf("construct ntp request error \n");
				switch_server_flag = !switch_server_flag;
				close(sockfd);
				break;
			}
			sendto(sockfd, buf, nbytes, 0, (struct sockaddr*)&servaddr,  sizeof(struct sockaddr));
			printf("line %d\n",__LINE__);			
			FD_ZERO(&readfds);
			FD_SET(sockfd, &readfds);
			maxfd1 = sockfd + 1;
			timeout.tv_sec = TIMEOUT;
			timeout.tv_usec = 0;
			printf("line %d\n",__LINE__);
		    ret = select(maxfd1, &readfds, NULL, NULL, &timeout);
			printf("line %d\n",__LINE__);
			if (ret > 0) 
			{
				if (FD_ISSET(sockfd, &readfds)) 
				{
					if ((nbytes = recv(sockfd, buf, BUFSIZE, 0)) < 0)  
					{
						switch_server_flag = !switch_server_flag;
						close(sockfd);
						break;
					}
					printf("line %d\n",__LINE__);
					if(nbytes == 48)
					{
					//计算C/S时间偏移量
					gettimeofday(&recvtv, NULL);
					struct ntphdr * ntp_data = (struct ntphdr *) buf;
				/*	printf("##############Server Ntp Info##################\n");
					printf("ntp_li = %u\n",ntp_data->ntp_li);
					printf("ntp_vn = %u\n",ntp_data->ntp_vn);
					printf("ntp_mode = %u\n",ntp_data->ntp_mode);
					printf("ntp_stratum = %u\n",ntp_data->ntp_stratum);
					printf("ntp_poll = %u\n",ntp_data->ntp_poll);
					printf("ntp_precision = %d\n",ntp_data->ntp_precision);
					printf("ntp_rtdelay.intpart = %u\n",ntp_data->ntp_rtdelay.intpart);
					printf("ntp_rtdelay.fracpart = %u\n",ntp_data->ntp_rtdelay.fracpart);
					printf("ntp_rtdispersion.intpart = %u\n",ntp_data->ntp_rtdispersion.intpart);
					printf("ntp_rtdispersion.fracpart = %u\n",ntp_data->ntp_rtdispersion.fracpart);
					printf("ntp_refid = %u\n",ntp_data->ntp_refid);
					printf("ntp_refts.intpart = %u\n",ntp_data->ntp_refts.intpart);
					printf("ntp_refts.fracpart = %u\n",ntp_data->ntp_refts.fracpart);
					printf("ntp_orits.intpart = %u\n",ntp_data->ntp_orits.intpart);
					printf("ntp_orits.fracpart = %u\n",ntp_data->ntp_orits.fracpart);		
					printf("ntp_recvts.intpart = %u\n",ntp_data->ntp_recvts.intpart);
					printf("ntp_recvts.fracpart = %u\n",ntp_data->ntp_recvts.fracpart);
					printf("ntp_transts.intpart = %u\n",ntp_data->ntp_transts.intpart);
					printf("ntp_transts.fracpart = %u\n",ntp_data->ntp_transts.fracpart);
					printf("###############################################\n");*/
					offset = get_offset((struct ntphdr *) buf, &recvtv); 
					printf("%d ---------------------------------------------- \n", offset);
					pushOffset(&NTPqueue, offset*1000);					
					pthread_mutex_lock(&info->mutex); 
					info->ntp_active_offset = (uint32_t)(offset*1000.0);
					pthread_mutex_unlock(&info->mutex); // 
					//更新系统时间
					gettimeofday(&tv, NULL);
					timestamp=tv.tv_sec * 1000000 + tv.tv_usec;;
					//offset = offset * 1000000;
				/*	if(offset < 20000 && offset > -20000)
					{
					  	printf("diff small %f\n",offset);
						sleep(10);
						break;
					}*/
					timestamp += offset * 1000000;
					tv.tv_sec = (long)(timestamp / 1000000);
					tv.tv_usec = (long)(timestamp % 1000000);
					local = localtime((time_t *) &tv.tv_sec); 
					strftime(dateBuf, 64, "%Y-%m-%d %H:%M:%S", local);
					put_shm_kv(&shm_key_value, "ntp_time", dateBuf);
					if(offset < 20000 && offset > -20000)
					{
						printf("setting--time---------------%s-------------\n",dateBuf);
						sprintf(cmd, "system busybox date -s \"%s\"", dateBuf);
						if (settimeofday(&tv, NULL) != 0) 
						{
							perror("set time of day error\n");
						}
					}
					printf("%s \n", ctime((time_t *) &tv.tv_sec));
					printf("dateBuf:%s\n", dateBuf);
					double rms = calculateRMS(&NTPqueue);
					printf("Calculated RMS (jitter):%.6f\n", rms);
					double delay = (double)((double)ntohs(ntp_data->ntp_rtdelay.intpart) + (ntohs(ntp_data->ntp_rtdelay.fracpart) / 65536.0))* 1000; // 转毫秒 
					int poll_interval = (int)pow(2, ntp_data->ntp_poll);  // 轮询间隔（秒）
					char refid_str[16];
					if (ntp_data->ntp_stratum == 1) 
					{
						// refid is ASCII identifier
						memcpy(refid_str, &ntp_data->ntp_refid,  4);
						refid_str[4] = '\0';
					} 
					else 
					{
						inet_ntop(AF_INET, &ntp_data->ntp_refid,  refid_str, 16); // refid转IP格式 
					}
						time_t  when = time(NULL) - (ntohl(ntp_data->ntp_transts.intpart) - JAN_1970);
						int local_date_time = tv.tv_sec*1000 + tv.tv_usec/1000.0;
						int ntp_date_time = ntp_info.local_date_time + ntp_info.ntp_active_offset;
						uint8_t mode = ntp_data->ntp_mode  & 0x07;
						printf("##############Client Ntp Info##################\n");
						printf("ntp_current_mode = %u\n",ntp_data->ntp_mode);
						printf("ntp_active_ref_id = %s\n",refid_str);
						printf("ntp_active_ref_name = %s\n",switch_server_flag? g_ntp_ip1:g_ntp_ip2);
						printf("ntp_active_offset = %.2f\n",offset*1000);
						printf("local_date_time = %u\n",local_date_time);
						printf("ntp_date_time = %u\n",ntp_date_time);
						printf("###############################################\n");
						// 输出字段（示例输出）
						printf("remote: %s\n", switch_server_flag? g_ntp_ip1:g_ntp_ip2);
						printf("refid: %s\n", refid_str);
						printf("st: %d\n", ntp_data->ntp_stratum);
						printf("t: %s\n", (mode == 3) ? "c": (mode == 4) ? "s":(mode == 5) ?"b":"u"); // 类型映射：u/b/l/s 
						printf("when: %ld sec\n", when);
						printf("poll: %d sec\n", poll_interval);
						printf("delay: %.2f ms\n", delay);
						printf("offset: %.2f ms\n", offset*1000);
						rms = calculateRMS(&NTPqueue);
						printf("New RMS (jitter): %.6f\n", rms);
						char json_buf[1024];
						int len=sprintf(json_buf,
						"{"						
						"\"mode\":%u,"
						"\"refid\":\"%s\","
						"\"refname\":\"%s\","
						"\"offset_ms\":%.2f,"
						"\"local_time\":%u,"
						"\"ntp_time\":%u,"
						"\"remote\":\"%s\","
						"\"stratum\":%d,"
						"\"type\":\"%s\","
						"\"when\":%ld,"
						"\"poll\":%d,"
						"\"delay_ms\":%.2f,"
						"\"jitter\":%.6f"
						"}\n",ntp_data->ntp_mode,
						refid_str,
						switch_server_flag ? g_ntp_ip1 : g_ntp_ip2,
						offset * 1000,
						local_date_time,
						ntp_date_time,
						switch_server_flag ? g_ntp_ip1 : g_ntp_ip2,
						ntp_data->ntp_stratum,
						(mode == 3) ? "c" : (mode == 4) ? "s" : (mode == 5) ? "b" : "u",
						when,
						poll_interval,
						delay,
						rms);
					//	printf("json:%s\n",json_buf);调试
					    //set_kv_string("ntp_status", json_buf, len);
						sendUDP(5,json_buf,len);
					}
					else
					{
						printf("Invalid stratum value\n");
					}
				}
			}
			else
			{
				switch_server_flag = !switch_server_flag;
				close(sockfd);
				break;
			}
			count=0;			
		}
	}
	return 0;
}
ntp_info_t * get_ntp_info()
{
	struct timeval tv;
	pthread_mutex_lock(&ntp_info.mutex);
	gettimeofday(&tv, NULL);
	ntp_info.local_date_time = tv.tv_sec*1000 + tv.tv_usec/1000.0;
	ntp_info.ntp_date_time = ntp_info.local_date_time + ntp_info.ntp_active_offset;
	pthread_mutex_unlock(&ntp_info.mutex); // 
	printf("##############Client Ntp Info##################\n");
	printf("ntp_current_mode = %u\n",ntp_info.ntp_current_mode);
	printf("ntp_active_ref_id = %u\n",ntp_info.ntp_active_ref_id);
	printf("ntp_active_ref_name = %s\n",ntp_info.ntp_active_ref_name);
	printf("ntp_active_offset = %u\n",ntp_info.ntp_active_offset);
	printf("local_date_time = %u\n",ntp_info.local_date_time);
	printf("ntp_date_time = %u\n",ntp_info.ntp_date_time);
	printf("###############################################\n");
	return &ntp_info;
}
int set_light_sensor_val(char* fval, char* bval)
{
	if (!fval || !bval) {
        return -1;
    }
	snprintf(g_front_val, sizeof(g_front_val), "%s", fval);
    snprintf(g_back_val, sizeof(g_back_val), "%s", bval);
}
int start_ntp_timing_task(char* ntp_ip1, char* ntp_ip2)
{	
    int ret;
	printf("shmdb_init\n");
	if (init_shm_kv(&shm_key_value) == 0) {
           printf("init_shared_memory success:%0x\n",shm_key_value.shm_id);
    } else {
    	printf("init_shared_memory failed\n");
    }
	put_shm_kv(&shm_key_value, "ntp_time", "unkown");
    if((ntp_ip1 == NULL)||(0 != is_vaild_ntp_ip(ntp_ip1))||(ntp_ip2 == NULL)||(0 != is_vaild_ntp_ip(ntp_ip2)))
    {
        printf("error\n");
        return -1;
    }	
    initQueue(&NTPqueue);
    g_ntp_ip1 = ntp_ip1;
    g_ntp_ip2 = ntp_ip2;
    memset(&ntp_info,0,sizeof(ntp_info));
    ntp_info.ntp_current_mode = 3;
	ntp_info.ntp_active_ref_id = ret;
	sprintf(ntp_info.ntp_active_ref_name,"%s",REF_NAME);
    pthread_mutex_init(&ntp_info.mutex, NULL);
    pthread_create(&ntp_thread, NULL,ntp_timing_task,&ntp_info);
   // while(1)
   // {
  //  	get_ntp_info();
  //      sleep(5);
   // }
}

