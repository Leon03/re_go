/* overlay.c -- Overlay 系统实现 */
#include "overlay.h"
#include "dosif.h"
#include "ems.h"
#include "lzss.h"
#include "data.h"

/* ===== 全局变量 ===== */
overlay_info_t _overlays[MAX_OVERLAYS] = {{0}};
u16 _overlay_loaded_count = 0;

/*** Overlay 文件名表 (对应字符串: OVER0, OVER1, OVER2, LOAD_A, RUN_EXE, G_ARJ, GO_IP_, GO_CS_) */
static const char *overlay_names[] = {
    "OVER0",
    "OVER1",
    "OVER2",
    "LOAD_A",
    "RUN_EXE",
    "G_ARJ",
    "GO_IP_",
    "GO_CS_",
    0
};

/* ===== 初始化 ===== */
void overlay_init(void)
{
    for (int i = 0; i < MAX_OVERLAYS; i++) {
        _overlays[i].id = 0xFFFF;
        _overlays[i].handle = 0xFFFF;
        _overlays[i].segment = 0;
        _overlays[i].pages = 0;
        _overlays[i].size = 0;
        _overlays[i].in_ems = 0;
        _overlays[i].loaded = 0;
        _overlays[i].entry = 0;
    }
    _overlay_loaded_count = 0;
    OVERLAY_COUNT = 0;
}

/*** 扫描 overlay 文件 */
u8 overlay_scan_files(void)
{
    u16 count = 0;
    for (int i = 0; overlay_names[i] && count < MAX_OVERLAYS; i++) {
        char filename[16];
        /* 尝试 .OVL 和无后缀 */
        for (int ext = 0; ext < 2; ext++) {
            if (ext == 0) {
                sprintf(filename, "%s.OVL", overlay_names[i]);
            } else {
                strcpy(filename, overlay_names[i]);
            }

            u16 handle = dos_open(filename, 0);  /* 只读 */
            if (handle != 0xFFFF) {
                dos_close(handle);
                _overlays[count].id = count;
                _overlays[count].loaded = 0;
                count++;
                break;
            }
        }
    }
    OVERLAY_COUNT = count;
    _overlay_loaded_count = count;
    return count > 0 ? 0 : 0xFF;
}

/*** 读取 overlay 头部 */
u8 overlay_read_header(u16 id, overlay_header_t *hdr)
{
    if (id >= _overlay_loaded_count) return 0xFF;

    char filename[16];
    sprintf(filename, "%s.OVL", overlay_names[id]);

    u16 handle = dos_open(filename, 0);
    if (handle == 0xFFFF) return 0xFF;

    u16 read = dos_read(handle, hdr, sizeof(overlay_header_t));
    dos_close(handle);

    if (read != sizeof(overlay_header_t)) return 0xFE;

    /* 验证签名 */
    if (hdr->signature[0] != 'O' || hdr->signature[1] != 'V' || hdr->signature[2] != 'L') {
        /* 尝试 ARJ 签名 */
        if (hdr->signature[0] != 'A' || hdr->signature[1] != 'R' || hdr->signature[2] != 'J')
            return 0xFD;
    }
    return 0;
}

