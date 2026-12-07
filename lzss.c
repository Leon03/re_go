/* lzss.c -- LZSS+Huffman 解压实现 (移植自 10b8:3493/3879/38b3) */
#include "lzss.h"
#include "dosif.h"  /* 只为 ASSERT */

/* ===== 位流实现 ===== */
void bs_init(bitstream_t *bs, const u8 __far *src, u16 len)
{
    bs->src = src;
    bs->src_len = len;
    bs->bitbuf = 0;
    bs->bits_left = 0;
}

u16 bs_read(bitstream_t *bs, u8 n)
{
    while (bs->bits_left < n) {
        if (bs->src_len == 0) return 0xFFFF;  /* EOF */
        bs->bitbuf |= (u16)(*bs->src++) << bs->bits_left;
        bs->bits_left += 8;
        bs->src_len--;
    }
    u16 val = bs->bitbuf & ((1u << n) - 1);
    bs->bitbuf >>= n;
    bs->bits_left -= n;
    return val;
}

u16 bs_read1(bitstream_t *bs)
{
    return bs_read(bs, 1);
}

/* ===== 规范 Huffman 树构建 ===== */
/*
 * 算法对应 FUN_10b8_38b3:
 * 1. 统计每种码长的符号数
 * 2. 计算每个码长的起始码值 (next_code)
 * 3. 按符号顺序分配码值
 * 4. 构建二叉树用于解码
 */
u16 huff_build_canonical(const u8 *codelens, u16 nsyms, huff_node_t *tree)
{
    u16 count[HUFF_MAX_CODELEN + 1] = {0};
    u16 next_code[HUFF_MAX_CODELEN + 1] = {0};
    u16 codes[HUFF_MAX_SYMBOLS] = {0};
    u16 i, node_idx = 0;

    /* 统计码长分布 */
    for (i = 0; i < nsyms; i++) {
        if (codelens[i] != 0 && codelens[i] <= HUFF_MAX_CODELEN)
            count[codelens[i]]++;
    }

    /* 计算每个码长的起始码值 */
    u16 code = 0;
    for (i = 1; i <= HUFF_MAX_CODELEN; i++) {
        next_code[i] = code;
        code = (code + count[i]) << 1;
    }

    /* 分配规范码值 */
    for (i = 0; i < nsyms; i++) {
        u8 len = codelens[i];
        if (len != 0)
            codes[i] = next_code[len]++;
    }

    /* 构建解码树: 从根节点开始, 按位插入 */
    node_idx = 0;
    tree[node_idx].left = tree[node_idx].right = -1;
    tree[node_idx].symbol = 0xFFFF;
    u16 root = 0;

    for (i = 0; i < nsyms; i++) {
        u8 len = codelens[i];
        if (len == 0) continue;

        u16 code_val = codes[i];
        u16 cur = root;

        /* 从最高位到最低位遍历 */
        for (i16 bit = len - 1; bit >= 0; bit--) {
            u16 direction = (code_val >> bit) & 1;
            i16 *child_ptr = direction ? &tree[cur].right : &tree[cur].left;

            if (*child_ptr == -1) {
                node_idx++;
                if (node_idx >= HUFF_MAX_NODES) return 0xFFFF; /* 溢出 */
                *child_ptr = node_idx;
                tree[node_idx].left = tree[node_idx].right = -1;
                tree[node_idx].symbol = 0xFFFF;
            }
            cur = *child_ptr;
        }
        tree[cur].symbol = i;  /* 叶子存符号 */
    }
    return root;
}

/* ===== Huffman 解码 ===== */
i16 huff_decode_symbol(bitstream_t *bs, const huff_node_t *tree, u16 root)
{
    u16 cur = root;
    while (1) {
        u16 bit = bs_read1(bs);
        if (bit == 0xFFFF) return -1;  /* 数据不全 */

        cur = bit ? tree[cur].right : tree[cur].left;
        if (cur == 0xFFFF) return -1;  /* 树损坏 */

        if (tree[cur].symbol != 0xFFFF) {
            return tree[cur].symbol;  /* 找到叶子 */
        }
    }
}

