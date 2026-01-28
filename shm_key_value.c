#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <pthread.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/sem.h>
#include <fcntl.h>

#include "hash.h"
#include "shm_key_value.h"
#include "redis_client.h"

#define SHM_FILE "/tmp/shm_file"
#define SEM_FILE "/tmp/sem_file"


int init_semaphore(ShmKeyValue* shm) {
	int fd = -1;
	if(shm == NULL){
    	return -1;
    }
    fd = open(SEM_FILE, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fd == -1){
		if(errno == EEXIST) {
			perror("semaphore file have been exist\n");
		}
		else{
			printf("semaphore file can not unable to process\n");
			return -1;
		}
	}
	close(fd);
    key_t key = ftok(SEM_FILE, 'a');
    if (key == -1) {
        perror("semaphore ftok failed");
        return -1;
    }
    shm->sem_id = semget(key, 1, IPC_CREAT | 0666);
    if (shm->sem_id == -1) {
        perror("semaphore semget failed");
        return -1;
    }
    return 0;
}
int init_share_memory(ShmKeyValue* shm) {
    int fd = -1;
    if(shm == NULL){
    	return -1;
    }
    fd = open(SHM_FILE, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fd == -1){
		if(errno == EEXIST) {
			perror("share memory file have been exist\n");
		}
		else{
			perror("can not unable to process share memory file\n");
			return -1;
		}
	}
	close(fd);
    key_t key = ftok(SHM_FILE, 'a');
    if (key == -1) {
        perror("share memory ftok failed");
        return -1;
    }
    // ŽŽœš»òžœŒÓ¹²ÏíÄÚŽæ
    shm->shm_id = shmget(key, sizeof(SharedData), IPC_CREAT | 0666); //IPC_PRIVATE
    if (shm->shm_id == -1) {
        perror("share memory shmget failed");
        return -1;
    }
    shm->shared_data = (SharedData*)shmat(shm->shm_id, NULL, 0);
    if (!shm->shared_data) {
        perror("share memory shmat failed");
        return -1;
    }
    return 0;
}

int get_hash_index(const char *key) {
    return murmur_hash3_32(key, strlen(key), 0) % HASH_SIZE;
}
int init_shm_kv(ShmKeyValue* shm) {
	int ret = -1;
	if(shm == NULL){
    	return -1;
    }
    ret = init_kv_storage();
	if(ret != 0)
	{
		perror("init_kv_storage failed");
        //return -1;
	}
	ret = init_share_memory(shm);
    if (ret != 0) {
        perror("create share memory failed");
        return -1;
    }
    ret = init_semaphore(shm);
    if (ret != 0) {
        perror("create semaphore failed");
        return -1;
    }
    semctl(shm->sem_id, 0, SETVAL, 1);
    return 0;
}

// ²åÈë/žüÐÂŒüÖµ¶Ô
int put_shm_kv(ShmKeyValue* shm, const char* key, const char* value) {
	int ret;
    struct sembuf sops = {
		.sem_num = 0,   // ²Ù×÷µÚ0žöÐÅºÅÁ¿
		.sem_op = -1,   // P²Ù×÷£šÉêÇë×ÊÔŽ£©
		.sem_flg = 0    // ×èÈûÄ£Êœ
	};
	if(shm == NULL || key == NULL || value == NULL){
    	return -1;
    }
	ret = set_kv_string(key, value);
	if (ret != 0) {
		perror("set_kv_string failed");
	}
	semop(shm->sem_id, &sops, 1);
    int index = get_hash_index(key);
    int original_index = index;
    // ÏßÐÔÌœ²âœâŸö³åÍ»
    while (shm->shared_data->entries[index].is_occupied) {
        if (strcmp(shm->shared_data->entries[index].key, key) == 0) {
            // ŒüÒÑŽæÔÚ£¬žüÐÂÖµ
            strncpy(shm->shared_data->entries[index].value, value, sizeof(shm->shared_data->entries[index].value)-1);
            sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
			semop(shm->sem_id, &sops, 1);
            return 0;
        }
        index = (index + 1) % HASH_SIZE;
        if (index == original_index) {
            // ¹þÏ£±íÒÑÂú
            fprintf(stderr, "Hash table full\n");
            sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
			semop(shm->sem_id, &sops, 1);
            return -1;
        }
    }
    // ²åÈëÐÂŒüÖµ¶Ô
    strncpy(shm->shared_data->entries[index].key, key, sizeof(shm->shared_data->entries[index].key)-1);
    strncpy(shm->shared_data->entries[index].value, value, sizeof(shm->shared_data->entries[index].value)-1);
    shm->shared_data->entries[index].is_occupied = 1;
    sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
	semop(shm->sem_id, &sops, 1);
	return 0;
}

