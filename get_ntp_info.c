#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>
#include <ctype.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/stat.h>
#include <sys/wait.h>


#include "redis_client.h"

// é…ç½®é¡¹ï¼šæ˜¯å¦å¯ç”¨DNSåå‘è§£æï¼ˆå…³é—­å¯æå‡æ€§èƒ½ï¼‰
#define ENABLE_DNS_RESOLVE 1
// æœ€å¤§æ”¯æŒçš„æœåŠ¡å™¨æ•°é‡
#define MAX_SERVER_COUNT 2
// åˆç†çš„ç¼“å†²åŒºå¤§å°ï¼ˆntpqè¾“å‡ºé€šå¸¸è¾ƒå°ï¼‰
#define BUF_SIZE 1024
// é…ç½®é¡¹

// ¶¨Òå ntpEntStatus ºËĞÄÈ¡Öµ£¨²Î¿¼ SNMP NTP-MIB ¹æ·¶£©
#define NTP_ENT_STATUS_ACTIVE       1   // Õı³£ÔËĞĞÇÒÍ¬²½
#define NTP_ENT_STATUS_INACTIVE     2   // Î´ÔËĞĞ»òÎ´Í¬²½
#define NTP_ENT_STATUS_UNAVAILABLE  4   // ´æÔÚµ«²»¿ÉÓÃ

// ¶¨Òå ntpEntSystemType È¡Öµ£¨²Î¿¼ SNMP NTP-MIB ¹æ·¶£©
#define NTP_ENT_SYSTEM_TYPE_UNIX     3   // UNIX ÀàÏµÍ³£¨Linux¡¢FreeBSD µÈ£©
#define NTP_ENT_SYSTEM_TYPE_WINDOWS  5   // Windows ÏµÍ³
#define NTP_ENT_SYSTEM_TYPE_MACOS    6   // macOS ÏµÍ³
#define NTP_ENT_SYSTEM_TYPE_OTHER     1   // ÆäËûÏµÍ³

// å®šä¹‰å­˜å‚¨assidå’Œreachçš„ç»“æ„ä½“ï¼ˆassidæ˜¯ç¬¬äºŒåˆ—çš„å…³è”IDï¼‰
typedef struct {
    int assid;            // NTPå…³è”IDï¼ˆç¬¬äºŒåˆ—ï¼‰
    bool reach;           // reachçŠ¶æ€ï¼ˆç¬¬å…«åˆ—ï¼štrue=yesï¼Œfalse=noï¼‰
} NtpAssocReach;

// å®šä¹‰NTPè¯¦ç»†çŠ¶æ€ç»“æ„ä½“
typedef struct {
    int         ntpAssocId;          // å…³è”IDï¼ˆassidï¼‰
    char        ntpAssocName[64];    // å¯¹ç­‰ä½“åç§°ï¼ˆåå‘è§£æè·å–ï¼‰
    char        ntpAssocRefId[16];   // å‚è€ƒIDï¼ˆIP/æ ‡è¯†ï¼‰
    char        ntpAssocAddressType[8]; // åœ°å€ç±»å‹ï¼ˆIPv4/IPv6ï¼‰
    char        ntpAssocAddress[32]; // å¯¹ç­‰ä½“åœ°å€ï¼ˆip:portï¼‰
    double      ntpAssocOffset;      // æ—¶é—´åç§»ï¼ˆmsï¼‰
    int         ntpAssocStratum;     // NTPå±‚çº§
    double      ntpAssocStatusJitter;// æŠ–åŠ¨ï¼ˆmsï¼‰
    double      ntpAssocStatusDelay; // å»¶è¿Ÿï¼ˆmsï¼‰
    int         err_code;            // é”™è¯¯ç ï¼š0=æˆåŠŸï¼Œé0=å¤±è´¥
    char        err_msg[128];        // é”™è¯¯ä¿¡æ¯
} NtpAssocInfo;

// é”™è¯¯ç±»å‹æšä¸¾
typedef enum {
    PARSE_ERR_NONE = 1,
    PARSE_ERR_NULL_INPUT,
    PARSE_ERR_ASSOCID_MISSING,
    PARSE_ERR_STRATUM_MISSING,
    PARSE_ERR_SRCADR_MISSING,
    PARSE_ERR_SRCPORT_MISSING,
    PARSE_ERR_REFID_MISSING,
    PARSE_ERR_CMD_EXEC
} ParseError;

// ¶¨Òå½á¹¹Ìå´æ´¢ËùÓĞ NTP ×´Ì¬ĞÅÏ¢
typedef struct {
    // Ô­ÓĞ×Ö¶Î£¨±£³Ö²»±ä£©
    int ent_status;                  // ntpEntStatus£ººËĞÄ×´Ì¬
    int current_mode;                // ntpEntStatusCurrentMode£ºµ±Ç°ÔËĞĞÄ£Ê½
    int leap_second;                 // ntpEntStatusLeapSecond£ºÈòÃë×´Ì¬
    int leap_sec_direction;          // ntpEntStatusLeapSecDirection£ºÈòÃë·½Ïò
    unsigned long in_pkts;           // ntpEntStatusInPkts£ºÊäÈëÊı¾İ°üÊıÁ¿
    unsigned long out_pkts;          // ntpEntStatusOutPkts£ºÊä³öÊı¾İ°üÊıÁ¿
    unsigned long bad_version;       // ntpEntStatusBadVersion£º´íÎó°æ±¾Êı¾İ°üÊıÁ¿
    unsigned long protocol_error;    // ntpEntStatusProtocolError£ºĞ­Òé´íÎóÊı¾İ°üÊıÁ¿
    unsigned long notifications;     // ntpEntStatusNotifications£º·¢ËÍµÄÍ¨ÖªÊıÁ¿
    int stratum;                     // ntpEntStatusStratum£º²ã¼¶
    char active_ref_source_id[20];   // ntpEntStatusActiveRefSourceId£º»îÔ¾²Î¿¼Ô´ID£¨refid£©
    char acf_source_name[50];        // ntpEntStatusAcfSourceName£º»îÔ¾²Î¿¼Ô´Ãû³Æ
    int num_ref_sources;             // ntpEntStatusNumberOfRefSources£º²Î¿¼Ô´ÊıÁ¿
    double dispersion;               // ntpEntStatusDispersion£ºÉ«É¢£¨rootdisp£©
    unsigned long entity_uptime;     // ntpEntStatusEntityUptime£ºÊµÌåÔËĞĞÊ±¼ä£¨Ãë£©
    char date_time[30];              // ntpEntStatusDateTime£ºµ±Ç°ÈÕÆÚÊ±¼ä
    double active_offset;            // ntpEntStatusActiveOffset£º»îÔ¾Æ«ÒÆÁ¿

    // ĞÂÔö×Ö¶Î
    char software_name[20];          // ntpEntSoftwareName£ºÈí¼şÃû³Æ£¨Èç ntpd£©
    char software_version[30];       // ntpEntSoftwareVersion£ºÈí¼ş°æ±¾
    char software_vendor[50];        // ntpEntSoftwareVendor£ºÈí¼ş¹©Ó¦ÉÌ
    int system_type;                 // ntpEntSystemType£ºÏµÍ³ÀàĞÍ£¨Ã¶¾ÙÖµ£©
    int heartbeat_interval;          // ntpEntHeartbeatInterval£ºĞÄÌø¼ä¸ô£¨Ãë£©
    unsigned short notif_bits;       // ntpEntNotifBits£ºÍ¨ÖªÆôÓÃÎ»Í¼£¨16Î»£©
    char notif_message[100];         // ntpEntNotifMessage£º×î½üÍ¨ÖªÏûÏ¢
} NtpEntStatusInfo;

static NtpEntStatusInfo info = {0}; // ³õÊ¼»¯ËùÓĞ×Ö¶ÎÎª0
static NtpAssocInfo info_list[MAX_SERVER_COUNT];

/**
 * @brief è·³è¿‡ç©ºç™½å­—ç¬¦ï¼ˆç©ºæ ¼ã€åˆ¶è¡¨ç¬¦ã€æ¢è¡Œç­‰ï¼‰
 * ä¼˜åŒ–ï¼šç›´æ¥è¿”å›æŒ‡é’ˆï¼Œå‡å°‘å‡½æ•°è°ƒç”¨å¼€é”€
 */
static inline char* skip_whitespace(char *str) {
    while (str && *str && isspace((unsigned char)*str)) {
        str++;
    }
    return str;
}

/**
 * @brief å‹ç¼©å¤šç©ºæ ¼ä¸ºå•ä¸ªç©ºæ ¼ï¼ˆç”¨äºåˆ—åˆ†å‰²ï¼‰
 */
static inline void compress_whitespace(char *str) {
    if (!str) return;
    char *dst = str;
    bool in_space = false;
    while (*str) {
        if (isspace((unsigned char)*str)) {
            if (!in_space) {
                *dst++ = ' ';
                in_space = true;
            }
        } else {
            *dst++ = *str;
            in_space = false;
        }
        str++;
    }
    *dst = '\0';
}

