#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <linux/serial.h>
#include <fcntl.h>
#include <sys/select.h>
#include <stdint.h>
#define DEVICE "/dev/ttySP2"
#define MODELNUM 18 // 模组个数

// 处理接收到的帧，提取 VR 电压和异常值
char *process_frames(uint8_t *recv_buffer, size_t recv_len, size_t *result_len, size_t byteperframe)
{
    char *result = (char *)malloc(recv_len); // 动态分配内存存储结果
    size_t idx = 0;
    *result_len = 0;
    static bool modelwasDemaged = false;
    static size_t ModelNumbeenRead;
    // 设置模组ID不完全，模组可能损坏
    if (byteperframe == 13 && (ModelNumbeenRead = recv_len / byteperframe) != MODELNUM)
    {
        printf("Warining:Insufficient number of bytes read to represent the status values of all modules. Some modules may be damaged.\n");
        modelwasDemaged = true;
    }
    for (size_t i = 0; i < recv_len; i += byteperframe)
    {
        if (recv_buffer[i] != 0xA5 || recv_buffer[i + byteperframe - 1] != 0xFF || recv_buffer[i + byteperframe - 2] != 0xFF || recv_buffer[i + byteperframe - 3] != 0xFC || recv_buffer[i + byteperframe - 4] != 0xFF)
        {
          //  printf("invalid frame at index:%zu\n", i);
          //  printf("Frame sign bytes: 0X%02X , 0X%02X , 0X%02X, 0X%02X, 0X%02X", recv_buffer[i], recv_buffer[i + 16], recv_buffer[i + 17], recv_buffer[i + 18], recv_buffer[i + 19]);
        }
        if (byteperframe == 20)
        {
            uint8_t vr_value = recv_buffer[i + 7]; // VR电压值
            uint8_t anomalies = (recv_buffer[i + 8] << 5) | (recv_buffer[i + 9] << 4) | (recv_buffer[i + 10] << 3) |
                                (recv_buffer[i + 11] << 2) | (recv_buffer[i + 12] << 1) | (recv_buffer[i + 13]);
            // 按照小端格式存储 VR 电压值和异常状态
            result[idx++] = vr_value;  // VR电压值
            result[idx++] = anomalies; // 异常值，六个状态，1个字节
            *result_len += 2; // 每帧2个字节
        }
    }
    //板子直接损坏设置不了ID的，电压值赋0，异常值全赋1
    if (byteperframe == 20 && modelwasDemaged)
    {
        for (size_t i = 0; i < MODELNUM - recv_len / byteperframe; i++)
        {
            result[idx++] = 0x00; 
            result[idx++] = 0xFF; 
			*result_len += 2; // 每帧2个字节
        }		  
    }
    return result;
}

// 发送命令到 RS-485
int rs485_send(int fd, const uint8_t *data, size_t len)
{
    ssize_t bytes_written = write(fd, data, len);
    if (bytes_written == -1)
    {
        perror("Failed to send data\n");
        return -1;
    }
    else if ((size_t)bytes_written == len)
    {
        printf("Data sent: ");
        for (size_t i = 0; i < len; i++)
        {
            printf("%02X ", data[i]); // 以两位十六进制格式打印每个字节
        }
        printf("\n");
        printf("Data transmission was successful!\n");
    }
    else if ((size_t)bytes_written != len)
    {
        fprintf(stderr, "Warning: Actual number of bytes sent does not match the expected amount\n");
    }
    return 0;
}

int rs485_receive(int fd, uint8_t *buffer, size_t len)
{

    //使用 select 设置超时机制
    fd_set readfds;
    struct timeval timeout;
    int retval;

    //清空文件描述符集合并设置监听串口文件描述符
    FD_ZERO(&readfds);
    FD_SET(fd, &readfds);

    //设置超时时间（可以根据需要调整）
    timeout.tv_sec = 4;
    timeout.tv_usec = 0;

    //使用 select 来等待数据
    retval = select(fd + 1, &readfds, NULL, NULL, &timeout);

    if (retval == -1)
    {
        perror("select() error");
        return -1;
    }
    else if (retval == 0)
    {
        return 0; // 超时没有数据接收
    }
    else
    {
        // 数据可用，读取数据
        ssize_t bytes_read = read(fd, buffer, len);
        if (bytes_read == -1)
        {
            perror("Failed to receive data");
            return -1;
        }
        // 在成功接收到数据后，继续监听下一个数据帧
        return bytes_read;
    }
}