/*** 加载到常规内存 */
u16 overlay_load_to_mem(u16 id)
{
    if (id >= _overlay_loaded_count) return 0;
    if (_overlays[id].loaded) return _overlays[id].segment;

    overlay_header_t hdr;
    if (overlay_read_header(id, &hdr)) return 0;

    /* 分配常规内存 (段落数 = 解压大小/16 + 1) */
    u16 paras = (hdr.decompressed_size + 15) / 16;
    u16 seg = dos_alloc(paras);
    if (seg == 0xFFFF) return 0;

    /* 读取压缩数据 */
    char filename[16];
    sprintf(filename, "%s.OVL", overlay_names[id]);
    u16 handle = dos_open(filename, 0);
    if (handle == 0xFFFF) {
        dos_free(seg);
        return 0;
    }

    /* 跳过头部 */
    dos_lseek(handle, sizeof(overlay_header_t), 0);

    /* 分配临时缓冲区读取压缩数据 */
    u16 comp_paras = (hdr.compressed_size + 15) / 16;
    u16 comp_seg = dos_alloc(comp_paras);
    if (comp_seg == 0xFFFF) {
        dos_close(handle);
        dos_free(seg);
        return 0;
    }

    u8 __far *comp_buf = MK_FP(comp_seg, 0);
    dos_read(handle, comp_buf, (u16)hdr.compressed_size);
    dos_close(handle);

    /* 解压到目标段 */
    u8 __far *dst = MK_FP(seg, 0);
    i16 result = lzss_decompress_far(comp_buf, (u16)hdr.compressed_size,
                                      dst, (u16)hdr.decompressed_size);
    dos_free(comp_seg);

    if (result < 0) {
        dos_free(seg);
        return 0;
    }

    /* 处理重定位 (简化) */
    if (hdr.reloc_count > 0) {
        /* TODO: 读取重定位表并应用 */
    }

    _overlays[id].segment = seg;
    _overlays[id].pages = paras / (EMS_PAGE_SIZE / 16);
    _overlays[id].size = hdr.decompressed_size;
    _overlays[id].in_ems = 0;
    _overlays[id].loaded = 1;
    _overlays[id].entry = MK_FP(seg, hdr.entry_offset);
    OVERLAY_SEGS[id] = seg;
    OVERLAY_PAGES[id] = _overlays[id].pages;

    return seg;
}

/*** 加载到 EMS (对应 FUN_1000_0806/092d: 分配句柄、映射、复制) */
u16 overlay_load_to_ems(u16 id)
{
    if (id >= _overlay_loaded_count) return 0xFFFF;
    if (_overlays[id].loaded && _overlays[id].in_ems) return _overlays[id].handle;
    if (EMS_AVAILABLE != 'Y') return 0xFFFF;

    overlay_header_t hdr;
    if (overlay_read_header(id, &hdr)) return 0xFFFF;

    u16 pages = (hdr.decompressed_size + EMS_PAGE_SIZE - 1) / EMS_PAGE_SIZE;
    if (pages > _ems_available_pages) return 0xFFFF;

    /* 分配 EMS 句柄 */
    u16 handle = ems_alloc_handle(pages);
    if (handle == 0xFFFF) return 0xFFFF;

    /* 读取压缩数据 */
    char filename[16];
    sprintf(filename, "%s.OVL", overlay_names[id]);
    u16 fhandle = dos_open(filename, 0);
    if (fhandle == 0xFFFF) {
        ems_free_handle(handle);
        return 0xFFFF;
    }
    dos_lseek(fhandle, sizeof(overlay_header_t), 0);

    u16 comp_paras = (hdr.compressed_size + 15) / 16;
    u16 comp_seg = dos_alloc(comp_paras);
    if (comp_seg == 0xFFFF) {
        dos_close(fhandle);
        ems_free_handle(handle);
        return 0xFFFF;
    }

    u8 __far *comp_buf = MK_FP(comp_seg, 0);
    dos_read(fhandle, comp_buf, (u16)hdr.compressed_size);
    dos_close(fhandle);

    /* 逐页解压并复制到 EMS */
    u8 __far *page_buf = (u8 __far *)_dos_alloc(EMS_PAGE_SIZE / 16 + 1);
    if (!page_buf) {
        dos_free(comp_seg);
        ems_free_handle(handle);
        return 0xFFFF;
    }

    u8 __far *comp_ptr = comp_buf;
    u16 comp_remaining = (u16)hdr.compressed_size;
    u32 total_decompressed = 0;

    for (u16 page = 0; page < pages; page++) {
        u16 this_page_size = (total_decompressed + EMS_PAGE_SIZE > hdr.decompressed_size) ?
            (hdr.decompressed_size - total_decompressed) : EMS_PAGE_SIZE;

        /* 解压一页 */
        i16 result = lzss_decompress_far(comp_ptr, comp_remaining,
                                          page_buf, this_page_size);
        if (result < 0) {
            _dos_free(FP_SEG(page_buf));
            dos_free(comp_seg);
            ems_free_handle(handle);
            return 0xFFFF;
        }

        /* 复制到 EMS 页框 */
        u8 err = ems_copy_page(handle, page, page_buf);
        if (err) {
            _dos_free(FP_SEG(page_buf));
            dos_free(comp_seg);
            ems_free_handle(handle);
            return 0xFFFF;
        }

        total_decompressed += result;
        /* 更新压缩指针 (简化: 假设 lzss 返回消耗的输入字节数) */
        comp_ptr += result / 2;  /* 粗略估计 */
        comp_remaining -= result / 2;
    }

    _dos_free(FP_SEG(page_buf));
    dos_free(comp_seg);

    _overlays[id].handle = handle;
    _overlays[id].segment = _ems_page_frame_seg;
    _overlays[id].pages = pages;
    _overlays[id].size = hdr.decompressed_size;
    _overlays[id].in_ems = 1;
    _overlays[id].loaded = 1;
    _overlays[id].entry = MK_FP(_ems_page_frame_seg, hdr.entry_offset);
    OVERLAY_HANDLES[id] = handle;
    OVERLAY_SEGS[id] = _ems_page_frame_seg;
    OVERLAY_PAGES[id] = pages;

    return handle;
}