/**
 * @brief æ‰§è¡Œç³»ç»Ÿå‘½ä»¤å¹¶æ•è·è¾“å‡ºï¼ˆä¼˜åŒ–ï¼šä½¿ç”¨freadå‡å°‘å†…å­˜æ‹·è´ï¼Œç¼“å†²åŒºå¤ç”¨ï¼‰
 * @return æˆåŠŸè¿”å›è¯»å–çš„å­—èŠ‚æ•°ï¼Œå¤±è´¥è¿”å›-1
 */
ssize_t exec_cmd(const char *cmd, char *output, size_t out_len) {
    if (!cmd || !output || out_len == 0) {
        return -1;
    }

    memset(output, 0, out_len);
    FILE *fp = popen(cmd, "r");
    if (!fp) {
        return -1;
    }

    // ä¼˜åŒ–ï¼šä½¿ç”¨freadç›´æ¥è¯»å–ï¼Œå‡å°‘fgetsçš„å¤šæ¬¡è°ƒç”¨å’Œstrcatçš„å†…å­˜æ‹·è´
    ssize_t read_len = fread(output, 1, out_len - 1, fp);
    pclose(fp);

    return read_len > 0 ? read_len : -1;
}

/**
 * @brief è§£æntpq -c associations -nè¾“å‡ºï¼Œæå–assidï¼ˆç¬¬äºŒåˆ—ï¼‰å’Œreachï¼ˆç¬¬å…«åˆ—ï¼‰
 * ä¿®å¤ï¼šæŒ‰åˆ—ç´¢å¼•æå–ï¼Œè·³è¿‡è¡¨å¤´è¡Œï¼Œé€‚é…å®é™…è¾“å‡ºæ ¼å¼
 */
bool parse_associations(char *assoc_output, NtpAssocReach *assoc_list, int max_list_len, int *count) {
    if (!assoc_output || !assoc_list || !count || max_list_len <= 0) {
        return false;
    }

    *count = 0;
    char *line = assoc_output;
    char *line_end = NULL;

    // éå†æ¯ä¸€è¡Œï¼Œè·³è¿‡è¡¨å¤´è¡Œï¼ˆåŒ…å«"ind assid"æˆ–"===="çš„è¡Œï¼‰
    while ((line_end = strchr(line, '\n')) != NULL && *count < max_list_len) {
        *line_end = '\0'; // ä¸´æ—¶æˆªæ–­ä¸ºå•è¡Œ
        char *trimmed_line = skip_whitespace(line);

        // è·³è¿‡ç©ºè¡Œã€è¡¨å¤´è¡Œï¼ˆåŒ…å«"ind assid"æˆ–"===="ï¼‰
        if (*trimmed_line == '\0' || strstr(trimmed_line, "ind assid") != NULL || strstr(trimmed_line, "====") != NULL) {
            line = line_end + 1;
            continue;
        }

        // å‹ç¼©å¤šç©ºæ ¼ä¸ºå•ä¸ªç©ºæ ¼ï¼Œä¾¿äºæŒ‰åˆ—åˆ†å‰²
        char line_copy[BUF_SIZE] = {0};
        strncpy(line_copy, trimmed_line, sizeof(line_copy) - 1);
        compress_whitespace(line_copy);

        // æŒ‰ç©ºæ ¼åˆ†å‰²åˆ—ï¼Œæå–ç¬¬äºŒåˆ—ï¼ˆassidï¼‰å’Œç¬¬å…«åˆ—ï¼ˆreachï¼‰
        char *col = strtok(line_copy, " ");
        int col_idx = 0;
        int assid = -1;
        bool reach = false;

        while (col != NULL) {
            col_idx++;
            // ç¬¬äºŒåˆ—ï¼šassidï¼ˆæ•°å­—ï¼‰
            if (col_idx == 2) {
                if (isdigit((unsigned char)*col)) {
                    assid = atoi(col);
                }
            }
            // ç¬¬å…«åˆ—ï¼šreachï¼ˆyes/noï¼‰
            else if (col_idx == 5) {
                if (strcmp(col, "yes") == 0) {
                    reach = true;
                } else if (strcmp(col, "no") == 0) {
                    reach = false;
                }
            }
            col = strtok(NULL, " ");
        }

        // ä»…å­˜å‚¨æœ‰æ•ˆassidï¼ˆé-1ï¼‰
        if (assid != -1) {
            assoc_list[*count].assid = assid;
            assoc_list[*count].reach = reach;
            (*count)++;
        }

        line = line_end + 1; // ç§»åŠ¨åˆ°ä¸‹ä¸€è¡Œ
    }

    return *count > 0;
}

/**
 * @brief ä»å­—ç¬¦ä¸²ä¸­æå–æ•´æ•°ï¼ˆä¼˜åŒ–ï¼šç›´æ¥éå†ï¼Œå‡å°‘strstrè°ƒç”¨ï¼‰
 */
int extract_int_from_line(const char *input, const char *key, ParseError *error) {
    if (!input || !key) {
        if (error) *error = PARSE_ERR_NULL_INPUT;
        return -1;
    }

    const char *pos = strstr(input, key);
    if (!pos) {
        if (error) {
            if (strcmp(key, "associd=") == 0) *error = PARSE_ERR_ASSOCID_MISSING;
            else if (strcmp(key, "stratum=") == 0) *error = PARSE_ERR_STRATUM_MISSING;
        }
        return -1;
    }

    pos += strlen(key);
    const char *num_ptr = skip_whitespace((char*)pos);

    // ä¼˜åŒ–ï¼šatoiæ¯”sscanfæ›´è½»é‡
    return atoi(num_ptr);
}

/**
 * @brief ä»å­—ç¬¦ä¸²ä¸­æå–æµ®ç‚¹æ•°ï¼ˆä¼˜åŒ–ï¼šç›´æ¥éå†ï¼Œå‡å°‘strstrè°ƒç”¨ï¼‰
 */
double extract_double_from_line(const char *input, const char *key) {
    if (!input || !key) {
        return -1.0;
    }

    const char *pos = strstr(input, key);
    if (!pos) {
        return -1.0;
    }

    pos += strlen(key);
    const char *num_ptr = skip_whitespace((char*)pos);

    // ä¼˜åŒ–ï¼šatofæ¯”sscanfæ›´è½»é‡
    return atof(num_ptr);
}

/**
 * @brief ä»å­—ç¬¦ä¸²ä¸­æå–å­—ç¬¦ä¸²ï¼ˆä¼˜åŒ–ï¼šå‡å°‘åˆ†éš”ç¬¦éå†ï¼Œç›´æ¥æˆªæ–­ï¼‰
 */
bool extract_string_from_line(const char *input, const char *key, char *output, size_t out_len, ParseError *error) {
    if (!input || !key || !output || out_len == 0) {
        if (error) *error = PARSE_ERR_NULL_INPUT;
        return false;
    }

    const char *pos = strstr(input, key);
    if (!pos) {
        if (error) {
            if (strcmp(key, "srcadr=") == 0) *error = PARSE_ERR_SRCADR_MISSING;
            else if (strcmp(key, "srcport=") == 0) *error = PARSE_ERR_SRCPORT_MISSING;
            else if (strcmp(key, "refid=") == 0) *error = PARSE_ERR_REFID_MISSING;
        }
        return false;
    }

    pos += strlen(key);
    const char *start_ptr = skip_whitespace((char*)pos);
    const char *end_ptr = start_ptr;

    // ä¼˜åŒ–ï¼šä»…éå†åˆ°ç¬¬ä¸€ä¸ªåˆ†éš”ç¬¦ï¼ˆ, \t ; \nï¼‰ï¼Œå‡å°‘strpbrkè°ƒç”¨
    while (*end_ptr && !strchr(",\t;\n", *end_ptr)) {
        end_ptr++;
    }

    size_t len = end_ptr - start_ptr;
    if (len == 0 || len >= out_len) {
        len = out_len - 1;
    }

    memset(output, 0, out_len);
    strncpy(output, start_ptr, len);
    output[len] = '\0';

    return true;
}

#if ENABLE_DNS_RESOLVE
/**
 * @brief é€šè¿‡IPåœ°å€åå‘è§£æä¸»æœºåï¼ˆLinuxåŸç”Ÿï¼‰
 */
bool resolve_hostname(const char *ip, char *hostname, size_t len) {
    if (!ip || !hostname || len == 0) {
        return false;
    }

    memset(hostname, 0, len);

    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;    // æ”¯æŒIPv4/IPv6
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(ip, NULL, &hints, &res) != 0) {
        return false;
    }

    char host[NI_MAXHOST];
    int ret = getnameinfo(res->ai_addr, res->ai_addrlen, host, NI_MAXHOST, NULL, 0, NI_NAMEREQD);
    freeaddrinfo(res);

    if (ret != 0) {
        return false;
    }

    strncpy(hostname, host, len - 1);
    hostname[len - 1] = '\0';
    return true;
}
#endif

