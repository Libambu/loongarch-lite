#include "temu.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h>
#include <errno.h>
#include <stdarg.h>

/* token 类型：单字符运算符直接用 ASCII 码，其余从 256 开始。 */
enum {
	NOTYPE = 256,
	NUM,			/* 十进制数或 0x 开头的十六进制数 */
	REG,			/* 寄存器名，$ 可有可无 */
	EQ,			/* == */
	NEQ,			/* != */
	LE,			/* <= */
	GE,			/* >= */
	AND,			/* && */
	OR,			/* || */
	SHL,			/* << */
	SHR			/* >> */
};

static struct rule {
	char *regex;
	int token_type;
} rules[] = {

	/* 正则规则的顺序是敏感的：
	 *   - 多字符运算符必须排在它的单字符前缀前面
	 *     （"=="、"<<"、"<="、"&&" 等都在 "<"、"&" 之前）；
	 *   - 空格规则放最前，匹配到后只跳过、不产生 token；
	 *   - 寄存器规则放在数字规则之后，避免把 "0x..." 里的字母当成寄存器。
	 */

	{"[ \t]+",	NOTYPE},				// spaces

	{"0[xX][0-9a-fA-F]+", NUM},			// hexadecimal number
	{"[0-9]+",	NUM},					// decimal number
	{"\\$?[a-zA-Z][a-zA-Z0-9]*", REG},		// register name, $ optional

	{"==",	EQ},
	{"!=",	NEQ},
	{"<=",	LE},
	{">=",	GE},
	{"<<",	SHL},
	{">>",	SHR},
	{"&&",	AND},
	{"\\|\\|",	OR},

	{"\\+", '+'},
	{"-",	'-'},
	{"\\*",	'*'},					// 乘号还是解引用由语法分析决定
	{"/",	'/'},
	{"%",	'%'},
	{"\\(",	'('},
	{"\\)",	')'},
	{"<",	'<'},
	{">",	'>'},
	{"&",	'&'},
	{"\\|",	'|'},
	{"\\^",	'^'},
	{"~",	'~'},
	{"!",	'!'}
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]) )

static regex_t re[NR_REGEX];

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
	int i;
	char error_msg[128];
	int ret;

	for(i = 0; i < NR_REGEX; i ++) {
		ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
		if(ret != 0) {
			regerror(ret, &re[i], error_msg, 128);
			Assert(ret == 0, "regex compilation failed: %s\n%s", error_msg, rules[i].regex);
		}
	}
}

typedef struct token {
	int type;
	char str[32];
	uint32_t value;			/* NUM 存数值；REG 存寄存器编号（32 表示 pc） */
} Token;

Token tokens[32];
int nr_token;

/* 整条表达式只打印第一条错误，避免递归一层层往上退时刷屏。 */
static bool expr_failed;

static bool failf(const char *fmt, ...) {
	if(!expr_failed) {
		char buf[256];
		va_list ap;

		va_start(ap, fmt);
		vsnprintf(buf, sizeof(buf), fmt, ap);
		va_end(ap);

		expr_failed = true;
		printf("Error: %s\n", buf);
	}
	return false;
}

#define REG_PC 32

/* 比较寄存器名时忽略开头的 '$'，所以 "$a0" 和 "a0" 都认。
 * 除了 regfile[] 里的 32 个通用寄存器，也支持 "$pc"。 */
static int reg_index(const char *name) {
	const char *n = name;
	int i;

	if(*n == '$') { n ++; }
	if(strcmp(n, "pc") == 0) { return REG_PC; }

	for(i = 0; i < 32; i ++) {
		const char *r = regfile[i];
		if(*r == '$') { r ++; }
		if(strcmp(n, r) == 0) { return i; }
	}
	return -1;
}