// ²éÑ¯ŒüÖµ¶Ô
const char* get_shm_kv(ShmKeyValue* shm,const char* key) {
    int index = 0;
    int original_index = 0;
    char *ret_str;
	size_t str_len = 0;
	int ret;
    struct sembuf sops = {
		.sem_num = 0,   // ²Ù×÷µÚ0žöÐÅºÅÁ¿
		.sem_op = -1,   // P²Ù×÷£šÉêÇë×ÊÔŽ£©
		.sem_flg = 0    // ×èÈûÄ£Êœ
	};
	
	if(shm == NULL || key == NULL){
    	return NULL;
    }
	ret = get_kv_string(key, &ret_str, &str_len);
	if (ret != 0) {
    	perror("get_kv_string failed");
	} 
	else
	{
		printf("get_kv_string return %s-%uz\n", ret_str, str_len);
		free(ret_str);
		//return ret_str;
	}
	semop(shm->sem_id, &sops, 1);
    index = get_hash_index(key);
    original_index = index;
    while (shm->shared_data->entries[index].is_occupied) {
        if (strcmp(shm->shared_data->entries[index].key, key) == 0) {
            sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
			semop(shm->sem_id, &sops, 1);
            return shm->shared_data->entries[index].value;
        }
        index = (index + 1) % HASH_SIZE;
        if (index == original_index) break;
    }
    sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
	semop(shm->sem_id, &sops, 1);
    return NULL; // ÎŽÕÒµœ
}
// ²éÑ¯ŒüÖµ¶Ô
int del_shm_kv(ShmKeyValue* shm, const char* key) {
    int index = 0;
    int original_index = 0;
    struct sembuf sops = {
		.sem_num = 0,   // ²Ù×÷µÚ0žöÐÅºÅÁ¿
		.sem_op = -1,   // P²Ù×÷£šÉêÇë×ÊÔŽ£©
		.sem_flg = 0    // ×èÈûÄ£Êœ
	};
	if(shm == NULL || key == NULL){
    	return -1;
    }
	semop(shm->sem_id, &sops, 1);
    index = get_hash_index(key);
    original_index = index;
    while (shm->shared_data->entries[index].is_occupied) {
        if (strcmp(shm->shared_data->entries[index].key, key) == 0) {
            memset(shm->shared_data->entries[index].key,'\0',KEY_LEN);
            shm->shared_data->entries[index].is_occupied = 0;
            sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
			semop(shm->sem_id, &sops, 1);
            return 0;
        }
        index = (index + 1) % HASH_SIZE;
        if (index == original_index) break;
    }
    sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
	semop(shm->sem_id, &sops, 1);
    return -1; // ÎŽÕÒµœ
}
// ²éÑ¯ŒüÖµ¶Ô
int del_all_shm_kv(ShmKeyValue* shm) {
    struct sembuf sops = {
		.sem_num = 0,   // ²Ù×÷µÚ0žöÐÅºÅÁ¿
		.sem_op = -1,   // P²Ù×÷£šÉêÇë×ÊÔŽ£©
		.sem_flg = 0    // ×èÈûÄ£Êœ
	};
	if(shm == NULL) {
    	return -1;
    }
	semop(shm->sem_id, &sops, 1);
    memset(shm->shared_data->entries, 0, HASH_SIZE);
    sops.sem_op = 1;    // V²Ù×÷£šÊÍ·Å×ÊÔŽ£©
	semop(shm->sem_id, &sops, 1);
    return 0; // ÎŽÕÒµœ
}
// ·ÖÀë¹²ÏíÄÚŽæ
int detach_shared_memory(ShmKeyValue* shm) {
	int ret = -1;
    if(shm == NULL) {
    	return -1;
    }
    ret = shmdt(shm->shared_data);
    if (ret == -1) {
        perror("share memory shmdt failed"); 
    }
    return ret;
}

// Ïú»Ù¹²ÏíÄÚŽæ
int destroy_shared_memory(ShmKeyValue* shm) {
    int ret = -1;
    if(shm == NULL) {
    	return -1;
    }
    ret = shmctl(shm->shm_id, IPC_RMID, NULL);
    if (ret == -1) {
        perror("share memory shmctl(IPC_RMID) failed"); 
    }
    return ret;
}
// Ïú»ÙÐÅºÅÁ¿
int destroy_semaphore(ShmKeyValue* shm) {
    int ret = -1;
    if(shm == NULL) {
    	return -1;
    }
    ret = semctl(shm->sem_id,0,IPC_RMID);
    if (ret == -1) {
        perror("semaphore semctl(IPC_RMID) failed"); 
    }
    return ret;
}
int deinit_shm_kv(ShmKeyValue* shm){
	int ret = -1;
	if(shm == NULL) {
    	return -1;
    }
	ret = detach_shared_memory(shm);
	if(ret == -1) {
    	return -1;
    }
	ret = destroy_shared_memory(shm);
	if(ret == -1) {
    	return -1;
    }
	ret = destroy_semaphore(shm);
	if(ret == -1) {
    	return -1;
    }
    deinit_kv_storage();
    return 0;
}

