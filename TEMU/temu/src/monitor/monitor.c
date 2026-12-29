#include "temu.h"
#include "monitor.h"
#include "watchpoint.h"

#include <stdlib.h>

#define ENTRY_START 0x80000000
#define GOLDEN_TRACE_FILE "golden_trace.txt"

char *exec_file;

void init_regex();
void init_ddr3();

FILE *log_fp = NULL;
static FILE *golden_trace_fp = NULL;

static void init_log() {
	log_fp = fopen("log.txt", "w");
	Assert(log_fp, "Can not open 'log.txt'");
}

static void open_golden_trace() {
	golden_trace_fp = fopen(GOLDEN_TRACE_FILE, "w");
	Assert(golden_trace_fp, "Can not open '%s'", GOLDEN_TRACE_FILE);
}

void close_golden_trace(void) {
	if(golden_trace_fp != NULL) {
		fflush(golden_trace_fp);
		fclose(golden_trace_fp);
		golden_trace_fp = NULL;
	}
}

void write_golden_trace(uint32_t pc, uint8_t rd, uint32_t val) {
	if(golden_trace_fp != NULL) {
		fprintf(golden_trace_fp, "%08x %02x %08x\n",
				pc, (unsigned)rd, val);
		fflush(golden_trace_fp);
	}
}

static void welcome() {
	printf("Welcome to TEMU!\nThe executable is %s.\nFor help, type \"help\"\n",
			exec_file);
}

void init_monitor(int argc, char *argv[]) {
	/* Perform some global initialization */

	/* Open the log file. */
	exec_file = (argc > 1) ? argv[1] : "inst.bin";
	init_log();

	/* 丙：打开 Golden Trace 文件 */
	open_golden_trace();
	atexit(close_golden_trace);

	/* Compile the regular expressions. */
	init_regex();

	/* Initialize the watchpoint pool. */
	init_wp_pool();

	/* 丙：挂接 hook，完整 TEMU 才启用 Trace 与监视点检查 */
	golden_trace_hook = write_golden_trace;
	watchpoint_hook = check_watchpoints;

	/* Display welcome message. */
	welcome();
}

static void load_entry() {
	int ret;

	FILE *fp = fopen("inst.bin", "rb");
	Assert(fp, "Can not open 'inst.bin'");
	fseek(fp, 0, SEEK_END);
	size_t file_size = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	ret = fread((void *)(hw_mem + (ENTRY_START & 0x7FFFFFFF)), file_size, 1, fp);
	assert(ret == 1);
	fclose(fp);

	fp = fopen("data.bin", "rb");
	Assert(fp, "Can not open 'data.bin'");
	fseek(fp, 0, SEEK_END);
	file_size = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	/* 测试程序没有 .data 段时 data.bin 是 0 字节 */
	if(file_size > 0) {
		ret = fread((void *)(hw_mem + ((ENTRY_START + 0x10000) & 0x7FFFFFFF)), file_size, 1, fp);
		assert(ret == 1);
	}
	fclose(fp);
}

void restart() {
	/* Read the entry code into memory. */
	load_entry();

	/* Set the initial instruction pointer. */
	cpu.pc = ENTRY_START;

	/* Initialize DRAM. */
	init_ddr3();
}