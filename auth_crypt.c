#include "auth_crypt.h"
int auth_crypt=0;

void generate_32bytes(const char* seed, uint8_t* output) {
    // 将种子转换为字节数组
    unsigned char bytes[8];
    for (int i = 0; i < 8; i++) {
        sscanf(seed + (i * 2), "%2hhx", &bytes[i]);
    }
    // 生成16个字符的输出
    for (int i = 0; i < 16; i++) {
        unsigned char new_byte;
        new_byte = bytes[i % 8];
        if (i < 8) {
            new_byte = ((new_byte << (i % 3 + 1)) | (new_byte >> (8 - (i % 3 + 1))));
            new_byte ^= bytes[(i + 3) % 8];
        }
        else {
            new_byte = ((new_byte + bytes[i % 8]) & 0xFF);
            new_byte ^= output[i - 8];
        }
        // 将字节转换为可打印字符 (范围：33-126)
        output[i*1] = (new_byte % 94) + 33;
        output[16+i] = (new_byte % 32) + 48;
    }
    output[32] = '\0';  // 字符串结束符
}
// 自定义字符集映射函数（字母、数字、少量标点符号）
char custom_char_map(uint8_t byte) {
    // 定义一个字符集，包括字母数字标点符号10%比例出现符号
    const char charset[] = "ABCDEFGHIJKLM#$NOPQRSTUVWXYZabcdefghijklmnop*+,qrstuvwxyz0123456789!%&'!@";
    size_t charset_len = strlen(charset);
    return charset[byte % charset_len];  // 使用字节值映射到字符集
}
// 将十六进制字符转换为数值（0-15）
int hex_char_to_int(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1; // 非法字符
}

// 编码函数
char* encode(const char* s) {
    int len = strlen(s);
    char* encoded =(char*) malloc(len * 2 + 1); // 两倍长度 + 终止符
    if (!encoded) return NULL;
    for (int i = 0; i < len; i++) {
        int val = hex_char_to_int(s[i]);
        if (val < 0) {
            free(encoded);
            return NULL;
        }
        int high = (val >> 2) & 0x03;
        int low = val & 0x03;
        // 组合并转换为十六进制字符
        encoded[i*2]   = "0123456789abcdef"[(high << 2) | 0b00];
        encoded[i*2+1] = "0123456789abcdef"[(low << 2) | 0b01];
    }
    encoded[len*2] = '\0';
    return encoded;
}

// 解码函数
char* decode(const char* s) {
    int len = strlen(s);
    if (len % 2 != 0) return NULL;

    char* decoded =(char*) malloc(len / 2 + 1);
    if (!decoded) return NULL;

    for (int i = 0; i < len; i += 2) {
        int val_high = hex_char_to_int(s[i]);
        int val_low = hex_char_to_int(s[i+1]);

        if (val_high < 0 || val_low < 0) {
            free(decoded);
            return NULL;
        }

        // 验证标记位
        if ((val_high & 0b11) != 0b00 || (val_low & 0b11) != 0b01) {
            free(decoded);
            return NULL;
        }

        int original = ((val_high >> 2) << 2) | (val_low >> 2);
        decoded[i/2] = "0123456789abcdef"[original];
    }
    decoded[len/2] = '\0';
    return decoded;
}

// 将32字节加密值转换为自定义字符集
void map_hash_to_chars(uint8_t* hash, size_t len, char* output) {
    for (size_t i = 0; i < len; i++) {
        output[i] = custom_char_map(hash[i]);
    }
    output[len] = '\0';  // 添加字符串结束符
}
// 生成授权字符串1.3.6.1.4.1.2000.8.3.1
void generate_authorization_string(const char *input, char *output) {   
    char temp[16];
    uint8_t hash[33];
    for (int i = 0; i < 16; i++)
    {
        temp[i] = input[i];
    }
   // encrypt_string(temp, hash);
    generate_32bytes(temp, hash);
    // 将哈希值映射为包含字母、数字和少量标点符号的字符
    map_hash_to_chars(hash, 32, output);
    printf("gen_auth_str_SN:%s  PUK:%s\n", input, output);
}
// 验证授权字符串
int verify_authorization_string(const char *input, const char *puk_string) {
    char generated_auth_string[32];
	printf("verify_authorization_string %s :%s\n",input,puk_string);
    generate_authorization_string(input, generated_auth_string);
    // 比较生成的授权字符串与传入的授权字符串
    if (strcmp(puk_string, generated_auth_string) == 0) {
		printf("verify_authorization sucessed\n");
        return 1;  // 验证通过
    } else {
		printf("verify_authorization faild\n");
        return 0;  // 验证失败
    }
}

unsigned int mHash(const char *str) {
    unsigned int hash = 0;
    int c;
    while ((c = *str++)) {
        hash = c + (hash << 6) + (hash << 16) - hash;
    }
    return hash;
}
