#ifndef _AUTH_CRYPT_H_
#define _AUTH_CRYPT_H_
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/sem.h>
#include <string.h> 
void generate_authorization_string(const char *input, char *output);
int verify_authorization_string(const char *input, const char *puk_string);
char custom_char_map(uint8_t byte);
unsigned int mHash(const char *str);
#endif