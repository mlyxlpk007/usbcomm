#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>  
#include <time.h>
#include "redis_client.h"


#define REDIS_STR_BUF_SIZE  1024
#define REDIS_BLOB_BUF_SIZE (800*1024)

// 错误码定义（便于调用者判断失败原因）
typedef enum {
    REDIS_ERRR_OK = 0,                // 成功
    REDIS_ERR_CONNECT = -1,      // 连接失败
    REDIS_ERR_AUTH = -2,         // 认证失败
    REDIS_ERR_COMMAND = -3,      // 命令执行失败
    REDIS_ERR_TYPE = -4,         // 返回类型不匹配
    REDIS_ERR_MEMORY = -5,       // 内存分配失败
    REDIS_ERR_PARAM = -6,         // 输入参数无效
    REDIS_ERR_KEY = -7
} RedisResult;
static redisContext*  g_redis_ctx = NULL;

static char redis_str_buf[REDIS_STR_BUF_SIZE];

static unsigned char redis_blob_buf[REDIS_BLOB_BUF_SIZE];

// ======================================
// 1. Redis 连接与认证（基础接口 ?
// ======================================
/**
 * @brief 创建 Redis 连接并认 ?
 * @param host: Redis 服务器地址（如 "127.0.0.1" ?
 * @param port: Redis 端口（默 ?6379 ?
 * @param password: 密码（无密码 ?NULL ?
 * @return 成功返回 redisContext 指针，失败返 ?NULL（需调用者用 redisFree 释放 ?
 */
static redisContext* redis_create_conn(const char* host, int port, const char* password) {
    if (!host || port <= 0) {
        fprintf(stderr, "error：Invalid connection parameters（host=%s, port=%d）\n", host, port);
        return NULL;
    }

    // 创建连接
    redisContext* c = redisConnect(host, port);
    if (c == NULL || c->err) {
        char err_msg[128] = {0};
        snprintf(err_msg, sizeof(err_msg), "Connect Redis server failed %s", (c ? c->errstr : "Failed to create a connection object"));
        fprintf(stderr, "error %s\n", err_msg);
        if (c) redisFree(c);
        return NULL;
    }

    // 密码认证（若有密码）
    if (password && strlen(password) > 0) {
        redisReply* reply = (redisReply*)redisCommand(c, "AUTH %s", password);
        if (!reply || reply->type == REDIS_REPLY_ERROR) {
            fprintf(stderr, "error：Redis Authentication failed（password %s）\n", password);
            freeReplyObject(reply);
            redisFree(c);
            return NULL;
        }
        freeReplyObject(reply);
    }

    printf("connect redis server success %s:%d）\n", host, port);
    return c;
}

// ======================================
// 2. int 类型操作接口（Redis 存储为字符串 ?
// ======================================
/**
 * @brief 设置 int 类型数据（存储为字符串）
 * @param c: Redis 连接句柄（redis_create_conn 返回值）
 * @param key: 键名（非空）
 * @param value: 要设置的 int  ?
 * @return RedisResult 错误码（REDIS_ERRR_OK 为成功）
 */
