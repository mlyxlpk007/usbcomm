#include "detection.h"
#include "stdio.h"
#include <stdlib.h>
#include "msg_que.h"
#include <string.h>
#include "sockets.h"
#include "redis_client.h"

int BOX_ROWS = 6;/* 以中板为单位 */
int BOX_COLS = 3;
#define model_len 16*8//
#define bad_pixles_size (512*5+2)
extern int msgid;
extern unsigned char *share_memery_addr;
/* ---------------- 译码 ---------------- */
static unsigned bitloaded = 0;              /* 只在一块中板译码期间递增 */
static unsigned x_initial, y_initial;       /* 当前小板左上角 */
static unsigned curSmallOrd = (unsigned)-1; /* 正在处理的小板序号(优先级) */
static unsigned curSmallIdx = 0;            /* 小板在 midBoards 中的下标 */
static unsigned curPixelOrd = 0;            /* 当前像素在小板中的优先级 */
static unsigned char *
makeBadLampList(const unsigned char *rMap,
                const unsigned char *gMap,
                const unsigned char *bMap,
                const unsigned char *mMap,
                unsigned rows, unsigned cols,
                int startMode, 
                size_t *outBytes,unsigned int *sum,unsigned int *Rcount,unsigned int *Gcount,unsigned int *Bcount) /* 返回长度 */
{
    /* 1. 统计坏灯个数（每个通道独立计一次） */
   unsigned char mask;
   unsigned int badCnt = 0;
   unsigned int cr=0,cb=0,cg=0;
    for (unsigned idx = 0; idx < rows * cols; ++idx)
    {
		mask = 0;//
		if (rMap[idx]) mask |= 0x01;
		if (gMap[idx]) mask |= 0x02;
		if (bMap[idx]) mask |= 0x04;
		if (mMap[idx]) mask |= 0x08;
		if (mask != 0)
		{	
			++badCnt;
		}
	    if (rMap[idx])
		{	
			cr++;	
          //  ++badCnt;
		}
        if (gMap[idx])
		{
			cg++;
          //  ++badCnt;
		}
        if (bMap[idx])
		{
			cb++;
         //   ++badCnt;
		}
        if (mMap[idx])
		{
          ///  ++badCnt;
		}
    }

    /* 2. 申请结果缓冲：2 字节计数 + N * 5 字节 */
    size_t bufSz = 2 + badCnt * 5;
	*sum=badCnt;
	*Rcount=cr;
	*Gcount=cg;
	*Bcount=cb;
    unsigned char *out = (unsigned char *)malloc(bufSz * sizeof(unsigned char));
    if (!out)
    {
        perror("malloc badLamp list");
        exit(1);
    }

    /* 3. 写入坏灯数量（高字节在前，大端） */
    out[0] = (badCnt >> 8) & 0xFF;
    out[1] = badCnt & 0xFF;

    /* 4. 逐像素、逐通道写入坐标与通道号 */
    size_t ofs = 2;
	
    for (unsigned x = 0; x < rows; ++x)
    {
        for (unsigned y = 0; y < cols; ++y)
        {
            unsigned idx = x * cols + y;
            unsigned yOut = (startMode == 0) ? y : (cols - 1 - y);
			mask = 0;//
			if (rMap[idx]) mask |= 0x01;
			if (gMap[idx]) mask |= 0x02;
			if (bMap[idx]) mask |= 0x04;
			if (mMap[idx]) mask |= 0x08;
			if (mask != 0)
			{
				out[ofs++] = (x >> 8) & 0xFF;
				out[ofs++] = x & 0xFF;
				out[ofs++] = (yOut >> 8) & 0xFF;
				out[ofs++] = yOut & 0xFF;
				out[ofs++] = mask;
			}
           /* if (rMap[idx])
            {/ / R 坏灯 
                out[ofs++] = (x >> 8) & 0xFF;
                out[ofs++] = x & 0xFF;
                out[ofs++] = (yOut >> 8) & 0xFF;
                out[ofs++] = yOut & 0xFF;
                out[ofs++] = 0x01; // 通道号 
            }
            if (gMap[idx])
            { // G 坏灯 
                out[ofs++] = (x >> 8) & 0xFF;
                out[ofs++] = x & 0xFF;
                out[ofs++] = (yOut >> 8) & 0xFF;
                out[ofs++] = yOut & 0xFF;
                out[ofs++] = 0x02;
            }
            if (bMap[idx])
            { // B 坏灯 
                out[ofs++] = (x >> 8) & 0xFF;
                out[ofs++] = x & 0xFF;
                out[ofs++] = (yOut >> 8) & 0xFF;
                out[ofs++] = yOut & 0xFF;
                out[ofs++] = 0x03;
            }
            if (mMap[idx])
            { // 电气故障 
                out[ofs++] = (x >> 8) & 0xFF;
                out[ofs++] = x & 0xFF;
                out[ofs++] = (yOut >> 8) & 0xFF;
                out[ofs++] = yOut & 0xFF;
                out[ofs++] = 0x04;
            }*/
        }
    }
    *outBytes = bufSz;
    return out;
}
/* 将一串 8 bit 写进 midBuf（0/1），smallBoards 与 midBoards 都是一维数组 */
static void midBoardDeserialization(
    unsigned char ch,
    unsigned int *midBuf,            /* midBoardrows * midBoardcols */
    const unsigned int *smallBoards, /* totalSmallBoards * smallArea */
    const unsigned int *midBoards,   /* totalMidBoards  * totalSmallBoards */
    unsigned int midIdx,
    /* 尺寸参数 */
    unsigned midBoardrows, unsigned midBoardcols,
    unsigned smallBoardrows, unsigned smallBoardcols,
    unsigned totalSmallBoards,
    unsigned long long midArea, unsigned long long smallArea,
    int reset)
{
    if (reset)
    {
        bitloaded = 0;
        x_initial = y_initial = 0;
        curSmallOrd = (unsigned)-1;
        curSmallIdx = 0;
        curPixelOrd = 0;
        return;
    }

    for (int i = 0; i < 8; ++i)
    {

        /* 进入下一小板 */
        if (bitloaded % smallArea == 0)
        {
            ++curSmallOrd;
            curPixelOrd = 0;

            /* 找到 “优先级 = curSmallOrd” 的小板在 midBoards 中的下标 */
            int found = 0;
            for (unsigned j = 0; j < totalSmallBoards; ++j)
            {
                if (midBoards[midIdx * totalSmallBoards + j] == curSmallOrd)
                {
                    curSmallIdx = j;
                    found = 1;
                    break;
                }
            }
            if (!found)
            {
                fprintf(stderr, "[Err] midBoards 映射非法! mid=%u, ord=%u\n",
                        midIdx, curSmallOrd);
                return;
            }
            /* 该小板左上角在 midBuf 中的坐标 */
            unsigned smallsPerRow = midBoardcols / smallBoardcols;
            y_initial = (curSmallIdx % smallsPerRow) * smallBoardcols;
            x_initial = (curSmallIdx / smallsPerRow) * smallBoardrows;
        }

        /* 按 smallBoards 的像素优先级找到本 bit 要写的位置 */
        for (unsigned j = 0; j < smallArea; ++j)
        {
            if (smallBoards[curSmallIdx * smallArea + j] == curPixelOrd)
            {

                unsigned row = x_initial + j / smallBoardcols;
                unsigned col = y_initial + j % smallBoardcols;

                midBuf[row * midBoardcols + col] = (ch >> (7 - i)) & 1U;

                ++curPixelOrd;
                ++bitloaded;
                break;
            }
        }
        if (bitloaded >= midArea)
            return; /* 当前中板填满 */
    }
}
/* ---------- 打印矩阵 ---------- */
static void printBox(unsigned rows, unsigned cols,
                     const unsigned int *buf, int startMode)
{
    if (startMode == 0)
    { /* 左上 → 右下（原样） */
        for (unsigned r = 0; r < rows; ++r)
        {
            for (unsigned c = 0; c < cols; ++c)
            {
                printf("%u ", buf[r * cols + c]);
            }
            putchar('\n');
        }
    }
    else
    {                                             /* 右上 → 左下（反向列块） */
        const unsigned midCols = cols / BOX_COLS; /* 每块中板的列宽 */

        for (unsigned r = 0; r < rows; ++r)
        {
            for (int mid = BOX_COLS - 1; mid >= 0; --mid)
            {
                for (unsigned c = 0; c < midCols; ++c)
                {
                    printf("%u ",
                           buf[r * cols + mid * midCols + c]);
                }
            }
            putchar('\n');
        }
    }
}
void generate_svg_with_highlight_and_borders(
    const char* filename,
    int board_cols,
    int board_rows,
    unsigned char* badpixels
) {
    const int UNIT_COLS = 16;      // 每块单元板列数
    const int UNIT_ROWS = 8;       // 每块单元板行数
    const int SPACING = 8;         // 圆点间距
    const int RADIUS = 3;          // 圆点半径

    int total_width = UNIT_COLS * board_cols * SPACING;
    int total_height = UNIT_ROWS * board_rows * SPACING;

    FILE *fp = fopen(filename, "w");
    if (!fp) {
        perror("Cannot open output file");
        return;
    }
    fprintf(fp, "<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">\n",
            total_width, total_height, total_width, total_height);

    // ✅ 定义 symbol，用于封装一块单元板（16x8）
    fprintf(fp, "<defs>\n");
    fprintf(fp, "<symbol id=\"unit\">\n");
    for (int row = 0; row < UNIT_ROWS; ++row) {
        for (int col = 0; col < UNIT_COLS; ++col) {
            int cx = col * SPACING + SPACING / 2;
            int cy = row * SPACING + SPACING / 2;
            fprintf(fp, "  <circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"#654321\" />\n", cx, cy, RADIUS);
        }
    }
    fprintf(fp, "</symbol>\n");
    fprintf(fp, "</defs>\n");

    fprintf(fp, "<g>\n");

    // ✅ 每块单元板只引用 symbol
    for (int by = 0; by < board_rows; ++by) {
        for (int bx = 0; bx < board_cols; ++bx) {
            int x_offset = bx * UNIT_COLS * SPACING;
            int y_offset = by * UNIT_ROWS * SPACING;

            // 绘制边框
            int rect_w = UNIT_COLS * SPACING;
            int rect_h = UNIT_ROWS * SPACING;
            fprintf(fp,
                "  <rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"none\" stroke=\"#333\" stroke-width=\"1\" />\n",
                x_offset, y_offset, rect_w, rect_h);

            // 用 <use> 引用单元板 symbol
            fprintf(fp,
                "  <use href=\"#unit\" x=\"%d\" y=\"%d\" />\n",
                x_offset, y_offset);
        }
    }

    // ✅ 保持高亮坏点绘制不变
    int highlight_count = badpixels[0]*256 + badpixels[1];
	if(highlight_count<=6144)
	{
		for (int i = 0; i < highlight_count; ++i) {
			int sy = badpixels[i*5+2]*256 + badpixels[i*5+2+1];
			int sx = badpixels[i*5+2+2]*256 + badpixels[i*5+2+3];
			int cx = sx * SPACING + SPACING / 2;
			int cy = sy * SPACING + SPACING / 2;
			fprintf(fp, "<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"red\" />\n", cx, cy, RADIUS);
		}
		fprintf(fp, "</g>\n");
	}else{
		fprintf(fp, "</g>\n");
		fprintf(fp,
			"<text x=\"%d\" y=\"%d\" text-anchor=\"middle\" dominant-baseline=\"middle\" "
			"font-family=\"Arial\" font-size=\"12\" fill=\"red\">Too many bad pixels:%d</text>\n",
			total_width / 2, total_height / 2, highlight_count);
	}
    fprintf(fp, "</svg>\n");
    fclose(fp);
}

static void renderBox(unsigned midBoardrows, unsigned midBoardcols,
                      unsigned smallBoardrows, unsigned smallBoardcols,
                      const unsigned char *byteStream, const unsigned char *boardStatus,
                      int startMode)
{
    /* -------- A. 计算派生尺寸 -------- */
    unsigned long long midArea = 1ULL * midBoardrows * midBoardcols;
    unsigned long long smallArea = 1ULL * smallBoardrows * smallBoardcols;
    if (midArea % smallArea)
    {
        fprintf(stderr, "面积不匹配\n");
        return;
    }

    unsigned totalSmallBoards = (unsigned)(midArea / smallArea);

    unsigned bigBoardrows = BOX_ROWS * midBoardrows;
    unsigned bigBoardcols = BOX_COLS * midBoardcols;
    unsigned totalMidBoards = BOX_ROWS * BOX_COLS;

    size_t bytesPerMid = midArea / 8;            /* 一块中板字节数   */
    size_t bytesPerRow = bytesPerMid * BOX_COLS; /* 一行(单通道)字节 */
    /* 传进来的 byteStream 已保证长度 >= 以下大小 */
    size_t totalBytesRGB = bytesPerRow * BOX_ROWS * 3;

    /* -------- B. 读取优先级映射 --------
       这里只用固定测试数据，可以替换为 scanf 读取            */
    unsigned int *midBoards =(unsigned int *)
        malloc(totalMidBoards * totalSmallBoards * sizeof(unsigned int));
    unsigned int *smallBoards =(unsigned int *)
        malloc(totalSmallBoards * smallArea * sizeof(unsigned int));
    if (!midBoards || !smallBoards)
    {
        perror("malloc boards");
        return;
    }

    unsigned int tmpMid[] = {2, 3, 6, 7, 0, 1, 4, 5};
    unsigned int tmpSmall[] = {3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12};

    for (unsigned m = 0; m < totalMidBoards; ++m)
    {
        for (unsigned i = 0; i < totalSmallBoards; ++i)
        {
            midBoards[m * totalSmallBoards + i] = tmpMid[i];
        }
    }
    for (unsigned i = 0; i < totalSmallBoards; ++i)
    {
        for (unsigned j = 0; j < smallArea; ++j)
        {
            smallBoards[i * smallArea + j] = tmpSmall[j];
        }
    }

    /* -------- C. 结果箱体 -------- */
    unsigned int *bigBoards =(unsigned int *)
        calloc(bigBoardrows * bigBoardcols, sizeof(unsigned int));
    /* 3个单通道掩码，用 0/1 表示是否亮（坏灯判断用） */
    unsigned char *mapR =(unsigned char *) calloc(bigBoardrows * bigBoardcols, 1);
    unsigned char *mapG = (unsigned char *)calloc(bigBoardrows * bigBoardcols, 1);
    unsigned char *mapB =(unsigned char *) calloc(bigBoardrows * bigBoardcols, 1);
    unsigned char *mapM =(unsigned char *) calloc(bigBoardrows * bigBoardcols, 1);
    if (!bigBoards || !mapR || !mapG || !mapB || !mapM)
    {
        perror("calloc bigBoards");
        return;
    }

    /* -------- D. 逐通道译码并累加 -------- */
    const int weight[3] = {1, 2, 3};
    size_t rowBlock = bytesPerRow * 3;

    for (int chan = 0; chan < 3; ++chan)
    { /* 0:R 1:G 2:B */
        for (unsigned midIdx = 0; midIdx < totalMidBoards; ++midIdx)
        {

            unsigned rowIdx = midIdx / BOX_COLS;
            unsigned colIdx = midIdx % BOX_COLS;

            size_t offset = rowIdx * rowBlock + chan * bytesPerRow + colIdx * bytesPerMid;

            unsigned int *midBuf =(unsigned int *)
                calloc(midBoardrows * midBoardcols, sizeof(unsigned int));
            if (!midBuf)
            {
                perror("calloc midBuf");
                return;
            }

            midBoardDeserialization(0, NULL, NULL, NULL, 0,
                                    midBoardrows, midBoardcols,
                                    smallBoardrows, smallBoardcols,
                                    totalSmallBoards,
                                    midArea, smallArea,
                                    1); /* reset */

            for (size_t k = 0; k < bytesPerMid; ++k)
                midBoardDeserialization(byteStream[offset + k],
                                        midBuf,
                                        smallBoards,
                                        midBoards,
                                        midIdx,
                                        midBoardrows, midBoardcols,
                                        smallBoardrows, smallBoardcols,
                                        totalSmallBoards,
                                        midArea, smallArea,
                                        0);

            /* 累加到大箱体 / 填掩码 */
            unsigned originR = rowIdx * midBoardrows;
            unsigned originC = colIdx * midBoardcols;
            for (unsigned r = 0; r < midBoardrows; ++r)
            {
                for (unsigned c = 0; c < midBoardcols; ++c)
                {
                    unsigned idx = (originR + r) * bigBoardcols + (originC + c);
                    unsigned val = midBuf[r * midBoardcols + c];
                    bigBoards[idx] += weight[chan] * val;

                    if (val)
                    { /* 设置坏灯掩码 */
                        if (chan == 0)
                            mapR[idx] = 1;
                        else if (chan == 1)
                            mapG[idx] = 1;
                        else
                            mapB[idx] = 1;
                    }
                }
            }
            free(midBuf);
        }
    }

    /* -------- D2. 处理整板机械故障 -------- */
    for (unsigned row = 0; row < BOX_ROWS; ++row)
    {
        for (unsigned col = 0; col < BOX_COLS; ++col)
        {

            /* 根据 startMode 计算 boardStatus 中的字节序号 */
            unsigned byteIdx = (startMode == 0)
                                   ? (row * BOX_COLS + col)
                                   : (row * BOX_COLS + (BOX_COLS - 1 - col));

            if (boardStatus[byteIdx] == 0)
                continue; /* 正常 */

            /* 将该中板全部像素设为坏灯(通道 4) */
            unsigned physCol = (startMode == 0) ? col : (BOX_COLS - 1 - col);
            unsigned originR = row * midBoardrows;
            unsigned originC = physCol * midBoardcols;
            for (unsigned r = 0; r < midBoardrows; ++r)
            {
                for (unsigned c = 0; c < midBoardcols; ++c)
                {
                    unsigned idx = (originR + r) * bigBoardcols + (originC + c);
                    mapM[idx] = 1;           /* 标记机械坏灯 */
                    if (bigBoards[idx] == 0) /* 若此前为 0, 置 1 便于直观看图 */
                        bigBoards[idx] = 1;
                }
            }
        }
    }
    /* -------- E. 打印结果 -------- */
  //  puts("\n===== 合并后箱体像素图 (R*1+G*2+B*3) =====");
  //  printBox(bigBoardrows, bigBoardcols, bigBoards, startMode);

    /* -------- F. 生成坏灯列表 -------- */
    size_t listLen = 0;
	unsigned int BadCount=0,rc,gc,bc;
    unsigned char *badLampList =
        makeBadLampList(mapR, mapG, mapB, mapM,
                        bigBoardrows, bigBoardcols, startMode, &listLen,&BadCount,&rc,&gc,&bc);

    /* 将坏灯列表以 16 进制打印出来 */
    printf("\n坏灯列表 (%zu bytes):\n", listLen);
    for (size_t i = 0; i < listLen; ++i)
    {
        printf("0x%02X%s", badLampList[i],
               ((i + 1) % 16 == 0 || i + 1 == listLen) ? "\n" : ",");
    }
    set_kv_blob("detection_data", (unsigned char*)badLampList, (size_t)listLen);
    printf("_________________+++++++++++++++++++++++++++__________________________\n");
    unsigned char *tmp;
    get_kv_blob("detection_data",&tmp,&listLen);
    for (size_t i = 0; i < listLen; ++i)
    {
        printf("0x%02X%s", tmp[i],
               ((i + 1) % 16 == 0 || i + 1 == listLen) ? "\n" : ",");
    }
    
	generate_svg_with_highlight_and_borders("/home/websocket/temp.svg", BOX_COLS, BOX_ROWS,badLampList);
	//memcpy(share_memery_addr,badLampList,listLen);
	int sum = BOX_COLS * BOX_ROWS;
	char lens[12];
	lens[0]=sum/256;//size
	lens[1]=sum%256;
	lens[2]=BadCount/256;//sum
	lens[3]=BadCount%256;
	lens[4]=rc/256;//r
	lens[5]=rc%256;
	lens[6]=gc/256;//g
	lens[7]=gc%256;
	lens[8]=bc/256;//b
	lens[9]=bc%256;
	printf("===========================get bad_point_info success===================\n");
	printf("sum:%d\n",sum);
	printf("BadCount:%d\n",BadCount);
	printf("rc:%d\n",rc);
	printf("gc:%d\n",gc);
	printf("bc:%d\n",bc);
	set_kv_blob("bad_point_info", (unsigned char*)lens, (size_t)12);
	printf("===========================get bad_point_info end===================\n");
	//sndMsgQue(msgid,7,lens, 12);
	//printf("sndMsgQue msgid=%d,%d",msgid,7);
    /* -------- G. 释放 -------- */
    free(badLampList);
    free(mapR);
    free(mapG);
    free(mapB);
    free(mapM);
    free(bigBoards);
    free(smallBoards);
    free(midBoards);
	//free(lens);
    (void)totalBytesRGB;
}

int bitMap[model_len] = {0x00};
unsigned char *buffer;
int counter=0;
/*typedef struct bad_pixel{
	int px;
	int py;
	int rgb;
}pixels[50];*//*
typedef struct _pixel_conf{
	int px;
	int py;
	int rgb;
}_pixel_conf[50];*/
char bad_pixels[bad_pixles_size];
//char min_pixels[8192];
int bad_pixels_idx=0;
int bad_pixels_len=0;
void clearPixels()
{
	//memset((char *)min_pixels, 0,sizeof(min_pixels));
	memset((char *)bad_pixels, 0,sizeof(bad_pixels));
	bad_pixels_idx=0;
	bad_pixels_len=0;
}
void addPixel(int x,int y,int bad)
{	
	bad_pixels[bad_pixels_idx*5 + 2] = x/256;
	bad_pixels[bad_pixels_idx*5 + 3] = x%256;
	bad_pixels[bad_pixels_idx*5 + 4] = y/256;
	bad_pixels[bad_pixels_idx*5 + 5] = y%256;
	bad_pixels[bad_pixels_idx*5 + 6] = bad;
	bad_pixels_idx ++;
	bad_pixels[0] = bad_pixels_idx/256;
	bad_pixels[1] = bad_pixels_idx%256;
	bad_pixels_len=bad_pixels_idx*5+2;
}
///一个模组的数据
///一个模组16*8
void setBitmap(int x,int y,int pix) {
    bitMap[y * 16 + x] = pix;
};

int getBitmap(int x, int y)
{
    return bitMap[y * 16 + x];
}
///一个接收卡的数据，内部解析箱体内模组走线
void checkBox(unsigned char *data,int index){
	const unsigned char volts[48]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
	renderBox(8, 16,4, 4,data,volts,0);	//模组行，列，IC4*4/
	return;
	clearPixels();
	counter=0;
	buffer = data;
	int mod_x,mod_y;
	int model = 0;
	int k=0;
	int j=0;
	int n=8;
	for (k = 0; k < 1;k++ ) {//24//8*3通道
		//printf("****************************************************************************\n");      
		for (j = 0; j < n; j++) {
			//N片IC一个模组的一个通道
			//一次传16bit数据，1片IC
			setIC(k,j, buffer[model * 16 + j * 2] * 256 + buffer[model * 16 + j * 2 + 1],index);//单通道单模组
		}
		model++;
    }
	printf("GET_DETECTION_DATA [%d]\n",bad_pixels_len);
	//sndMsgQue(msgid,0x1010, bad_pixels, 1);
	//memset(addr,0,48);  
	//memcpy(addr,bad_pixels,bad_pixels_len);
	//send_bad_pixels(0,bad_pixels, bad_pixels_len);
	return;
}	
int x = 0, y = 0;
void getXY(int index,int *mx,int *my,int *rgb)
{//左边严格跟箱体模组行列数及颜色通道密切相关.一个模组RGB
	switch (index)
    {
		case 0:
			*mx = 0;
			*my = 0;
			*rgb=1;
			break;		
		case 1:
			*mx = 0;
			*my = 0;
			*rgb=2;
			break;		
		case 2:
			*mx = 0;
			*my = 0;
			*rgb=3;
			break;		
		default:
			break;
	}
}
//检测坐标及颜色办公室32*32箱体分布//有8个模组24个通道块一一排列
void getXY1(int index,int *mx,int *my,int *rgb)
{
	switch (index)
    {
		case 0:
			*mx = 0;
			*my = 0;
			*rgb=1;
			break;
		case 1:
			*mx = 16;
			*my = 0;
			*rgb=1;
			break;
		case 2:
			*mx = 0;
			*my = 0;
			*rgb=2;
			break;
		case 3:
			*mx = 16;
			*my = 0;
			*rgb=2;
			break;
		case 4:
			*mx = 0;
			*my = 0;
			*rgb=3;
			break;
		case 5:
			*mx = 16;
			*my = 0;
			*rgb=3;
			break;
		case 6:
			*mx = 0;
			*my = 8;
			*rgb=1;
			break;
		case 7:
			*mx = 16;
			*my = 8;
			*rgb=1;
			break;
		case 8:
			*mx = 0;
			*my = 8;
			*rgb=2;
			break;
		case 9:
			*mx = 16;
			*my = 8;
			*rgb=2;
			break;
		case 10:
			*mx = 0;
			*my = 8;
			*rgb=3;
			break;
		case 11:
			*mx = 16;
			*my = 8;
			*rgb=3;
			break;
		case 12:
			*mx = 0;
			*my = 16;
			*rgb=1;
			break;
		case 13:
			*mx = 16;
			*my = 16;
			*rgb=1;
			break;
		case 14:
			*mx = 0;
			*my = 16;
			*rgb=2;
			break;
		case 15:
			*mx = 16;
			*my = 16;
			*rgb=2;
			break;
		case 16:
			*mx = 0;
			*my = 16;
			*rgb=3;
			break;
		case 17:
			*mx = 16;
			*my = 16;
			*rgb=3;
			break;
		case 18:
			*mx = 0;
			*my = 24;
			*rgb=1;
			break;
		case 19:
			*mx = 16;
			*my = 24;
			*rgb=1;
			break;
		case 20:
			*mx = 0;
			*my = 24;
			*rgb=2;
			break;
		case 21:
			*mx = 16;
			*my = 24;
			*rgb=2;
			break;
		case 22:
			*mx = 0;
			*my = 24;
			*rgb=3;
			break;
		case 23:
			*mx = 16;
			*my = 24;
			*rgb=3;
			break;
		default:
			break;
	}
}
int getCarriageColor(int number) {
    // 检查输入范围
    if (number < 0 || number > 1000) {
        return -1; // 错误的输入范围
    }
    
    // 计算车厢颜色
    // 每9个数字为一个完整循环(红绿蓝各占3个数字)
    int remainder = number % 9;
    
    // 根据余数判断颜色
    if (remainder >= 0 && remainder <= 2) {
        return 1; // 红色车厢
    } else if (remainder >= 3 && remainder <= 5) {
        return 2; // 绿色车厢
    } else { // remainder >= 6 && remainder <= 8
        return 3; // 蓝色车厢
    }
}
//模组内IC串联的分布关系。
void setIC(int model_idx,int ic_idex,int data,int index)
{
    int test=0;	
    test = ic_idex * 16;
    int px = 0, py = 0;
    switch (ic_idex)
    {
		case 0:
			px = 0;
			py = 4;
			break;
		case 1:
			px =4;
			py = 4;
			break;
		case 2:
			px = 0;
			py = 0;
			break;
		case 3:
			px =4;
			py = 0;
			break;
		case 4:
			px =8;
			py = 4;
			break;
		case 5:
			px = 12;
			py = 4;
			break;
		case 6:
			px = 8;
			py = 0;
			break;
		case 7:
			px = 12;
			py = 0;
			break;
		default:
			break;
    }
    int pox = 0;
    int mov = 0x0001;
    for (int h = 0; h < 4; h++)
    {
        for (int w = 3; w >=0; w--)
        {
            mov = 0x8000 >> pox;
            if ((data & mov) > 0)
            {
                setBitmap(w + px, h + py,1);
                x = w + px;
                y = h + py;
				int sx=0,sy=0,rgb;
				getXY(model_idx,&sx,&sy,&rgb);
				addPixel( x+sx , y+sy ,rgb );			
				printf("bad_pixel sum%2d: color %d[%2d,%2d] \n",index,getCarriageColor(index),(x+sx+index%3*16),y+sy+index/9*8);
				counter++;
            }
            else {
                setBitmap(w + px, h + py, 0);
            }
            pox++;
        }
    }
}