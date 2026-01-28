#ifndef _MSG_QUE_H_
#define _MSG_QUE_H_

//#define MSG_FILE "/tmp/msgque"  //进程通信共有的文件

#ifdef __cplusplus
extern "C" {
#endif

/*
注意：进程通信消息队列的总缓冲区大小有限制，传输的消息量比较多的时候，就不适合使用
在Linux中，/proc/sys/kernel/msgmax和/proc/sys/kernel/msgmnb文件记载了消息缓冲队列的大小
其中，kernel.msgmax表示消息大小的最大值，kernel.msgmnb表示消息缓冲区的最大值。
*/

#define MAX_QUEUE_TEXT_LENGTH 1024  //发送消息最大长度
struct msg_form {
	long mtype;//类型
	char mtext[MAX_QUEUE_TEXT_LENGTH];//消息
}__attribute__((packed));

typedef enum { //类型(类型必须大于0)
	NONE = 0,
	SET_BRIGHT_MSG,
	GET_BRIGHT_MSG,
	PIXEL_DETECTION_MSG,
	SET_ACTIVE_MSG,
	GET_ACTIVE_MSG,
	SET_DETECTION_DATA,
	GET_DETECTION_DATA,
}MSG_QUE_TYPE;
/*
typedef struct{
    long type;
    int len;
    char msg[512];
}OLIVER_MSG;*/

/**
函数功能：创建消息队列，返回消息队列的标识
入参: key:消息队列名
出参：无
返回：成功返回消息队列的标识，失败返回-1
**/
int creatMsgQue(int key);

/**
函数功能：消息队列的删除
入参:msqid:消息队列的标识 
出参：无
返回：成功返回0，失败返回-1
**/	
int deleteMsgQue(int msgid);

/**
函数功能：发送消息
入参:
	msgid:由msgget函数返回的消息队列的标识码，即将消息添加到那个消息队列中。
	type:消息类型
	msg:发送的消息
	length：消息长度
出参：无
返回：成功返回0，失败返回-1
**/
int sndMsgQue(int msgid, int type, char *msg, int length);

/**
函数功能：从消息队列中堵塞接收消息
入参:msgid:为读的对象，即从哪个消息队列获取的消息
	type:消息类型，0的话，函数将不做类型检查而自动返回队列中的最旧的消息。
	rcvBuf：接收消息缓冲区
	bufSize：接收消息缓冲区大小
出参：rcvBuf:接收消息的缓冲区
返回：成功返回接收到的实际字节数，失败返回-1
解除阻塞的条件有以下三个：
1、消息队列中有了满足条件的消息。
2、消息队列被删除。
3、用msgrcv()的进程被信号中断。
**/	
int blockRcvMsgQue(int msgid, int type, char rcvBuf[], int bufSize);

/**
函数功能：从消息队列中不堵塞接收消息
入参:
	msgid:为读的对象，即从哪个消息队列获取的消息
	type:消息类型，0的话，函数将不做类型检查而自动返回队列中的最旧的消息。
	rcvBuf：接收消息缓冲区
	bufSize：接收消息缓冲区大小
出参：rcvBuf:接收消息的缓冲区
返回：成功返回接收到的实际字节数，-1：消息队列为空
**/	
int noBlockRcvMsgQue(int msgid, int type, char *rcvBuf, int bufSize);

#ifdef __cplusplus
}
#endif

#endif