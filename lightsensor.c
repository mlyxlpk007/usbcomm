#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <signal.h>
#include <errno.h>
#include <math.h>
#include "sqlite3.h"
#include "ntp.h"
#include "sqliteComm.h"
#define BH1750_AD1 0x23  // BH1750 I2C 地址
#define BH1750_AD2 0x5c  // BH1750 I2C 地址
#define BH1750_CMD_START 0x01  // 启动高分辨率测量模式
#define I2C_DEVICE "/dev/i2c-3"
#define GPIO_PATH "/sys/class/gpio/"
#define GPIO_PIN 131
// 启动测量命令
#define BH1750_CMD_CONT_H  0x10 // 高精度连续测量命令

// 超时时间（秒）
#define TIMEOUT 1

// 最大重试次数
#define MAX_RETRIES 1
#define SIG_REINIT SIGUSR1  // 使用SIGUSR1作为重新初始化信号
#define MAX_LUX 65535
#define QUEUE_SIZE 10
// 每个区间的开始和结束值
typedef struct {
    unsigned int start;
    unsigned int end;
    unsigned int level;
} Level;

// 重叠区间定义
Level *levels;
int i2c_fd;  // I2C 文件描述符
int BH1750_ADDRESS = 0x23;
int fd1, fd2;
// 读取亮度数据的函数
bool ready=1;
void handle_signal(int signal);
extern int set_bright(int bright);
int do_bright_val=0;
int max_lev = 255; 
int NUM_LEVEL=10;
int old_bright_val = 0; 
int lux1=0,lux2=0;
int bright_mode=2;//auto;
int disable_sensor = 0;//0-all,1-enable front,2-enable front back;
// 队列结构
typedef struct {
    int data[QUEUE_SIZE]; // 队列数组
    int front;            // 队列头
    int rear;             // 队列尾
    int size;             // 队列当前大小
} FIFOQueue;

// 初始化队列
void initQueue(FIFOQueue* queue) {
    queue->front = 0;
    queue->rear = 0;
    queue->size = 0;
}

// 入队操作
void enqueue(FIFOQueue* queue, int value) {
    // 如果队列满了，移除队列头的元素
    if (queue->size == QUEUE_SIZE) {
        queue->front = (queue->front + 1) % QUEUE_SIZE;
    } else {
        queue->size++;
    }

    // 将新元素添加到队列尾部
    queue->data[queue->rear] = value;
    queue->rear = (queue->rear + 1) % QUEUE_SIZE;
}

// 计算队列元素的平均值
double getAverage(FIFOQueue* queue) {
    int sum = 0;
    for (int i = 0; i < queue->size; i++) {
        sum += queue->data[(queue->front + i) % QUEUE_SIZE];
    }
    return (double)sum / queue->size;
}
FIFOQueue queue,queue1;
// 函数：导出 GPIO 端口
void export_gpio(int pin) {
    FILE *f = fopen(GPIO_PATH "export", "w");
    if (f == NULL) {
        perror("Error exporting GPIO");
        exit(1);
    }
    fprintf(f, "%d", pin);
    fclose(f);
}
// 函数：设置 GPIO 端口为输出模式
void set_gpio_direction(int pin, const char *direction) {
    char path[100];
    snprintf(path, sizeof(path), "%s/gpio%d/direction", GPIO_PATH, pin);
    FILE *f = fopen(path, "w");
    if (f == NULL) {
        perror("Error setting GPIO direction");
        exit(1);
    }
    fprintf(f, "%s", direction);
    fclose(f);
}
// 函数：写入 GPIO 端口值（0 或 1）
void write_gpio_value(int pin, int value) {
    char path[100];
    snprintf(path, sizeof(path), "%s/gpio%d/value", GPIO_PATH, pin);
    FILE *f = fopen(path, "w");
    if (f == NULL) {
        perror("Error writing GPIO value");
        exit(1);
    }
    fprintf(f, "%d", value);
    fclose(f);
}

