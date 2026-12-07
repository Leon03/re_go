/* ems.c -- EMS 管理实现 */
#include "ems.h"
#include "dosif.h"
#include "data.h"

/* ===== 全局变量定义 ===== */
u16 _ems_page_frame_seg = 0;
u16 _ems_total_pages = 0;
u16 _ems_available_pages = 0;
u16 _ems_handle_count = 0;
ems_handle_entry_t _ems_handles[MAX_OVERLAYS] = {{0}};

/* ===== EMS 驱动检测 (对应 FUN_1000_075d) ===== */
/* 检查 EMMXXXX0 设备名, 验证 EMS 3.2+ */
u8 ems_detect(void)
{
    u16 flags;
    u16 ax, bx;
    __asm__ volatile (
        "mov $0x3567, %%ax\n"  /* 获取 int 0x67 向量 */
        "int $0x21\n"
        "pushf\n"
        "pop %0\n"
        : "=r"(flags), "=b"(bx), "=a"(ax)
        : : "es", "cc");

    if (flags & 1) return 0;  /* 无中断向量 */

    /* 检查设备名 EMMXXXX0 */
    char __far *name = MK_FP(bx, ax + 10);  /* EMM 设备名在入口点+10 */
    static const char emm_name[8] = {'E','M','M','X','X','X','X','0'};
    for (int i = 0; i < 8; i++) {
        if (name[i] != emm_name[i]) return 0;
    }
    return 1;
}

/* ===== EMS 初始化 (对应 FUN_1000_0712/0731) ===== */
u8 ems_init(void)
{
    if (!ems_detect()) {
        EMS_AVAILABLE = 'N';
        return 0;
    }

    /* 获取页框段 */
    _ems_page_frame_seg = ems_get_page_frame();
    if (_ems_page_frame_seg == 0) {
        EMS_AVAILABLE = 'N';
        return 0;
    }

    /* 获取页统计 */
    ems_get_pages(&_ems_total_pages, &_ems_available_pages);
    if (_ems_available_pages == 0) {
        EMS_AVAILABLE = 'N';
        return 0;
    }

    EMS_AVAILABLE = 'Y';
    EMS_PAGE_FRAME = _ems_page_frame_seg;
    return 1;
}

/*** 分配 EMS 句柄 (对应 FUN_1000_0878) */
u16 ems_alloc_handle(u16 pages)
{
    if (pages == 0 || pages > _ems_available_pages) return 0xFFFF;

    u16 handle;
    u8 err = ems_alloc_handle(pages, &handle);  /* DOS 中断封装 */
    if (err) return 0xFFFF;

    /* 记录到句柄表 */
    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (!_ems_handles[i].in_use) {
            _ems_handles[i].handle = handle;
            _ems_handles[i].page_count = pages;
            _ems_handles[i].logical_pages = pages;
            _ems_handles[i].in_use = 1;
            _ems_handle_count++;
            _ems_available_pages -= pages;
            return handle;
        }
    }
    /* 表满, 释放刚分配的 */
    ems_free_handle(handle);
    return 0xFFFF;
}

/*** 释放 EMS 句柄 (对应 FUN_1000_0b33) */
u8 ems_free_handle(u16 handle)
{
    u8 err = ems_free_handle(handle);  /* DOS 中断封装 */
    if (err) return err;

    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (_ems_handles[i].in_use && _ems_handles[i].handle == handle) {
            _ems_available_pages += _ems_handles[i].page_count;
            _ems_handles[i].in_use = 0;
            _ems_handles[i].handle = 0;
            _ems_handles[i].page_count = 0;
            _ems_handle_count--;
            return 0;
        }
    }
    return 0xFF;  /* 未找到 */
}

/*** 映射 EMS 页 (对应 FUN_1000_0806/08f8) */
u8 ems_map_page(u16 handle, u8 logical_page, u16 physical_page)
{
    /* 物理页索引转换: 物理页 = 逻辑页在分配中的索引 */
    return ems_map_page(handle, logical_page, physical_page);
}

/*** 批量复制页数据到常规内存 (对应 FUN_1000_092d) */
u8 ems_copy_page(u16 handle, u8 logical_page, void __far *dest)
{
    /* 映射页到页框 */
    u8 err = ems_map_page(handle, logical_page, 0);  /* 物理页 0 = 页框第一页 */
    if (err) return err;

    /* 复制 16KB (0x4000 字节) */
    u16 frame_seg = _ems_page_frame_seg;
    u8 __far *src = MK_FP(frame_seg, 0);
    u8 __far *dst = dest;

    for (u16 i = 0; i < EMS_PAGE_SIZE; i++) {
        dst[i] = src[i];
    }
    return 0;
}

