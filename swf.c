/* swf.c -- SWF 资源实现 */
#include "swf.h"
#include "dosif.h"
#include "lzss.h"
#include "ems.h"
#include "data.h"
#include <string.h>

/* ===== 已知 SWF 文件名 (从 GO.EXE 字符串提取) ===== */
const char *swf_known_names[] = {
    "A.SWF",
    "B.SWF",
    "C.SWF",
    "D.SWF",
    "E.SWF",
    "MAGIC.SWF",
    "M_00.SWF",
    "Y_00.SWF",
    "SAY.SWF",
    "MUSIC.SWF",
    "NUM.SWF",
    "CHA.SWF",
    "BK.SWF",
    "UN.SWF",
    0
};

/* ===== 全局变量 ===== */
swf_info_t _swf_files[MAX_SWF_FILES] = {{0}};
u16 _swf_count = 0;

/* ===== 初始化 ===== */
void swf_init(void)
{
    for (int i = 0; i < MAX_SWF_FILES; i++) {
        _swf_files[i].handle = 0xFFFF;
        _swf_files[i].ems_handle = 0xFFFF;
        _swf_files[i].data_ptr = 0;
        _swf_files[i].loaded = 0;
    }
    _swf_count = 0;
    SWF_COUNT = 0;
}

/*** 扫描 SWF 文件 */
u8 swf_scan_files(void)
{
    u16 count = 0;
    for (int i = 0; swf_known_names[i] && count < MAX_SWF_FILES; i++) {
        u16 handle = dos_open(swf_known_names[i], 0);
        if (handle != 0xFFFF) {
            dos_close(handle);
            strcpy(_swf_files[count].name, swf_known_names[i]);
            _swf_files[count].loaded = 0;
            count++;
        }
    }
    _swf_count = count;
    SWF_COUNT = count;
    return count > 0 ? 0 : 0xFF;
}

/*** 读取 SWF 头部 */
u8 swf_read_header(u16 idx, swf_header_t *hdr)
{
    if (idx >= _swf_count) return 0xFF;

    u16 handle = dos_open(_swf_files[idx].name, 0);
    if (handle == 0xFFFF) return 0xFF;

    u16 read = dos_read(handle, hdr, sizeof(swf_header_t));
    dos_close(handle);

    if (read != sizeof(swf_header_t)) return 0xFE;

    /* 验证魔数 */
    if ((hdr->magic & 0xFFFFFF) != SWF_MAGIC) {
        /* 可能是压缩 SWF (CWS) */
        if ((hdr->magic & 0xFFFFFF) != 0x535743) /* "CWS" */
            return 0xFD;
        hdr->compressed = 1;
    }

    _swf_files[idx].file_size = hdr->file_size;
    _swf_files[idx].data_offset = hdr->data_offset;
    _swf_files[idx].data_size = hdr->data_size;
    _swf_files[idx].compressed = hdr->compressed;

    return 0;
}

/*** 加载 SWF (解压如果需要) */
u8 swf_load(u16 idx)
{
    if (idx >= _swf_count) return 0xFF;
    if (_swf_files[idx].loaded) return 0;

    swf_header_t hdr;
    if (swf_read_header(idx, &hdr)) return 0xFF;

    u16 handle = dos_open(_swf_files[idx].name, 0);
    if (handle == 0xFFFF) return 0xFF;

    /* 分配缓冲区读取数据段 */
    u16 paras = (hdr.data_size + 15) / 16;
    u16 seg = dos_alloc(paras);
    if (seg == 0xFFFF) {
        dos_close(handle);
        return 0xFF;
    }

    u8 __far *buf = MK_FP(seg, 0);
    dos_lseek(handle, hdr.data_offset, 0);
    dos_read(handle, buf, (u16)hdr.data_size);
    dos_close(handle);

    if (hdr.compressed) {
        /* 解压 SWF 数据 (Zlib/LZSS) */
        u16 out_paras = (hdr.file_size + 15) / 16;
        u16 out_seg = dos_alloc(out_paras);
        if (out_seg == 0xFFFF) {
            dos_free(seg);
            return 0xFF;
        }

        u8 __far *out_buf = MK_FP(out_seg, 0);
        i16 result = lzss_decompress_far(buf, (u16)hdr.data_size,
                                          out_buf, (u16)hdr.file_size);
        dos_free(seg);

        if (result < 0) {
            dos_free(out_seg);
            return 0xFE;
        }

        buf = out_buf;
        seg = out_seg;
    }

    _swf_files[idx].handle = handle;
    _swf_files[idx].data_ptr = buf;
    _swf_files[idx].loaded = 1;
    _swf_files[idx].ems_handle = 0xFFFF;

    return 0;
}

