/* lzss.h -- LZSS+Huffman 解压接口 (对应 10b8:3493/3879/38b3) */
#ifndef LZSS_H
#define LZSS_H

#include "types.h"

/* ===== 常量 ===== */
#define LZSS_WINDOW_SIZE      4096
#define LZSS_WINDOW_MASK      0x0FFF
#define LZSS_MIN_MATCH        3
#define LZSS_MAX_MATCH        0x102  /* 258 */
#define LZSS_NIL                0xFFFF

#define HUFF_MAX_SYMBOLS      288
#define HUFF_MAX_CODELEN      16
#define HUFF_MAX_NODES        512

/* ===== 位流读取器 ===== */
typedef struct {
    const u8 __far *src;      /* 压缩数据源 */
    u16             src_len;  /* 剩余字节数 */
    u16             bitbuf;   /* 16位位缓冲 */
    u8              bits_left;/* 缓冲中有效位数 */
} bitstream_t;

/* ===== Huffman 树节点 ===== */
typedef struct {
    i16  left;    /* 左子节点索引, -1 = 叶子 */
    i16  right;   /* 右子节点索引 */
    u16  symbol;  /* 叶子时的符号值 */
} huff_node_t;

/* ===== 解压上下文 ===== */
typedef struct {
    bitstream_t     bs;
    u8 __far       *window;     /* 滑动窗口 (4KB) */
    u16             win_pos;    /* 窗口写入位置 */
    huff_node_t     litlen_tree[HUFF_MAX_NODES];
    huff_node_t     dist_tree[HUFF_MAX_NODES];
    u16             litlen_root;
    u16             dist_root;
    u8              codelens[HUFF_MAX_SYMBOLS];
    u16             output_pos; /* 输出位置 */
    u8 __far       *output;     /* 输出缓冲区 */
    u16             output_max; /* 输出缓冲区大小 */
} lzss_ctx_t;

/* ===== 接口函数 ===== */

/*** 初始化位流 */
extern void bs_init(bitstream_t *bs, const u8 __far *src, u16 len);

/*** 读取 n 位 (n <= 16) */
extern u16 bs_read(bitstream_t *bs, u8 n);

/*** 读取 1 位 */
extern u16 bs_read1(bitstream_t *bs);

/*** 构建规范 Huffman 树
 * codelens: 符号码长数组 (0 = 不使用)
 * nsyms: 符号数
 * tree: 输出树节点数组
 * 返回: 根节点索引 */
extern u16 huff_build_canonical(const u8 *codelens, u16 nsyms,
                                huff_node_t *tree);

/*** 从位流解码一个符号 */
extern i16 huff_decode_symbol(bitstream_t *bs, const huff_node_t *tree,
                              u16 root);

/*** LZSS 解压主函数 (far 指针版)
 * src: 压缩数据
 * src_len: 压缩数据长度
 * dst: 输出缓冲区 (必须足够大)
 * dst_max: 输出缓冲区最大字节数
 * 返回: 解压后字节数, 负值=错误码 */
extern i16 lzss_decompress_far(const u8 __far *src, u16 src_len,
                               u8 __far *dst, u16 dst_max);

/*** 近指针版本 (用于常规内存测试) */
extern i16 lzss_decompress_near(const u8 *src, u16 src_len,
                                u8 *dst, u16 dst_max);

/*** 高级接口: 带上下文的流式解压 */
extern void lzss_ctx_init(lzss_ctx_t *ctx,
                          const u8 __far *src, u16 src_len,
                          u8 __far *dst, u16 dst_max);
extern i16 lzss_ctx_decompress(lzss_ctx_t *ctx);

#endif /* LZSS_H */