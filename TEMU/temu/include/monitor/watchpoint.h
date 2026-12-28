#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include "common.h"

typedef struct watchpoint {
	int NO;
	struct watchpoint *next;

	/* 实验三 · 乙：被监视的表达式原文与上一次的求值结果。
	 * expr 最多 127 个字符（连同结尾 '\0' 共 128 字节）；
	 * value 用来和下一次求值结果比较，判断“值有没有变化”。 */
	char expr[128];
	uint32_t value;

} WP;

/* ---------------- 供 ui.c 使用的接口 ---------------- */

/* 初始化 32 个监视点槽位。 */
void init_wp_pool(void);

/* 取一个空闲监视点（编号 1..32）。
 * 池满时打印 "Error: ..." 并返回 NULL，不会崩。
 * 调用者随后填写 expr / value；典型用法（ui.c 的 w 命令）：
 *     WP *wp = new_wp();
 *     if (wp) { strncpy(wp->expr, args, sizeof(wp->expr) - 1);
 *               wp->value = expr(args, &ok); }
 */
WP *new_wp(void);

/* 把监视点还回空闲池。若它不在活动链表中，打印 Error 后忽略。 */
void free_wp(WP *wp);

/* 按编号删除监视点；找不到时打印 Error 并返回 false（不崩）。 */
bool free_wp_by_no(int no);

/* 每条指令执行完后调用（由丙在 cpu-exec.c 里接入）。
 * 重新求值所有监视点，值变化时打印：
 *     Watchpoint N: <expr>
 *     Old value = 0x........
 *     New value = 0x........
 * 最后打印 Program stopped at 0x........ 并把 temu_state 置为 STOP。 */
void check_watchpoints(void);

/* info w 用的遍历接口：可以从 wp_head() 开始，也可以直接用 head。 */
extern WP *head;
WP *wp_head(void);

#endif