/**
 * @brief è·å–è§£æé”™è¯¯çš„æè¿°ä¿¡æ¯
 */
static inline const char* get_parse_error_desc(ParseError err) {
    switch (err) {
        case PARSE_ERR_NONE: return "æ— é”™è¯¯";
        case PARSE_ERR_NULL_INPUT: return "è¾“å…¥å‚æ•°ä¸ºç©º";
        case PARSE_ERR_ASSOCID_MISSING: return "ç¼ºå¤±associdå­—æ®µ";
        case PARSE_ERR_STRATUM_MISSING: return "ç¼ºå¤±stratumå­—æ®µ";
        case PARSE_ERR_SRCADR_MISSING: return "ç¼ºå¤±srcadrå­—æ®µ";
        case PARSE_ERR_SRCPORT_MISSING: return "ç¼ºå¤±srcportå­—æ®µ";
        case PARSE_ERR_REFID_MISSING: return "ç¼ºå¤±refidå­—æ®µ";
        case PARSE_ERR_CMD_EXEC: return "å‘½ä»¤æ‰§è¡Œå¤±è´¥";
        default: return "æœªçŸ¥é”™è¯¯";
    }
}

/**
 * @brief å°†ç»“æœå†™å…¥æ—¥å¿—æ–‡ä»¶ï¼ˆä¼˜åŒ–ï¼šæ‰¹é‡å†™å…¥ï¼Œå‡å°‘fopen/fcloseæ¬¡æ•°ï¼‰
 */
void write_log(const NtpAssocInfo *info_list, int count) {
    if (!info_list || count <= 0) {
        return;
    }

    // ä¼˜åŒ–ï¼šä¸€æ¬¡æ€§æ‰“å¼€æ–‡ä»¶ï¼Œå†™å…¥æ‰€æœ‰ç»“æœï¼Œå‡å°‘fopen/fcloseçš„IOå¼€é”€
    FILE *fp = fopen("ntp_status.log", "w");
    if (!fp) {
        return;
    }

    fprintf(fp, "=== NTPçŠ¶æ€æ—¥å¿— === %s\n\n", __TIME__ " " __DATE__);

    for (int i = 0; i < count; i++) {
        const NtpAssocInfo *info = &info_list[i];
        if (info->err_code == 0) {
            fprintf(fp, "=== NTPå…³è”ID %d è¯¦ç»†çŠ¶æ€ ===\n", info->ntpAssocId);
            fprintf(fp, "ntpAssocId:          %d\n", info->ntpAssocId);
            fprintf(fp, "ntpAssocName:        %s\n", info->ntpAssocName);
            fprintf(fp, "ntpAssocRefId:       %s\n", info->ntpAssocRefId);
            fprintf(fp, "ntpAssocAddressType: %s\n", info->ntpAssocAddressType);
            fprintf(fp, "ntpAssocAddress:     %s\n", info->ntpAssocAddress);
            fprintf(fp, "ntpAssocOffset:      %.3f ms\n", info->ntpAssocOffset);
            fprintf(fp, "ntpAssocStratum:     %d\n", info->ntpAssocStratum);
            fprintf(fp, "ntpAssocStatusJitter: %.3f ms\n", info->ntpAssocStatusJitter);
            fprintf(fp, "ntpAssocStatusDelay:  %.3f ms\n", info->ntpAssocStatusDelay);
            fprintf(fp, "=====================================\n\n");
        } else {
            fprintf(fp, "NTPå…³è”ID %dï¼šè§£æå¤±è´¥ï¼ˆ%sï¼‰\n\n", info->ntpAssocId, info->err_msg);
        }
    }

    fclose(fp);
}

/**
 * @brief è§£æntpq -c "rv <assid>"è¾“å‡ºï¼Œå¡«å……è¯¦ç»†çŠ¶æ€ç»“æ„ä½“ï¼ˆä¼˜åŒ–ï¼šå‡å°‘å†—ä½™æ“ä½œï¼‰
 */
bool parse_ntp_assoc_info(const char *ntpq_output, NtpAssocInfo *info, ParseError *error) {
    ParseError err = PARSE_ERR_NONE;
    if (error) *error = PARSE_ERR_NONE;

    if (!ntpq_output || !info) {
        err = PARSE_ERR_NULL_INPUT;
        if (error) *error = err;
        return false;
    }

    memset(info, 0, sizeof(NtpAssocInfo));

    // æå–associdï¼ˆæ³¨æ„ï¼šrvè¾“å‡ºä¸­æ˜¯associd=xxxï¼Œå¯¹åº”ç¬¬äºŒåˆ—çš„assidï¼‰
    info->ntpAssocId = extract_int_from_line(ntpq_output, "associd=", &err);
    if (info->ntpAssocId == -1) {
        if (error) *error = err;
        return false;
    }

    // æå–refid
    if (!extract_string_from_line(ntpq_output, "refid=", info->ntpAssocRefId, sizeof(info->ntpAssocRefId), &err)) {
        if (error) *error = err;
        return false;
    }

    // æå–srcadrå’Œsrcport
    char srcadr[INET6_ADDRSTRLEN] = {0};
    char srcport[8] = {0};
    if (!extract_string_from_line(ntpq_output, "srcadr=", srcadr, sizeof(srcadr), &err)) {
        if (error) *error = err;
        return false;
    }
    if (!extract_string_from_line(ntpq_output, "srcport=", srcport, sizeof(srcport), &err)) {
        if (error) *error = err;
        return false;
    }

    // ä¼˜åŒ–ï¼šsnprintfç›´æ¥æ‹¼æ¥ï¼Œå‡å°‘ä¸­é—´å˜é‡
    snprintf(info->ntpAssocAddress, sizeof(info->ntpAssocAddress), "%s:%s", srcadr, srcport);

    // ç¡®å®šåœ°å€ç±»å‹ï¼ˆIPv4/IPv6ï¼‰
    if (strchr(srcadr, ':') != NULL) {
        strncpy(info->ntpAssocAddressType, "IPv6", sizeof(info->ntpAssocAddressType) - 1);
    } else {
        strncpy(info->ntpAssocAddressType, "IPv4", sizeof(info->ntpAssocAddressType) - 1);
    }

    // ä¼˜åŒ–ï¼šæ ¹æ®å®æ§åˆ¶æ˜¯å¦å¯ç”¨DNSè§£æ
    #if ENABLE_DNS_RESOLVE
    if (!resolve_hostname(srcadr, info->ntpAssocName, sizeof(info->ntpAssocName))) {
        strncpy(info->ntpAssocName, "unkown", sizeof(info->ntpAssocName) - 1);
    }
    #else
    strncpy(info->ntpAssocName, "Disable DNS resolution", sizeof(info->ntpAssocName) - 1);
    #endif

    // æå–æ—¶é—´åç§»ã€å±‚çº§ã€æŠ–åŠ¨ã€å»¶è¿Ÿ
    info->ntpAssocOffset = extract_double_from_line(ntpq_output, "offset=");
    info->ntpAssocStratum = extract_int_from_line(ntpq_output, "stratum=", &err);
    if (info->ntpAssocStratum == -1) {
        if (error) *error = err;
        return false;
    }
    info->ntpAssocStatusJitter = extract_double_from_line(ntpq_output, "jitter=");
    info->ntpAssocStatusDelay = extract_double_from_line(ntpq_output, "delay=");

    return true;
}

/**
 * @brief ¼ì²é ntpd ½ø³ÌÊÇ·ñÔËĞĞ
 * @return 1: ÔËĞĞ£¬0: Î´ÔËĞĞ£¬-1: ¼ì²éÊ§°Ü
 */
int is_ntpd_running() {
    FILE *fp;
    char buf[128] = {0};

    // Ö´ĞĞ pgrep ÃüÁî¼ì²é ntpd ½ø³Ì
    fp = popen("pgrep -x ntpd", "r");
    if (fp == NULL) {
        perror("popen(pgrep) failed");
        return -1;
    }

    // ¶ÁÈ¡ÃüÁîÊä³ö£¨ÈôÓĞÊä³öÔò½ø³Ì´æÔÚ£©
    int ret = (fgets(buf, sizeof(buf), fp) != NULL) ? 1 : 0;
    pclose(fp);
    return ret;
}

/**
 * @brief ½« NTP Ê±¼ä´Á×ª»»Îª¿É¶ÁÈÕÆÚÊ±¼ä
 * @param ntp_timestamp NTP Ê±¼ä´Á×Ö·û´®£¨¸ñÊ½£ºe8d3f4a1.12345678£©
 * @param datetime Êä³öµÄ¸ñÊ½»¯ÈÕÆÚÊ±¼ä×Ö·û´®£¨³¤¶ÈÖÁÉÙ 30£©
 */
