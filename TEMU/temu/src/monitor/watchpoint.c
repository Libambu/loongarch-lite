#include "watchpoint.h"
#include "expr.h"
#include "monitor.h"
#include "temu.h"

#define NR_WP 32

static WP wp_pool[NR_WP];
WP *head = NULL;
static WP *free_ = NULL;

void init_wp_pool(void) {
	int i;
	for(i = 0; i < NR_WP; i ++) {
		wp_pool[i].NO = i + 1;			/* 编号从 1 开始，和演示里的 d 1 对应 */
		wp_pool[i].next = (i + 1 < NR_WP) ? &wp_pool[i + 1] : NULL;
		wp_pool[i].expr[0] = '\0';
		wp_pool[i].value = 0;
	}

	head = NULL;
	free_ = wp_pool;
}

WP *wp_head(void) {
	return head;
}

/* 按 NO 从小到大插进活动链表，让 info w 的输出顺序稳定。 */
static void link_wp(WP *wp) {
	WP **pp = &head;
	while(*pp != NULL && (*pp)->NO < wp->NO) {
		pp = &(*pp)->next;
	}
	wp->next = *pp;
	*pp = wp;
}

WP *new_wp(void) {
	WP *wp;

	if(free_ == NULL) {
		printf("Error: no free watchpoint (max %d)\n", NR_WP);
		return NULL;
	}

	wp = free_;
	free_ = free_->next;

	wp->expr[0] = '\0';
	wp->value = 0;
	wp->next = NULL;
	link_wp(wp);
	return wp;
}

void free_wp(WP *wp) {
	WP **pp;

	if(wp == NULL) { return; }

	pp = &head;
	while(*pp != NULL && *pp != wp) {
		pp = &(*pp)->next;
	}
	if(*pp == NULL) {
		printf("Error: watchpoint %d not found\n", wp->NO);
		return;
	}

	*pp = wp->next;
	wp->next = free_;
	free_ = wp;
	wp->expr[0] = '\0';
	wp->value = 0;
}

bool free_wp_by_no(int no) {
	WP *p;

	for(p = head; p != NULL; p = p->next) {
		if(p->NO == no) {
			free_wp(p);
			return true;
		}
	}
	printf("Error: watchpoint %d not found\n", no);
	return false;
}

void check_watchpoints(void) {
	WP *p;
	bool hit = false;

	for(p = head; p != NULL; p = p->next) {
		bool success = false;
		uint32_t new_value = expr(p->expr, &success);

		if(!success) {
			/* 正常不会发生：w 命令创建监视点前已经验证过表达式。 */
			printf("Error: watchpoint %d has an invalid expression\n", p->NO);
			continue;
		}
		if(new_value != p->value) {
			printf("Watchpoint %d: %s\n", p->NO, p->expr);
			printf("Old value = 0x%08x\n", p->value);
			printf("New value = 0x%08x\n", new_value);
			p->value = new_value;
			hit = true;
		}
	}

	if(hit) {
		printf("Program stopped at 0x%08x.\n", cpu.pc);
		temu_state = STOP;
	}
}