// 函数：释放 GPIO 端口
void unexport_gpio(int pin) {
    FILE *f = fopen(GPIO_PATH "unexport", "w");
    if (f == NULL) {
        perror("Error unexporting GPIO");
        exit(1);
    }
    fprintf(f, "%d", pin);
    fclose(f);
}
char val=0;
unsigned char BH1750_CMD[1]={0x01};
// 读取 BH1750 传感器数据
float read_brightness() {
    unsigned char buf[2];
    float lux;
		if(ioctl( i2c_fd,I2C_SLAVE,BH1750_AD1)<0 )
        {
          return 1;
        }
        val=0x01;
        if(write(i2c_fd,&val,1)<0)
        {
            printf("write 0x01 err\r\n");
        }
        val=0x10;
        if(write(i2c_fd,&val,1)<0)
        {
            printf("write 0x10 err\r\n");
        }
    // 发送启动命令，开始测量
    if (write(i2c_fd,BH1750_CMD,1) != 1) {
        return -1;
    }
    // 等待传感器准备好数据，通常约 180 毫秒
    usleep(180000);  // 180 毫秒
    // 从传感器读取两个字节数据
    if (read(i2c_fd, buf, 2) != 2) {
        perror("Failed to read data from sensor");
        return -1;
    }
	lux=(buf[0]*256+buf[1]);///1.2; // 可以根据需要乘以增益值进行调整（1.2 是常见的增益值）
    printf("light is %6.3f\n",lux);  
    return lux;
}
float read_brightness2() {
    unsigned char buf[2];
    float lux;
		if(ioctl( i2c_fd,I2C_SLAVE,BH1750_AD2)<0 )
        {
          return 1;
        }
        val=0x01;
        if(write(i2c_fd,&val,1)<0)
        {
            printf("write 0x01 err\r\n");
        }
        val=0x10;
        if(write(i2c_fd,&val,1)<0)
        {
            printf("write 0x10 err\r\n");
        }
    // 发送启动命令，开始测量
    if (write(i2c_fd,BH1750_CMD,1) != 1) {
        return -1;
    }
    // 等待传感器准备好数据，通常约 180 毫秒
    usleep(180000);  // 180 毫秒
    // 从传感器读取两个字节数据
    if (read(i2c_fd, buf, 2) != 2) {
        perror("Failed to read data from sensor");
        return -1;
    }
	lux=(buf[0]*256+buf[1]);///1.2; // 可以根据需要乘以增益值进行调整（1.2 是常见的增益值）
    printf("light is %6.3f\n",lux);  
    return lux;
}
int read_brightness_fd(int fd) {
	if(!ready)
	{
		return -2;
	}
	if(fd==1)
	{
		uint8_t data[2];
		int brightness = 0;
		int retries = 0;
		while (retries < MAX_RETRIES) {
			if (read(fd1, data, 2) != 2) {
				perror("Failed to read data");
				retries++;
				usleep(500000);  // 延时500ms后重试
			} else {
				// 合并两个字节
				brightness = (data[0] << 8) | data[1];
				enqueue(&queue, brightness);
				return (int)getAverage(&queue);
			}
		}
		fprintf(stderr, "Error: Failed to read data after %d retries\n", MAX_RETRIES);
		kill(getpid(), SIG_REINIT);
		return 0;
	}else{
		uint8_t data[2];
		int brightness = 0;
		int retries = 0;
		while (retries < MAX_RETRIES) {
			if (read(fd2, data, 2) != 2) {
				perror("Failed to read data");
				retries++;
				usleep(500000);  // 延时500ms后重试
			} else {
				// 合并两个字节
				brightness = (data[0] << 8) | data[1];
				enqueue(&queue1, brightness);
				return (int)getAverage(&queue1);
			}
		}
		kill(getpid(), SIG_REINIT);
		fprintf(stderr, "Error: Failed to read data after %d retries\n", MAX_RETRIES);
		return 0;
	}
    
}
// 向BH1750发送命令（启用传感器）
int send_command(int fd, uint8_t cmd) {
    if (write(fd, &cmd, 1) != 1) {
        perror("Failed to send command");
        return -1;
    }
    return 0;
}