void ntp_timestamp_to_datetime(const char *ntp_timestamp, char *datetime) {
    if (!ntp_timestamp || !datetime) return;

    char sec_hex[9] = {0};
    char frac_hex[9] = {0};
    unsigned long long sec_dec;
    double frac_dec;
    time_t epoch;
    struct tm *tm_info;

    // ÌáÈ¡ÃëºÍĞ¡Êı²¿·Ö
    sscanf(ntp_timestamp, "%8[0-9a-f].%8[0-9a-f]", sec_hex, frac_hex);

    // ×ª»»Ãë²¿·ÖÎªÊ®½øÖÆ£¨NTP Ê±¼ä´Á´Ó 1900-01-01 ¿ªÊ¼£¬Ğè¼õÈ¥ 70 ÄêµÄÃëÊı×ª»»Îª Unix Ê±¼ä´Á£©
    sscanf(sec_hex, "%llx", &sec_dec);
    epoch = (time_t)(sec_dec - 2208988800ULL);  // 2208988800 = 70Äê*365Ìì*24Ğ¡Ê±*3600Ãë£¨ºöÂÔÈòÄê£©

    // ×ª»»Ğ¡Êı²¿·ÖÎªÊ®½øÖÆ£¨ÓÃÓÚºÁÃë£©
    sscanf(frac_hex, "%llx", &sec_dec);
    frac_dec = (double)sec_dec / 0x100000000ULL;  // 2^32 = 4294967296

    // ¸ñÊ½»¯ÈÕÆÚÊ±¼ä
    tm_info = localtime(&epoch);
    if (tm_info) {
        strftime(datetime, 30, "%Y-%m-%d %H:%M:%S", tm_info);
        // Ìí¼ÓºÁÃë£¨±£Áô3Î»Ğ¡Êı£©
        char ms_str[10] = {0};
        snprintf(ms_str, sizeof(ms_str), ".%03d", (int)(frac_dec * 1000));
        strcat(datetime, ms_str);
    } else {
        strcpy(datetime, "Invalid datetime");
    }
}

/**
 * @brief »ñÈ¡ NTP Èí¼şĞÅÏ¢£¨Ãû³Æ¡¢°æ±¾¡¢¹©Ó¦ÉÌ£©
 * @param info Ö¸Ïò NtpEntStatusInfo ½á¹¹ÌåµÄÖ¸Õë
 */
void get_ntp_software_info(NtpEntStatusInfo *info) {
    FILE *fp;
    char buf[256] = {0};
    char *ptr = NULL;

    // Ö´ĞĞ ntpq -c "version" »ñÈ¡Èí¼şĞÅÏ¢
    fp = popen("ntpq -c \"version\" localhost", "r");
    if (fp == NULL) {
        perror("popen(ntpq version) failed");
        strcpy(info->software_name, "unknown");
        strcpy(info->software_version, "unknown");
        strcpy(info->software_vendor, "unknown");
        return;
    }

    // ¶ÁÈ¡Êä³ö£¨Ê¾Àı£ºntpd 4.2.8p15@1.3728-o Tue Mar 16 12:34:56 UTC 2023 (1)£©
    if (fgets(buf, sizeof(buf), fp) != NULL) {
        // ÌáÈ¡Èí¼şÃû³Æ£¨µÚÒ»¸öµ¥´Ê£©
        sscanf(buf, "%19s", info->software_name);

        // ÌáÈ¡°æ±¾ºÅ£¨µÚ¶ş¸öµ¥´Ê£©
        ptr = strtok(buf, " ");
        if (ptr != NULL) {
            ptr = strtok(NULL, " ");
            if (ptr != NULL) {
                strncpy(info->software_version, ptr, sizeof(info->software_version) - 1);
            }
        }

        // ¹©Ó¦ÉÌ£ºntpd ¶ÔÓ¦ NTP.org£¬chronyd ¶ÔÓ¦ chrony project
        if (strcmp(info->software_name, "ntpd") == 0) {
            strcpy(info->software_vendor, "NTP.org");
        } else if (strcmp(info->software_name, "chronyd") == 0) {
            strcpy(info->software_vendor, "chrony project");
        } else {
            strcpy(info->software_vendor, "unknown");
        }
    }

    pclose(fp);
}

/**
 * @brief »ñÈ¡ÏµÍ³ÀàĞÍ£¨Ó³Éäµ½ ntpEntSystemType£©
 * @return ÏµÍ³ÀàĞÍÃ¶¾ÙÖµ
 */
int get_system_type() {
    FILE *fp;
    char buf[128] = {0};

    // Ö´ĞĞ uname -s »ñÈ¡ÏµÍ³ÀàĞÍ
    fp = popen("uname -s", "r");
    if (fp == NULL) {
        perror("popen(uname -s) failed");
        return NTP_ENT_SYSTEM_TYPE_OTHER;
    }

    if (fgets(buf, sizeof(buf), fp) != NULL) {
        // È¥³ı»»ĞĞ·û
        buf[strcspn(buf, "\n")] = 0;

        // Ó³ÉäÏµÍ³ÀàĞÍ
        if (strcmp(buf, "Linux") == 0) {
            pclose(fp);
            return NTP_ENT_SYSTEM_TYPE_UNIX;
        } else if (strcmp(buf, "Windows_NT") == 0) {
            pclose(fp);
            return NTP_ENT_SYSTEM_TYPE_WINDOWS;
        } else if (strcmp(buf, "Darwin") == 0) {
            pclose(fp);
            return NTP_ENT_SYSTEM_TYPE_MACOS;
        }
    }

    pclose(fp);
    return NTP_ENT_SYSTEM_TYPE_OTHER;
}

/**
 * @brief »ñÈ¡ÍêÕûµÄ NTP ÊµÌå×´Ì¬ĞÅÏ¢
 * @return NtpEntStatusInfo ½á¹¹Ìå£¬°üº¬ËùÓĞ×´Ì¬×Ö¶Î
 */
