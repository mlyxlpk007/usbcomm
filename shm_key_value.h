#ifndef __SHM_KEY_VALUE__
#define __SHM_KEY_VALUE__

#define KEY_LEN      64
#define VALUE_LEN    64
#define HASH_SIZE 256 
#pragma pack(1)
typedef struct {
    char key[KEY_LEN];          
    char value[VALUE_LEN];        
    int is_occupied;       
} HashEntry;
typedef struct SharedData_t {
   HashEntry entries[HASH_SIZE];
} SharedData;
#pragma pack()
typedef struct ShmKeyValue_t {
    SharedData *shared_data; 
    int shm_id; 
    int sem_id;
} ShmKeyValue;
extern int init_shm_kv(ShmKeyValue* shm);
extern int put_shm_kv(ShmKeyValue* shm, const char* key, const char* value);
extern const char* get_shm_kv(ShmKeyValue* shm, const char* key);
extern int del_shm_kv(ShmKeyValue* shm, const char* key);
extern int del_all_shm_kv(ShmKeyValue* shm);
extern int deinit_shm_kv(ShmKeyValue* shm);


#endif
