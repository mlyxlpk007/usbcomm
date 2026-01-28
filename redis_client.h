#ifndef __REDIS_CLIENT_H__
#define __REDIS_CLIENT_H__

#include "hiredis.h"

extern int init_kv_storage();
extern int set_kv_int(const char* key, const int value);
extern int get_kv_int(const char* key, int* value);
extern int set_kv_string(const char* key, const char* value);
extern int get_kv_string(const char* key, char** value, size_t* value_len);
extern int set_kv_blob(const char* key, const unsigned char* value, size_t value_len);
extern int get_kv_blob(const char* key, unsigned char** value, size_t* value_len);
extern int deinit_kv_storage();

#endif