// 设置I2C设备地址
int set_device_address(int fd, uint8_t address) {
    if (ioctl(fd, I2C_SLAVE, address) < 0) {
        perror("Failed to acquire bus access and/or talk to slave");
        return -1;
    }
    return 0;
}
int initialize_device(int *fd, uint8_t address);
void initFromDB()
{
	int i=0;
	sqlite3* dataPtr;
	char *errmsg;
	int databaseRst=sqlite3_open("/home/daylight.db",&dataPtr);
	int tablerows = getIntKeyDb(dataPtr,"tablerows");
	NUM_LEVEL=tablerows;
	printf("tablerows[%02d]\n",tablerows);
	int lens= tablerows * 6 + 1;
	char *temp = (char *)malloc(lens * sizeof(char));
	levels=(Level*)malloc(NUM_LEVEL * sizeof(Level));
	if(lens == getStrKeyDb(dataPtr,"dmsIllumBrightnessValues",temp))
	{
		//lens= tablerows * 6 + 1;
		unsigned int lightOutput,levelDown,levelUp;
		for(i < 0;i < tablerows ;i++)
		{			
			lightOutput = (temp[i * 6 + 1] + temp[i * 6 + 2] * 256);
			levelDown   = (temp[i * 6 + 4] + temp[i * 6 + 3] * 256);
			levelUp     = (temp[i * 6 + 6] + temp[i * 6 + 5] * 256);
			printf("level[%02d]-----lightOutput[%05d]-----levelDown[%05d]-----levelUp[%05d]\n",i+1
			,lightOutput,levelDown,levelUp);
			levels[i].level=lightOutput;
			levels[i].start=levelDown;
			levels[i].end=levelUp;
		}	
	}
	if (databaseRst == SQLITE_OK)
	{
		sqlite3_close(dataPtr);
	}	
}

int initialize(){
	initFromDB();	
    initQueue(&queue);
	initQueue(&queue1);
	signal(SIG_REINIT, handle_signal);
	export_gpio(GPIO_PIN);
    set_gpio_direction(GPIO_PIN, "out");
    write_gpio_value(GPIO_PIN, 1);
	if (initialize_device(&fd1, BH1750_AD1) < 0) {
        fprintf(stderr, "Failed to initialize Sensor 1\n");        
    }
    // 初始化第二个传感器
    if (initialize_device(&fd2, BH1750_AD2) < 0) {
        fprintf(stderr, "Failed to initialize Sensor 2\n");
       // close(fd1);  // 关闭第一个传感器文件描述符
    }
}
// 设备初始化，确保I2C设备成功打开并设置地址
int initialize_device(int *fd, uint8_t address) {
    *fd = open(I2C_DEVICE, O_RDWR);
    if (*fd < 0) {
        perror("Failed to open I2C device");
        return -1;
    }

    if (set_device_address(*fd, address) < 0) {
        close(*fd);
        return -1;
    }

    // 启动传感器测量
    if (send_command(*fd, BH1750_CMD_CONT_H) < 0) {
        close(*fd);
        return -1;
    }
    return 0;
}
// 终止信号处理
void handle_signal(int signal) {
    if (signal == SIG_REINIT) {
		ready=0;
		if (fd1 >= 0) close(fd1);
        if (fd2 >= 0) close(fd2);
		perror("Fail:closed i2c\n");
		sleep(2);
		if (initialize_device(&fd1, BH1750_AD1) < 0) {
			fprintf(stderr, "Failed to initialize Sensor 1\n");
			//要传感器报警
			sleep(10);
		}
		// 初始化第二个传感器
		if (initialize_device(&fd2, BH1750_AD2) < 0) {
			fprintf(stderr, "Failed to initialize Sensor 2\n");
			//要传感器报警
		    sleep(10);
			
		}
		perror("Fail:reopen i2c \n");
		sleep(1);
		ready=1;
	}
}

// 初始化 I2C 通信
int i2c_init() {
    i2c_fd = open(I2C_DEVICE, O_RDWR);
    if (i2c_fd < 0) {
        perror("Unable to open I2C device");
        return -1;
    }   
    return 0;
}
void bh_setaddr(bool double_sensor){
	if(double_sensor)
	{
		BH1750_ADDRESS = BH1750_AD1;
	}else{
		BH1750_ADDRESS = BH1750_AD2;
	}
}
float bright_gamma = 1.0f;
unsigned int gamma_map(long input, float _gamma) {
    // 1. 归一化输入值到 [0, 1] 范围
    float normalized_input = (float)input / 65535.0f;
    // 2. 进行伽马校正
    float corrected = powf(normalized_input, _gamma);
    // 3. 将结果映射到 [0, 255] 范围
    unsigned int output = (unsigned int)(corrected * 255);
   // printf("gamma_map %02d,%d\n", input, output);
    return output;
}

