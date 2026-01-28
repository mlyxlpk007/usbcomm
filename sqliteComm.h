#ifndef SQLITECOMM_H
#define SQLITECOMM_H
#include "sqlite3.h"
int readInt(const char *zSql,int count);
void closeDatabase();
int writeBlob(sqlite3 *db, const char *zKey, const unsigned char *zBlob,int nBlob);
int readBlob(sqlite3 *db,const char *zKey,unsigned char **pzBlob,int *pnBlob);
int getIntKeyDb(sqlite3 *Ptr,const char *key);
int setIntKey(const char *key,int val);
const int getStrKeyDb(sqlite3 *Ptr,const char *key,char *temp);
#endif