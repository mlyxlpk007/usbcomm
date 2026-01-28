#include <string.h>
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include "sqliteComm.h"
int databaseRst=0;
int resultInt=0;
sqlite3* dataPtr;
const char* db_path="/home/multiplayer.db"; 
// 定义一个延时xms毫秒的延时函数
void delay(unsigned int xms)  // xms代表需要延时的毫秒数
{
    unsigned int x,y;
    for(x=xms;x>0;x--)
        for(y=110;y>0;y--);
}
void set_wal_mode(sqlite3 *db) {
    char *err_msg = 0;

    // 设置 WAL 模式
  /*  if (sqlite3_exec(db, "PRAGMA journal_mode=WAL;", 0, 0, &err_msg) != SQLITE_OK) {
        fprintf(stderr, "Failed to set WAL mode: %s\n", err_msg);
        sqlite3_free(err_msg);
    }*/
}
int openDatabase(char* path);
int readImgBlockDb(sqlite3 *Ptr,const char *zSql,char *data);
int sqlCount=0;
int tempCount=0;
int openDatabase(char* path)
{
	start:databaseRst=sqlite3_open(path,&dataPtr);
	if (databaseRst != SQLITE_OK)
    {
		tempCount++;
		if(tempCount>5)
		{
			
			delay(100);
			printf("can not open database\n");
			goto start;
		}
		goto start;
		if(databaseRst == SQLITE_LOCKED)
        return 0;
    }
    else
    {
		// sqlCount=0;
		 tempCount=0;
		// set_wal_mode(dataPtr);
         return 1;
    }
}
void closeDatabase()
{
	if (databaseRst == SQLITE_OK)
    {
       sqlite3_close(dataPtr);
    }
}
int readInt(const char *zSql,int count)
{
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	if(openDatabase("/home/message.db")==0)
	{
		return -1;
	}
	sqlite3_busy_timeout(dataPtr, 200);
	int result=sqlite3_get_table(dataPtr,zSql,&resultDatas,&resultRow,&resultCunt,&resultErrMsg);
	resultInt=0;
	if(result == SQLITE_OK)
	{
		sqlCount=0;
		if(resultRow<1||resultCunt<count){
			sqlite3_free_table(resultDatas);
			sqlite3_close(dataPtr);
			return 0;
		}
		resultInt=atoi(resultDatas[resultCunt+count]);
		sqlite3_free_table(resultDatas);
		sqlite3_close(dataPtr);
	}else{
		sqlCount++;
		if(sqlCount>10)
		{
			
			printf("can not open database\n");
			exit(0);
		}
		printf("\nsql Err: %s \n",resultErrMsg);
		sqlite3_close(dataPtr);
	}
	return resultInt;
}
char* ret="";
char* readChar(const char *zSql,int count)
{
	
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	ret="";
	if(openDatabase("/home/message.db")==0)
	{
		return "";
	}
	sqlite3_busy_timeout(dataPtr, 200);
	int result=sqlite3_get_table(dataPtr,zSql,&resultDatas,&resultRow,&resultCunt,&resultErrMsg);
	if(result == SQLITE_OK)
	{
		sqlCount=0;
		if(resultRow<1||resultCunt<count){
			printf("read data failed : %s\n",zSql);
			sqlite3_free_table(resultDatas);
			sqlite3_close(dataPtr);
			return "";
		}
		ret = (resultDatas[resultCunt+count]);
	//	printf("readChar [%s = %s]\n",resultDatas[count],ret);
		//sqlite3_free_table(resultDatas);
		sqlite3_close(dataPtr);
	}else{
		sqlCount++;
		if(sqlCount>10)
		{
			
			printf("can not open database\n");
			exit(0);
		}
		printf("\nsql Err: %s \n",resultErrMsg);
		sqlite3_close(dataPtr);
	}
	return ret;
}
//char buffer[1024];

