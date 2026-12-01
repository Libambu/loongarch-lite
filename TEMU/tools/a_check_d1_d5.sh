#!/usr/bin/env bash
# =============================================================================
# 实验三 · 甲（D1-D5）自测脚本：14 条必做指令
#
#   用法（在 TEMU/ 目录下，或者任意目录都行）：
#       bash tools/a_check_d1_d5.sh
#
#   它做三件事：
#     1. 清掉旧的 build/ 重新编译 TEMU（框架的 Makefile 不跟踪源文件依赖，
#        改了 .c 必须 clean-temu，否则编的还是旧程序）
#     2. 用交叉工具链逐个汇编 loongarch_sc/src/test_*.S，并跑 si + info r
#     3. 把 info r 里每个寄存器的值和"手算的期望值"逐条比对
#
#   退出码 0 = 全过。
# =============================================================================
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

OUT="build/a_tests"
TESTS="test_addi test_add test_lu12i test_pcaddu12i test_or test_ori test_andi test_xor test_beq test_bne test_ldw test_stw test_stb test_ldb"

echo "== [1/3] 编译 TEMU =="
make -s clean-temu >/dev/null 2>&1
mkdir -p "$OUT"
if ! make -s; then
    echo "  编译失败：先修上面报的错（-Wall -Werror，警告也算错）"
    exit 1
fi
echo "  ok  build/temu"

echo
echo "== [2/3] 汇编并运行 14 个测试程序 =="
run_bad=0
for t in $TESTS; do
    if ! make -s -C loongarch_sc USER_PROGRAM="$t" > "$OUT/$t.build.log" 2>&1; then
        printf '  [BUILD-FAIL] %-14s 见 %s\n' "$t" "$OUT/$t.build.log"
        run_bad=$((run_bad + 1))
        continue
    fi
    # 用管道喂命令：跑最多 16 条指令 -> 打印寄存器 -> 退出
    printf 'si 16\ninfo r\nq\n' | ./build/temu "$t" > "$OUT/$t.log" 2>&1
    if grep -q 'HIT GOOD TRAP' "$OUT/$t.log"; then
        printf '  [trap ok]    %-14s\n' "$t"
    else
        printf '  [NO-TRAP]    %-14s 见 %s\n' "$t" "$OUT/$t.log"
        run_bad=$((run_bad + 1))
    fi
done

echo
echo "== [3/3] 核对寄存器 =="
pass=0
bad=0
while read -r t r e; do
    [ -z "${t:-}" ] && continue
    log="$OUT/$t.log"
    if [ ! -f "$log" ]; then
        bad=$((bad + 1))
        printf '  [FAIL] %-14s %-5s 没有日志\n' "$t" "$r"
        continue
    fi
    # readline 会先打 "(temu) " 提示符，输出可能和提示符挤在同一行，
    # 所以不能假设寄存器名就是第 1 个字段：扫一遍字段，找到名字再取下一个。
    got=$(awk -v n="$r" '{ for (i = 1; i < NF; i++) if ($i == n) { print $(i + 1); exit } }' "$log" | tr 'A-Z' 'a-z')
    if [ "$got" = "0x$e" ]; then
        pass=$((pass + 1))
        printf '  [ok]   %-14s %-5s = 0x%s\n' "$t" "$r" "$e"
    else
        bad=$((bad + 1))
        printf '  [FAIL] %-14s %-5s 期望 0x%s 实际 %s\n' "$t" "$r" "$e" "${got:-<info r 里没找到>}"
    fi
done <<'CHECKS'
test_addi      $a0 00000001
test_addi      $a1 00000000
test_addi      $a2 fffff800
test_addi      $a3 000007ff
test_add       $a2 7fffffff
test_add       $a3 fffffffe
test_lu12i     $a0 00000000
test_lu12i     $a1 00001000
test_lu12i     $a2 fffff000
test_lu12i     $a3 7ffff000
test_pcaddu12i $a0 80001004
test_pcaddu12i $a2 80000008
test_or        $a2 000000ff
test_or        $a3 00000000
test_ori       $a1 000001ff
test_ori       $a2 00000fff
test_ori       $a3 00000900
test_andi      $a0 800000ff
test_andi      $a1 000000ff
test_andi      $a2 00000000
test_xor       $a2 000000f0
test_xor       $a3 00000000
test_beq       $a2 00000000
test_beq       $a3 000000de
test_beq       $a4 0000014d
test_bne       $a2 00000000
test_bne       $a3 000000de
test_bne       $a4 0000014d
test_ldw       $a1 11223344
test_ldw       $a2 55667788
test_stw       $a2 000007ff
test_stw       $a3 55667788
test_stb       $a2 1122a544
test_ldb       $a1 ffffffa5
test_ldb       $a2 00000033
CHECKS

echo
echo "== 汇总 =="
printf '  寄存器检查: %d 通过, %d 失败\n' "$pass" "$bad"
printf '  程序运行  : %d 个测试, %d 个有问题（没跑通/没汇编过）\n' 14 "$run_bad"
if [ "$bad" -eq 0 ] && [ "$run_bad" -eq 0 ]; then
    echo "  ==> 全部 PASS"
    exit 0
else
    echo "  ==> 有失败，日志在 $OUT/"
    exit 1
fi
