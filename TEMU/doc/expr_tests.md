# 实验三 · 乙 · 表达式求值与监视点用例

> 对应分工：`实验三-三人分工方案.md` §7.2（乙的任务卡）与 §4.3（监视点检查点契约）。
> 实现文件：`temu/src/monitor/expr.c`、`temu/src/monitor/watchpoint.c`、
> `temu/include/monitor/watchpoint.h`；`expr.h` 的 `uint32_t expr(char *, bool *)`
> 签名保持原样未改。

---

## 1. 表达式语义约定

| 项目 | 约定 |
|---|---|
| 数字 | 十进制（如 `123`）或 `0x`/`0X` 前缀十六进制（如 `0x80010000`）。**前导 0 不按八进制**，`010` 就是十进制的 10 |
| 寄存器 | `regfile[]` 里的 32 个通用寄存器，`$` 可写可不写（`$a0` 与 `a0` 等价）；另外支持 `$pc` |
| 运算符优先级 | `||` < `&&` < `|` < `^` < `&` < `==` `!=` < `<` `>` `<=` `>=` < `<<` `>>` < `+` `-` < `*` `/` `%` < 一元 `-` `!` `~` `*` < 括号 |
| `*` 歧义 | 由语法位置决定：乘号层中间的 `*` 是乘，一元位置的 `*` 是解引用（读 4 字节字，地址先 `& 0x7FFFFFFF`） |
| `&&` / `||` | 支持短路：`0 && (1/0)` 不会报除零，`1 || (1/0)` 同理；结果是 0/1 |
| 比较 | 按 `uint32_t` 无符号比较（地址比较更符合直觉）；结果 0/1 |
| 移位 | 移位量取低 5 位（`& 31`）；`>>` 对 `uint32_t` 是逻辑右移 |
| 算术 | 全部按 `uint32_t` 回绕（`-1` 即 `0xffffffff`） |
| 错误处理 | 打印 `Error: <原因>`，`*success = false` 并返回 0，**不 assert、不崩** |
| token 上限 | 32 个（框架 `tokens[32]` 的硬限制），超出报错 |
| 解引用越界 | 物理地址超过 `HW_MEM_SIZE - 4` 时报错，避免触发 dram 的 assert |

`expr()` 出错时会自己打印 `Error: ...`，调用方（`ui.c`）**不要再重复打印一遍**，只看
`*success` 即可。

### 1.1 错误信息一览

| 触发 | 输出 |
|---|---|
| 空串 / 全是空格 | `Error: empty expression` |
| 除零 | `Error: division by zero` |
| 取模除零 | `Error: modulo by zero` |
| 括号没闭合 | `Error: unmatched '(' (missing ')')` |
| 表达式提前结束 | `Error: unexpected end of expression` |
| 多余 token | `Error: unexpected token 'xxx'` |
| 未定义寄存器 | `Error: unknown register 'xxx'` |
| 数字溢出 32 位或格式非法 | `Error: invalid number 'xxx'` |
| 无法识别的字符 | `Error: invalid character 'x' at position N` |
| 超过 32 个 token | `Error: expression too long (more than 32 tokens)` |
| 解引用地址越界 | `Error: invalid memory address 0x........` |

---

## 2. 表达式用例表（50 条）

以下用例默认环境：`$a0 = 0x80400000`、`$pc = 0x80000000`，
内存虚拟地址 `0x80010000` 处的 32 位字为 `0x12345678`。
除特别说明外，`*success` 的期望值已写在“期望”列。

### 2.1 正例（34 条）