static bool make_token(char *e) {
	int position = 0;
	int i;
	regmatch_t pmatch;

	nr_token = 0;

	while(e[position] != '\0') {
		/* Try all rules one by one. */
		for(i = 0; i < NR_REGEX; i ++) {
			if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
				char *substr_start = e + position;
				int substr_len = pmatch.rm_eo;
				int token_type = rules[i].token_type;

				position += substr_len;

				if(token_type == NOTYPE) {
					/* 空格只用来分词，不记录 */
					break;
				}

				if(substr_len >= (int)sizeof(tokens[0].str)) {
					return failf("token too long");
				}
				if(nr_token >= (int)(sizeof(tokens) / sizeof(tokens[0]))) {
					return failf("expression too long (more than 32 tokens)");
				}

				tokens[nr_token].type = token_type;
				memcpy(tokens[nr_token].str, substr_start, substr_len);
				tokens[nr_token].str[substr_len] = '\0';
				tokens[nr_token].value = 0;

				if(token_type == NUM) {
					char *end;
					unsigned long long value;
					int base = 10;

					if(substr_len > 2 && substr_start[0] == '0' &&
							(substr_start[1] == 'x' || substr_start[1] == 'X')) {
						base = 16;
					}
					errno = 0;
					value = strtoull(tokens[nr_token].str, &end, base);
					if(errno == ERANGE || *end != '\0' || value > 0xffffffffULL) {
						return failf("invalid number '%s'", tokens[nr_token].str);
					}
					tokens[nr_token].value = (uint32_t)value;
				}
				else if(token_type == REG) {
					int index = reg_index(tokens[nr_token].str);
					if(index < 0) {
						return failf("unknown register '%s'", tokens[nr_token].str);
					}
					tokens[nr_token].value = (uint32_t)index;
				}

				nr_token ++;
				break;
			}
		}

		if(i == NR_REGEX) {
			return failf("invalid character '%c' at position %d", e[position], position);
		}
	}

	return true;
}

/* ------------------------------------------------------------------ */
/* 递归下降求值                                                        */
/*                                                                     */
/*   lor    -> land ( '||' land )*                                     */
/*   land   -> bor  ( '&&' bor )*                                      */
/*   bor    -> bxor ( '|' bxor )*                                      */
/*   bxor   -> band ( '^' band )*                                      */
/*   band   -> eq   ( '&' eq )*                                        */
/*   eq     -> rel  ( ('=='|'!=') rel )*                               */
/*   rel    -> shift( ('<'|'>'|'<='|'>=') shift )*                     */
/*   shift  -> add  ( ('<<'|'>>') add )*                               */
/*   add    -> mul  ( ('+'|'-') mul )*                                 */
/*   mul    -> unary( ('*'|'/'|'%') unary )*                           */
/*   unary  -> ('-'|'!'|'~'|'*') unary | primary                       */
/*   primary-> NUM | REG | '(' lor ')'                                 */
/*                                                                     */
/* '*' 的歧义由语法位置自然消解：mul 层中间出现的 '*' 是乘号，            */
/* unary 层开头的 '*' 是解引用（等价于“前一个 token 是操作数就是乘号”）。*/
/* ------------------------------------------------------------------ */

static int expr_pos;
static int suppress_eval;		/* > 0：只解析不真正求值（&& / || 短路用） */

static uint32_t parse_lor(void);

static int peek_type(void) {
	if(expr_pos >= nr_token) { return 0; }
	return tokens[expr_pos].type;
}

static bool accept_token(int type) {
	if(expr_pos < nr_token && tokens[expr_pos].type == type) {
		expr_pos ++;
		return true;
	}
	return false;
}