// 查找输入照度所在的亮度区间
unsigned int mapToLevel(unsigned short input) {
    for (int i = 0; i < NUM_LEVEL; i++) {
        if (input >= levels[i].start && input <= levels[i].end) {
            return gamma_map(levels[i].level,bright_gamma);  // 返回区间编号，未考虑重叠方向
        }
    }
    return 0;  // BUG导致黑屏
}
unsigned int manualIndex(unsigned short index) {
    if (index <= NUM_LEVEL) {
		printf("manualIndex%d\n", index);
        int lel=gamma_map(levels[index-1].level, bright_gamma);  // 返回区间编号，未考虑重叠方向
		if(lel>=0&&lel<=255)
		{
			set_bright(lel);
		}
		return 0;
    }
    return 100;  // BUG导致黑屏
}
unsigned int manualDerict(unsigned short lel) {
    if (lel <= max_lev) {
		printf("manualDerict%d\n", lel);
		set_bright(lel);
		return 0;
    }
}

// 线程函数，用于循环读取亮度数据
void *brightness_thread(void *arg) {
	 if (i2c_init() < 0) {
        exit(EXIT_FAILURE);
    }
    while (1) {
        int lux = read_brightness();
        if (lux != -1) {
        //    printf("Current Light Level: %d lux\n", lux);
        }
        usleep(1000000);  // 每秒读取一次
    }
}

void set_disable_sensor(int status)
{
	printf("disable_sensor:%d\n",status);
	if(status<3)
	{
		disable_sensor=status;
	}
}
void set_bright_mode(int status)
{
	printf("set_bright_mode:%d\n",status);
	if(status<7)
	{
		bright_mode=status;
		old_bright_val=0;
	}
}
 
void set_level_max(int val)
{
	
	if(val<=255)
	{
		max_lev=val;
	}
}
void* sensor_polling_task(void*){
	bool double_sensor = 0;
	if (i2c_init() < 0) {
        exit(EXIT_FAILURE);
    }
	printf("sensor_polling_task\n");
	while (1) {
	//	printf("read\n");
		if(double_sensor)
		{
			//bh_setaddr(double_sensor);
			lux1 = read_brightness_fd(0);
		}else{
			//bh_setaddr(double_sensor);
			lux2 = read_brightness_fd(1);
		}
		char str[20];
		snprintf(str, sizeof(str), "%d", lux1);
		char str1[20];
		snprintf(str1, sizeof(str), "%d", lux2);
		set_light_sensor_val(str,str1);
		//printf("read end\n");
		switch(disable_sensor)
		{
			
			case 0:
				if (lux1 > lux2) {
					do_bright_val = mapToLevel(lux1);//gamma_map(lux2, bright_gamma);
				} else {
					do_bright_val = mapToLevel(lux2);
				}
				break;
			case 1://启用前探头
				do_bright_val = mapToLevel(lux1);
				break;
			case 2:
				do_bright_val = mapToLevel(lux2);
				break;
			default:
				break;
		}			
		if(bright_mode == 2){//auto brightnesslux2
			printf("disable_sensor :[%d] mode[%d],do[%d],[%d] [%d]\n",disable_sensor,bright_mode,do_bright_val,lux1,lux2);	
			if(do_bright_val > max_lev)
			{
				do_bright_val = max_lev;
			}
			if(old_bright_val != do_bright_val){
				set_bright(do_bright_val);
				old_bright_val = do_bright_val;
			}
		}
		//printf("do_bright_val[%d] old_bright_val[%d] light_sensor v1:[%6.3f] - v2:[%6.3f]\n",do_bright_val,old_bright_val, lux1,lux2);
        usleep(500000);  // 适当的时间间隔
		double_sensor = !double_sensor;
    }
}