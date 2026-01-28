#ifndef UDP_COMM_H
#define UDP_COMM_H

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>

// UDP通信结构体
typedef struct {
    int sockfd;
    struct sockaddr_in addr;
} UDP_Comm;
void* initudp(void* arg);
void sendUDP(int cmd,char *data,int len);
#endif
/*
UDP通信端口8888，
|----头---|-------|-------|-------|-------|
|--59 48--|--cmd--|--len--|--data-|--crc--|
-------------------------------------------
cmd:0x01//设置亮度，
len：2，
data[0]:data[0]==6调节模式，
data[1]:data[1]==亮度值，
-------------------------------------------
-------------------------------------------
cmd:0x02//启用光线传感器，
len：1，
data[0]:使能传感器，0=全部传感器，1启用前传感器禁止后传感器，
2，启用后传感器禁止前传感器

-------------------------------------------
-------------------------------------------
cmd:0x03//改变亮度调节模式，
len：1，
data[0]:调节模式，2:自动调节，5：手动调节直接值，6:手动调节索引，

-------------------------------------------
-------------------------------------------
cmd:0x04//最大亮度设置，
len：2，
data[0][1]:0-65535，亮度输出最大值，

-------------------------------------------
*/