int getIntKey(const char *key)
{
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	char * msql=sqlite3_mprintf("select value from keyValue where mKey='%s'",key);
	int result=-1;
	resultInt=0;
	if(openDatabase("/home/key2val.db")==0)
	{
		return 0;
	}
	sqlite3_busy_timeout(dataPtr, 200);
	result=sqlite3_get_table(dataPtr,msql,&resultDatas,&resultRow,&resultCunt,&resultErrMsg);
	if(result == SQLITE_OK)
	{
		sqlCount=0;
		if(resultRow<1||resultCunt<1){
			sqlite3_free_table(resultDatas);
			sqlite3_close(dataPtr);
			return -1;
		}
		resultInt=atoi(resultDatas[1]);
		//printf("read data [%s : %d ]\n",key,resultInt);
		sqlite3_free_table(resultDatas);
	}else{
		sqlCount++;
		if(sqlCount>10)
		{
			
			printf("can not open database\n");
			
		}
		printf("%s sql Err: %s \n",msql,resultErrMsg);
	}
	sqlite3_close(dataPtr);
	return resultInt;
}
int getIntKeyDb(sqlite3 *Ptr,const char *key)
{
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	char * msql=sqlite3_mprintf("select value from keyValue where mKey='%s'",key);
	int result=-1;
	resultInt=0;	
	sqlite3_busy_timeout(Ptr, 200);
	result=sqlite3_get_table(Ptr,msql,&resultDatas,&resultRow,&resultCunt,&resultErrMsg);
	if(result == SQLITE_OK)
	{
		sqlCount=0;
		if(resultRow<1||resultCunt<1){
			sqlite3_free_table(resultDatas);
			sqlite3_close(Ptr);
			return -1;
		}
		resultInt=atoi(resultDatas[1]);
		//printf("read data [%s : %d ]\n",key,resultInt);
		sqlite3_free_table(resultDatas);
	}else{
		sqlCount++;
		if(sqlCount>10)
		{
			
		}
		//printf("%s sql Err: %s \n",msql,resultErrMsg);
	}
	return resultInt;
}

int readImgBlockDb(sqlite3 *Ptr,const char *zSql,char *data)
{
	sqlite3_stmt *stat;
	int blob_size=0;
	int i=0;
	char* tmp;
	sqlite3_busy_timeout(Ptr, 200);
	int result = sqlite3_prepare(Ptr,zSql,-1,&stat,0);     
	result = sqlite3_step(stat);
	if(result == SQLITE_ROW)
	{
		blob_size = sqlite3_column_bytes(stat,0);
		data = (char *)realloc(data,blob_size * sizeof(char));
		if(blob_size>1024){
		   blob_size=1024;
		}
		tmp = (char *)sqlite3_column_blob(stat,0);	
		for(i=0;i<blob_size;i++)
		{
			data[i]=tmp[i];
		}
		sqlite3_close(Ptr);
	}else{
		printf("updataDataBlob Err: %d \n",result);
		sqlite3_close(Ptr);
	}
	sqlite3_finalize( stat );
	return blob_size;
}
const int getStrKeyDb(sqlite3 *Ptr,const char *key,char *temp)
{
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	char * msql=sqlite3_mprintf("select mstr from keyValue where mKey='%s'",key);
	int result=-1;
	result=readImgBlockDb(Ptr,msql,temp);
	return result;
}
int readBlob(
  sqlite3 *db,               /* Database containing blobs table */
  const char *zKey,          /* Null-terminated key to retrieve blob for */
  unsigned char **pzBlob,    /* Set *pzBlob to point to the retrieved blob */
  int *pnBlob                /* Set *pnBlob to the size of the retrieved blob */
){
  const char *zSql = "SELECT mstr FROM keyValue WHERE mKey = ?";
  sqlite3_stmt *pStmt;
  int rc;
  *pzBlob = 0;
  *pnBlob = 0;

  do {
    rc = sqlite3_prepare(db, zSql, -1, &pStmt, 0);
    if( rc!=SQLITE_OK ){
      return rc;
    }
    sqlite3_bind_text(pStmt, 1, zKey, -1, SQLITE_STATIC);
    rc = sqlite3_step(pStmt);
    if( rc==SQLITE_ROW ){     
      *pnBlob = sqlite3_column_bytes(pStmt, 0);
      *pzBlob = (unsigned char *)malloc(*pnBlob);
      memcpy(*pzBlob, sqlite3_column_blob(pStmt, 0), *pnBlob);
    }
    rc = sqlite3_finalize(pStmt);
  } while( rc==SQLITE_SCHEMA );

  return rc;
}
int writeBlob(
  sqlite3 *db,                   /* Database to insert data into */
  const char *zKey,              /* Null-terminated key string */
  const unsigned char *zBlob,    /* Pointer to blob of data */
  int nBlob                      /* Length of data pointed to by zBlob */
){
  const char *zSql = "INSERT INTO keyValue(mKey, mstr) VALUES(?, ?)";
  sqlite3_stmt *pStmt;
  int rc;

  do {
    /* Compile the INSERT statement into a virtual machine. */
    rc = sqlite3_prepare(db, zSql, -1, &pStmt, 0);
    if( rc!=SQLITE_OK ){
      return rc;
    }
    sqlite3_bind_text(pStmt, 1, zKey, -1, SQLITE_STATIC);
    sqlite3_bind_blob(pStmt, 2, zBlob, nBlob, SQLITE_STATIC);
    rc = sqlite3_step(pStmt);
    //assert( rc!=SQLITE_ROW );
    rc = sqlite3_finalize(pStmt);
  } while( rc==SQLITE_SCHEMA );
  return rc;
}
int setIntKey(const char *key,int val)
{
	int resultRow,resultCunt;
	char *resultErrMsg;
	char **resultDatas;
	char * msql;
	char *errmsg;
	int rc;
	msql=sqlite3_mprintf("update keyValue set value = %d where mKey = '%s'",val,key);
	rc=sqlite3_open("/home/key2val.db",&dataPtr);
	if (rc != SQLITE_OK)
    {
        printf("\nopen database failed\n");
        return -1;
    }
	sqlite3_busy_timeout(dataPtr, 200);
	rc=sqlite3_exec(dataPtr,msql,0,0,&errmsg);
	if(rc == SQLITE_OK)
	{
		sqlite3_close(dataPtr);
		return 0;
	}
	else
	{
		sqlite3_close(dataPtr);
		printf("updata fail %s\n",errmsg);
		return -1;
	}
}

