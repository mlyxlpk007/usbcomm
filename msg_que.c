#include <stdio.h>
#include <stdlib.h>
#include <sys/msg.h>
#include <unistd.h>
#include <string.h>
#include "msg_que.h"
#include <errno.h>


/**
函数功能：创建消息队列，返回消息队列的标识
入参: key:消息队列名
出参：无
返回：成功返回消息队列的标识，失败返回-1
**/
int creatMsgQue(int key)
{
	int msqid;

	/*
    key_t key;
	//获取key值,key代表要创建的消息队列的标识， 即为ipc键
    if((key = ftok(MSG_FILE,'z')) < 0) { //第一个参数代表路径，第二个参数代表权限只使用8bits
        perror("ftok error");
        return -1;
    }
	*/
    printf("Message Queue - Server key is: %d.\n", key);

    //创建消息队列，第一个参数 key：为由ftok创建的key值，第二个参数 msgflg：用来确定消息队列的访问权限。
    if (0 > (msqid = msgget(key, IPC_CREAT|0777))) { //第二个参数 用来确定消息队列的访问权限。返回消息队列的标识 如果这个消息队列已经存在，则返回ID
        perror("msgget error");
        return -1;
    }

	return msqid;
}

/**
函数功能：消息队列的删除
入参:msqid:消息队列的标识 
出参：无
返回：成功返回0，失败返回-1
**/	
int deleteMsgQue(int msgid)
{
	int ret = 0;

	ret = msgctl(msgid, IPC_RMID, NULL);
	if (0 > ret) {
		perror("msgctl");
		return -1;
	}
	
	return 0;
}

/**
函数功能：发送消息
入参:
	msgid:由msgget函数返回的消息队列的标识码，即将消息添加到那个消息队列中。
	type:消息类型
	msgBuff:发送的消息
	length：消息长度
出参：无
返回：成功返回0，失败返回-1
**/	
int sndMsgQue(int msgid, int type, char *msg, int length)
{
	int ret = 0;
	struct msg_form msgbuf;	
	  while (1) {
        memset(&msgbuf, 0, sizeof(msgbuf));
        ret = msgrcv(msgid, &msgbuf, sizeof(msgbuf.mtext), type, IPC_NOWAIT);
        if (ret < 0) {
            break; // 没有更多该类型消息，退出循环
        }
    }
	memset(&msgbuf, 0, sizeof(msgbuf));
	if (length >= (int)sizeof(msgbuf.mtext)) {
		fprintf(stderr, "msg length is too int\n");
		return -1;
	}	
	msgbuf.mtype = type;
	memcpy(msgbuf.mtext, msg, length);
	//ret = msgsnd(msgid, (void*)&msgbuf, sizeof(msgbuf) - sizeof(int), IPC_NOWAIT);//当队列满时不阻塞，立刻返回
	ret = msgsnd(msgid, (void*)&msgbuf, length, IPC_NOWAIT);//当队列满时不阻塞，立刻返回
	if (0 > ret) {
		perror("msgsnd");
		return -1;
	}

	return 0;
}

/**
函数功能：从消息队列中堵塞接收消息
入参:msgid:为读的对象，即从哪个消息队列获取的消息
	type:消息类型，0的话，函数将不做类型检查而自动返回队列中的最旧的消息。
	rcvBuf：接收消息缓冲区
	bufSize：接收消息缓冲区大小
出参：rcvBuff:接收消息的缓冲区
返回：成功返回接收到的实际字节数，失败返回-1
解除阻塞的条件有以下三个：
1、消息队列中有了满足条件的消息。
2、消息队列被删除。
3、用msgrcv()的进程被信号中断。
**/	
int blockRcvMsgQue(int msgid, int type, char rcvBuf[], int bufSize)
{
	int ret = 0;
	struct msg_form msgbuf;
	memset(&msgbuf, 0, sizeof(msgbuf));

	ret = msgrcv(msgid, (void*)&msgbuf, sizeof(msgbuf) - sizeof(int), type, 0);//没有指定IPC_NOWAIT，进程阻塞，挂起执行直至有了指定类型的消息
	if (0 > ret) {
		perror("msgrcv");
		return -1;
	}
	
	//printf("rcv size ret=%d\n", ret);
	//memcpy(rcvBuf, msgbuf.mtext, ret);
	memcpy(rcvBuf, msgbuf.mtext, bufSize);
	return ret;
}


/**
函数功能：从消息队列中不堵塞接收消息
入参:
msgid:为读的对象，即从哪个消息队列获取的消息
type:消息类型，0的话，函数将不做类型检查而自动返回队列中的最旧的消息。
rcvBuff：接收消息缓冲区
rcvSize：接收消息缓冲区大小
出参：rcvBuff:接收消息的缓冲区
返回：成功返回接收到的实际字节数，-1：消息队列为空
**/	
int noBlockRcvMsgQue(int msgid, int type, char *rcvBuf, int bufSize)
{
	 int ret = 0;
    struct msg_form msgbuf;
    int found = 0;
    int lastMsgLen = 0;

    while (1) {
        memset(&msgbuf, 0, sizeof(msgbuf));
        ret = msgrcv(msgid, &msgbuf, sizeof(msgbuf.mtext), type, IPC_NOWAIT);
        if (ret < 0) {
            if (errno == ENOMSG) break;
            perror("msgrcv");
            return -1;
        }
        // 保存最后一条
        memcpy(rcvBuf, msgbuf.mtext, bufSize < ret ? bufSize : ret);
        lastMsgLen = ret;
        found = 1;
    }

    return found ? lastMsgLen : -1;
}