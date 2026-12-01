/* ===========================================================================
 * 实验三 · 甲 · 指令自测驱动程序（不属于仿真器本体）
 *
 * 为什么需要它：
 *   验证指令需要在"程序跑完之后"读寄存器。正规做法是 si / info r，
 *   但这两个命令属于分工里丙的任务（ui.c），在丙完成前不可用。
 *   所以这里做一个**独立的 main**：加载同一份 inst.bin / data.bin，
 *   直接调 cpu_exec()，然后把 32 个寄存器和 PC 打成固定格式。
 *
 *   它不修改、也不替代任何仿真器代码；temu 本身仍然照常 make run。
 *   等丙的 si / info r 上线后，这个文件可以留着当单元测试夹具，
 *   也可以直接删掉，不影响交付。
 *
 * 输出格式（tools/a_check_d1_d5.sh 依赖这个格式，改格式要同步改脚本）：
 *   TRAP pc=0x80000010          程序正常结束
 *   TIMEOUT pc=0x80000020       超出指令预算仍在 RUNNING（多半是死循环）
 *   $a0=0x00000001              每个寄存器一行
 *   $pc=0x80000010
 * =========================================================================== */

#include "temu.h"
#include "monitor.h"
#include "helper.h"

#include <stdio.h>
#include <stdlib.h>

#define ENTRY_START   0x80000000u
#define PHYS_TEXT     0x00000000u       /* .text  物理地址 */
#define PHYS_DATA     0x00010000u       /* .data  物理地址 */
#define STEP_BUDGET   200000u           /* 超过这么多条还在跑，就当死循环 */

FILE *log_fp = NULL;                    /* debug.h 的 Log_write 要用 */

void cpu_exec(volatile uint32_t);
void init_ddr3(void);

static void die(const char *msg) {
	fprintf(stderr, "a_sim: %s\n", msg);
	exit(2);
}

/* 与 monitor.c 的 load_entry() 等价：把 .text / .data 装进 hw_mem。
 * data.bin 允许是 0 字节（测试程序可以没有 .data 段）。 */
static void load_images(void) {
	long size;
	size_t got;
	FILE *fp;

	fp = fopen("inst.bin", "rb");
	if (!fp) { die("can not open 'inst.bin' (先跑 make -C loongarch_sc)"); }
	fseek(fp, 0, SEEK_END);
	size = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (size <= 0 || fread(hw_mem + PHYS_TEXT, (size_t)size, 1, fp) != 1) {
		fclose(fp);
		die("read 'inst.bin' failed");
	}
	fclose(fp);

	fp = fopen("data.bin", "rb");
	if (!fp) { die("can not open 'data.bin'"); }
	fseek(fp, 0, SEEK_END);
	size = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (size > 0) {
		got = fread(hw_mem + PHYS_DATA, (size_t)size, 1, fp);
		if (got != 1) { fclose(fp); die("read 'data.bin' failed"); }
	}
	fclose(fp);
}

int main(int argc, char *argv[]) {
	int i;

	(void)argc;
	(void)argv;

	/* Log_write() 会写 log_fp；用 tmpfile() 吞掉，避免污染工作目录。
	 * （直接用 NULL 会在第一条指令就段错误。） */
	log_fp = tmpfile();
	if (!log_fp) { die("can not create temp log file"); }

	init_ddr3();
	load_images();

	cpu.pc = ENTRY_START;
	temu_state = RUNNING;

	/* n > MAX_INSTR_TO_PRINT(64)，所以不会逐条打印反汇编；
	 * cpu_exec 内部遇到 tem_pass / END 会自己 return。 */
	cpu_exec(STEP_BUDGET);

	if (temu_state == END) {
		printf("TRAP pc=0x%08x\n", cpu.pc);
	} else {
		printf("TIMEOUT pc=0x%08x\n", cpu.pc);
	}

	for (i = 0; i < 32; i++) {
		printf("%s=0x%08x\n", regfile[i], cpu.gpr[i]._32);
	}
	printf("$pc=0x%08x\n", cpu.pc);

	fclose(log_fp);
	return (temu_state == END) ? 0 : 1;
}
