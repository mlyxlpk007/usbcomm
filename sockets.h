#ifndef _SOCKETS_H_
#define _SOCKETS_H_
int inint_client(void);
void* socketReadData(void*);
void* init_server(void*);
int send_bad_pixels(long number,char *send_data,int datalength);
#endif