| # | 表达式 | 期望结果（`success=true`） | 覆盖点 |
|---|---|---|---|
| 1 | `1+2*3` | `0x00000007` | 乘加优先级 |
| 2 | `(1+2)*3` | `0x00000009` | 括号 |
| 3 | `1+2*3-4/2` | `0x00000005` | 多级优先级、除法 |
| 4 | `2*(3+4)-5` | `0x00000009` | 括号嵌套 |
| 5 | `0x10+0x20` | `0x00000030` | 十六进制 |
| 6 | `0xffffffff` | `0xffffffff` | 32 位边界 |
| 7 | `4294967295` | `0xffffffff` | 十进制上界 |
| 8 | `7%3` | `0x00000001` | 取模 |
| 9 | `1<<4\|0xf` | `0x0000001f` | 移位与按位或 |
| 10 | `0x80>>4` | `0x00000008` | 右移 |
| 11 | `~0` | `0xffffffff` | 按位取反 |
| 12 | `-1` | `0xffffffff` | 一元负号回绕 |
| 13 | `!0` | `0x00000001` | 逻辑非 |
| 14 | `!5` | `0x00000000` | 逻辑非 |
| 15 | `3&6` | `0x00000002` | 按位与 |
| 16 | `3\|4` | `0x00000007` | 按位或 |
| 17 | `3^5` | `0x00000006` | 按位异或 |
| 18 | `1<2` | `0x00000001` | 小于 |
| 19 | `2<=1` | `0x00000000` | 小于等于 |
| 20 | `0xffffffff>0` | `0x00000001` | 无符号比较 |
| 21 | `1==1` | `0x00000001` | 等于 |
| 22 | `1!=2` | `0x00000001` | 不等于 |
| 23 | `1&&0` | `0x00000000` | 逻辑与 |
| 24 | `0\|\|5` | `0x00000001` | 逻辑或 |
| 25 | `0 && (1/0)` | `0x00000000` | 短路，不报除零 |
| 26 | `1 \|\| (1/0)` | `0x00000001` | 短路，不报除零 |
| 27 | `  ( 1 + 2 ) * 3  ` | `0x00000009` | 空白与括号 |
| 28 | `$a0` | `0x80400000` | 带 `$` 的寄存器 |
| 29 | `a0` | `0x80400000` | 不带 `$` 的寄存器（契约五） |
| 30 | `$a0 + 4` | `0x80400004` | 寄存器参与运算 |
| 31 | `$pc` | `0x80000000` | `$pc` |
| 32 | `*0x80010000` | `0x12345678` | 解引用读 4 字节 |
| 33 | `2 * *0x80010000` | `0x2468acf0` | 乘号与解引用共存 |
| 34 | 16 个 `1` 用 `+` 相连（31 个 token） | `0x00000010` | 32 token 上限内可用 |

> 第 34 条的实际输入：`1+1+1+1+1+1+1+1+1+1+1+1+1+1+1+1`。

### 2.2 负例（16 条）

| # | 表达式 | 期望 | 错误信息（示例） |
|---|---|---|---|
| 35 | `1/0` | `success=false`，返回 0 | `Error: division by zero` |
| 36 | `1%0` | `success=false`，返回 0 | `Error: modulo by zero` |
| 37 | `(1+2` | `success=false`，返回 0 | `Error: unmatched '(' (missing ')')` |
| 38 | `1+` | `success=false`，返回 0 | `Error: unexpected end of expression` |
| 39 | `()` | `success=false`，返回 0 | `Error: unexpected token ')'` |
| 40 | `$foo+1` | `success=false`，返回 0 | `Error: unknown register '$foo'` |
| 41 | 空串 `""` | `success=false`，返回 0 | `Error: empty expression` |
| 42 | 只有空格 `"   "` | `success=false`，返回 0 | `Error: empty expression` |
| 43 | `1 2` | `success=false`，返回 0 | `Error: unexpected token '2'` |
| 44 | `0x1g` | `success=false`，返回 0 | `Error: unknown register 'g'` |
| 45 | `0x100000000` | `success=false`，返回 0 | `Error: invalid number '0x100000000'`（超过 32 位） |
| 46 | `1/0+1` | `success=false`，返回 0 | `Error: division by zero` |
| 47 | `1 && (1/0)` | `success=false`，返回 0 | `Error: division by zero`（不短路，左值非 0） |
| 48 | `*0xfffffff0` | `success=false`，返回 0 | `Error: invalid memory address 0xfffffff0` |
| 49 | `1 $a0` | `success=false`，返回 0 | `Error: unexpected token '$a0'` |
| 50 | 17 个 `1` 用 `+` 相连（33 个 token） | `success=false`，返回 0 | `Error: expression too long (more than 32 tokens)` |

---

## 3. 监视点用例

接口与输出格式见 `temu/include/monitor/watchpoint.h` 的注释。要点：

- 32 个槽位，编号 **1..32**，与演示里的 `d 1` 对应；删除只归还原编号，不重新编号。
- `new_wp()` 池满打印 `Error: no free watchpoint (max 32)` 并返回 `NULL`。
- `free_wp_by_no(no)` 删除成功返回 `true`；找不到打印 `Error: watchpoint N not found` 并返回 `false`。
- `check_watchpoints()` 在每条指令后调用，重新求值；命中时打印三行并置 `temu_state = STOP`，最后打印 `Program stopped at 0x........`。
- 一次检查命中多个监视点时，按编号顺序全部打印，然后统一停一次。
- `w` 命令必须**先**用 `expr(args, &ok)` 验证，`ok` 为真再 `new_wp()`；否则非法表达式会白占一个槽位。