static uint32_t parse_primary(void) {
	Token *t;

	if(expr_pos >= nr_token) {
		failf("unexpected end of expression");
		return 0;
	}

	t = &tokens[expr_pos];

	if(t->type == NUM) {
		expr_pos ++;
		return suppress_eval ? 0 : t->value;
	}

	if(t->type == REG) {
		uint32_t value = 0;
		if(!suppress_eval) {
			if(t->value == REG_PC) {
				value = cpu.pc;
			}
			else {
				value = reg_w((int)t->value);
			}
		}
		expr_pos ++;
		return value;
	}

	if(t->type == '(') {
		uint32_t value;
		expr_pos ++;
		value = parse_lor();
		if(expr_failed) { return 0; }
		if(!accept_token(')')) {
			failf("unmatched '(' (missing ')')");
			return 0;
		}
		return value;
	}

	failf("unexpected token '%s'", t->str);
	return 0;
}

static uint32_t parse_unary(void) {
	int type = peek_type();

	if(type == '-') {
		uint32_t value;
		expr_pos ++;
		value = parse_unary();
		if(expr_failed) { return 0; }
		return suppress_eval ? 0 : (uint32_t)(0u - value);
	}

	if(type == '!') {
		uint32_t value;
		expr_pos ++;
		value = parse_unary();
		if(expr_failed) { return 0; }
		return suppress_eval ? 0 : (value == 0 ? 1u : 0u);
	}

	if(type == '~') {
		uint32_t value;
		expr_pos ++;
		value = parse_unary();
		if(expr_failed) { return 0; }
		return suppress_eval ? 0 : ~value;
	}

	if(type == '*') {
		uint32_t value;
		uint32_t addr;

		expr_pos ++;
		value = parse_unary();
		if(expr_failed) { return 0; }
		if(suppress_eval) { return 0; }

		addr = value & 0x7fffffffu;
		/* 越界访问会让 dram 里的 Assert 直接崩掉，这里先报错。 */
		if(addr > (uint32_t)(HW_MEM_SIZE - 4)) {
			failf("invalid memory address 0x%08x", value);
			return 0;
		}
		return mem_read(addr, 4);
	}

	return parse_primary();
}

static uint32_t parse_mul(void) {
	uint32_t value = parse_unary();

	while(!expr_failed) {
		int type = peek_type();
		uint32_t rhs;

		if(type != '*' && type != '/' && type != '%') { break; }
		expr_pos ++;
		rhs = parse_unary();
		if(expr_failed) { return 0; }

		if(suppress_eval) {
			value = 0;
			continue;
		}

		if(type == '*') {
			value = value * rhs;
		}
		else if(type == '/') {
			if(rhs == 0) {
				failf("division by zero");
				return 0;
			}
			value = value / rhs;
		}
		else {
			if(rhs == 0) {
				failf("modulo by zero");
				return 0;
			}
			value = value % rhs;
		}
	}

	return value;
}

static uint32_t parse_add(void) {
	uint32_t value = parse_mul();

	while(!expr_failed) {
		int type = peek_type();
		uint32_t rhs;

		if(type != '+' && type != '-') { break; }
		expr_pos ++;
		rhs = parse_mul();
		if(expr_failed) { return 0; }

		if(suppress_eval) {
			value = 0;
			continue;
		}
		value = (type == '+') ? (value + rhs) : (value - rhs);
	}

	return value;
}

static uint32_t parse_shift(void) {
	uint32_t value = parse_add();

	while(!expr_failed) {
		int type = peek_type();
		uint32_t rhs;
		uint32_t shift;

		if(type != SHL && type != SHR) { break; }
		expr_pos ++;
		rhs = parse_add();
		if(expr_failed) { return 0; }

		if(suppress_eval) {
			value = 0;
			continue;
		}
		shift = rhs & 0x1fu;		/* 移位量只有 5 位有效，& 31 避免未定义行为 */
		value = (type == SHL) ? (value << shift) : (value >> shift);
	}

	return value;
}