/*** 卸载 overlay */
void overlay_unload(u16 id)
{
    if (id >= _overlay_loaded_count) return;

    if (_overlays[id].loaded) {
        if (_overlays[id].in_ems) {
            ems_free_handle(_overlays[id].handle);
        } else {
            dos_free(_overlays[id].segment);
        }
        _overlays[id].loaded = 0;
        _overlays[id].segment = 0;
        _overlays[id].handle = 0xFFFF;
        _overlays[id].pages = 0;
        OVERLAY_SEGS[id] = 0;
        OVERLAY_HANDLES[id] = 0xFFFF;
        OVERLAY_PAGES[id] = 0;
    }
}

/*** 获取入口点 */
void __far *overlay_get_entry(u16 id)
{
    if (id >= _overlay_loaded_count) return 0;
    if (!_overlays[id].loaded) return 0;
    return _overlays[id].entry;
}

/*** 执行 overlay (far call) */
u16 overlay_execute(u16 id, u16 arg)
{
    void __far *entry = overlay_get_entry(id);
    if (!entry) return 0xFFFF;

    u16 result;
    __asm__ volatile (
        "push %%bp\n"
        "mov %2, %%ax\n"
        "call *%3\n"
        "mov %%ax, %0\n"
        "pop %%bp\n"
        : "=r"(result)
        : "0"(arg), "r"(arg), "r"(entry)
        : "ax", "cc");
    return result;
}

/*** 解压 overlay 数据 (通用) */
i16 overlay_decompress(u16 id, void __far *dst, u16 dst_max)
{
    if (id >= _overlay_loaded_count) return -1;

    char filename[16];
    sprintf(filename, "%s.OVL", overlay_names[id]);

    u16 handle = dos_open(filename, 0);
    if (handle == 0xFFFF) return -1;

    overlay_header_t hdr;
    dos_read(handle, &hdr, sizeof(overlay_header_t));

    u16 comp_paras = (hdr.compressed_size + 15) / 16;
    u16 comp_seg = dos_alloc(comp_paras);
    if (comp_seg == 0xFFFF) {
        dos_close(handle);
        return -1;
    }

    u8 __far *comp_buf = MK_FP(comp_seg, 0);
    dos_read(handle, comp_buf, (u16)hdr.compressed_size);
    dos_close(handle);

    i16 result = lzss_decompress_far(comp_buf, (u16)hdr.compressed_size,
                                      dst, dst_max);
    dos_free(comp_seg);
    return result;
}