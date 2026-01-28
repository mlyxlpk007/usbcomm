#ifndef _LIGHTSENSOR_H_
#define _LIGHTSENSOR_H_
int i2c_init();
float read_brightness();
void *brightness_thread(void *arg);
void bh_setaddr(bool double_sensor);
int read_brightness_fd(int fd);
int initialize_device(int *fd, uint8_t address);
int initialize();
unsigned int manualIndex(unsigned short index);
unsigned char mapToLevel(unsigned short input);
void set_disable_sensor(int status);
void set_bright_mode(int status);
float read_brightness2();
void set_level_max(int val);
unsigned int manualDerict(unsigned short index);
#endif