static uint32_t parse_rel(void) {
	uint32_t value = parse_shift();

	while(!expr_failed) {
		int type = peek_type();
		uint32_t rhs;
		bool result;

		if(type != '<' && type != '>' && type != LE && type != GE) { break; }
		expr_pos ++;
		rhs = parse_shift();
		if(expr_failed) { return 0; }

		if(suppress_eval) {
			value = 0;
			continue;
		}

		/* 操作数是 uint32_t，按无符号比较；地址比较更符合直觉。 */
		switch(type) {
			case '<':	result = (value < rhs);  break;
			case '>':	result = (value > rhs);  break;
			case LE:	result = (value <= rhs); break;
			default:	result = (value >= rhs); break;
		}
		value = result ? 1u : 0u;
	}

	return value;
}

static uint32_t parse_eq(void) {
	uint32_t value = parse_rel();

	while(!expr_failed) {
		int type = peek_type();
		uint32_t rhs;

		if(type != EQ && type != NEQ) { break; }
		expr_pos ++;
		rhs = parse_rel();
		if(expr_failed) { return 0; }

		if(suppress_eval) {
			value = 0;
			continue;
		}
		value = ((type == EQ) ? (value == rhs) : (value != rhs)) ? 1u : 0u;
	}

	return value;
}

static uint32_t parse_band(void) {
	uint32_t value = parse_eq();

	while(!expr_failed && peek_type() == '&') {
		uint32_t rhs;
		expr_pos ++;
		rhs = parse_eq();
		if(expr_failed) { return 0; }
		value = suppress_eval ? 0 : (value & rhs);
	}

	return value;
}

static uint32_t parse_bxor(void) {
	uint32_t value = parse_band();

	while(!expr_failed && peek_type() == '^') {
		uint32_t rhs;
		expr_pos ++;
		rhs = parse_band();
		if(expr_failed) { return 0; }
		value = suppress_eval ? 0 : (value ^ rhs);
	}

	return value;
}

static uint32_t parse_bor(void) {
	uint32_t value = parse_bxor();

	while(!expr_failed && peek_type() == '|') {
		uint32_t rhs;
		expr_pos ++;
		rhs = parse_bxor();
		if(expr_failed) { return 0; }
		value = suppress_eval ? 0 : (value | rhs);
	}

	return value;
}

static uint32_t parse_land(void) {
	uint32_t value = parse_bor();

	while(!expr_failed && peek_type() == AND) {
		uint32_t rhs;
		bool skip;

		expr_pos ++;
		skip = (value == 0);

		/* 左边已经是 0：右边只解析、不求值，1/0 之类的错误也不会报 */
		if(skip) { suppress_eval ++; }
		rhs = parse_bor();
		if(skip) { suppress_eval --; }

		if(expr_failed) { return 0; }
		if(skip) {
			value = 0;
		}
		else {
			value = (value != 0 && rhs != 0) ? 1u : 0u;
		}
	}

	return value;
}

static uint32_t parse_lor(void) {
	uint32_t value = parse_land();

	while(!expr_failed && peek_type() == OR) {
		uint32_t rhs;
		bool skip;

		expr_pos ++;
		skip = (value != 0);

		/* 左边已经非 0：右边只解析、不求值 */
		if(skip) { suppress_eval ++; }
		rhs = parse_land();
		if(skip) { suppress_eval --; }

		if(expr_failed) { return 0; }
		if(skip) {
			value = 1;
		}
		else {
			value = (value != 0 || rhs != 0) ? 1u : 0u;
		}
	}

	return value;
}

uint32_t expr(char *e, bool *success) {
	uint32_t result;

	expr_failed = false;
	expr_pos = 0;
	suppress_eval = 0;
	nr_token = 0;

	if(success != NULL) { *success = false; }

	if(e == NULL || e[0] == '\0') {
		failf("empty expression");
		return 0;
	}

	if(!make_token(e)) {
		return 0;
	}

	if(nr_token == 0) {
		failf("empty expression");
		return 0;
	}

	result = parse_lor();
	if(expr_failed) { return 0; }

	if(expr_pos < nr_token) {
		failf("unexpected token '%s'", tokens[expr_pos].str);
		return 0;
	}

	if(success != NULL) { *success = true; }
	return result;
}