// RS-485初始化函数
int rs485_init(int *fd)
{
    struct serial_rs485 rs485conf;
    struct termios options;
    size_t recvByte_len = 0;
    size_t recvFrames_len = 0;
    uint8_t recv_buffer[1024]; // 接收缓冲区
    size_t *result_len;
    // 打开串口设备
    if ((*fd = open(DEVICE, O_RDWR | O_NOCTTY)) < 0) // 阻塞方式
    {
        printf("Failed to open %s\n", DEVICE);
        exit(1);
    }
    // *fd = open(DEVICE, O_RDWR | O_NOCTTY | O_NDELAY);
    if (*fd == -1)
    {
        perror("Failed to open serial port");
        return -1;
    }
    // 获取当前串口设置
    if (tcgetattr(*fd, &options) != 0)
    {
        perror("Failed to get serial port settings");
        close(*fd);
        return -1;
    }
    // 设置串口参数
    cfsetispeed(&options, B115200);
    cfsetospeed(&options, B115200);
    options.c_cflag &= ~PARENB; // 无奇偶校验
    options.c_cflag &= ~CSTOPB; // 1位停止位
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8; // 8位数据位
    // options.c_cflag &= ~CRTSCTS;       // 禁用硬件流控制
    options.c_cflag |= CREAD | CLOCAL; // 启用接收器，忽略调制解调器状态线
    // 设置串口为原始模式
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_iflag &= ~(IXON | IXOFF | IXANY);
    options.c_oflag &= ~OPOST;
    // 应用设置
    if (tcsetattr(*fd, TCSANOW, &options) != 0)
    {
        perror("Failed to set serial port parameters");
        close(*fd);
        return -1;
    }
    uint8_t set_data[] = {0xA5, 0x01, 0xFF, 0xFF, 0x01, 0x00, 0x74, 0x18, 0xFF, 0xFC, 0xFF, 0xFF};
    // 发送设置ID值命令
    if (rs485_send(*fd, set_data, sizeof(set_data)) != 0)
    {
        close(*fd);
        return EXIT_FAILURE;
    }
    printf("Ready to receive data\n");
    // 持续接收数据，直到超时
    while (1)
    {
        int bytes_received = rs485_receive(*fd, recv_buffer + recvByte_len, sizeof(recv_buffer) - recvByte_len);
        if (bytes_received > 0)
        {
            printf("Successfully received data, Currently receiving the %zuth frame, Byte count:%zd\n", recvFrames_len, bytes_received);
            recvFrames_len++;
            printf("Received data: ");
            for (int i = 0; i < bytes_received; i++)
            {
                printf("0X%02X ", recv_buffer[recvByte_len + i]);
            }
            printf("\n");
            recvByte_len += bytes_received;
        }
        else if (bytes_received == 0)
        {
            // 超时，结束接收
            printf("Total number of received frames:%zu\n", recvFrames_len);
            printf("Total number of received bytes:%zu\n", recvByte_len);
            printf("Receive timeout, terminating data reception\n");
            break;
        }
        else
        {
            printf("Error receiving data, terminating\n");
            break;
        }
    }
    process_frames(recv_buffer, recvByte_len, result_len, 13);
    return 0;
}

int gainStatusFromRS485(int fd, char **processed_data, size_t *result_len)
{
    uint8_t read_data[] = {0xA5, 0x01, 0xFF, 0xFF, 0x02, 0x00, 0x84, 0x18, 0xFF, 0xFC, 0xFF, 0xFF};
    // 0xA5, 0x00, 0x00, 0x00, 0x02, 0x00, 0x60, 0x25, 0xFF, 0xFC, 0xFF, 0xFF latest version
    // 0xA5, 0x01, 0xFF, 0xFF, 0x02, 0x00, 0x84, 0x18, 0xFF, 0xFC, 0xFF, 0xFF readID origin version
    size_t recvByte_len = 0;
    size_t recvFrames_len = 0;
    uint8_t recv_buffer[1024]; // 接收缓冲区
    if (rs485_send(fd, read_data, sizeof(read_data)) != 0)
    {
        close(fd);
        return EXIT_FAILURE;
    }
    printf("Ready to receive data\n");
    // 持续接收数据，直到超时
    while (1)
    {
        int bytes_received = rs485_receive(fd, recv_buffer + recvByte_len, sizeof(recv_buffer) - recvByte_len);
        if (bytes_received > 0)
        {
            printf("Successfully received data, Currently receiving the %zuth frame, Byte count:%zd\n", recvFrames_len, bytes_received);
            recvFrames_len++;
            printf("Received data: ");
            for (int i = 0; i < bytes_received; i++)
            {
                printf("0X%02X ", recv_buffer[recvByte_len + i]);
            }
            printf("\n");
            recvByte_len += bytes_received;
        }
        else if (bytes_received == 0)
        {
            // 超时，结束接收
            printf("Total number of received frames:%zu\n", recvFrames_len);
            printf("Total number of received bytes:%zu\n", recvByte_len);
            printf("Receive timeout, terminating data reception\n");
            break;
        }
        else
        {
            // 出错
            printf("Error receiving data, terminating\n");
            break;
        }
    }

    // 统一处理所有接收到的数据
    if (recvByte_len > 0)
    {
        *processed_data = process_frames(recv_buffer, recvByte_len, result_len, 20);
        return 0;
    }
    else
    {
        *processed_data = NULL;
        *result_len = 0;
        return -1;
    }
}
int offFd(int *fd)
{
    if (close(*fd) == -1)
    {
        perror("Failed to close serial port");
        return -1;
    }
    return 0;
}