NtpEntStatusInfo* get_ntp_ent_status() {
    FILE *fp;
    char buf[512] = {0};
    char *ptr = NULL;
    memset(&info, 0 , sizeof(NtpEntStatusInfo));
    // ²½Öè1£º¼ì²é ntpd ÊÇ·ñÔËĞĞ
    int ntpd_running = is_ntpd_running();
    if (ntpd_running == -1 || ntpd_running == 0) {
        info.ent_status = NTP_ENT_STATUS_INACTIVE;
        return &info;
    }

    // ²½Öè2£º»ñÈ¡ NTP Èí¼şĞÅÏ¢£¨Ãû³Æ¡¢°æ±¾¡¢¹©Ó¦ÉÌ£©
    get_ntp_software_info(&info);

    // ²½Öè3£º»ñÈ¡ÏµÍ³ÀàĞÍ
    info.system_type = get_system_type();
    // ²½Öè4£ºÖ´ĞĞ ntpq -c "rv 0" »ñÈ¡ÍêÕû×´Ì¬±äÁ¿
    fp = popen("ntpq -c \"rv 0\" localhost", "r");
    if (fp == NULL) {
        perror("popen(ntpq rv 0) failed");
        info.ent_status = NTP_ENT_STATUS_UNAVAILABLE;
        return &info;
    }

    // ²½Öè5£ºÖğĞĞ½âÎö ntpq Êä³ö£¬ÌáÈ¡¸÷×´Ì¬×Ö¶Î
    while (fgets(buf, sizeof(buf), fp) != NULL) {
        // Ô­ÓĞ×Ö¶Î½âÎö£¨±£³Ö²»±ä£©
        if ((ptr = strstr(buf, "mode=")) != NULL) {
            sscanf(ptr, "mode=%d", &info.current_mode);
        }
        if ((ptr = strstr(buf, "leap=")) != NULL) {
            sscanf(ptr, "leap=%d", &info.leap_second);
            info.leap_sec_direction = info.leap_second;
        }
        if ((ptr = strstr(buf, "inpkts=")) != NULL) {
            sscanf(ptr, "inpkts=%lu", &info.in_pkts);
        }
        if ((ptr = strstr(buf, "outpkts=")) != NULL) {
            sscanf(ptr, "outpkts=%lu", &info.out_pkts);
        }
        if ((ptr = strstr(buf, "badver=")) != NULL) {
            sscanf(ptr, "badver=%lu", &info.bad_version);
        }
        if ((ptr = strstr(buf, "procerr=")) != NULL) {
            sscanf(ptr, "procerr=%lu", &info.protocol_error);
        }
        if ((ptr = strstr(buf, "trap2cnt=")) != NULL) {
            sscanf(ptr, "trap2cnt=%lu", &info.notifications);
        }
        if ((ptr = strstr(buf, "status=")) != NULL) {
            char status_hex[5] = {0};
            sscanf(ptr, "status=%4s", status_hex);
            if (strlen(status_hex) == 4 && status_hex[2] == '1') {
                info.ent_status = NTP_ENT_STATUS_ACTIVE;
            } else {
                info.ent_status = NTP_ENT_STATUS_INACTIVE;
            }
        }
        if ((ptr = strstr(buf, "stratum=")) != NULL) {
            sscanf(ptr, "stratum=%d", &info.stratum);
        }
        if ((ptr = strstr(buf, "refid=")) != NULL) {
            sscanf(ptr, "refid=%19s", info.active_ref_source_id);
            strncpy(info.acf_source_name, info.active_ref_source_id, sizeof(info.acf_source_name) - 1);
        }
        if ((ptr = strstr(buf, "peers=")) != NULL) {
            sscanf(ptr, "peers=%d", &info.num_ref_sources);
        }
        if ((ptr = strstr(buf, "rootdisp=")) != NULL) {
            sscanf(ptr, "rootdisp=%lf", &info.dispersion);
        }
        if ((ptr = strstr(buf, "uptime=")) != NULL) {
            sscanf(ptr, "uptime=%lu", &info.entity_uptime);
        }
        if ((ptr = strstr(buf, "clock=")) != NULL) {
            char clock_str[32] = {0};
            sscanf(ptr, "clock=%31s", clock_str);
            ntp_timestamp_to_datetime(clock_str, info.date_time);
        }
        if ((ptr = strstr(buf, "offset=")) != NULL) {
            sscanf(ptr, "offset=%lf", &info.active_offset);
        }

        // ĞÂÔö×Ö¶Î½âÎö
        // 1. ntpEntHeartbeatInterval£ºĞÄÌø¼ä¸ô£¨Ãë£©
        // ×¢Òâ£ºntpq Êä³öÖĞÎŞÖ±½Ó×Ö¶Î£¬Ê¹ÓÃÄ¬ÈÏÖµ 60 Ãë£¨ntpd µäĞÍÖµ£©
        info.heartbeat_interval = 60;

        // 2. ntpEntNotifBits£ºÍ¨ÖªÆôÓÃÎ»Í¼£¨16Î»£©
        // Î»0£ºntpAlarmNotifEnable£¨¸æ¾¯Í¨Öª£©
        // Î»1£ºntpSyncChangeNotifEnable£¨Í¬²½±ä»¯Í¨Öª£©
        // Î»2£ºntpPeerChangeNotifEnable£¨¶ÔµÈÌå±ä»¯Í¨Öª£©
        // ÆäËûÎ»£º±£Áô
        info.notif_bits = 0;
        // Èô trap2cnt > 0£¬ËµÃ÷ÆôÓÃÁË¸æ¾¯Í¨Öª£¨Î»0ÉèÎª1£©
        if (info.notifications > 0) {
            info.notif_bits |= (1 << 0);
        }
        // Í¬²½±ä»¯Í¨Öª£¨Î»1ÉèÎª1£¬Ä¬ÈÏÆôÓÃ£©
        info.notif_bits |= (1 << 1);
        // ¶ÔµÈÌå±ä»¯Í¨Öª£¨Î»2ÉèÎª1£¬Ä¬ÈÏÆôÓÃ£©
        info.notif_bits |= (1 << 2);

        // 3. ntpEntNotifMessage£º×î½üÍ¨ÖªÏûÏ¢£¨¼ò»¯´¦Àí£©
        if (info.ent_status == NTP_ENT_STATUS_ACTIVE) {
            snprintf(info.notif_message, sizeof(info.notif_message), "NTP is synchronized to %s, stratum %d", 
                     info.active_ref_source_id, info.stratum);
        } else {
            snprintf(info.notif_message, sizeof(info.notif_message), "NTP is not synchronized");
        }
    }

    pclose(fp);
    return &info;
}
/**
 * @brief æŸ¥æ‰¾å­—ç¬¦ä¸²ä¸­ç¬¬ä¸€ä¸ªéç©ºç™½å­—ç¬¦çš„ä½ç½®ï¼ˆä»æŒ‡å®šä½ç½®å¼€å§‹ï¼‰
 */
static inline char* find_non_space(char *str, int start) {
    if (!str) return NULL;
    char *p = str + start;
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    return *p ? p : NULL;
}

/**
 * @brief æŸ¥æ‰¾å­—ç¬¦ä¸²ä¸­ç¬¬ä¸€ä¸ªç©ºç™½å­—ç¬¦çš„ä½ç½®ï¼ˆä»æŒ‡å®šä½ç½®å¼€å§‹ï¼‰
 */
static inline char* find_space(char *str, int start) {
    if (!str) return NULL;
    char *p = str + start;
    while (*p && !isspace((unsigned char)*p)) {
        p++;
    }
    return *p ? p : NULL;
}

/**
 * @brief ä»ntp.confä¸­æå–å‰ä¸¤ä¸ªéæ³¨é‡Šçš„serverè¡Œçš„IPåœ°å€ï¼ˆä¸ä¿®æ”¹åŸæ–‡ä»¶ç»“æ„ï¼‰
 * @param conf_path: ntp.confè·¯å¾„
 * @param ip1: å­˜å‚¨ç¬¬ä¸€ä¸ªserverçš„IP
 * @param ip2: å­˜å‚¨ç¬¬äºŒä¸ªserverçš„IP
 * @return 0æˆåŠŸï¼Œ-1å¤±è´¥
 */
int get_current_ntp_ips(const char *conf_path, char *ip1, size_t ip1_len, char *ip2, size_t ip2_len) {
    if (!conf_path || !ip1 || !ip2) {
        fprintf(stderr, "å‚æ•°é”™è¯¯ï¼šç©ºæŒ‡é’ˆ\n");
        return -1;
    }

    // åˆå§‹åŒ–IPç¼“å†²åŒº
    memset(ip1, 0, ip1_len);
    memset(ip2, 0, ip2_len);

    FILE *fp = fopen(conf_path, "r");
    if (!fp) {
        perror("fopen ntp.conf failed");
        return -1;
    }

    char buf[BUF_SIZE] = {0};
    int server_count = 0;

    // é€è¡Œè¯»å–æ–‡ä»¶
    while (fgets(buf, sizeof(buf), fp) != NULL) {
        char *line = buf;
        int len = strlen(line);

        // è·³è¿‡ç©ºè¡Œï¼ˆåŒ…å«å…¨ç©ºç™½çš„è¡Œï¼‰
        int is_empty = 1;
        for (int i = 0; i < len; i++) {
            if (!isspace((unsigned char)line[i])) {
                is_empty = 0;
                break;
            }
        }
        if (is_empty) {
            continue;
        }

        // è·³è¿‡æ³¨é‡Šè¡Œï¼ˆä»¥#å¼€å¤´ï¼Œ#å‰å¯åŒ…å«ç©ºç™½å­—ç¬¦ï¼‰
        char *comment = NULL;
        for (int i = 0; i < len; i++) {
            if (line[i] == '#') {
                comment = &line[i];
                break;
            } else if (!isspace((unsigned char)line[i])) {
                break;
            }
        }
        if (comment != NULL) {
            continue;
        }

        // æŸ¥æ‰¾serverå…³é”®å­—ï¼ˆå¿½ç•¥å¼€å¤´ç©ºç™½ï¼Œå¤§å°å†™ä¸æ•æ„Ÿï¼‰
        char *server_key = NULL;
        int pos = 0;
        char *p = find_non_space(line, pos);
        if (p != NULL && strncmp(p, "server", 6) == 0) {
            // æ£€æŸ¥"server"åæ˜¯å¦æ˜¯ç©ºç™½å­—ç¬¦
            if (isspace((unsigned char)p[6]) || p[6] == '\0') {
                server_key = p;
            }
        }

        if (server_key != NULL) {
            server_count++;
            // æ‰¾åˆ°serveråçš„ç¬¬ä¸€ä¸ªéç©ºç™½å­—ç¬¦ï¼ˆIPçš„èµ·å§‹ä½ç½®ï¼‰
            char *ip_start = find_non_space(line, server_key - line + 6);
            if (ip_start == NULL) {
                continue; // æ— IPï¼Œè·³è¿‡
            }
            // æ‰¾åˆ°IPåçš„ç¬¬ä¸€ä¸ªç©ºç™½å­—ç¬¦ï¼ˆIPçš„ç»“æŸä½ç½®ï¼‰
            char *ip_end = find_space(line, ip_start - line);
            int ip_len = ip_end ? (ip_end - ip_start) : strlen(ip_start);

            // å­˜å‚¨å‰ä¸¤ä¸ªserverçš„IP
            if (server_count == 1) {
                strncpy(ip1, ip_start, ip_len < ip1_len - 1 ? ip_len : ip1_len - 1);
            } else if (server_count == 2) {
                strncpy(ip2, ip_start, ip_len < ip2_len - 1 ? ip_len : ip2_len - 1);
                break; // åªå–å‰ä¸¤ä¸ªï¼Œæå‰é€€å‡º
            }
        }

        memset(buf, 0, sizeof(buf));
    }

    fclose(fp);

    // æ£€æŸ¥æ˜¯å¦æå–åˆ°è‡³å°‘ä¸¤ä¸ªIPï¼ˆè‹¥ä¸è¶³ï¼Œä»è¿”å›æˆåŠŸï¼Œåç»­å¯¹æ¯”ä¼šåˆ¤å®šä¸ºä¸ä¸€è‡´ï¼‰
    if (server_count < 2) {
        fprintf(stderr, "è­¦å‘Šï¼šntp.confä¸­ä»…æ‰¾åˆ°%dä¸ªéæ³¨é‡Šçš„serverè¡Œ\n", server_count);
    }

    return 0;
}

