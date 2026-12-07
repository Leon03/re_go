/* ems.h -- EMS 管理模块 (对应 FUN_1000_0712/0731/075d/07b7/0806/0878/08da/08ee/08f8) */
#ifndef EMS_H
#define EMS_H

#include "types.h"
#include "data.h"

/* ===== EMS 常量 ===== */
#define EMS_PAGE_SIZE       0x4000  /* 16KB */
#define EMS_MAX_HANDLES     255
#define EMS_MAX_PAGES       0xFFFF
#define EMS_FRAME_SEG_DEFAULT 0xD000  /* 典型页框段 */

/* ===== EMS 句柄表项 ===== */
typedef struct {
    u16 handle;         /* EMS 句柄 */
    u16 page_count;     /* 分配页数 */
    u16 logical_pages;  /* 逻辑页数 */
    u8  in_use;         /* 使用标志 */
    u8  reserved;
} ems_handle_entry_t;

/* ===== 全局 EMS 状态 (对应数据段变量) ===== */
extern u16 _ems_page_frame_seg;   /* 页框段地址 */
extern u16 _ems_total_pages;
extern u16 _ems_available_pages;
extern u16 _ems_handle_count;
extern ems_handle_entry_t _ems_handles[MAX_OVERLAYS];

/*** EMS 驱动检测 (对应 FUN_1000_075d) */
extern u8 ems_detect(void);

/*** EMS 初始化 (对应 FUN_1000_0712/0731) */
extern u8 ems_init(void);

/*** 分配 EMS 句柄 (对应 FUN_1000_0878) */
extern u16 ems_alloc_handle(u16 pages);

/*** 释放 EMS 句柄 (对应 FUN_1000_0b33 部分) */
extern u8 ems_free_handle(u16 handle);

/*** 映射 EMS 页到页框 (对应 FUN_1000_0806/08f8) */
extern u8 ems_map_page(u16 handle, u8 logical_page, u16 physical_page);

/*** 批量映射 (对应 FUN_1000_092d: 复制 0x4000 字节) */
extern u8 ems_copy_page(u16 handle, u8 logical_page, void __far *dest);

/*** 卸载所有 overlay 的 EMS 页 (对应 FUN_1000_07b7) */
extern void ems_unload_all_overlays(void);

/*** 获取 EMS 状态信息 */
extern void ems_get_info(u16 *frame_seg, u16 *total, u16 *free);

#endif /* EMS_H */