/* types.h -- 16-bit DOS types for OpenWatcom large model */
#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>

/* ===== 基础类型 ===== */
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;

/* ===== far/near 指针 (large model: code far, data far) ===== */
#define FAR    __far
#define NEAR   __near
#define HUGE   __huge

/* 段:偏移 组合/拆分 */
#define MK_FP(seg, off)   ((void __far *)(((u32)(seg) << 16) | (u16)(off)))
#define FP_SEG(fp)        ((u16)(((u32)(fp)) >> 16))
#define FP_OFF(fp)        ((u16)(fp))

/* ===== 段寄存器访问 ===== */
static __inline u16 get_ds(void) { u16 v; __asm__("mov %%ds, %0" : "=r"(v)); return v; }
static __inline u16 get_es(void) { u16 v; __asm__("mov %%es, %0" : "=r"(v)); return v; }
static __inline u16 get_ss(void) { u16 v; __asm__("mov %%ss, %0" : "=r"(v)); return v; }
static __inline u16 get_cs(void) { u16 v; __asm__("mov %%cs, %0" : "=r"(v)); return v; }

/* ===== 16-bit 远指针算术 ===== */
static __inline void __far *fp_add(void __far *p, u16 delta) {
    return MK_FP(FP_SEG(p), FP_OFF(p) + delta);
}
static __inline void __far *fp_sub(void __far *p, u16 delta) {
    return MK_FP(FP_SEG(p), FP_OFF(p) - delta);
}

/* ===== 中断调用约定 ===== */
#define INTERRUPT  __interrupt
#define CDECL      __cdecl

/* ===== 常用端口/中断 ===== */
#define INT_DOS        0x21
#define INT_EMS        0x67
#define INT_MOUSE      0x33

/* ===== DOS 错误码 ===== */
#define DOS_ERR_NONE       0
#define DOS_ERR_FILE_NOT_FOUND  2
#define DOS_ERR_PATH_NOT_FOUND  3
#define DOS_ERR_TOO_MANY_OPEN   4
#define DOS_ERR_ACCESS_DENIED   5
#define DOS_ERR_INVALID_HANDLE  6
#define DOS_ERR_MCB_DESTROYED   7
#define DOS_ERR_INSUFFICIENT_MEM 8

/* ===== EMS 状态码 ===== */
#define EMS_OK              0x00
#define EMS_MALFUNCTION     0x80
#define EMS_NO_DRIVER       0x81
#define EMS_NO_HANDLES      0x82
#define EMS_NO_PAGES        0x83
#define EMS_MAP_FAILED      0x84
#define EMS_SAVE_FAILED     0x85
#define EMS_RESTORE_FAILED  0x86
#define EMS_INVALID_HANDLE  0x87
#define EMS_INVALID_FUNCTION 0x88

/* ===== 编译器属性 ===== */
#define PACKED   __attribute__((packed))
#define ALIGNED(n) __attribute__((aligned(n)))
#define UNUSED   __attribute__((unused))
#define NORETURN __attribute__((noreturn))

/* ===== 断言/调试 ===== */
#ifdef DEBUG
#  define ASSERT(cond) do { if (!(cond)) __asm__("int $3"); } while(0)
#else
#  define ASSERT(cond) ((void)0)
#endif

#endif /* TYPES_H */