/**
 * @brief æ‰§è¡Œç³»ç»Ÿå‘½ä»¤å¹¶è¿”å›ç»“æœ
 * @return 0æˆåŠŸï¼Œé0å¤±è´¥
 */
int exec_system_cmd(const char *cmd) {
    if (!cmd) return -1;
    int ret = system(cmd);
    if (ret == -1) {
        perror("system cmd failed");
        return -1;
    }
    // æ£€æŸ¥å‘½ä»¤æ‰§è¡Œç»“æœï¼ˆWEXITSTATUSè·å–å­è¿›ç¨‹é€€å‡ºç ï¼‰
    if (WIFEXITED(ret) && WEXITSTATUS(ret) != 0) {
        fprintf(stderr, "å‘½ä»¤æ‰§è¡Œå¤±è´¥ï¼š%s\n", cmd);
        return WEXITSTATUS(ret);
    }
    return 0;
}

/**
 * @brief é‡å¯NTPæœåŠ¡ï¼ˆå…¼å®¹Systemd/SysVinitï¼‰
 */
/*int restart_ntp_service(const char *service_name) {
    if (!service_name) return -1;

    // æ£€æŸ¥Systemdï¼ˆsystemctlæ˜¯å¦å­˜åœ¨ï¼‰
    if (access("/bin/systemctl", F_OK) != -1) {
        // å…ˆæ£€æŸ¥æœåŠ¡æ˜¯å¦æ´»è·ƒ
        char check_cmd[128] = {0};
        snprintf(check_cmd, sizeof(check_cmd), "systemctl is-active --quiet %s", service_name);
        if (exec_system_cmd(check_cmd) == 0) {
            // é‡å¯ntpd
            char restart_cmd[128] = {0};
            snprintf(restart_cmd, sizeof(restart_cmd), "systemctl restart %s", service_name);
            if (exec_system_cmd(restart_cmd) == 0) {
                printf("\n%sæœåŠ¡å·²é‡å¯ï¼ˆSystemdï¼‰\n", service_name);
                return 0;
            }
        } else {
            // å°è¯•chronyd
            snprintf(check_cmd, sizeof(check_cmd), "systemctl is-active --quiet chronyd");
            if (exec_system_cmd(check_cmd) == 0) {
                char restart_cmd[128] = {0};
                snprintf(restart_cmd, sizeof(restart_cmd), "systemctl restart chronyd");
                if (exec_system_cmd(restart_cmd) == 0) {
                    printf("\nchronydæœåŠ¡å·²é‡å¯ï¼ˆSystemdï¼ŒåŸ%sä¸å­˜åœ¨ï¼‰\n", service_name);
                    return 0;
                }
            } else {
                fprintf(stderr, "\né”™è¯¯ï¼š%så’ŒchronydæœåŠ¡å‡æœªæ‰¾åˆ°ï¼Œæ— æ³•é‡å¯NTPæœåŠ¡\n", service_name);
                return -1;
            }
        }
    } else {
        // SysVinitï¼ˆserviceæˆ–/etc/init.dï¼‰
        if (access("/usr/sbin/service", F_OK) != -1) {
            char restart_cmd[128] = {0};
            snprintf(restart_cmd, sizeof(restart_cmd), "service %s restart", service_name);
            if (exec_system_cmd(restart_cmd) == 0) {
                printf("\n%sæœåŠ¡å·²é‡å¯ï¼ˆSysVinitï¼‰\n", service_name);
                return 0;
            }
        } else if (access("/etc/init.d/" NTP_SERVICE, F_OK) != -1) {
            char restart_cmd[128] = {0};
            snprintf(restart_cmd, sizeof(restart_cmd), "/etc/init.d/%s restart", service_name);
            if (exec_system_cmd(restart_cmd) == 0) {
                printf("\n%sæœåŠ¡å·²é‡å¯ï¼ˆSysVinitï¼‰\n", service_name);
                return 0;
            }
        } else {
            fprintf(stderr, "\né”™è¯¯ï¼šæœªæ‰¾åˆ°æœåŠ¡ç®¡ç†å·¥å…·ï¼Œæ— æ³•é‡å¯NTPæœåŠ¡\n");
            return -1;
        }
    }

    return -1;
}*/

/**
 * @brief æ›¿æ¢serverè¡Œçš„IPåœ°å€ï¼ˆä¿ç•™åŸæ–‡ä»¶æ‰€æœ‰ç»“æ„ï¼šç©ºæ ¼ã€åˆ¶è¡¨ç¬¦ã€ç©ºè¡Œã€æ³¨é‡Šï¼‰
 */