### 3.1 自测检查项（12 项，全部通过）

| # | 检查项 | 期望 | 结果 |
|---|---|---|---|
| 1 | 创建 `$a0 == 0x1010`（`$a0=0`） | 分配 NO=1，初始 value=0 | 通过 |
| 2 | 把 `$a0` 改成 `0x1010` 后 `check_watchpoints()` | 打印 3 行，`temu_state==STOP`，value 更新为 1 | 通过 |
| 3 | 值不变再检查 | 不停机（`RUNNING`） | 通过 |
| 4 | `free_wp_by_no(1)` | 返回 true，链表清空 | 通过 |
| 5 | `free_wp_by_no(99)` | 返回 false，不崩 | 通过 |
| 6 | 删除后再创建 | 复用槽位，NO 仍为 1 | 通过 |
| 7 | 连续创建 32 个 | 全部成功 | 通过 |
| 8 | 第 33 个 `new_wp()` | 返回 NULL，打印 Error | 通过 |
| 9 | 两个监视点同时命中 | 两个都更新、都打印，最后停一次 | 通过 |
| 10 | 删除链表中间节点 | 前后节点仍正确相连 | 通过 |
| 11 | 非法表达式 `1/0` 先验证 | `ok=false`，不创建监视点 | 通过 |
| 12 | 多监视点按 NO 顺序输出 | 1 在 2 前 | 通过 |

### 3.2 现场演示（乙的 6 分钟）

```text
(temu) w $a0 == 0x80400100
(temu) c
(temu) info w
(temu) d 1
(temu) info w
(temu) x 2 $a0 + 4
(temu) x 4 *0x80010000
```

预期命中时的输出：

```text
Watchpoint 1: $a0 == 0x80400100
Old value = 0x00000000
New value = 0x00000001
Program stopped at 0x80000008.
```

---

## 4. 给丙的集成速查

`watchpoint.h` 暴露的接口：

```c
void init_wp_pool(void);        /* monitor.c 已调用，无需改 */
WP  *new_wp(void);
void free_wp(WP *wp);
bool free_wp_by_no(int no);
void check_watchpoints(void);
extern WP *head;                /* info w 可直接遍历 */
WP  *wp_head(void);             /* 等价取表头，二选一 */
```

`w` 命令的写法：

```c
static int cmd_w(char *args) {
    bool ok = false;
    WP *wp;
    uint32_t value;

    if (args == NULL) { printf("Error: w needs an expression\n"); return 0; }
    value = expr(args, &ok);          /* 失败时 expr 自己打印 Error */
    if (!ok) { return 0; }

    wp = new_wp();                    /* 先验证、后占槽位 */
    if (wp == NULL) { return 0; }

    strncpy(wp->expr, args, sizeof(wp->expr) - 1);
    wp->expr[sizeof(wp->expr) - 1] = '\0';
    wp->value = value;
    printf("Watchpoint %d: %s\n", wp->NO, wp->expr);
    return 0;
}
```

`info w` 的写法：

```c
printf("Num\tExpr\t\t\tValue\n");
for (WP *p = wp_head(); p != NULL; p = p->next) {
    printf("%d\t%s\t\t0x%08x\n", p->NO, p->expr, p->value);
}
```

`d N` 的写法：

```c
int no = atoi(args);
free_wp_by_no(no);      /* 找不到时函数内部已打印 Error */
```

`cpu-exec.c` 的调用位置（在 `cpu.pc` 更新之后、`temu_state` 判断之前）：

```c
exec(pc);
if (!pc_updated) { cpu.pc += 4; }
trace_step(pc_vaddr);
check_watchpoints();    /* 乙的实现：自己打印、自己置 STOP */
```

---

## 5. 自测记录

实现完成后用独立测试驱动（不依赖 `ui.c` 的 `w`/`info w`）跑了 **62 项**：

- 表达式 50 项（34 正例 + 16 负例，见第 2 节）；
- 监视点 12 项（见第 3.1 节）。

在 MinGW-w64（GNU regex）和 WSL/Linux（glibc regex）两个环境下均为 **62 passed, 0 failed**，
`-Wall -Werror -std=gnu11` 无警告。