/* ===== 读取码长表 (对应 FUN_10b8_38b3 的树重建逻辑) ===== */
/*
 * 压缩格式:
 * - 首字节: 额外信息标志
 * - 然后是码长表, 使用游程编码
 * - 两套树: 字面量/长度树 (288符号) + 距离树 (32符号)
 */
static i16 read_codelens(bitstream_t *bs, u8 *codelens, u16 nsyms)
{
    u16 i = 0;
    while (i < nsyms) {
        u16 symbol = huff_decode_symbol(bs, 
            (huff_node_t __far *)0, 0); /* 这里需要预定义的码长树 */
        if (symbol == (u16)-1) return -1;

        if (symbol < 16) {
            /* 直接码长 */
            codelens[i++] = (u8)symbol;
        } else if (symbol == 16) {
            /* 重复前一个码长 3-6 次 */
            u16 repeat = 3 + bs_read(bs, 2);
            u8 prev = (i > 0) ? codelens[i-1] : 0;
            while (repeat-- && i < nsyms) codelens[i++] = prev;
        } else if (symbol == 17) {
            /* 重复 0 码长 3-10 次 */
            u16 repeat = 3 + bs_read(bs, 3);
            while (repeat-- && i < nsyms) codelens[i++] = 0;
        } else if (symbol == 18) {
            /* 重复 0 码长 11-138 次 */
            u16 repeat = 11 + bs_read(bs, 7);
            while (repeat-- && i < nsyms) codelens[i++] = 0;
        }
    }
    return 0;
}

/* ===== 简化版: 使用固定 Huffman 树 (DEFLATE 兼容) ===== */
/* 实际原版是动态构建, 这里提供兼容 DEFLATE 的固定树作为基础 */
static const u8 fixed_litlen_lens[288] = {
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 0-15 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 16-31 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 32-47 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 48-63 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 64-79 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 80-95 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 96-111 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 112-127 */
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,  /* 128-143 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 144-159 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 160-175 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 176-191 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 192-207 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 208-223 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 224-239 */
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,  /* 240-255 */
    7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7,  /* 256-271 */
    7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7   /* 272-287 */
};

static const u8 fixed_dist_lens[32] = {
    5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5,
    5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5
};

/*** 预构建固定树用于引导动态树读取 */
static huff_node_t fixed_litlen_tree[HUFF_MAX_NODES];
static huff_node_t fixed_dist_tree[HUFF_MAX_NODES];
static u16 fixed_litlen_root = 0xFFFF;
static u16 fixed_dist_root = 0xFFFF;

static void build_fixed_trees(void)
{
    if (fixed_litlen_root != 0xFFFF) return;
    fixed_litlen_root = huff_build_canonical(fixed_litlen_lens, 288, fixed_litlen_tree);
    fixed_dist_root = huff_build_canonical(fixed_dist_lens, 32, fixed_dist_tree);
}

/*** 读取动态码长表 (使用固定树解码) */
static i16 read_dynamic_codelens(bitstream_t *bs,
                                 u8 *litlen_lens, u8 *dist_lens)
{
    build_fixed_trees();

    /* HLIT, HDIST, HCLEN (5+5+4 bits) */
    u16 hlit = 257 + bs_read(bs, 5);
    u16 hdist = 1 + bs_read(bs, 5);
    u16 hclen = 4 + bs_read(bs, 4);

    /* 码长码长表顺序 */
    static const u8 clen_order[19] = {
        16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
    };
    u8 clens[19] = {0};
    for (u16 i = 0; i < hclen; i++) {
        clens[clen_order[i]] = (u8)bs_read(bs, 3);
    }

    /* 构建码长树 */
    huff_node_t clen_tree[HUFF_MAX_NODES];
    u16 clen_root = huff_build_canonical(clens, 19, clen_tree);

    /* 解码字面量/长度码长 */
    u16 total = hlit + hdist;
    u8 all_lens[288 + 32];
    u16 i = 0;
    while (i < total) {
        i16 sym = huff_decode_symbol(bs, clen_tree, clen_root);
        if (sym < 0) return -1;

        if (sym < 16) {
            all_lens[i++] = (u8)sym;
        } else if (sym == 16) {
            u16 repeat = 3 + bs_read(bs, 2);
            u8 prev = (i > 0) ? all_lens[i-1] : 0;
            while (repeat-- && i < total) all_lens[i++] = prev;
        } else if (sym == 17) {
            u16 repeat = 3 + bs_read(bs, 3);
            while (repeat-- && i < total) all_lens[i++] = 0;
        } else if (sym == 18) {
            u16 repeat = 11 + bs_read(bs, 7);
            while (repeat-- && i < total) all_lens[i++] = 0;
        }
    }

    /* 分离两组码长 */
    for (i = 0; i < hlit; i++) litlen_lens[i] = all_lens[i];
    for (i = 0; i < hdist; i++) dist_lens[i] = all_lens[hlit + i];
    /* 剩余填 0 */
    for (; i < 288; i++) litlen_lens[i] = 0;
    for (; i < hdist; i++) dist_lens[i] = 0;

    return 0;
}

