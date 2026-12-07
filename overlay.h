/* overlay.h -- Overlay 加载/卸载系统 (对应 OVER0/OVER1/OVER2/LOAD_A/RUN_EXE/G_ARJ/GO_IP_/GO_CS_) */
#ifndef OVERLAY_H
#define OVERLAY_H

#include "types.h"
#include "data.h"
#include "ems.h"
#include "lzss.h"

/* ===== Overlay 常量 ===== */
#define MAX_OVERLAYS        16
#define OVERLAY_NAME_LEN    13  /* 8.3 格式 */
#define OVERLAY_HEADER_SIZE 32  /* 头部大小 */

/* Overlay 类型 */
typedef enum {
    OVL_TYPE_CODE    = 0,  /* 代码段 */
    OVL_TYPE_DATA    = 1,  /* 数据段 */
    OVL_TYPE_RESOURCE = 2, /* 资源 (SWF 等) */
} overlay_type_t;

/*** Overlay 头部 (文件开头) */
typedef struct PACKED {
    char     signature[4];    /* "OVL" 或 "ARJ" */
    u16      overlay_id;      /* overlay 编号 */
    u16      type;            /* 类型 */
    u32      compressed_size; /* 压缩大小 */
    u32      decompressed_size; /* 解压大小 */
    u16      load_segment;    /* 目标加载段 */
    u16      entry_offset;    /* 入口偏移 */
    u16      reloc_count;     /* 重定位项数 */
    u16      checksum;        /* 校验和 */
} overlay_header_t;

/*** 重定位表项 */
typedef struct PACKED {
    u16 offset;   /* 段内偏移 */
    u8  type;     /* 重定位类型 */
    u8  reserved;
} reloc_entry_t;

/*** Overlay 运行时信息 */
typedef struct {
    u16 id;
    u16 handle;         /* EMS 句柄 */
    u16 segment;        /* 加载段 (常规内存或 EMS 页框) */
    u16 pages;          /* 占用页数 */
    u32 size;           /* 解压后大小 */
    u8  in_ems;         /* 是否在 EMS 中 */
    u8  loaded;         /* 已加载标志 */
    void __far *entry;  /* 入口点 */
} overlay_info_t;

/*** 全局 overlay 表 */
extern overlay_info_t _overlays[MAX_OVERLAYS];
extern u16 _overlay_loaded_count;

/*** 接口函数 */

/*** 初始化 overlay 系统 */
extern void overlay_init(void);

/*** 扫描并注册所有 overlay 文件 */
extern u8 overlay_scan_files(void);

/*** 加载 overlay 到常规内存
 * id: overlay 编号
 * 返回: 加载段地址, 0=失败 */
extern u16 overlay_load_to_mem(u16 id);

/*** 加载 overlay 到 EMS (对应 FUN_1000_0806/092d)
 * 返回: EMS 句柄, 0xFFFF=失败 */
extern u16 overlay_load_to_ems(u16 id);

/*** 卸载 overlay */
extern void overlay_unload(u16 id);

/*** 获取 overlay 入口点远指针 */
extern void __far *overlay_get_entry(u16 id);

/*** 执行 overlay (far call) */
extern u16 overlay_execute(u16 id, u16 arg);

/*** 读取 overlay 文件头 */
extern u8 overlay_read_header(u16 id, overlay_header_t *hdr);

/*** 解压 overlay 数据 */
extern i16 overlay_decompress(u16 id, void __far *dst, u16 dst_max);

#endif /* OVERLAY_H */