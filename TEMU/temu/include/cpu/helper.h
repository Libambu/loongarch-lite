#ifndef __HELPER_H__
#define __HELPER_H__

#include "temu.h"
#include "operand.h"

#define REG_NAME(index) regfile[index]

#define concat(x, y) concat_temp(x, y)

/* All function defined with 'make_helper' return the length of the operation. */
#define make_helper(name) void name(uint32_t pc)

static inline uint32_t instr_fetch(uint32_t addr, size_t len) {
	return mem_read(addr, len);
}

/* shared by all helper function */
extern Operands ops_decoded;

#define op_src1 (&ops_decoded.src1)
#define op_src2 (&ops_decoded.src2)
#define op_dest (&ops_decoded.dest)

#ifdef DEBUG
#define print_asm(...) Assert(snprintf(assembly, 80, __VA_ARGS__) < 80, "buffer overflow!")
#else
#define print_asm(...)
#endif


/* ==================================================================
 * 实验三（LoongArch32-Lite）· 甲 · 地基部分
 * ================================================================== */

/* 分支/跳转指令是否已经改写过 cpu.pc。
 * cpu_exec() 的循环体读这个标志：为 true 时不再无条件 `cpu.pc += 4`，
 * 否则分支 helper 算好的目标地址会被多加 4，永远跳错。
 * 定义在 src/cpu/exec.c，每次取指时清零。 */
extern bool pc_updated;

/* 立即数符号扩展。
 * 用法：sext_bits(instr >> 10, 12) 取出 instr[21:10] 并按 12 位符号扩展。
 * 原理：先左移把目标字段的最高位顶到 bit31，再算术右移回来，符号位自然补满。
 *   si12  = sext_bits(instr >> 10, 12)   // 2RI12 / 访存的偏移
 *   offs16= sext_bits(instr >> 10, 16)   // 2RI16 分支的偏移（单位 4 字节）
 *   si20  = sext_bits(instr >>  5, 20)   // 1RI20 的立即数
 * 只取 shift 之后值的低 n 位，所以 x 高位有没有垃圾都不影响。 */
#define sext_bits(x, n) (((int32_t)((uint32_t)(x) << (32 - (n)))) >> (32 - (n)))

/* 写通用寄存器：$r0 恒为 0，对它的写入直接丢弃。 */
/* 丙：Golden Trace 用的“本步写寄存器”记录变量。
 * 定义在 cpu-exec.c，cpu_exec 每步执行前清零。 */
/* 丙：Golden Trace 本步写回信息，定义在 cpu-exec.c */
extern bool trace_reg_write;
extern uint8_t trace_rd;
extern uint32_t trace_val;

/* 写通用寄存器：$r0 恒为 0，对它的写入直接丢弃。
 * 同时记录本步是否写 GPR、写哪个、写什么值，供 Golden Trace 使用。 */
#define write_gpr(index, value) \
	do { \
		uint32_t __dst = (index); \
		if (__dst != 0) { \
			uint32_t __val = (uint32_t)(value); \
			reg_w(__dst) = __val; \
			trace_reg_write = true; \
			trace_rd = (uint8_t)__dst; \
			trace_val = __val; \
		} \
	} while (0)
#endif