/* ===== LZSS 解压主循环 ===== */
i16 lzss_decompress_far(const u8 __far *src, u16 src_len,
                        u8 __far *dst, u16 dst_max)
{
    bitstream_t bs;
    bs_init(&bs, src, src_len);

    u8 __far *window = (u8 __far *)_dos_alloc(LZSS_WINDOW_SIZE / 16 + 1);
    if (!window) return -1;
    u16 win_pos = 0xFEE;  /* 标准 LZSS 初始位置 */

    u16 out_pos = 0;
    u8  final_block = 0;

    while (!final_block && out_pos < dst_max) {
        /* 块头: 1 bit final + 2 bits type */
        final_block = bs_read1(&bs);
        if (final_block == 0xFFFF) break;
        u16 btype = bs_read(&bs, 2);
        if (btype == 0xFFFF) break;

        if (btype == 0) {
            /* 无压缩块: 字节对齐, 然后 LEN/NLEN, 然后原始数据 */
            bs.bits_left = 0; bs.bitbuf = 0; /* 字节对齐 */
            if (bs.src_len < 4) break;
            u16 len = bs.src[0] | (bs.src[1] << 8);
            u16 nlen = bs.src[2] | (bs.src[3] << 8);
            bs.src += 4; bs.src_len -= 4;
            if (len != (~nlen & 0xFFFF)) return -2;
            if (bs.src_len < len || out_pos + len > dst_max) return -3;
            for (u16 i = 0; i < len; i++) {
                u8 b = *bs.src++;
                bs.src_len--;
                dst[out_pos++] = b;
                window[win_pos++] = b;
                win_pos &= LZSS_WINDOW_MASK;
            }
        } else if (btype == 1) {
            /* 固定 Huffman 树 */
            build_fixed_trees();
            while (out_pos < dst_max) {
                i16 sym = huff_decode_symbol(&bs, fixed_litlen_tree, fixed_litlen_root);
                if (sym < 0) break;
                if (sym == 256) break;  /* 块结束 */
                if (sym < 256) {
                    dst[out_pos++] = (u8)sym;
                    window[win_pos++] = (u8)sym;
                    win_pos &= LZSS_WINDOW_MASK;
                } else {
                    /* 长度/距离编码 */
                    static const u16 len_base[29] = {
                        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
                        35,43,51,59,67,83,99,115,131,163,195,227,258
                    };
                    static const u8 len_extra[29] = {
                        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,
                        3,3,3,3,4,4,4,4,5,5,5,5,0
                    };
                    static const u16 dist_base[30] = {
                        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,
                        257,385,513,769,1025,1537,2049,3073,4097,6145,
                        8193,12289,16385,24577
                    };
                    static const u8 dist_extra[30] = {
                        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,
                        7,7,8,8,9,9,10,10,11,11,12,12,13,13
                    };

                    u16 len_idx = sym - 257;
                    u16 len = len_base[len_idx] + bs_read(&bs, len_extra[len_idx]);

                    i16 dist_sym = huff_decode_symbol(&bs, fixed_dist_tree, fixed_dist_root);
                    if (dist_sym < 0) return -4;
                    u16 dist = dist_base[dist_sym] + bs_read(&bs, dist_extra[dist_sym]);

                    /* 复制匹配数据 */
                    if (out_pos + len > dst_max) return -5;
                    u16 src_pos = (win_pos - dist) & LZSS_WINDOW_MASK;
                    for (u16 k = 0; k < len; k++) {
                        u8 b = window[(src_pos + k) & LZSS_WINDOW_MASK];
                        dst[out_pos++] = b;
                        window[win_pos++] = b;
                        win_pos &= LZSS_WINDOW_MASK;
                    }
                }
            }
        } else if (btype == 2) {
            /* 动态 Huffman 树 */
            u8 litlen_lens[288], dist_lens[32];
            if (read_dynamic_codelens(&bs, litlen_lens, dist_lens) < 0) return -6;

            huff_node_t dyn_litlen[HUFF_MAX_NODES];
            huff_node_t dyn_dist[HUFF_MAX_NODES];
            u16 litlen_root = huff_build_canonical(litlen_lens, 288, dyn_litlen);
            u16 dist_root = huff_build_canonical(dist_lens, 32, dyn_dist);

            while (out_pos < dst_max) {
                i16 sym = huff_decode_symbol(&bs, dyn_litlen, litlen_root);
                if (sym < 0) break;
                if (sym == 256) break;
                if (sym < 256) {
                    dst[out_pos++] = (u8)sym;
                    window[win_pos++] = (u8)sym;
                    win_pos &= LZSS_WINDOW_MASK;
                } else {
                    /* 长度/距离 - 同固定树逻辑 */
                    static const u16 len_base[29] = {
                        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
                        35,43,51,59,67,83,99,115,131,163,195,227,258
                    };
                    static const u8 len_extra[29] = {
                        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,
                        3,3,3,3,4,4,4,4,5,5,5,5,0
                    };
                    static const u16 dist_base[30] = {
                        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,
                        257,385,513,769,1025,1537,2049,3073,4097,6145,
                        8193,12289,16385,24577
                    };
                    static const u8 dist_extra[30] = {
                        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,
                        7,7,8,8,9,9,10,10,11,11,12,12,13,13
                    };

                    u16 len_idx = sym - 257;
                    u16 len = len_base[len_idx] + bs_read(&bs, len_extra[len_idx]);

                    i16 dist_sym = huff_decode_symbol(&bs, dyn_dist, dist_root);
                    if (dist_sym < 0) return -7;
                    u16 dist = dist_base[dist_sym] + bs_read(&bs, dist_extra[dist_sym]);

                    if (out_pos + len > dst_max) return -8;
                    u16 src_pos = (win_pos - dist) & LZSS_WINDOW_MASK;
                    for (u16 k = 0; k < len; k++) {
                        u8 b = window[(src_pos + k) & LZSS_WINDOW_MASK];
                        dst[out_pos++] = b;
                        window[win_pos++] = b;
                        win_pos &= LZSS_WINDOW_MASK;
                    }
                }
            }
        } else {
            return -9;  /* 保留块类型 */
        }
    }

    _dos_free(FP_SEG(window));
    return out_pos;
}