int modify_ntp_server(const char *conf_path, const char *ip1, const char *ip2) {
    // ä¸´æ—¶æ–‡ä»¶è·¯å¾„ï¼ˆä¸åŸæ–‡ä»¶åŒç›®å½•ï¼‰
    char tmp_path[256] = {0};
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", conf_path);

    // æ‰“å¼€åŸæ–‡ä»¶å’Œä¸´æ—¶æ–‡ä»¶
    FILE *fp_in = fopen(conf_path, "r");
    if (!fp_in) {
        perror("fopen input file failed");
        return -1;
    }
    FILE *fp_out = fopen(tmp_path, "w");
    if (!fp_out) {
        perror("fopen output file failed");
        fclose(fp_in);
        return -1;
    }

    char buf[BUF_SIZE] = {0};
    int server_count = 0;

    // é€è¡Œè¯»å–åŸæ–‡ä»¶
    while (fgets(buf, sizeof(buf), fp_in) != NULL) {
        char *line = buf;
        int len = strlen(line);
        char new_line[BUF_SIZE] = {0};
        memcpy(new_line, line, len); // å…ˆå¤åˆ¶åŸè¡Œå†…å®¹ï¼ˆä¿ç•™æ‰€æœ‰ç»“æ„ï¼‰

        // å¤„ç†ç©ºè¡Œï¼šç›´æ¥å†™å…¥åŸè¡Œ
        int is_empty = 1;
        for (int i = 0; i < len; i++) {
            if (!isspace((unsigned char)line[i])) {
                is_empty = 0;
                break;
            }
        }
        if (is_empty) {
            fputs(new_line, fp_out);
            continue;
        }

        // å¤„ç†æ³¨é‡Šè¡Œï¼šç›´æ¥å†™å…¥åŸè¡Œï¼ˆä¿ç•™æ³¨é‡Šä½ç½®ï¼‰
        char *comment = NULL;
        for (int i = 0; i < len; i++) {
            if (line[i] == '#') {
                comment = &line[i];
                break;
            } else if (!isspace((unsigned char)line[i])) {
                break;
            }
        }
        if (comment != NULL) {
            fputs(new_line, fp_out);
            continue;
        }

        // æŸ¥æ‰¾serverå…³é”®å­—ï¼ˆå¿½ç•¥å¼€å¤´ç©ºç™½ï¼Œå¤§å°å†™ä¸æ•æ„Ÿï¼‰
        char *server_key = NULL;
        char *p = find_non_space(line, 0);
        if (p != NULL && strncmp(p, "server", 6) == 0) {
            // æ£€æŸ¥"server"åæ˜¯å¦æ˜¯ç©ºç™½å­—ç¬¦
            if (isspace((unsigned char)p[6]) || p[6] == '\0') {
                server_key = p;
            }
        }

        if (server_key != NULL) {
            server_count++;
            // æ‰¾åˆ°serveråçš„ç¬¬ä¸€ä¸ªéç©ºç™½å­—ç¬¦ï¼ˆåŸIPçš„èµ·å§‹ä½ç½®ï¼‰
            char *ip_start = find_non_space(line, server_key - line + 6);
            if (ip_start == NULL) {
                // æ— IPï¼Œç›´æ¥å†™å…¥åŸè¡Œ
                fputs(new_line, fp_out);
                continue;
            }
            // æ‰¾åˆ°åŸIPåçš„ç¬¬ä¸€ä¸ªç©ºç™½å­—ç¬¦ï¼ˆåŸIPçš„ç»“æŸä½ç½®ï¼‰
            char *ip_end = find_space(line, ip_start - line);
            int ip_start_pos = ip_start - line;
            int ip_end_pos = ip_end ? (ip_end - line) : len;

            // æ„å»ºæ–°è¡Œï¼šä¿ç•™åŸè¡Œå‰åŠéƒ¨åˆ† + æ–°IP + åŸè¡ŒååŠéƒ¨åˆ†
            char temp[BUF_SIZE] = {0};
            // å¤åˆ¶åŸè¡Œä¸­IPä¹‹å‰çš„å†…å®¹ï¼ˆä¿ç•™ç©ºæ ¼/åˆ¶è¡¨ç¬¦ï¼‰
            strncpy(temp, new_line, ip_start_pos);
            // æ·»åŠ æ–°IP
            if (server_count == 1) {
                strcat(temp, ip1);
            } else if (server_count == 2) {
                strcat(temp, ip2);
            } else {
                // åç»­serverè¡Œä¿ç•™åŸIP
                strncat(temp, ip_start, ip_end_pos - ip_start_pos);
            }
            // å¤åˆ¶åŸè¡Œä¸­IPä¹‹åçš„å†…å®¹ï¼ˆä¿ç•™ç©ºæ ¼ã€å‚æ•°ã€æ³¨é‡Šç­‰ï¼‰
            strcat(temp, new_line + ip_end_pos);

            // å†™å…¥æ–°è¡Œ
            fputs(temp, fp_out);
        } else {
            // éserverè¡Œï¼šç›´æ¥å†™å…¥åŸè¡Œ
            fputs(new_line, fp_out);
        }

        memset(buf, 0, sizeof(buf));
    }

    // å…³é—­æ–‡ä»¶
    fclose(fp_in);
    fclose(fp_out);

    // å¤‡ä»½åŸæ–‡ä»¶
    char bak_path[256] = {0};
    snprintf(bak_path, sizeof(bak_path), "%s.bak", conf_path);
    if (rename(conf_path, bak_path) == -1) {
        perror("rename backup failed");
        remove(tmp_path);  // åˆ é™¤ä¸´æ—¶æ–‡ä»¶
        return -1;
    }

    // æ›¿æ¢åŸæ–‡ä»¶
    if (rename(tmp_path, conf_path) == -1) {
        perror("rename tmp file failed");
        rename(bak_path, conf_path);  // æ¢å¤åŸæ–‡ä»¶
        remove(tmp_path);
        return -1;
    }

    // æ¢å¤æ–‡ä»¶æƒé™ï¼ˆä¸åŸæ–‡ä»¶ä¸€è‡´ï¼Œä¿ç•™åŸæƒé™ï¼‰
    struct stat st;
    if (stat(bak_path, &st) == 0) {
        chmod(conf_path, st.st_mode);
    } else {
        chmod(conf_path, 0644); // å…œåº•ï¼šä½¿ç”¨é»˜è®¤æƒé™
    }

    return 0;
}
int set_ntp_conf_server_ip(const char *conf_path, const char *ip1, const char *ip2)
{
	if((conf_path == NULL) || (ip1 == NULL) || (ip2 == NULL))
		return -1;
	 // æ£€æŸ¥æ˜¯å¦ä¸ºrootç”¨æˆ·ï¼ˆä¿®æ”¹/etc/ntp.conféœ€è¦rootæƒé™ï¼‰
    if (getuid() != 0) {
        fprintf(stderr, "Error: Root privileges are required to run this program!\n");
        return -2;
    }

    // æ£€æŸ¥ntp.confæ˜¯å¦å­˜åœ¨
    if (access(conf_path, F_OK) == -1) {
        fprintf(stderr, "Error: The file %s does not exist!\n", conf_path);
        return -3;
    }

    // ========== æ­¥éª¤1ï¼šæå–ç°æœ‰IPå¹¶å¯¹æ¯” ==========
    char current_ip1[64] = {0};
    char current_ip2[64] = {0};
    if (get_current_ntp_ips(conf_path, current_ip1, sizeof(current_ip1), current_ip2, sizeof(current_ip2)) != 0) {
        fprintf(stderr, "Extracting existing NTP IP failed!\n");
        return -4;
    }

    // æ‰“å°ç°æœ‰IPå’Œç›®æ ‡IP
    printf("The current server IP in ntp.conf is: \n");
    printf("First IP: %s\n", current_ip1);
    printf("Second IP: %s\n", current_ip2);
    printf("Target IP:\n");
    printf("First IP: %s\n", ip1);
    printf("Second IP: %s\n", ip2);

    // å¯¹æ¯”IPæ˜¯å¦ä¸€è‡´
    if (strcmp(current_ip1, ip1) == 0 && strcmp(current_ip2, ip2) == 0) {
        printf("\nThe current IP is exactly the same as the target IP and does not need to be modified!\n");
        return -5;
    }
    printf("\nå½“å‰IPä¸ç›®æ ‡IPä¸ä¸€è‡´ï¼Œå¼€å§‹ä¿®æ”¹...\n");

    // ========== æ­¥éª¤2ï¼šæ‰§è¡Œä¿®æ”¹ï¼ˆä¿ç•™åŸæ–‡ä»¶ç»“æ„ï¼‰ ==========
    if (modify_ntp_server(conf_path, ip1, ip2) != 0) {
        fprintf(stderr, "Failed to modify ntp.conf!\n");
        return -6;
    }

    printf("Successfully modified ntp.conf:\n");
    printf("Original IP:%s and%s\n", current_ip1, current_ip2);
    printf("New IP:%s and%s\n", ip1, ip2);
    printf("The original file has been backed up as:%s.bak\n", conf_path);

    // ========== æ­¥éª¤3ï¼šé‡å¯NTPæœåŠ¡ ==========
    //restart_ntp_service(NTP_SERVICE);

    return 0;


}



