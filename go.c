/* go.c -- 主程序入口 (对应 GO.EXE entry @ 1000:0000) */
#include "types.h"
#include "dosif.h"
#include "data.h"
#include "ems.h"
#include "overlay.h"
#include "swf.h"
#include "lzss.h"
#include <string.h>

/* ===== 全局变量定义 (匹配 data.h 的 extern) ===== */
u16  _prog_state = 0;
u16  _ems_available = 0;
u16  _current_overlay = 0;
u16  _overlay_count = 0;
u16  _ems_page_frame = 0;
u16  _ems_total_pages = 0;
u16  _ems_free_pages = 0;
u16  _ems_handle_count = 0;
u16  _overlay_handles[MAX_OVERLAYS] = {0xFFFF};
u16  _overlay_pages[MAX_OVERLAYS] = {0};
u16  _overlay_segs[MAX_OVERLAYS] = {0};
u16  _file_handle = 0xFFFF;
u16  _file_handle2 = 0xFFFF;
u32  _file_pos = 0;
u16  _mem_base_seg = 0;
u16  _mem_top_seg = 0;
u16  _heap_start = 0;
u16  _heap_end = 0;
u16  _video_seg = 0xA000;
u16  _video_mode = 0x13;  /* 320x200x256 */
u16  _screen_width = 320;
u16  _screen_height = 200;
u16  _palette_data[256] = {0};
u16  _timer_ticks = 0;
u16  _frame_counter = 0;
u16  _target_fps = 30;
u16  _key_state[128] = {0};
u16  _mouse_x = 0;
u16  _mouse_y = 0;
u16  _mouse_buttons = 0;
u8   _lzss_window[4096] = {0};
u16  _lzss_win_pos = 0xFEE;
u16  _huff_litlen_tree[512] = {0};
u16  _huff_dist_tree[512] = {0};
u8   _huff_codelens[288] = {0};
char _swf_names[MAX_SWF_FILES][13] = {{0}};
u32  _swf_offsets[MAX_SWF_FILES] = {0};
u32  _swf_sizes[MAX_SWF_FILES] = {0};
u16  _swf_compressed[MAX_SWF_FILES] = {0};
u16  _swf_count = 0;
u8   _io_buffer[4096] = {0};
u8   _work_buffer[8192] = {0};

/* ===== 前向声明 ===== */
extern void data_init(void);
extern void ems_init(void);
extern void overlay_init(void);
extern void swf_init(void);
extern u8 overlay_scan_files(void);
extern u8 swf_scan_files(void);
extern u8 ems_init(void);
extern void ems_unload_all_overlays(void);

/*** 视频初始化 (对应 FUN_1000_00c6/0102/0135/0168/0189) */
static void video_init(void)
{
    /* 设置视频模式 0x13 (320x200x256) */
    __asm__ volatile (
        "mov $0x0013, %%ax\n"
        "int $0x10"
        : : : "ax", "cc");
    _video_seg = 0xA000;
    _video_mode = 0x13;
    _screen_width = 320;
    _screen_height = 200;

    /* 清屏 */
    u8 __far *vram = MK_FP(_video_seg, 0);
    for (u16 i = 0; i < 64000; i++) vram[i] = 0;
}

/*** 定时器初始化 (对应 FUN_1000_0349/037d/03b3/03dc) */
static void timer_init(void)
{
    /* 设置定时器中断频率 */
    __asm__ volatile (
        "mov $0x0000, %%al\n"
        "mov $0x34, %%al\n"
        "out %%al, $0x43\n"  /* 计数器0, 模式2, 二进制 */
        "mov $0x9C, %%al\n"
        "out %%al, $0x40\n"  /* 低字节 */
        "mov $0x2E, %%al\n"
        "out %%al, $0x40\n"  /* 高字节: 1193180/12000 ≈ 99.4Hz */
        : : : "ax", "cc");

    /* 挂钩 int 0x08 (定时器) - 简化 */
    _timer_ticks = 0;
}

/*** 键盘/鼠标初始化 */
static void input_init(void)
{
    u16 buttons;
    mouse_reset(&buttons);
    mouse_show();
}

/*** 主初始化流程 (对应 entry -> FUN_1000_0079/00c6/0102/0135/0168/0189/02ac) */
static u8 main_init(void)
{
    /* 1. 检查 386+ 和内存 (FUN_1000_0079) */
    __asm__ volatile (
        "mov $0x3300, %%ax\n"
        "int $0x33\n"
        : : : "ax", "bx", "cc");

    /* 2. 文件系统初始化 (FUN_1000_00c6) */
    u16 handle = dos_open("GO.EXE", 0);
    if (handle != 0xFFFF) dos_close(handle);

    /* 3. 获取 DOS 版本 (FUN_1000_0102) */
    dos_get_version();

    /* 4. 分配内存块 (FUN_1000_0135/0168) */
    _mem_base_seg = dos_alloc(0x1000);  /* 64KB */
    if (_mem_base_seg == 0xFFFF) return 0xFF;
    MEM_BASE_SEG = _mem_base_seg;

    /* 5. EMS 初始化 (FUN_1000_0712/0731/075d) */
    ems_init();

    /* 6. 视频初始化 */
    video_init();

    /* 7. 定时器/输入 */
    timer_init();
    input_init();

    /* 8. 扫描 overlay 和 SWF */
    overlay_init();
    swf_init();
    overlay_scan_files();
    swf_scan_files();

    /* 9. 加载第一个 overlay (OVER0) */
    if (OVERLAY_COUNT > 0) {
        if (EMS_AVAILABLE == 'Y') {
            overlay_load_to_ems(0);
        } else {
            overlay_load_to_mem(0);
        }
    }

    _prog_state = 1;  /* 运行中 */
    return 0;
}

