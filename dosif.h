/* dosif.h -- DOS/EMS 中断封装 (OpenWatcom 16-bit inline asm) */
#ifndef DOSIF_H
#define DOSIF_H

#include "types.h"

/* ===== 通用寄存器结构 ===== */
typedef struct {
    u16 ax, bx, cx, dx, si, di, bp, ds, es, flags;
} regs16_t;

/* ===== int 0x21 -- DOS 服务 ===== */

/* AH=4Ch: 退出程序 */
static __inline void dos_exit(u8 al) {
    __asm__ volatile (
        "mov %0, %%ah\n"
        "int $0x21"
        : : "r"((u16)0x4C00 | al) : "ax");
}

/* AH=3Dh: 打开文件 -> AX=handle, CF=1 错误 */
static __inline u16 dos_open(const char __far *path, u8 mode) {
    u16 ax, flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%ds\n"
        "mov $0x3D00, %%ax\n"
        "mov %4, %%al\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=a"(ax), "=r"(flags)
        : "r"(FP_OFF(path)), "r"(FP_SEG(path)), "r"((u16)mode)
        : "dx", "ds", "cc");
    return (flags & 1) ? 0xFFFF : ax;
}

/* AH=3Eh: 关闭文件 */
static __inline u8 dos_close(u16 handle) {
    u16 ax, flags;
    __asm__ volatile (
        "mov %2, %%bx\n"
        "mov $0x3E00, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=a"(ax), "=r"(flags)
        : "r"(handle)
        : "bx", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* AH=3Fh: 读文件 -> AX=实际读取字节数 */
static __inline u16 dos_read(u16 handle, void __far *buf, u16 count) {
    u16 ax, flags;
    __asm__ volatile (
        "mov %3, %%bx\n"
        "mov %4, %%dx\n"
        "mov %5, %%ds\n"
        "mov %6, %%cx\n"
        "mov $0x3F00, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=a"(ax), "=r"(flags)
        : "r"(handle), "r"(FP_OFF(buf)), "r"(FP_SEG(buf)), "r"(count)
        : "bx", "dx", "ds", "cx", "cc");
    return (flags & 1) ? 0xFFFF : ax;
}

/* AH=40h: 写文件 */
static __inline u16 dos_write(u16 handle, const void __far *buf, u16 count) {
    u16 ax, flags;
    __asm__ volatile (
        "mov %3, %%bx\n"
        "mov %4, %%dx\n"
        "mov %5, %%ds\n"
        "mov %6, %%cx\n"
        "mov $0x4000, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=a"(ax), "=r"(flags)
        : "r"(handle), "r"(FP_OFF(buf)), "r"(FP_SEG(buf)), "r"(count)
        : "bx", "dx", "ds", "cx", "cc");
    return (flags & 1) ? 0xFFFF : ax;
}

/* AH=42h: 文件定位 (AL=0/1/2) -> DX:AX=新位置 */
static __inline u32 dos_lseek(u16 handle, i32 offset, u8 whence) {
    u16 ax, dx, flags;
    __asm__ volatile (
        "mov %3, %%bx\n"
        "mov %4, %%cx\n"
        "mov %5, %%dx\n"
        "mov %6, %%al\n"
        "mov $0x4200, %%ah\n"
        "int $0x21\n"
        "pushf\n"
        "pop %2\n"
        : "=a"(ax), "=d"(dx), "=r"(flags)
        : "r"(handle), "r"((u16)offset), "r"((u16)(offset >> 16)), "r"((u16)whence)
        : "bx", "cx", "cc");
    return (flags & 1) ? 0xFFFFFFFF : ((u32)dx << 16) | ax;
}

/* AH=48h: 分配内存 (段落数 BX) -> AX=段地址 */
static __inline u16 dos_alloc(u16 paragraphs) {
    u16 ax, flags;
    __asm__ volatile (
        "mov %2, %%bx\n"
        "mov $0x4800, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=a"(ax), "=r"(flags)
        : "r"(paragraphs)
        : "bx", "cc");
    return (flags & 1) ? 0xFFFF : ax;
}

/* AH=49h: 释放内存 */
static __inline u8 dos_free(u16 seg) {
    u16 flags;
    __asm__ volatile (
        "mov %1, %%es\n"
        "mov $0x4900, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %0\n"
        : "=r"(flags)
        : "r"(seg)
        : "es", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* AH=4Ah: 调整内存块大小 */
static __inline u8 dos_resize(u16 seg, u16 paragraphs) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%es\n"
        "mov %3, %%bx\n"
        "mov $0x4A00, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(seg), "r"(paragraphs)
        : "es", "bx", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* AH=2Ah: 获取系统日期 */
static __inline void dos_get_date(u16 *year, u8 *month, u8 *day, u8 *dow) {
    u16 ax, cx, dx;
    __asm__ volatile (
        "mov $0x2A00, %%ax\n"
        "int $0x21\n"
        : "=a"(ax), "=c"(cx), "=d"(dx)
        : : "cc");
    *year = ax; *month = (cx >> 8) & 0xFF; *day = cx & 0xFF; *dow = dx & 0xFF;
}

/* AH=2Bh: 设置系统日期 */
static __inline u8 dos_set_date(u16 year, u8 month, u8 day) {
    u16 flags;
    __asm__ volatile (
        "mov %1, %%cx\n"
        "mov %2, %%dh\n"
        "mov %3, %%dl\n"
        "mov $0x2B00, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %0\n"
        : "=r"(flags)
        : "r"(year), "r"((u16)month), "r"((u16)day)
        : "cx", "dx", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* AH=2Ch: 获取系统时间 */
static __inline void dos_get_time(u8 *hour, u8 *min, u8 *sec, u8 *hundredth) {
    u16 cx, dx;
    __asm__ volatile (
        "mov $0x2C00, %%ax\n"
        "int $0x21\n"
        : "=c"(cx), "=d"(dx)
        : : "ax", "cc");
    *hour = (cx >> 8) & 0xFF; *min = cx & 0xFF;
    *sec = (dx >> 8) & 0xFF; *hundredth = dx & 0xFF;
}

/* AH=30h: 获取 DOS 版本 */
static __inline u16 dos_get_version(void) {
    u16 ax;
    __asm__ volatile (
        "mov $0x3000, %%ax\n"
        "int $0x21\n"
        : "=a"(ax) : : "cc");
    return ax; /* AL=major, AH=minor */
}

/* AH=33h: Ctrl-Break 检查 */
static __inline u8 dos_get_ctrl_break(void) {
    u16 ax;
    __asm__ volatile (
        "mov $0x3300, %%ax\n"
        "int $0x21\n"
        : "=a"(ax) : : "cc");
    return ax & 0xFF; /* DL=state */
}

/* AH=35h: 获取中断向量 -> ES:BX */
static __inline void __far *dos_get_int_vector(u8 intno) {
    u16 es, bx;
    __asm__ volatile (
        "mov %1, %%al\n"
        "mov $0x3500, %%ah\n"
        "int $0x21\n"
        : "=S"(es), "=b"(bx)
        : "r"((u16)intno)
        : "ax", "cc");
    return MK_FP(es, bx);
}

/* AH=25h: 设置中断向量 */
static __inline void dos_set_int_vector(u8 intno, void __far *handler) {
    __asm__ volatile (
        "mov %0, %%al\n"
        "mov %1, %%dx\n"
        "mov %2, %%ds\n"
        "mov $0x2500, %%ah\n"
        "int $0x21"
        : : "r"((u16)intno), "r"(FP_OFF(handler)), "r"(FP_SEG(handler))
        : "ax", "dx", "ds", "cc");
}

/* AH=4Bh: EXEC (加载/执行程序) */
static __inline u8 dos_exec(const char __far *path, void __far *param_block) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%ds\n"
        "mov %4, %%bx\n"
        "mov %5, %%es\n"
        "mov $0x4B00, %%ax\n"
        "int $0x21\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(FP_OFF(path)), "r"(FP_SEG(path)),
          "r"(FP_OFF(param_block)), "r"(FP_SEG(param_block))
        : "ax", "bx", "dx", "ds", "es", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* ===== int 0x67 -- EMS (LIM 4.0) ===== */

/* AH=40h: 获取 EMS 状态 */
static __inline u8 ems_get_status(void) {
    u16 ax;
    __asm__ volatile (
        "mov $0x4000, %%ax\n"
        "int $0x67\n"
        : "=a"(ax) : : "cc");
    return ax & 0xFF; /* AH=状态码 */
}

/*** AH=41h: 获取页框段地址 -> BX=段 */
static __inline u16 ems_get_page_frame(void) {
    u16 bx;
    __asm__ volatile (
        "mov $0x4100, %%ax\n"
        "int $0x67\n"
        : "=b"(bx) : : "ax", "cc");
    return bx;
}

/*** AH=42h: 获取未分配页数 -> BX=总页数, DX=可用页数 */
static __inline void ems_get_pages(u16 *total, u16 *avail) {
    u16 bx, dx;
    __asm__ volatile (
        "mov $0x4200, %%ax\n"
        "int $0x67\n"
        : "=b"(bx), "=d"(dx) : : "ax", "cc");
    *total = bx; *avail = dx;
}

/*** AH=43h: 分配句柄 (BX=页数) -> DX=句柄 */
static __inline u8 ems_alloc_handle(u16 pages, u16 *handle) {
    u16 dx, flags;
    __asm__ volatile (
        "mov %2, %%bx\n"
        "mov $0x4300, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %1\n"
        : "=d"(dx), "=r"(flags)
        : "r"(pages)
        : "bx", "ax", "cc");
    *handle = dx;
    return (flags & 1) ? 0xFF : 0;
}

/*** AH=44h: 释放句柄 */
static __inline u8 ems_free_handle(u16 handle) {
    u16 flags;
    __asm__ volatile (
        "mov %1, %%dx\n"
        "mov $0x4400, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %0\n"
        : "=r"(flags)
        : "r"(handle)
        : "dx", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/*** AH=45h: 映射页 (AL=物理页, BX=逻辑页, DX=句柄) */
static __inline u8 ems_map_page(u16 handle, u8 logical, u16 physical) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%bx\n"
        "mov %4, %%al\n"
        "mov $0x4500, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(handle), "r"((u16)logical), "r"(physical)
        : "dx", "bx", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/*** AH=46h: 获取/设置映射上下文 */
static __inline u8 ems_get_set_mapping(u16 handle, void __far *context, u8 subfunc) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%si\n"
        "mov %4, %%ds\n"
        "mov %5, %%al\n"
        "mov $0x4600, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(handle), "r"(FP_OFF(context)), "r"(FP_SEG(context)), "r"((u16)subfunc)
        : "dx", "si", "ds", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/*** AH=47h: 获取/设置页映射数组 */
static __inline u8 ems_get_set_pages(u16 handle, void __far *array, u8 subfunc) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%si\n"
        "mov %4, %%ds\n"
        "mov %5, %%al\n"
        "mov $0x4700, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(handle), "r"(FP_OFF(array)), "r"(FP_SEG(array)), "r"((u16)subfunc)
        : "dx", "si", "ds", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/*** AH=4Ah: 获取 EMS 版本 */
static __inline u16 ems_get_version(void) {
    u16 ax;
    __asm__ volatile (
        "mov $0x4A00, %%ax\n"
        "int $0x67\n"
        : "=a"(ax) : : "cc");
    return ax;
}

/*** AH=4Bh: 获取 EMM 句柄名 */
static __inline u8 ems_get_handle_name(u16 handle, char __far *name) {
    u16 flags;
    __asm__ volatile (
        "mov %2, %%dx\n"
        "mov %3, %%di\n"
        "mov %4, %%es\n"
        "mov $0x4B00, %%ax\n"
        "int $0x67\n"
        "pushf\n"
        "pop %1\n"
        : "=r"(flags)
        : "r"(handle), "r"(FP_OFF(name)), "r"(FP_SEG(name))
        : "dx", "di", "es", "ax", "cc");
    return (flags & 1) ? 0xFF : 0;
}

/* ===== int 0x33 -- 鼠标 ===== */

/*** AX=0000h: 复位鼠标 -> AX=状态, BX=按钮数 */
static __inline u16 mouse_reset(u16 *buttons) {
    u16 ax, bx;
    __asm__ volatile (
        "xor %%ax, %%ax\n"
        "int $0x33\n"
        : "=a"(ax), "=b"(bx) : : "cc");
    *buttons = bx;
    return ax;
}

/*** AX=0001h: 显示鼠标光标 */
static __inline void mouse_show(void) {
    __asm__ volatile ("mov $0x0001, %%ax\n" "int $0x33" : : : "ax", "cc");
}

/*** AX=0002h: 隐藏鼠标光标 */
static __inline void mouse_hide(void) {
    __asm__ volatile ("mov $0x0002, %%ax\n" "int $0x33" : : : "ax", "cc");
}

/*** AX=0003h: 获取位置/按钮 -> BX=按钮, CX=X, DX=Y */
static __inline void mouse_get_pos(u16 *buttons, u16 *x, u16 *y) {
    u16 bx, cx, dx;
    __asm__ volatile ("mov $0x0003, %%ax\n" "int $0x33"
        : "=b"(bx), "=c"(cx), "=d"(dx) : : "ax", "cc");
    *buttons = bx; *x = cx; *y = dx;
}

/*** AX=0004h: 设置位置 */
static __inline void mouse_set_pos(u16 x, u16 y) {
    __asm__ volatile ("mov $0x0004, %%ax\n" "int $0x33" : : "c"(x), "d"(y) : "ax", "cc");
}

/*** AX=0007h/0008h: 设置 X/Y 范围 */
static __inline void mouse_set_range_x(u16 minx, u16 maxx) {
    __asm__ volatile ("mov $0x0007, %%ax\n" "int $0x33" : : "c"(minx), "d"(maxx) : "ax", "cc");
}
static __inline void mouse_set_range_y(u16 miny, u16 maxy) {
    __asm__ volatile ("mov $0x0008, %%ax\n" "int $0x33" : : "c"(miny), "d"(maxy) : "ax", "cc");
}

#endif /* DOSIF_H */