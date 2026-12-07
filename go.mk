# go.mk -- OpenWatcom wmake Makefile

# ===== 编译器/链接器 =====
CC      = wcc
LINK    = wlink
CFLAGS  = -ml -zq -ox -d2 -w4 -s -bt=dos -fo=.obj
LFLAGS  = @go.lnk

# ===== 目标 =====
TARGET  = GO.EXE

# ===== 源文件 =====
SRCS    = go.c ems.c overlay.c swf.c lzss.c
OBJS    = $(SRCS:.c=.obj)

# ===== 默认目标 =====
all: $(TARGET)

# ===== 链接 =====
$(TARGET): $(OBJS)
	$(LINK) $(LFLAGS) FILE {$(OBJS)} NAME $(TARGET)

# ===== 编译规则 =====
.c.obj:
	$(CC) $(CFLAGS) $[

# ===== 依赖关系 =====
go.obj:     go.c types.h dosif.h data.h ems.h overlay.h swf.h lzss.h
ems.obj:    ems.c types.h dosif.h data.h ems.h
overlay.obj: overlay.c types.h dosif.h data.h ems.h overlay.h lzss.h
swf.obj:    swf.c types.h dosif.h data.h lzss.h ems.h overlay.h swf.h
lzss.obj:   lzss.c types.h lzss.h

# ===== 伪目标 =====
clean:
	del *.obj *.map *.err 2>nul

rebuild: clean all

# ===== 仅编译不链接 (检查语法) =====
check:
	$(CC) $(CFLAGS) $(SRCS)

# ===== 生成反汇编 =====
disasm: $(TARGET)
	wdis $(TARGET) > GO.asm

# ===== 在 DOSBox-X 中运行 =====
run: $(TARGET)
	dosbox-x -conf /dev/null -c "mount c ." -c "c:" -c "$(TARGET)" -c "exit"

.PHONY: all clean rebuild check disasm run
