#ifndef __NTP_H__
#define __NTP_H__
#include <pthread.h>
typedef struct ntp_info
{
	unsigned char ntp_current_mode;
	unsigned int ntp_active_ref_id;
	char ntp_active_ref_name[64];
    unsigned int  ntp_active_offset;
    unsigned int  ntp_date_time; 
    unsigned int  local_date_time; 
    pthread_mutex_t mutex;
}ntp_info_t;

extern int start_ntp_timing_task(char* ntp_ip1, char* ntp_ip2);
extern int set_light_sensor_val(char* fval, char* bval);
#endif /* _NTP_H_ */


