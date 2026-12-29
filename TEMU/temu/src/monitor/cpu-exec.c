#include "monitor.h"
#include "helper.h"

#define MAX_INSTR_TO_PRINT 64

int temu_state = STOP;

void exec(uint32_t);

char assembly[80];
char asm_buf[128];

/* 丙：hook，默认 NULL；完整 TEMU 由 monitor.c 初始化挂接 */
golden_trace_func golden_trace_hook = NULL;
watchpoint_func watchpoint_hook = NULL;

/* 丙：本步写回信息 */
bool trace_reg_write = false;
uint8_t trace_rd = 0;
uint32_t trace_val = 0;

void print_bin_instr(uint32_t pc) {
	int i;
	int l = sprintf(asm_buf, "%8x:   ", pc);
	for(i = 3; i >= 0; i --) {
		l += sprintf(asm_buf + l, "%02x ", instr_fetch(pc + i, 1));
	}
	sprintf(asm_buf + l, "%*.s", 8, "");
}

/* Simulate how the LoongArch32-Lite CPU works. */
void cpu_exec(volatile uint32_t n) {

	uint32_t pc;
	if(temu_state == END) {
		printf("Program execution has ended. To restart the program, exit TEMU and run again.\n");
		return;
	}
	temu_state = RUNNING;

#ifdef DEBUG
	volatile uint32_t n_temp = n;
#endif

	for(; n > 0; n --) {

		/* 丙：Golden Trace 使用执行前的原始 PC（保留 0x80000000 高位） */
		uint32_t trace_pc = cpu.pc;

		pc = cpu.pc & 0x7FFFFFFF;  //map the virtual address to the physical address

#ifdef DEBUG
		uint32_t pc_temp = pc;
		if((n & 0xffff) == 0) {
			fputc('.', stderr);
		}
#endif

		/* 丙：每步执行前清零写回记录 */
		trace_reg_write = false;

		/* Execute one instruction. */
		exec(pc);

		/* 丙：若本步写了 GPR，则输出 Golden Trace。
		 * LA32 的分支/Store 不写 GPR，因此自动被过滤。 */
		if(trace_reg_write && golden_trace_hook != NULL) {
			golden_trace_hook(trace_pc, trace_rd, trace_val);
		}

		/* 分支指令已经自己把 cpu.pc 改成目标地址，别再 +4 */
		if(!pc_updated) {
			cpu.pc += 4;
		}

#ifdef DEBUG
		print_bin_instr(pc_temp);
		strcat(asm_buf, assembly);
		Log_write("%s\n", asm_buf);
		if(n_temp <= MAX_INSTR_TO_PRINT) {
			printf("%s\n", asm_buf);
		}
#endif

		/* 若 exec 已置 END，直接返回 */
		if(temu_state != RUNNING) { return; }

		/* 丙：每条指令执行完后检查监视点；a_sim 未挂接时自动跳过 */
		if(watchpoint_hook != NULL) {
			watchpoint_hook();
		}
		if(temu_state != RUNNING) { return; }
	}

	if(temu_state == RUNNING) { temu_state = STOP; }
}