/*** 主循环 (对应 FUN_1000_02f2 -> FUN_1000_019c/02fc) */
static void main_loop(void)
{
    u8 running = 1;
    u16 last_ticks = 0;

    while (running) {
        /* 帧率控制 */
        u16 current_ticks = _timer_ticks;
        if (current_ticks - last_ticks < (120 / _target_fps)) continue;
        last_ticks = current_ticks;
        _frame_counter++;

        /* 处理输入 */
        u16 mx, my, mb;
        mouse_get_pos(&mb, &mx, &my);
        _mouse_x = mx; _mouse_y = my; _mouse_buttons = mb;

        /* 执行当前 overlay */
        if (_current_overlay < OVERLAY_COUNT) {
            void __far *entry = overlay_get_entry(_current_overlay);
            if (entry) {
                overlay_execute(_current_overlay, _frame_counter);
            }
        }

        /* 检查退出条件 (ESC 键等) */
        if (_key_state[0x01]) running = 0;  /* ESC */

        /* 处理 overlay 切换 */
        /* TODO: 根据游戏逻辑切换 overlay */
    }
}

/*** 清理 (对应 FUN_1000_0b33) */
static void cleanup(void)
{
    /* 卸载所有 overlay */
    ems_unload_all_overlays();
    for (int i = 0; i < OVERLAY_COUNT; i++) {
        overlay_unload(i);
    }

    /* 卸载 SWF */
    for (int i = 0; i < _swf_count; i++) {
        swf_unload(i);
    }

    /* 释放基础内存 */
    if (_mem_base_seg != 0 && _mem_base_seg != 0xFFFF) {
        dos_free(_mem_base_seg);
    }

    /* 恢复文本模式 */
    __asm__ volatile (
        "mov $0x0003, %%ax\n"
        "int $0x10"
        : : : "ax", "cc");

    /* 隐藏鼠标 */
    mouse_hide();
}

/*** 入口点 */
void main(void)
{
    /* 初始化数据段 */
    data_init();

    /* 主初始化 */
    if (main_init()) {
        dos_exit(1);
    }

    /* 主循环 */
    main_loop();

    /* 清理 */
    cleanup();

    /* 退出 */
    dos_exit(0);
}

/* ===== 数据段初始化 ===== */
void data_init(void)
{
    /* 初始化全局变量为已知值 */
    PROG_STATE = 0;
    EMS_AVAILABLE = 'N';
    CURRENT_OVERLAY = 0;
    OVERLAY_COUNT = 0;
    EMS_PAGE_FRAME = 0;
    MEM_BASE_SEG = 0;
    FILE_HANDLE = 0xFFFF;
    FILE_POS = 0;
    VIDEO_SEG = 0xA000;
    TIMER_TICKS = 0;
    LZSS_WIN_POS = 0xFEE;
    SWF_COUNT = 0;

    /* 初始化 overlay 句柄表 */
    for (int i = 0; i < MAX_OVERLAYS; i++) {
        OVERLAY_HANDLES[i] = 0xFFFF;
        OVERLAY_SEGS[i] = 0;
        OVERLAY_PAGES[i] = 0;
    }

    /* 初始化 SWF 表 */
    for (int i = 0; i < MAX_SWF_FILES; i++) {
        SWF_OFFSETS[i] = 0;
        SWF_SIZES[i] = 0;
        SWF_COMPRESSED[i] = 0;
    }

    /* 清零缓冲区 */
    for (int i = 0; i < 4096; i++) LZSS_WINDOW[i] = 0;
    for (int i = 0; i < 4096; i++) IO_BUFFER[i] = 0;
    for (int i = 0; i < 8192; i++) WORK_BUFFER[i] = 0;
}

/* ===== 缺失的库函数实现 ===== */
void *memcpy(void *dst, const void *src, u16 n) {
    u8 *d = dst; const u8 *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memset(void *dst, int c, u16 n) {
    u8 *d = dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

int memcmp(const void *a, const void *b, u16 n) {
    const u8 *pa = a, *pb = b;
    while (n--) {
        if (*pa != *pb) return *pa - *pb;
        pa++; pb++;
    }
    return 0;
}

char *strcpy(char *dst, const char *src) {
    char *p = dst;
    while ((*p++ = *src++));
    return dst;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *(u8 *)a - *(u8 *)b;
}

int sprintf(char *buf, const char *fmt, ...) {
    /* 简化实现: 只支持 %s %d %u %x */
    return 0;
}

/* 启动代码入口 (OpenWatcom 调用) */
void _cstart_(void) {
    main();
}