/*** 加载 SWF 到 EMS */
u8 swf_load_to_ems(u16 idx)
{
    if (idx >= _swf_count) return 0xFF;
    if (_swf_files[idx].loaded && _swf_files[idx].ems_handle != 0xFFFF)
        return 0;
    if (EMS_AVAILABLE != 'Y') return 0xFF;

    swf_header_t hdr;
    if (swf_read_header(idx, &hdr)) return 0xFF;

    u16 pages = (hdr.file_size + EMS_PAGE_SIZE - 1) / EMS_PAGE_SIZE;
    if (pages > _ems_available_pages) return 0xFFFF;

    u16 handle = ems_alloc_handle(pages);
    if (handle == 0xFFFF) return 0xFFFF;

    /* 读取并解压到 EMS (简化: 先解压到常规内存再复制) */
    u8 err = swf_load(idx);
    if (err) {
        ems_free_handle(handle);
        return err;
    }

    u8 __far *src = _swf_files[idx].data_ptr;
    u8 __far *page_buf = (u8 __far *)_dos_alloc(EMS_PAGE_SIZE / 16 + 1);
    if (!page_buf) {
        ems_free_handle(handle);
        return 0xFF;
    }

    u32 remaining = hdr.file_size;
    u8 __far *src_ptr = src;

    for (u16 page = 0; page < pages; page++) {
        u16 this_size = (remaining > EMS_PAGE_SIZE) ? EMS_PAGE_SIZE : (u16)remaining;
        for (u16 i = 0; i < this_size; i++) {
            page_buf[i] = src_ptr[i];
        }
        err = ems_copy_page(handle, page, page_buf);
        if (err) break;
        src_ptr += this_size;
        remaining -= this_size;
    }

    _dos_free(FP_SEG(page_buf));

    if (!err) {
        /* 释放常规内存副本 */
        if (_swf_files[idx].data_ptr) {
            dos_free(FP_SEG(_swf_files[idx].data_ptr));
        }
        _swf_files[idx].data_ptr = MK_FP(_ems_page_frame_seg, 0);
        _swf_files[idx].ems_handle = handle;
    } else {
        ems_free_handle(handle);
    }

    return err;
}

/*** 卸载 SWF */
void swf_unload(u16 idx)
{
    if (idx >= _swf_count) return;

    if (_swf_files[idx].loaded) {
        if (_swf_files[idx].ems_handle != 0xFFFF) {
            ems_free_handle(_swf_files[idx].ems_handle);
        } else if (_swf_files[idx].data_ptr) {
            dos_free(FP_SEG(_swf_files[idx].data_ptr));
        }
        _swf_files[idx].loaded = 0;
        _swf_files[idx].data_ptr = 0;
        _swf_files[idx].ems_handle = 0xFFFF;
    }
}

/*** 解析标签 (回调) */
u8 swf_parse_tags(u16 idx, swf_tag_callback_t cb, void *user)
{
    if (idx >= _swf_count || !_swf_files[idx].loaded) return 0xFF;

    u8 __far *ptr = _swf_files[idx].data_ptr;
    u8 __far *end = ptr + _swf_files[idx].data_size;

    while (ptr < end) {
        if (ptr + 4 > end) break;

        swf_tag_header_t tag;
        tag.tag_type = *(u16 __far *)ptr;
        ptr += 2;

        /* 长度编码: 短格式(6位)或长格式 */
        u16 tag_code_and_len = tag.tag_type;
        u32 tag_len = (tag_code_and_len >> 6) & 0x3F;
        tag.tag_type = tag_code_and_len & 0x3F;

        if (tag_len == 0x3F) {
            /* 长格式: 接 4 字节长度 */
            if (ptr + 4 > end) break;
            tag_len = *(u32 __far *)ptr;
            ptr += 4;
        }

        if (tag.tag_type == TAG_END) break;

        if (ptr + tag_len > end) break;

        u8 cb_ret = cb(tag.tag_type, tag_len, ptr, user);
        if (cb_ret) return cb_ret;  /* 回调请求停止 */

        ptr += tag_len;
    }
    return 0;
}

/*** 获取数据指针 */
void __far *swf_get_data(u16 idx)
{
    if (idx >= _swf_count) return 0;
    return _swf_files[idx].data_ptr;
}

u32 swf_get_data_size(u16 idx)
{
    if (idx >= _swf_count) return 0;
    return _swf_files[idx].data_size;
}

/*** 查找索引 */
i16 swf_find_index(const char *name)
{
    for (int i = 0; i < _swf_count; i++) {
        if (strcmp(_swf_files[i].name, name) == 0)
            return i;
    }
    return -1;
}

/* strcopy 简化实现 */
char *strcpy(char *dst, const char *src) {
    char *p = dst;
    while ((*p++ = *src++));
    return dst;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *(u8 *)a - *(u8 *)b;
}