static RedisResult redis_set_int(redisContext* c, const char* key, int value) {
    if (!c || !key || strlen(key) == 0) {
        fprintf(stderr, "error: redis_set_int Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    redisReply* reply = (redisReply*)redisCommand(c, "SET %s %d", key, value);
    if (!reply) {
        fprintf(stderr, "error: redis_set_int Command execution failed(key=%s)\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error: redis_set_int Redis error report(key=%s, err=%s)\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STATUS || strcmp(reply->str, "OK") != 0) {
        fprintf(stderr, "error: redis_set_int Return type exception(key=%s)\n", key);
        ret = REDIS_ERR_TYPE;
    }

    freeReplyObject(reply);
    return ret;
}

/**
 * @brief 读取 int 类型数据（从字符串解析）
 * @param c: Redis 连接句柄
 * @param key: 键名（非空）
 * @param out_value: 输出参数（存储读取到 ?int 值，需提前分配空间 ?
 * @return RedisResult 错误码（REDIS_ERRR_OK 为成功）
 */
static RedisResult redis_get_int(redisContext* c, const char* key, int* out_value) {
    if (!c || !key || strlen(key) == 0 || !out_value) {
        fprintf(stderr, "error：redis_get_int Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    redisReply* reply = (redisReply*)redisCommand(c, "GET %s", key);
    if (!reply) {
        fprintf(stderr, "error：redis_get_int Command execution failed（key=%s）\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_get_int Redis error report（key=%s, err=%s）\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STRING) {
        fprintf(stderr, "error：redis_get_int The return type is not a string（key=%s）\n", key);
        ret = REDIS_ERR_TYPE;
    } else {
        // 字符串转 int（支持正负值）
        *out_value = atoi(reply->str);
    }

    freeReplyObject(reply);
    return ret;
}

// ======================================
// 3. string 类型操作接口（Redis 原生字符串）
// ======================================
/**
 * @brief 设置 string 类型数据（可打印字符 ?
 * @param c: Redis 连接句柄
 * @param key: 键名（非空）
 * @param value: 要设置的字符串（非空 ?
 * @return RedisResult 错误 ?
 */
static RedisResult redis_set_string(redisContext* c, const char* key, const char* value) {
    if (!c || !key || strlen(key) == 0 || !value) {
        fprintf(stderr, "error：redis_set_string Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    redisReply* reply = (redisReply*)redisCommand(c, "SET %s %s", key, value);
    if (!reply) {
        fprintf(stderr, "error：redis_set_string Command execution failed（key=%s）\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_set_string Redis error report（key=%s, err=%s）\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STATUS || strcmp(reply->str, "OK") != 0) {
        fprintf(stderr, "error：redis_set_string Return type exception（key=%s）\n", key);
        ret = REDIS_ERR_TYPE;
    }

    freeReplyObject(reply);
    return ret;
}

/**
 * @brief 读取 string 类型数据
 * @param c: Redis 连接句柄
 * @param key: 键名（非空）
 * @param out_value: 输出参数（存储读取到的字符串，需调用者用 free 释放 ?
 * @param out_len: 输出参数（存储字符串长度，可 ?NULL ?
 * @return RedisResult 错误 ?
 */
static RedisResult redis_get_string(redisContext* c, const char* key, char** out_value, size_t* out_len) {
    if (!c || !key || strlen(key) == 0 || !out_value || !out_len) {
        fprintf(stderr, "error：redis_get_string Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    redisReply* reply = (redisReply*)redisCommand(c, "GET %s", key);
    if (!reply) {
        fprintf(stderr, "error：redis_get_string Command execution failed（key=%s）\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_get_string Redis error report（key=%s, err=%s）\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STRING) {
        fprintf(stderr, "error：redis_get_string The return type is not a string（key=%s）\n", key);
        ret = REDIS_ERR_TYPE;
    } else {
    	if(reply->len >= REDIS_STR_BUF_SIZE)
    	{
			reply->len = REDIS_STR_BUF_SIZE-1;
    	}
        strncpy(redis_str_buf, reply->str, reply->len);
        redis_str_buf[reply->len] = '\0';  // 手动添加结束 ?
        *out_len = reply->len + 1; 
        *out_value = redis_str_buf;
    }

    freeReplyObject(reply);
    return ret;
}

// ======================================
// 4. binary(blob) 类型操作接口（二进制安全 ?
// ======================================
/**
 * @brief 设置 binary(blob) 类型数据（支持非打印字符 ?x00 ?
 * @param c: Redis 连接句柄
 * @param key: 键名（非空）
 * @param data: 二进制数据指针（非空 ?
 * @param data_len: 二进制数据长度（>0 ?
 * @return RedisResult 错误 ?
 */
static RedisResult redis_set_blob(redisContext* c, const char* key, const unsigned char* data, size_t data_len) {
    if (!c || !key || strlen(key) == 0 || !data || data_len == 0) {
        fprintf(stderr, "error：redis_set_blob Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    // 使用 %b 格式化：支持二进制安全（参数 ?数据指针 + 长度 ?
    redisReply* reply = (redisReply*)redisCommand(c, "SET %s %b", key, data, data_len);
    if (!reply) {
        fprintf(stderr, "error：redis_set_blob Command execution failed(key=%s)\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_set_blob Redis error report(key=%s, err=%s)\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STATUS || strcmp(reply->str, "OK") != 0) {
        fprintf(stderr, "error：redis_set_blob Return type exception(key=%s)\n", key);
        ret = REDIS_ERR_TYPE;
    }

    freeReplyObject(reply);
    return ret;
}

/**
 * @brief 读取 binary(blob) 类型数据
 * @param c: Redis 连接句柄
 * @param key: 键名（非空）
 * @param out_data: 输出参数（存储二进制数据，需调用者用 free 释放 ?
 * @param out_len: 输出参数（存储数据长度，非空 ?
 * @return RedisResult 错误 ?
 */
static RedisResult redis_get_blob(redisContext* c, const char* key, unsigned char** out_data, size_t* out_len) {
    if (!c || !key || strlen(key) == 0 || !out_data || !out_len) {
        fprintf(stderr, "error：redis_get_blob Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    redisReply* reply = (redisReply*)redisCommand(c, "GET %s", key);
    if (!reply) {
        fprintf(stderr, "error：redis_get_blob Command execution failed(key=%s)\n", key);
        return REDIS_ERR_COMMAND;
    }

    RedisResult ret = REDIS_ERRR_OK;
    if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_get_blob Redis error report(key=%s, err=%s)\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    } else if (reply->type != REDIS_REPLY_STRING) {
        fprintf(stderr, "error：redis_get_blob The return type is not a string(key=%s)\n", key);
        ret = REDIS_ERR_TYPE;
    } else {
        if(reply->len > REDIS_BLOB_BUF_SIZE)
    	{
			reply->len = REDIS_BLOB_BUF_SIZE;
    	}
        memcpy(redis_blob_buf, reply->str, reply->len);
        *out_len = reply->len; 
        *out_data = redis_blob_buf;
    }

    freeReplyObject(reply);
    return ret;
}

/**
 * @brief 删除单个 Redis 键（使用 UNLINK 异步删除，避免阻塞）
 * @param c: Redis 连接上下 ?
 * @param key: 要删除的 ?
 * @return 0 成功 ?1 失败
 */
static RedisResult  redis_delete_single_key(redisContext* c, const char* key) 
{
    if (c == NULL || key == NULL || strlen(key) == 0) {
        fprintf(stderr, "error：redis_delete_single_key Invalid parameters\n");
        return REDIS_ERR_PARAM;
    }

    // 执行 UNLINK 命令（异步删除，Redis 4.0+ 支持；若版本低于4.0，替换为 DEL ?
    redisReply* reply = (redisReply*)redisCommand(c, "UNLINK %s", key);
    if (!reply) { 
        fprintf(stderr, "error：redis_delete_single_key Command execution failed（key=%s）\n", key);
        return REDIS_ERR_COMMAND;
    }
    RedisResult ret = REDIS_ERRR_OK;
    // 解析结果：UNLINK/DEL 返回整数（成功删除的键数 ?
     if (reply->type == REDIS_REPLY_ERROR) {
        fprintf(stderr, "error：redis_get_blob Redis error report（key=%s, err=%s）\n", key, reply->str);
        ret = REDIS_ERR_COMMAND;
    }
    else if (reply->type == REDIS_REPLY_INTEGER) {
        if (reply->integer == 1) {
            printf("Successfully deleted key %s\n", key);
        } else if (reply->integer == 0) {
            printf("The key does not exist %s\n", key);
            ret = REDIS_ERR_KEY;
        }
    }else {
        printf("Deletion failed %s\n", reply->str);
        freeReplyObject(reply);
        ret = REDIS_ERR_TYPE;
    }

    freeReplyObject(reply); // 释放结果内存
    return ret;
}
/**
 * @brief 删除多个 Redis  ?
 * @param c: Redis 连接上下 ?
 * @param keys: 键数 ?
 * @param key_count: 键的数量
 * @return 0 成功 ?1 失败
 */
/*int redis_delete_multi_keys(redisContext* c, const char** keys, int key_count) {
    if (c == NULL || keys == NULL || key_count <= 0) {
        fprintf(stderr, "error：redis_delete_multi_keys Invalid parameters\n");
        return -1;
    }

    // 构 ?UNLINK 命令（支持多个键 ?
    redisReply* reply = (redisReply*)redisCommand(c, "UNLINK %s", keys[0]);
    for (int i = 1; i < key_count; i++) {
        redisAppendCommand(c, "UNLINK %s", keys[i]); // 批量发送命令，减少网络开销
    }
    // 执行并释放所有命令结 ?
    int success_count = 0;
    void* privdata = NULL;
    while (redisGetReply(c, (void**)&reply) == REDIS_OK) {
        if (reply != NULL) {
            if (reply->type == REDIS_REPLY_INTEGER) {
                success_count += reply->integer;
            }
            freeReplyObject(reply);
        } else {
            break;
        }
    }

    printf("Batch deletion completed: A total of%d keys were successfully deleted (out of a total of%d keys passed in)\n", success_count, key_count);
    return success_count;
}*/


/**
 * @brief 断开 Redis 连接，释放资 ?
 * @param c: Redis 连接上下 ?
 */
static void redis_disconnect(redisContext* c) 
{
    if (c != NULL) {
        redisFree(c);
        c = NULL;
        printf("Redis disconnect\n");
    }
}

int init_kv_storage()
{
	g_redis_ctx = redis_create_conn("127.0.0.1", 6379, NULL);
	if (g_redis_ctx) 
	{
	  	printf("init kv storage success\n");
		return 0;
	}
	else
	{
		fprintf(stderr, "init kv storage falied, connect redis server failed\n");
	   	return -1;
	}
}
int set_kv_int(const char* key, const int value)
{
	if(key == NULL)
		return -3;
	if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_set_int(g_redis_ctx, key, value);
		if (ret == REDIS_ERRR_OK) {
			printf("set int: key=%s, value=%d\n", key, value);
			return 0;
		} else {
			printf("set int failed(error code:%d)\n", ret);
			return -1;
		}
    }
    else
    {
    	printf("set int failed, g_redis_ctx is NULL\n");
		return -2;
    }
}
int get_kv_int(const char* key, int* value)
{
	 if((key == NULL)||(value == NULL))
		return -3;

	 if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_get_int(g_redis_ctx, key, value);
		if (ret == REDIS_ERRR_OK) {
			printf("get int: key=%s, value=%d\n", key, *value);
			return 0;
		} else {
		   printf("get int faild(error code: %d)\n", ret);
		   return -1;
		}
    }
    else
    {
    	printf("get int failed, g_redis_ctx is NULL\n");
		return -2;
    }
}

int set_kv_string(const char* key, const char* value)
{
	if((key == NULL)||(value == NULL))
		return -3;
	if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_set_string(g_redis_ctx, key, value);
		if (ret == REDIS_ERRR_OK) {
			printf("set string: key=%s, value=%s\n", key, value);
			return 0;
		} else {
			printf("set string failed(error code:%d)\n", ret);
			return -1;
		}
    }
    else
    {
    	printf("set string failed, g_redis_ctx is NULL\n");
		return -2;
    }
}
int get_kv_string(const char* key, char** value, size_t* value_len)
{
	 if((key == NULL)||(value_len == NULL))
		return -3;

	 if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_get_string(g_redis_ctx, key, value, value_len);
		if (ret == REDIS_ERRR_OK) {
			printf("get string: key=%s, value=%s(len:%zu)\n", key, *value, *value_len);
			return 0;
		} else {
		   printf("get string faild(error code: %d)\n", ret);
		   return -1;
		}
    }
    else
    {
    	printf("get string failed, g_redis_ctx is NULL\n");
		return -2;
    }
}
int set_kv_blob(const char* key, const unsigned char* value, size_t value_len)
{
	if((key == NULL)||(value == NULL)||(value_len == 0))
     	return -3;
	if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_set_blob(g_redis_ctx, key, value, value_len);
		if (ret == REDIS_ERRR_OK) {
			printf("set blob: key=%s, value=%s(len:%zu)\n", key, value, value_len);
			return 0;
		} else {
			printf("set blob failed(error code:%d)\n", ret);
			return -1;
		}
    }
    else
    {
    	printf("set blob failed, g_redis_ctx is NULL\n");
		return -2;
    }
}
int get_kv_blob(const char* key, unsigned char** value, size_t* value_len)
{
     if((key == NULL)||(value_len == NULL))
     	return -3;
	 if (g_redis_ctx) {
		RedisResult ret = REDIS_ERRR_OK;
		ret = redis_get_blob(g_redis_ctx, key, value, value_len);
		if (ret == REDIS_ERRR_OK) {
			printf("get blob: key=%s(len%zu):", key, *value_len);
			for(int i = 0; i < *value_len; i++)
			{
				printf(" %d", (*value)[i]);
			}
			printf("\n");
			return 0;
		} else {
		   printf("get blob fail (error code: %d)\n", ret);
		   return -1;
		}
    }
    else
    {
    	printf("get blob failed, g_redis_ctx is NULL\n");
		return -2;
    }
}
int deinit_kv_storage()
{
	redis_disconnect(g_redis_ctx);
	printf("deinit kv storage success\n");
	return 0;
}


