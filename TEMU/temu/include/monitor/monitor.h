#ifndef __MONITOR_H__
#define __MONITOR_H__

#include "common.h"

enum { STOP, RUNNING, END };
extern int temu_state;

/* 丙：Golden Trace / 监视点 hook。
 * cpu-exec.c 定义，默认 NULL；完整 TEMU 由 monitor.c 初始化挂接。
 * 这样 tools/a_check_d1_d5.sh 只链接 cpu-exec.c 时不会缺符号。 */
typedef void (*golden_trace_func)(uint32_t pc, uint8_t rd, uint32_t val);
typedef void (*watchpoint_func)(void);

extern golden_trace_func golden_trace_hook;
extern watchpoint_func watchpoint_hook;

void write_golden_trace(uint32_t pc, uint8_t rd, uint32_t val);
void close_golden_trace(void);

#endif