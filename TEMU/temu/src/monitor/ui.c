#include "monitor.h"
#include "temu.h"
#include "watchpoint.h"
#include "expr.h"

#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>

void cpu_exec(volatile uint32_t);
void display_reg();

/* We use the `readline' library to provide more flexibility to read from stdin. */
char* rl_gets() {
	static char *line_read = NULL;

	if (line_read) {
		free(line_read);
		line_read = NULL;
	}

	line_read = readline("(temu) ");

	if (line_read && *line_read) {
		add_history(line_read);
	}

	return line_read;
}

static int cmd_c(char *args) {
	cpu_exec(-1);
	return 0;
}

static int cmd_q(char *args) {
	close_golden_trace();
	return -1;
}

static int cmd_help(char *args);

static int cmd_si(char *args) {
	int n = 1;

	if(args != NULL) {
		while(*args == ' ' || *args == '\t') args++;
		if(*args != '\0') {
			char *end = NULL;
			long v = strtol(args, &end, 10);
			if(end == args || v <= 0) {
				printf("Usage: si [N]\n");
				return 0;
			}
			n = (int)v;
		}
	}

	cpu_exec((uint32_t)n);
	return 0;
}

static void print_watchpoints(void) {
	WP *wp = wp_head();
	if(wp == NULL) {
		printf("No watchpoints.\n");
		return;
	}

	printf("NO  Expression                       Value\n");
	for(; wp != NULL; wp = wp->next) {
		printf("%-3d %-32s 0x%08x\n", wp->NO, wp->expr, wp->value);
	}
}

static int cmd_info(char *args) {
	if(args == NULL) {
		printf("Usage: info r | info w\n");
		return 0;
	}

	while(*args == ' ' || *args == '\t') args++;

	if(strncmp(args, "r", 1) == 0 &&
			(args[1] == '\0' || args[1] == ' ' || args[1] == '\t')) {
		display_reg();
	}
	else if(strncmp(args, "w", 1) == 0 &&
			(args[1] == '\0' || args[1] == ' ' || args[1] == '\t')) {
		print_watchpoints();
	}
	else {
		printf("Usage: info r | info w\n");
	}

	return 0;
}

static int cmd_x(char *args) {
	if(args == NULL) {
		printf("Usage: x N EXPR\n");
		return 0;
	}

	char *p = args;
	while(*p == ' ' || *p == '\t') p++;

	char *n_start = p;
	while(*p != '\0' && *p != ' ' && *p != '\t') p++;
	if(*p == '\0') {
		printf("Usage: x N EXPR\n");
		return 0;
	}
	*p++ = '\0';

	int n = atoi(n_start);
	while(*p == ' ' || *p == '\t') p++;

	if(n <= 0 || *p == '\0') {
		printf("Usage: x N EXPR\n");
		return 0;
	}

	bool ok = false;
	uint32_t addr = expr(p, &ok);
	if(!ok) {
		printf("Error: invalid expression\n");
		return 0;
	}

	for(int i = 0; i < n; i++) {
		uint32_t cur = addr + (uint32_t)i * 4;
		uint32_t val = mem_read(cur & 0x7FFFFFFF, 4);
		printf("0x%08x: 0x%08x\n", cur, val);
	}

	return 0;
}

static int cmd_w(char *args) {
	if(args == NULL) {
		printf("Usage: w EXPR\n");
		return 0;
	}

	while(*args == ' ' || *args == '\t') args++;
	if(*args == '\0') {
		printf("Usage: w EXPR\n");
		return 0;
	}

	WP *wp = new_wp();
	if(wp == NULL) return 0;

	/* 先保存表达式原文；expr() 目前不改原串，但保存副本更安全 */
	strncpy(wp->expr, args, sizeof(wp->expr) - 1);
	wp->expr[sizeof(wp->expr) - 1] = '\0';

	bool ok = false;
	uint32_t val = expr(args, &ok);
	if(!ok) {
		printf("Error: invalid expression\n");
		free_wp(wp);
		return 0;
	}

	wp->value = val;
	printf("Watchpoint %d: %s (value = 0x%08x)\n",
			wp->NO, wp->expr, wp->value);

	return 0;
}

static int cmd_d(char *args) {
	if(args == NULL) {
		printf("Usage: d N\n");
		return 0;
	}

	int no = atoi(args);
	if(no <= 0) {
		printf("Usage: d N\n");
		return 0;
	}

	free_wp_by_no(no);
	return 0;
}

static struct {
	char *name;
	char *description;
	int (*handler) (char *);
} cmd_table [] = {
	{ "help", "Display informations about all supported commands", cmd_help },
	{ "c", "Continue the execution of the program", cmd_c },
	{ "q", "Exit TEMU", cmd_q },
	{ "si", "Step N instructions (default 1)", cmd_si },
	{ "info", "Display register/watchpoint info: info r | info w", cmd_info },
	{ "x", "Examine memory: x N EXPR", cmd_x },
	{ "w", "Set watchpoint: w EXPR", cmd_w },
	{ "d", "Delete watchpoint: d N", cmd_d }
};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

static int cmd_help(char *args) {
	char *arg = args;
	int i;

	if(arg != NULL) {
		while(*arg == ' ' || *arg == '\t') arg++;
		if(*arg == '\0') arg = NULL;
	}

	if(arg == NULL) {
		for(i = 0; i < NR_CMD; i ++) {
			printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
		}
	}
	else {
		for(i = 0; i < NR_CMD; i ++) {
			int len = strlen(cmd_table[i].name);
			if(strncmp(arg, cmd_table[i].name, len) == 0 &&
					(arg[len] == '\0' || arg[len] == ' ' || arg[len] == '\t')) {
				printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
				return 0;
			}
		}
		printf("Unknown command '%s'\n", arg);
	}
	return 0;
}

void ui_mainloop() {
	while(1) {
		char *str = rl_gets();
		if(str == NULL) return;

		char *p = str;
		while(*p == ' ' || *p == '\t') p++;
		if(*p == '\0') continue;

		char *cmd = p;
		while(*p != '\0' && *p != ' ' && *p != '\t') p++;

		char *args = NULL;
		if(*p != '\0') {
			*p = '\0';
			p++;
			while(*p == ' ' || *p == '\t') p++;
			if(*p != '\0') args = p;
		}

		int i;
		for(i = 0; i < NR_CMD; i ++) {
			if(strcmp(cmd, cmd_table[i].name) == 0) {
				if(cmd_table[i].handler(args) < 0) { return; }
				break;
			}
		}

		if(i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
	}
}