NtpAssocInfo* get_assoc_info() 
{
	int assoc_count = 0;
    char assoc_output[BUF_SIZE] = {0};
    NtpAssocReach assoc_list[MAX_SERVER_COUNT] = {0};
	NtpAssocReach reach_yes_list[MAX_SERVER_COUNT] = {0};
	
	for(int i = 0; i < MAX_SERVER_COUNT; i++)
	{
		memset(&info_list[i], 0 , sizeof(NtpAssocInfo));
		strcpy(info_list[i].ntpAssocAddress,"unkown");
		strcpy(info_list[i].ntpAssocName,"unkown");
		strcpy(info_list[i].ntpAssocRefId,"unkown");
		strcpy(info_list[i].ntpAssocAddressType,"unkown");
	}
   int ntpd_running = is_ntpd_running();
   if (ntpd_running == -1 || ntpd_running == 0) 
   {
	   return info_list;
   }
	ssize_t assoc_len = exec_cmd("ntpq -c associations -n", assoc_output, sizeof(assoc_output));
	if (assoc_len == -1) {
		fprintf(stderr, "Failed to execute command: ntpq -c associations -n (%s)\n", strerror(errno));
		fprintf(stderr, "Please check: 1 Is the NTPD service running; 2. Do you have sufficient permissions to execute ntpq\n");
		return info_list;
	}
	// è§£æå…³è”åˆ—è¡¨ï¼ˆæœ€å¤š2ä¸ªï¼Œæå–ç¬¬äºŒåˆ—assidå’Œç¬¬å…«åˆ—reachï¼‰
	if (!parse_associations(assoc_output, assoc_list, MAX_SERVER_COUNT, &assoc_count)) {
		printf("No valid NTP association ID and reach status extracted\n");
		return info_list;
	}
	for (int i = 0; i < ((assoc_count > 2) ?  2 : assoc_count); i++) {
		info_list[i].ntpAssocId = assoc_list[i].assid;
		if (assoc_list[i].reach) {
			int assid = assoc_list[i].assid;
			char cmd[64] = {0};
			// ä¼˜åŒ–ï¼šæ·»åŠ -nç¦ç”¨DNSï¼Œå‡å°‘ntpqçš„å¼€é”€ï¼Œæ‰§è¡Œrvå‘½ä»¤è·å–assidçš„è¯¦ç»†çŠ¶æ€
			snprintf(cmd, sizeof(cmd), "ntpq -c \"rv %d\" -n", assid);

			char rv_output[BUF_SIZE] = {0};
			ssize_t rv_len = exec_cmd(cmd, rv_output, sizeof(rv_output));
			if (rv_len == -1) {
				info_list[i].err_code = PARSE_ERR_CMD_EXEC;
				snprintf(info_list[i].err_msg, sizeof(info_list[i].err_msg), "fail to carry out command:%s", strerror(errno));
				info_list[i].ntpAssocId = assid;
				continue;
			}
			// è§£æè¯¦ç»†çŠ¶æ€
			ParseError err;
			if (!parse_ntp_assoc_info(rv_output, &info_list[i], &err)) {
				info_list[i].err_code = err;
				snprintf(info_list[i].err_msg, sizeof(info_list[i].err_msg), "%s", get_parse_error_desc(err));
			} else {
				info_list[i].err_code = PARSE_ERR_NONE;
				strcpy(info_list[i].err_msg, "success");
			}
		} 
	}
	
	return info_list;
	
}
void* get_ntp_info_task(void *para)
{
	para = para;
	NtpEntStatusInfo *pent_status_info;
	NtpAssocInfo *passoc_info;
    char str[20];  // ×ã¹»´óµÄ»º³åÇø
    // ½«ÕûÊı×ª»»Îª×Ö·û´®£¬¸ñÊ½Îª "%d"£¨Ê®½øÖÆ£©
	while(1)
	{
		pent_status_info = get_ntp_ent_status();
		/*printf("\n=== NtpEntStatus Detailed Status ===\n");
		printf("ntpEntSoftwareName: 		   %s\n", pent_status_info->software_name);
		printf("ntpEntSoftwareVersion:		   %s\n", pent_status_info->software_version);
		printf("ntpEntSoftwareVendor:		   %s\n", pent_status_info->software_vendor);
		printf("ntpEntSystemType:              %d\n", pent_status_info->system_type);
		printf("ntpEntHeartbeatInterval:	   %d\n", pent_status_info->heartbeat_interval);
		printf("ntpEntNotifBits: 	           %d\n",pent_status_info->notif_bits);
		printf("ntpEntNotifMessage:	           %s\n", pent_status_info->notif_message);
		printf("ntpEntStatus:                  %d\n", pent_status_info->ent_status);
		printf("ntpEntStatusCurrentMode:       %d\n", pent_status_info->current_mode);
		printf("ntpEntStatusLeapSecond:        %d\n", pent_status_info->leap_second);
		printf("ntpEntStatusLeapSecDirection:  %d\n", pent_status_info->leap_sec_direction);
		printf("ntpEntStatusInPkts:		       %ld\n", pent_status_info->in_pkts);
		printf("ntpEntStatusOutPkts:           %ld\n", pent_status_info->out_pkts);
		printf("ntpEntStatusBadVersion:	       %ld\n", pent_status_info->bad_version);
		printf("ntpEntStatusProtocolError: 	   %ld\n",pent_status_info->protocol_error);
		printf("ntpEntStatusNotifications:	   %ld\n", pent_status_info->notifications);
		printf("ntpEntStatusStratum:           %d\n", pent_status_info->stratum);
		printf("ntpEntStatusActiveRefSourceId: %s\n", pent_status_info->active_ref_source_id);
		printf("ntpEntStatusAcfSourceName:	   %s\n", pent_status_info->acf_source_name);
		printf("ntpEntStatusNumberOfRefSources:%d\n", pent_status_info->num_ref_sources);
		printf("ntpEntStatusDispersion:	       %f\n", pent_status_info->dispersion);
		printf("ntpEntStatusEntityUptime: 	   %ld\n", pent_status_info->entity_uptime);
		printf("ntpEntStatusDateTime:	       %s\n", pent_status_info->date_time);
		printf("ntpEntStatusActiveOffset:      %f\n", pent_status_info->active_offset);*/
		set_kv_string("ntpEntSoftwareName", pent_status_info->software_name);
		set_kv_string("ntpEntSoftwareVersion",  pent_status_info->software_version);
		set_kv_string("ntpEntSoftwareVendor",  pent_status_info->software_vendor);
		sprintf(str, "%d",  pent_status_info->system_type);
		set_kv_string("ntpEntSystemType", str);
		sprintf(str, "%d",  pent_status_info->heartbeat_interval);
		set_kv_string("ntpEntHeartbeatInterval", str);
		sprintf(str, "%d",  pent_status_info->notif_bits);
		set_kv_string("ntpEntNotifBits", str);
		set_kv_string("ntpEntNotifMessage",  pent_status_info->notif_message);
		sprintf(str, "%d",  pent_status_info->ent_status);
		set_kv_string("ntpEntStatus", str);
		sprintf(str, "%d",  pent_status_info->current_mode);
		set_kv_string("ntpEntStatusCurrentMode", str);
		sprintf(str, "%d",  pent_status_info->leap_second);
		set_kv_string("ntpEntStatusLeapSecond", str);
		sprintf(str, "%d",  pent_status_info->leap_sec_direction);
		set_kv_string("ntpEntStatusLeapSecDirection", str);
		sprintf(str, "%ld",  pent_status_info->in_pkts);
		set_kv_string("ntpEntStatusInPkts", str);
		sprintf(str, "%ld",  pent_status_info->out_pkts);
		set_kv_string("ntpEntStatusOutPkts", str);
		sprintf(str, "%ld",  pent_status_info->bad_version);
		set_kv_string("ntpEntStatusBadVersion", str);
		sprintf(str, "%ld",  pent_status_info->protocol_error);
		set_kv_string("ntpEntStatusProtocolError", str);
		sprintf(str, "%ld",  pent_status_info->notifications);
		set_kv_string("ntpEntStatusNotifications", str);
		sprintf(str, "%d",  pent_status_info->stratum);
		set_kv_string("ntpEntStatusStratum", str);
		set_kv_string("ntpEntStatusActiveRefSourceId",  pent_status_info->active_ref_source_id);
		set_kv_string("ntpEntStatusAcfSourceName",  pent_status_info->acf_source_name);
		sprintf(str, "%d",  pent_status_info->num_ref_sources);
		set_kv_string("ntpEntStatusNumberOfRefSources", str);
		sprintf(str, "%f",  pent_status_info->dispersion);
		set_kv_string("ntpEntStatusDispersion",str);
		sprintf(str, "%ld",  pent_status_info->entity_uptime);
		set_kv_string("ntpEntStatusEntityUptime", str);
		set_kv_string("ntpEntStatusDateTime",  pent_status_info->date_time);
		sprintf(str, "%f",  pent_status_info->active_offset);
		set_kv_string("ntpEntStatusActiveOffset", str);

		passoc_info = (NtpAssocInfo*)get_assoc_info();
		for (int i = 0; i < MAX_SERVER_COUNT; i++) 
		{
		    char tmp_str[24];
			/*printf("\n=== Associated ID%d Detailed Status ===\n", passoc_info[i].ntpAssocId);
			printf("ntpAssocId: 		 %d\n", passoc_info[i].ntpAssocId);
			printf("ntpAssocName:		 %s\n", passoc_info[i].ntpAssocName);
			printf("ntpAssocRefId:		 %s\n", passoc_info[i].ntpAssocRefId);
			printf("ntpAssocAddressType: %s\n", passoc_info[i].ntpAssocAddressType);
			printf("ntpAssocAddress:	 %s\n", passoc_info[i].ntpAssocAddress);
			printf("ntpAssocOffset: 	 %.3f ms\n", passoc_info[i].ntpAssocOffset);
			printf("ntpAssocStratum:	 %d\n", passoc_info[i].ntpAssocStratum);
			printf("ntpAssocStatusJitter: %.3f ms\n", passoc_info[i].ntpAssocStatusJitter);
			printf("ntpAssocStatusDelay:  %.3f ms\n", passoc_info[i].ntpAssocStatusDelay);*/
			sprintf(str, "%ld", passoc_info[i].ntpAssocId);
			sprintf(tmp_str, "ntpAssocId%d", i);
			set_kv_string(tmp_str, str);
			sprintf(tmp_str, "ntpAssocName%d", i);
			set_kv_string(tmp_str, passoc_info[i].ntpAssocName);
			sprintf(tmp_str, "ntpAssocRefId%d", i);
			set_kv_string(tmp_str, passoc_info[i].ntpAssocRefId);
			sprintf(tmp_str, "ntpAssocAddressType%d", i);
			set_kv_string(tmp_str, passoc_info[i].ntpAssocAddressType);
			sprintf(tmp_str, "ntpAssocAddress%d", i);
			set_kv_string(tmp_str, passoc_info[i].ntpAssocAddress);
			sprintf(str, "%.3f", passoc_info[i].ntpAssocOffset);
			sprintf(tmp_str, "ntpAssocOffset%d", i);
			set_kv_string(tmp_str, str);
			sprintf(str, "%ld", passoc_info[i].ntpAssocStratum);
			sprintf(tmp_str, "ntpAssocStratum%d", i);
			set_kv_string(tmp_str, str);
			sprintf(str, "%.3f", passoc_info[i].ntpAssocStatusJitter);
			sprintf(tmp_str, "ntpAssocStatusJitter%d", i);
			set_kv_string(tmp_str, str);
			sprintf(str, "%.3f", passoc_info[i].ntpAssocStatusDelay);
			sprintf(tmp_str, "ntpAssocStatusDelay%d", i);
			set_kv_string(tmp_str, str);
		}
		sleep(5);
	}
}

