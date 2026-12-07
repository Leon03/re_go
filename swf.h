/* swf.h -- SWF 资源文件处理 (对应 A.SWF, B.SWF, C.SWF... 等) */
#ifndef SWF_H
#define SWF_H

#include "types.h"
#include "data.h"
#include "lzss.h"
#include "overlay.h"

/* ===== SWF 常量 ===== */
#define MAX_SWF_FILES       16
#define SWF_NAME_LEN        13  /* 8.3 */
#define SWF_MAGIC           0x465753  /* "SWF" little-endian */

/* SWF 文件头 */
typedef struct PACKED {
    u32  magic;         /* "SWF" + 版本 */
    u32  file_size;     /* 文件总大小 */
    u16  frame_count;   /* 帧数 (动画) */
    u16  frame_rate;    /* 帧率 */
    u16  width;         /* 宽 (twips) */
    u16  height;        /* 高 (twips) */
    u32  tag_count;     /* 标签数 */
    u32  data_offset;   /* 数据段偏移 */
    u32  data_size;     /* 数据段大小 */
    u8   compressed;    /* 是否压缩 */
    u8   version;       /* SWF 版本 */
    u16  reserved;
} swf_header_t;

/*** SWF 标签头 */
typedef struct PACKED {
    u16  tag_type;      /* 标签类型 */
    u32  tag_length;    /* 数据长度 */
} swf_tag_header_t;

/*** 常见标签类型 */
#define TAG_END                 0
#define TAG_SHOW_FRAME          1
#define TAG_DEFINE_SHAPE        2
#define TAG_PLACE_OBJECT        4
#define TAG_REMOVE_OBJECT       5
#define TAG_DEFINE_BITS         6
#define TAG_DEFINE_BUTTON       7
#define TAG_JPEGTABLES          8
#define TAG_SET_BACKGROUND_COLOR 9
#define TAG_DEFINE_FONT         10
#define TAG_DEFINE_TEXT         11
#define TAG_DO_ACTION           12
#define TAG_DEFINE_FONT_INFO    13
#define TAG_DEFINE_SOUND        14
#define TAG_START_SOUND         15
#define TAG_DEFINE_BITS_LOSSLESS 20
#define TAG_DEFINE_BITS_JPEG2   21
#define TAG_DEFINE_SHAPE2       22
#define TAG_DEFINE_BUTTON_CXFORM 23
#define TAG_PROTECT             24
#define TAG_DEFINE_MORPH_SHAPE  46
#define TAG_DEFINE_FONT2        48
#define TAG_EXPORT_ASSETS       56
#define TAG_IMPORT_ASSETS       57
#define TAG_ENABLE_DEBUGGER     58
#define TAG_DO_INIT_ACTION      59
#define TAG_DEFINE_VIDEO_STREAM 60
#define TAG_VIDEO_FRAME         61
#define TAG_DEFINE_FONT_INFO2   62
#define TAG_DEBUG_ID            63
#define TAG_ENABLE_DEBUGGER2    64
#define TAG_SCRIPT_LIMITS       65
#define TAG_SET_TAB_INDEX       66
#define TAG_FILE_ATTRIBUTES     69
#define TAG_PLACE_OBJECT3       70
#define TAG_IMPORT_ASSETS2      71
#define TAG_DEFINE_FONT_ALIGN_ZONES 73
#define TAG_CSM_TEXT_SETTINGS   74

/*** SWF 运行时信息 */
typedef struct {
    char    name[SWF_NAME_LEN];
    u16     handle;         /* 文件句柄 */
    u32     file_size;
    u32     data_offset;
    u32     data_size;
    u8      compressed;
    u8      loaded;
    u16     ems_handle;     /* EMS 句柄 (如果解压到 EMS) */
    void __far *data_ptr;   /* 解压后数据指针 */
} swf_info_t;

/*** 全局 SWF 表 */
extern swf_info_t _swf_files[MAX_SWF_FILES];
extern u16 _swf_count;

/*** 已知 SWF 文件名 (从字符串表提取) */
extern const char *swf_known_names[];

/*** 接口函数 */

/*** 初始化 SWF 系统 */
extern void swf_init(void);

/*** 扫描并注册所有 SWF 文件 */
extern u8 swf_scan_files(void);

/*** 读取 SWF 头部 */
extern u8 swf_read_header(u16 idx, swf_header_t *hdr);

/*** 加载 SWF 到内存 (解压如果需要) */
extern u8 swf_load(u16 idx);

/*** 卸载 SWF */
extern void swf_unload(u16 idx);

/*** 解析 SWF 标签 (回调模式) */
typedef u8 (*swf_tag_callback_t)(u16 tag_type, u32 tag_len,
                                  const u8 __far *data, void *user);
extern u8 swf_parse_tags(u16 idx, swf_tag_callback_t cb, void *user);

/*** 获取 SWF 数据指针 */
extern void __far *swf_get_data(u16 idx);
extern u32 swf_get_data_size(u16 idx);

/*** 查找 SWF 索引 */
extern i16 swf_find_index(const char *name);

#endif /* SWF_H */