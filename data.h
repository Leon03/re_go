/* data.h -- 全局数据段布局 (匹配反编译的 0x146a 段) */
#ifndef DATA_H
#define DATA_H

#include "types.h"

/* ===== 数据段基址 ===== */
#define DATA_SEG        0x146A
#define DATA_OFF(off)   MK_FP(DATA_SEG, off)

/* ===== 关键偏移 (从 Ghidra 反编译提取) ===== */

/* 程序状态 */
extern u16  _prog_state;        /* 0x0000 - 程序状态标志 */
extern u16  _ems_available;     /* 0x0002 - EMS 可用标志 ('Y'/'N') */
extern u16  _current_overlay;   /* 0x0004 - 当前 overlay 编号 */
extern u16  _overlay_count;     /* 0x0006 - overlay 总数 */

/*** EMS 相关 */
extern u16  _ems_page_frame;    /* 0x0020 - EMS 页框段地址 */
extern u16  _ems_total_pages;   /* 0x0022 - 总页数 */
extern u16  _ems_free_pages;    /* 0x0024 - 可用页数 */
extern u16  _ems_handle_count;  /* 0x0026 - 句柄数 */

/*** Overlay 句柄表 (对应 DAT_146a_0807) */
#define MAX_OVERLAYS    32
extern u16  _overlay_handles[MAX_OVERLAYS]; /* 0x0807 - EMS 句柄数组, 0xFFFF 结束 */
extern u16  _overlay_pages[MAX_OVERLAYS];  /* 0x0847 - 每个 overlay 页数 */
extern u16  _overlay_segs[MAX_OVERLAYS];   /* 0x0887 - 加载后段地址 */

/*** 文件句柄 */
extern u16  _file_handle;       /* 0x0734 - 当前文件句柄 */
extern u16  _file_handle2;      /* 0x0736 - 第二文件句柄 */
extern u32  _file_pos;          /* 0x0738 - 文件位置 */

/*** 内存管理 */
extern u16  _mem_base_seg;      /* 0x0020 - 基础内存段 (DAT_146a_0020) */
extern u16  _mem_top_seg;       /* 0x0022 - 内存顶端段 */
extern u16  _heap_start;        /* 0x0024 - 堆起始段 */
extern u16  _heap_end;          /* 0x0026 - 堆结束段 */

/*** 视频/显示 */
extern u16  _video_seg;         /* 0x073C - 视频段 (0xA000/0xB800) */
extern u16  _video_mode;        /* 0x073E - 视频模式 */
extern u16  _screen_width;      /* 0x0740 - 屏幕宽 */
extern u16  _screen_height;     /* 0x0742 - 屏幕高 */
extern u16  _palette_data[256]; /* 0x0744 - 调色板 */

/*** 定时/帧率 */
extern u16  _timer_ticks;       /* 0x0746 - 定时器计数 */
extern u16  _frame_counter;     /* 0x0748 - 帧计数 */
extern u16  _target_fps;        /* 0x074A - 目标 FPS */

/*** 输入 */
extern u16  _key_state[128];    /* 0x074C - 键盘状态 */
extern u16  _mouse_x;           /* 0x094C - 鼠标 X */
extern u16  _mouse_y;           /* 0x094E - 鼠标 Y */
extern u16  _mouse_buttons;     /* 0x0950 - 鼠标按钮 */

/*** 解压缩工作区 (对应 10b8 段数据) */
extern u8   _lzss_window[4096]; /* 0x0FF8 - 4KB 滑动窗口 */
extern u16  _lzss_win_pos;      /* 0x1FF8 - 窗口位置 */
extern u16  _huff_litlen_tree[512]; /* 0x2000 - 字面量/长度树 */
extern u16  _huff_dist_tree[512];   /* 0x2400 - 距离树 */
extern u8   _huff_codelens[288];    /* 0x2800 - 码长表 */

/*** SWF 资源索引 */
#define MAX_SWF_FILES   16
extern char _swf_names[MAX_SWF_FILES][13]; /* 0x2900 - 文件名 (8.3) */
extern u32  _swf_offsets[MAX_SWF_FILES];   /* 0x2A00 - 文件偏移 */
extern u32  _swf_sizes[MAX_SWF_FILES];     /* 0x2A40 - 文件大小 */
extern u16  _swf_compressed[MAX_SWF_FILES]; /* 0x2A80 - 是否压缩 */
extern u16  _swf_count;                    /* 0x2AA0 - 资源数 */

/*** 通用缓冲区 */
extern u8   _io_buffer[4096];  /* 0x3000 - 通用 I/O 缓冲 */
extern u8   _work_buffer[8192]; /* 0x4000 - 工作缓冲 */

/* ===== 访问宏 ===== */
#define GLOBAL_u16(off)   (*(u16 __far *)DATA_OFF(off))
#define GLOBAL_u32(off)   (*(u32 __far *)DATA_OFF(off))
#define GLOBAL_u8(off)    (*(u8 __far *)DATA_OFF(off))
#define GLOBAL_PTR(off)   (void __far *)DATA_OFF(off)

/*** 快捷访问 */
#define PROG_STATE        GLOBAL_u16(0x0000)
#define EMS_AVAILABLE     GLOBAL_u16(0x0002)
#define CURRENT_OVERLAY   GLOBAL_u16(0x0004)
#define OVERLAY_COUNT     GLOBAL_u16(0x0006)
#define EMS_PAGE_FRAME    GLOBAL_u16(0x0020)
#define MEM_BASE_SEG      GLOBAL_u16(0x0020)  /* 共用 0x0020 */
#define OVERLAY_HANDLES   ((u16 __far *)DATA_OFF(0x0807))
#define OVERLAY_PAGES     ((u16 __far *)DATA_OFF(0x0847))
#define OVERLAY_SEGS      ((u16 __far *)DATA_OFF(0x0887))
#define FILE_HANDLE       GLOBAL_u16(0x0734)
#define FILE_POS          GLOBAL_u32(0x0738)
#define VIDEO_SEG         GLOBAL_u16(0x073C)
#define TIMER_TICKS       GLOBAL_u16(0x0746)
#define LZSS_WINDOW       ((u8 __far *)DATA_OFF(0x0FF8))
#define LZSS_WIN_POS      GLOBAL_u16(0x1FF8)
#define IO_BUFFER         ((u8 __far *)DATA_OFF(0x3000))
#define WORK_BUFFER       ((u8 __far *)DATA_OFF(0x4000))
#define SWF_NAMES         ((char __far(*)[13])DATA_OFF(0x2900))
#define SWF_OFFSETS       ((u32 __far *)DATA_OFF(0x2A00))
#define SWF_SIZES         ((u32 __far *)DATA_OFF(0x2A40))
#define SWF_COMPRESSED    ((u16 __far *)DATA_OFF(0x2A80))
#define SWF_COUNT         GLOBAL_u16(0x2AA0)

/* ===== 初始化函数 ===== */
extern void data_init(void);

extern void data_init(void);

#endif /* DATA_H */