/*** 卸载所有 overlay (对应 FUN_1000_07b7) */
void ems_unload_all_overlays(void)
{
    if (EMS_AVAILABLE != 'Y') return;

    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (_ems_handles[i].in_use) {
            ems_free_handle(_ems_handles[i].handle);
        }
        OVERLAY_HANDLES[i] = 0xFFFF;
        OVERLAY_SEGS[i] = 0;
    }
}

/*** 获取 EMS 信息 */
void ems_get_info(u16 *frame_seg, u16 *total, u16 *free)
{
    if (frame_seg) *frame_seg = _ems_page_frame_seg;
    if (total) *total = _ems_total_pages;
    if (free) *free = _ems_available_pages;
}

/* ===== 内部: 修正中断封装名字冲突 ===== */
/* 注意: dosif.h 里的 ems_alloc_handle/ems_free_handle/ems_map_page
 * 与本文件同名, 需用不同名字或静态内联 */

static __inline u8 _ems_int_alloc(u16 pages, u16 *handle)
{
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

static __inline u8 _ems_int_free(u16 handle)
{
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

static __inline u8 _ems_int_map(u16 handle, u8 logical, u16 physical)
{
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

/* 重定义导出函数使用内部名 */
u16 ems_alloc_handle(u16 pages)
{
    if (pages == 0 || pages > _ems_available_pages) return 0xFFFF;

    u16 handle;
    u8 err = _ems_int_alloc(pages, &handle);
    if (err) return 0xFFFF;

    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (!_ems_handles[i].in_use) {
            _ems_handles[i].handle = handle;
            _ems_handles[i].page_count = pages;
            _ems_handles[i].logical_pages = pages;
            _ems_handles[i].in_use = 1;
            _ems_handle_count++;
            _ems_available_pages -= pages;
            OVERLAY_HANDLES[_ems_handle_count - 1] = handle;
            OVERLAY_PAGES[_ems_handle_count - 1] = pages;
            return handle;
        }
    }
    _ems_int_free(handle);
    return 0xFFFF;
}

/* 覆盖前面的声明 */
u8 ems_free_handle(u16 handle)
{
    u8 err = _ems_int_free(handle);
    if (err) return err;

    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (_ems_handles[i].in_use && _ems_handles[i].handle == handle) {
            _ems_available_pages += _ems_handles[i].page_count;
            _ems_handles[i].in_use = 0;
            _ems_handles[i].handle = 0;
            _ems_handles[i].page_count = 0;
            _ems_handle_count--;
            return 0;
        }
    }
    return 0xFF;
}

/* 覆盖前面的声明 */
u8 ems_map_page(u16 handle, u8 logical_page, u16 physical_page)
{
    return _ems_int_map(handle, logical_page, physical_page);
}

/* 覆盖前面的声明 */
u8 ems_copy_page(u16 handle, u8 logical_page, void __far *dest)
{
    u8 err = _ems_int_map(handle, logical_page, 0);
    if (err) return err;

    u16 frame_seg = _ems_page_frame_seg;
    u8 __far *src = MK_FP(frame_seg, 0);
    u8 __far *dst = dest;

    for (u16 i = 0; i < EMS_PAGE_SIZE; i++) {
        dst[i] = src[i];
    }
    return 0;
}

void ems_unload_all_overlays(void)
{
    if (EMS_AVAILABLE != 'Y') return;

    for (int i = 0; i < MAX_OVERLAYS; i++) {
        if (_ems_handles[i].in_use) {
            _ems_int_free(_ems_handles[i].handle);
            _ems_handles[i].in_use = 0;
        }
        OVERLAY_HANDLES[i] = 0xFFFF;
        OVERLAY_SEGS[i] = 0;
    }
    _ems_handle_count = 0;
    _ems_available_pages = _ems_total_pages;
}

void ems_get_info(u16 *frame_seg, u16 *total, u16 *free)
{
    if (frame_seg) *frame_seg = _ems_page_frame_seg;
    if (total) *total = _ems_total_pages;
    if (free) *free = _ems_available_pages;
}