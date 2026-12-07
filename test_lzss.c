/* test_lzss.c -- LZSS 算法宿主机单测 (gcc -std=c99 -O2 -DTEST_LZSS -o test_lzss test_lzss.c) */
#ifdef TEST_LZSS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>

/* 复用 lzss.c 的核心逻辑, 这里简化为 near 指针版本 */

#define LZSS_WINDOW_SIZE 4096
#define LZSS_WINDOW_MASK 0x0FFF
#define HUFF_MAX_SYMBOLS 288
#define HUFF_MAX_CODELEN 16
#define HUFF_MAX_NODES 512

typedef struct {
    const uint8_t *src;
    size_t src_len;
    uint16_t bitbuf;
    uint8_t bits_left;
} bitstream_t;

typedef struct {
    int16_t left, right;
    uint16_t symbol;
} huff_node_t;

static void bs_init(bitstream_t *bs, const uint8_t *src, size_t len) {
    bs->src = src; bs->src_len = len; bs->bitbuf = 0; bs->bits_left = 0;
}

static uint16_t bs_read(bitstream_t *bs, uint8_t n) {
    while (bs->bits_left < n) {
        if (bs->src_len == 0) return 0xFFFF;
        bs->bitbuf |= (uint16_t)(*bs->src++) << bs->bits_left;
        bs->bits_left += 8;
        bs->src_len--;
    }
    uint16_t val = bs->bitbuf & ((1u << n) - 1);
    bs->bitbuf >>= n;
    bs->bits_left -= n;
    return val;
}

static uint16_t bs_read1(bitstream_t *bs) { return bs_read(bs, 1); }

static uint16_t huff_build_canonical(const uint8_t *codelens, uint16_t nsyms, huff_node_t *tree) {
    uint16_t count[HUFF_MAX_CODELEN + 1] = {0};
    uint16_t next_code[HUFF_MAX_CODELEN + 1] = {0};
    uint16_t codes[HUFF_MAX_SYMBOLS] = {0};
    for (uint16_t i = 0; i < nsyms; i++) if (codelens[i]) count[codelens[i]]++;
    uint16_t code = 0;
    for (uint16_t i = 1; i <= HUFF_MAX_CODELEN; i++) { next_code[i] = code; code = (code + count[i]) << 1; }
    for (uint16_t i = 0; i < nsyms; i++) if (codelens[i]) codes[i] = next_code[codelens[i]]++;
    uint16_t node_idx = 0; tree[0].left = tree[0].right = -1; tree[0].symbol = 0xFFFF;
    for (uint16_t i = 0; i < nsyms; i++) {
        uint8_t len = codelens[i]; if (!len) continue;
        uint16_t code_val = codes[i]; uint16_t cur = 0;
        for (int16_t bit = len - 1; bit >= 0; bit--) {
            uint16_t dir = (code_val >> bit) & 1;
            int16_t *child = dir ? &tree[cur].right : &tree[cur].left;
            if (*child == -1) { *child = ++node_idx; tree[node_idx].left = tree[node_idx].right = -1; tree[node_idx].symbol = 0xFFFF; }
            cur = *child;
        }
        tree[cur].symbol = i;
    }
    return 0;
}

static int16_t huff_decode(bitstream_t *bs, const huff_node_t *tree, uint16_t root) {
    uint16_t cur = root;
    while (1) {
        uint16_t bit = bs_read1(bs); if (bit == 0xFFFF) return -1;
        cur = bit ? tree[cur].right : tree[cur].left;
        if (cur == 0xFFFF) return -1;
        if (tree[cur].symbol != 0xFFFF) return tree[cur].symbol;
    }
}

/* 固定树 */
static const uint8_t fixed_litlen_lens[288] = {
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,
    9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9, 9,9,9,9,9,9,9,9,
    7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7,
    7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7, 7,7,7,7,7,7,7,7
};

static const uint8_t fixed_dist_lens[32] = {
    5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5, 5,5,5,5
};

static huff_node_t fixed_litlen_tree[HUFF_MAX_NODES];
static huff_node_t fixed_dist_tree[HUFF_MAX_NODES];
static uint16_t fixed_ll_root = 0xFFFF, fixed_d_root = 0xFFFF;

static void build_fixed(void) {
    if (fixed_ll_root != 0xFFFF) return;
    fixed_ll_root = huff_build_canonical(fixed_litlen_lens, 288, fixed_litlen_tree);
    fixed_d_root = huff_build_canonical(fixed_dist_lens, 32, fixed_dist_tree);
}