int getdata()
{
//	sqlite3* db;
	int rc;
	char **dbResult;
	const char *zsql;
	char *sql,*data;
	char *errmsg;
	int r,n;
	rc=sqlite3_open(db_path,&dataPtr);
	sqlite3_busy_timeout(dataPtr, 200);
	if (rc != SQLITE_OK)
    {
        printf("\nopen database failed from appdata\n");
        return 0;
    }
    else
    {
        printf("\nopen database success\n");
    }	
	rc=sqlite3_get_table(dataPtr,"select * from graphicsTable",&dbResult,&r,&n,&errmsg);
	if(rc == SQLITE_OK)
	{
			int i=0,k,j;
			k=n;
			for(j=0;j<r;j++)
			{
				printf("\n---------------------------------------------------------\n");
				for(i=0;i<n;i++)
				{
				//	printf("\nnum %s \n",dbResult[k++]);
				}
			}
			sqlite3_free_table(dbResult);
			sqlite3_close(dataPtr);
	}
}

char *str2hex(char * sctr)
{
	int length=strlen(sctr);
	int i=0;
	for(i=0;i<length;i++)
	{
	//	printf("\nlength %d\n",sctr[i]-87);
		//switch()
	}
	//printf("\nlength %d\n",length);
	return sctr;	
}
int updataDatabasse(char *mSQL)
{
	
	char *errmsg;
	struct dmsGraphicTable_data * rowdata;
//	sqlite3* db;
	int rc;
	rc=sqlite3_open("/home/message.db",&dataPtr);
	sqlite3_busy_timeout(dataPtr, 200);
	if (rc != SQLITE_OK)
    {
        printf("\nopen database failed\n");
        return -2;
    }
	rc=sqlite3_exec(dataPtr,mSQL,0,0,&errmsg);
	if(rc == SQLITE_OK)
	{
		printf("updataDatabasse seccuss\n");
		sqlite3_close(dataPtr);
		return 0;
	}
	else
	{
		sqlite3_close(dataPtr);
		printf("updataDatabasse %s\n",errmsg);
		return -1;
	}
}
int updataDatabasse_1(char *mSQL)
{
	
	char *errmsg;
	struct dmsGraphicTable_data * rowdata;
//	sqlite3* db;
	int rc;
	rc=sqlite3_open(db_path,&dataPtr);
	sqlite3_busy_timeout(dataPtr, 200);
	if (rc != SQLITE_OK)
    {
        printf("\nopen database failed\n");
        return -2;
    }
	rc=sqlite3_exec(dataPtr,mSQL,0,0,&errmsg);
	if(rc == SQLITE_OK)
	{
		printf("updataDatabasse seccuss\n");
		sqlite3_close(dataPtr);
		return 0;
	}
	else
	{
		sqlite3_close(dataPtr);
		printf("updataDatabasse %s\n",errmsg);
		return -1;
	}
}
int updataDataImg(char *mSQL,char *buffer,int filesize)
{
	
	char *errmsg;
	sqlite3_stmt *stat;
	struct dmsGraphicTable_data * rowdata;
	//sqlite3* db;
	int rc;
	rc=sqlite3_open(db_path,&dataPtr);
	if (rc != SQLITE_OK)
    {
        printf("\nopen database failed\n");
        return -2;
    }
	sqlite3_busy_timeout(dataPtr, 200);
	sqlite3_prepare_v2(dataPtr, mSQL, -1, &stat, 0);
	sqlite3_bind_blob(stat, 1, buffer, filesize, NULL);	
	rc=sqlite3_step( stat );
	
	if(rc == SQLITE_OK||rc == SQLITE_DONE||rc ==SQLITE_ROW)
	{
	//	printf("updataDataImg [ %s ]\n",mSQL);
		sqlite3_close(dataPtr);
		sqlite3_finalize( stat );
		return 0;
	}
	else
	{
		sqlite3_close(dataPtr);
		sqlite3_finalize( stat );
		printf("updataDataBlob error :%d\n",rc);
		return -1;
	}
}