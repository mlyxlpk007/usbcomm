#ifndef __DETECTION_H__
#define __DETECTION_H__

void setBitmap(int x,int y,int pix);
int getBitmap(int x, int y);
void checkBox(unsigned char *data,int index);
void setIC(int model_idx,int ic_idex,int data,int index);
void getXY(int index,int *mx,int *my,int *rgb);
#endif