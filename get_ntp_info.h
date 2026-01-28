#ifndef __GET_NTP_INFO_H__
#define  __GET_NTP_INFO_H__

#define NTP_CONF_PATH "/etc/ntp.conf"
#define NTP_SERVICE "ntpd"       // NTP服务名（可改为chronyd）

extern void* get_ntp_info_task(void *para);
extern int set_ntp_conf_server_ip(const char *conf_path, const char *ip1, const char *ip2);

#endif