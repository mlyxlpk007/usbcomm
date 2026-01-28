
#ifndef __COMMON_UTILS_H__
#define __COMMON_UTILS_H__
//#define DEBUG

#ifndef makeword
#define makeword(a, b)      ((unsigned short)(((unsigned char)(((unsigned int)(a)) & 0xff)) | ((unsigned short)((unsigned char)(((unsigned int)(b)) & 0xff))) << 8))
#endif
#ifndef makeint
#define makeint(a, b)      ((unsigned int)(((unsigned short)(((unsigned int)(a)) & 0xffff)) | ((unsigned int)((unsigned short)(((unsigned int)(b)) & 0xffff))) << 16))
#endif
#ifndef loword
#define loword(l)           ((unsigned short)(((unsigned int)(l)) & 0xffff))
#endif
#ifndef hiword
#define hiword(l)           ((unsigned short)((((unsigned int)(l)) >> 16) & 0xffff))
#endif
#ifndef lobyte
#define lobyte(w)           ((unsigned char)(((unsigned int)(w)) & 0xff))
#endif
#ifndef hibyte
#define hibyte(w)           ((unsigned char)((((unsigned int)(w)) >> 8) & 0xff))
#endif

#ifndef makeintint
#define makeintint(a, b)      ((unsigned __int64)(((unsigned int)(((unsigned __int64)(a)) & 0xffffffff)) | ((unsigned __int64)((unsigned int)(((unsigned __int64)(b)) & 0xffffffff))) << 32))
#endif

#ifndef loint
#define loint(l)           ((unsigned int)(((unsigned __int64)(l)) & 0xffffffff))
#endif
#ifndef hiint
#define hiint(l)           ((unsigned int)((((unsigned __int64)(l)) >> 32) & 0xffffffff))
#endif

#ifndef ab_s
#define ab_s(x)  ( (x)>0?(x):-(x) )  
#endif
#ifndef hton_s
#define hton_s(s) ( (unsigned short)((( (unsigned short)(s) & 0xff) << 8) | (( (unsigned short)(s) >> 8) & 0xff )) ) 
#endif
#ifndef hton_l
#define hton_l(l) ( (unsigned int)((( (unsigned int)(l) & 0xff000000) >> 24) |  (( (unsigned int)(l) & 0x00ff0000) >> 8)  |  ((  (unsigned int)(l) & 0x0000ff00) << 8)  |  (( (unsigned int)(l) & 0x000000ff) << 24)) )
#endif

#ifndef hton64_l
#define hton64_l(host)  ((unsigned __int64)((unsigned __int64)hton_l((unsigned __int64)host & 0xffffffff) << 32 ) | (unsigned __int64)((unsigned __int64)hton_l(((unsigned __int64)host >> 32) & 0xffffffff)))
#endif

#endif