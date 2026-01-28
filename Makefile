CC = arm-none-linux-gnueabi-g++ 
CFLAGS = -static -std=c++11 

# 定义目标文件和依赖关系
SRC = mc_utils.cpp nvc_dev_comm.cpp nvc_usb_access.cpp vcm_attributes.cpp usbcomm.cpp msg_que.c
OBJ = $(SRC:.c=.o)

# 默认目标（生成可执行文件）
usbcomm: $(OBJ)
    $(CC) $(CFLAGS) -o $@ $^

# 生成目标文件
%.o: %.c
    $(CC) $(CFLAGS) -c -o $@ $<

# 清理生成文件
clean:
    rm -f $(OBJ) usbcomm