// share_mem.h
#ifndef SHARE_MEM_H
#define SHARE_MEM_H
#include <pthread.h>

// 定义共享数据结构
typedef struct {
    char mode[20];
    int temperature;
    int humidity;
    float voltage;
    char power[8];
    char vms_time[40];
    char ntp_time[40];
    char version_number[32];
    char system_state[20];
    char gps_lat[32];
    char gps_lng[32];
    char door[20];
} MonitorData;

// 定义缓存结构体
typedef struct {
    MonitorData data;  // 包含所有共享数据
} CacheData;

// 函数声明
void init_shared_memory();
void write_to_shared_memory(MonitorData *data);
void read_from_shared_memory(MonitorData *data);
void clear_shared_memory();
void close_shared_memory();
int update_mode(const char *mode);
int update_temperature(int temperature);
int update_humidity(int humidity);
int update_voltage(float voltage);
int update_power(const char *power);
int update_vms_time();
int update_ntp_time(const char *ntp_time);
int update_version_number(const char *version_number);
int update_system_state(const char *system_state);
int update_gps_lat(const char *gps_lat);
int update_gps_lng(const char *gps_lng);
int update_door(const char *door);
void *periodic_update(void *arg);

#endif // SHARE_MEM_H