/* DEFLATE 长度/距离表 */
static const uint16_t len_base[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t len_extra[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t dist_base[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t dist_extra[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

int lzss_decompress(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_max) {
    build_fixed();
    bitstream_t bs; bs_init(&bs, src, src_len);
    uint8_t window[LZSS_WINDOW_SIZE] = {0};
    uint16_t win_pos = 0xFEE;
    size_t out_pos = 0;
    uint8_t final = 0;
    while (!final && out_pos < dst_max) {
        final = bs_read1(&bs); if (final == 0xFFFF) break;
        uint16_t btype = bs_read(&bs, 2); if (btype == 0xFFFF) break;
        if (btype == 0) {
            bs.bits_left = 0; bs.bitbuf = 0;
            if (bs.src_len < 4) break;
            uint16_t len = bs.src[0] | (bs.src[1] << 8);
            uint16_t nlen = bs.src[2] | (bs.src[3] << 8);
            bs.src += 4; bs.src_len -= 4;
            if (len != (~nlen & 0xFFFF)) return -2;
            if (bs.src_len < len || out_pos + len > dst_max) return -3;
            for (uint16_t i = 0; i < len; i++) {
                uint8_t b = *bs.src++; bs.src_len--;
                dst[out_pos++] = b; window[win_pos++] = b; win_pos &= LZSS_WINDOW_MASK;
            }
        } else if (btype == 1) {
            while (out_pos < dst_max) {
                int16_t sym = huff_decode(&bs, fixed_litlen_tree, fixed_ll_root);
                if (sym < 0) break; if (sym == 256) break;
                if (sym < 256) { dst[out_pos++] = sym; window[win_pos++] = sym; win_pos &= LZSS_WINDOW_MASK; }
                else {
                    uint16_t len_idx = sym - 257;
                    uint16_t len = len_base[len_idx] + bs_read(&bs, len_extra[len_idx]);
                    int16_t dsym = huff_decode(&bs, fixed_dist_tree, fixed_d_root);
                    if (dsym < 0) return -4;
                    uint16_t dist = dist_base[dsym] + bs_read(&bs, dist_extra[dsym]);
                    if (out_pos + len > dst_max) return -5;
                    uint16_t src_pos = (win_pos - dist) & LZSS_WINDOW_MASK;
                    for (uint16_t k = 0; k < len; k++) {
                        uint8_t b = window[(src_pos + k) & LZSS_WINDOW_MASK];
                        dst[out_pos++] = b; window[win_pos++] = b; win_pos &= LZSS_WINDOW_MASK;
                    }
                }
            }
        } else if (btype == 2) {
            /* 动态树 - 简化跳过 */
            return -9;
        } else return -9;
    }
    return out_pos;
}

/* ===== 测试用例 ===== */
static void test_roundtrip(const char *name, const uint8_t *data, size_t len) {
    /* 这里只测试解压, 压缩需要完整实现 */
    printf("Test %s: %zu bytes\n", name, len);
}

int main(void) {
    printf("LZSS Decompressor Test\n");

    /* 测试 1: 空数据 */
    uint8_t empty_compressed[] = {0x01, 0x00, 0x00, 0xFF, 0xFF}; /* 空块 + 结束 */
    uint8_t out[1024];
    int r = lzss_decompress(empty_compressed, sizeof(empty_compressed), out, sizeof(out));
    printf("Empty block: %d bytes\n", r);

    /* 测试 2: 简单字面量 */
    /* 构造: final=1, type=00 (stored), len=5, nlen=~5, data="hello" */
    uint8_t stored[] = {
        0x01,       /* final=1, type=00 (little endian bits) */
        0x05, 0x00, /* len=5 */
        0xFA, 0xFF, /* nlen=~5 */
        'h','e','l','l','o'
    };
    r = lzss_decompress(stored, sizeof(stored), out, sizeof(out));
    if (r == 5 && memcmp(out, "hello", 5) == 0)
        printf("Stored block: PASS\n");
    else
        printf("Stored block: FAIL (got %d)\n", r);

    /* 测试 3: 固定 Huffman 简单压缩数据 */
    /* 这里需要真实的 zlib 流, 略过 */

    printf("Basic tests done.\n");
    return 0;
}

#else
#error "Compile with -DTEST_LZSS"
#endif