/*** 近指针版本 (用于宿主机测试) */
i16 lzss_decompress_near(const u8 *src, u16 src_len,
                         u8 *dst, u16 dst_max)
{
    /* 逻辑完全相同, 只是指针类型不同 */
    /* 为简化, 这里调用 far 版本 (在 large model 下 near/far 兼容) */
    return lzss_decompress_far((const u8 __far *)src, src_len,
                                (u8 __far *)dst, dst_max);
}

/* ===== 上下文版本 (流式) ===== */
void lzss_ctx_init(lzss_ctx_t *ctx,
                   const u8 __far *src, u16 src_len,
                   u8 __far *dst, u16 dst_max)
{
    bs_init(&ctx->bs, src, src_len);
    ctx->window = (u8 __far *)_dos_alloc(LZSS_WINDOW_SIZE / 16 + 1);
    ctx->win_pos = 0xFEE;
    ctx->output = dst;
    ctx->output_max = dst_max;
    ctx->output_pos = 0;
    build_fixed_trees();
}

i16 lzss_ctx_decompress(lzss_ctx_t *ctx)
{
    /* 简化: 一次性解完, 实际可分帧 */
    i16 ret = lzss_decompress_far(ctx->bs.src, ctx->bs.src_len,
                                   ctx->output, ctx->output_max);
    if (ctx->window) _dos_free(FP_SEG(ctx->window));
    return ret;
}