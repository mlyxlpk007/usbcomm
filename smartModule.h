#ifndef _SMARTMODULE_H_
#define _SMARTMODULE_H_
#include <stdint.h>
#include <stddef.h>
char *process_frames(uint8_t *recv_buffer, size_t recv_len, size_t *result_len, size_t byteperframe);
int rs485_send(int fd, const uint8_t *data, size_t len);
int rs485_receive(int fd, uint8_t *buffer, size_t len);
int rs485_init(int *fd);
int gainStatusFromRS485(int fd, char **processed_data, size_t *result_len);
#endif