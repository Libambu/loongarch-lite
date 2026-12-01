#!/usr/bin/env bash
# =============================================================================
# 实验三 · 甲（D1-D5）自测脚本：14 条必做指令
#
#   用法（任意目录都行）：
#       bash tools/a_check_d1_d5.sh
#
#   为什么不用 si / info r：
#       那两个命令属于分工里丙的任务（temu/src/monitor/ui.c），
#       在丙完成前敲进去只会得到 "Unknown command"。
#       本脚本用一个独立的驱动 tools/a_sim_main.c 直接调 cpu_exec()，
#       加载真实的 inst.bin / data.bin，跑完把寄存器打成固定格式再比对。
#       —— 因此它在丙的代码合进来之前、之后都能用。
#
#   三步：
#     1. make clean-temu && make      确认 TEMU 本体编得过
#     2. 编出 build/a_tests/a_sim     独立驱动（不含 ui.c）
#     3. 逐个汇编 test_*.S -> 跑 -> 比对寄存器
#
#   退出码 0 = 全过。
# =============================================================================
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

OUT="build/a_tests"
SIM="$OUT/a_sim"
TESTS="test_addi test_add test_lu12i test_pcaddu12i test_or test_ori test_andi test_xor test_beq test_bne test_ldw test_stw test_stb test_ldb"

INCS="-Itemu/include -Itemu/include/cpu -Itemu/include/memory -Itemu/include/monitor"
CPU_SRCS="temu/src/cpu/exec.c temu/src/cpu/3r-type.c temu/src/cpu/i12-type.c temu/src/cpu/i20-type.c temu/src/cpu/branch.c temu/src/cpu/special.c temu/src/cpu/reg.c"
MEM_SRCS="temu/src/memory/memory.c temu/src/memory/dram.c"

echo "== [1/4] 编译 TEMU 本体 =="
make -s clean-temu >/dev/null 2>&1
if ! make -s; then
    echo "  编译失败：先修上面报的错（-Wall -Werror，警告也算错）"
    exit 1
fi
echo "  ok  build/temu"

mkdir -p "$OUT"

echo
echo "== [2/4] 编译指令自测驱动 =="
if ! gcc $INCS -std=gnu11 -Wall -Werror -O2 \
        -o "$SIM" tools/a_sim_main.c $CPU_SRCS $MEM_SRCS temu/src/monitor/cpu-exec.c; then
    echo "  编译失败：驱动或 CPU 源码有问题"
    exit 1
fi
echo "  ok  $SIM"

echo
echo "== [3/4] 汇编并运行 14 个测试程序 =="
run_bad=0
for t in $TESTS; do
    # 删掉上一轮的 bin，确保跑的是本轮编出来的程序，而不是残留
    rm -f inst.bin data.bin

    if ! make -s -C loongarch_sc USER_PROGRAM="$t" > "$OUT/$t.build.log" 2>&1; then
        printf '  [BUILD-FAIL] %-14s\n' "$t"
        sed 's/^/      /' "$OUT/$t.build.log" | tail -n 15
        run_bad=$((run_bad + 1))
        continue
    fi

    "./$SIM" > "$OUT/$t.log" 2>&1

    if grep -q '^TRAP' "$OUT/$t.log"; then
        printf '  [trap ok]    %-14s\n' "$t"
    else
        printf '  [NO-TRAP]    %-14s\n' "$t"
        # 关键：直接把现场打出来，不用再去翻文件猜
        sed 's/^/      /' "$OUT/$t.log" | head -n 12
        run_bad=$((run_bad + 1))
    fi
done

echo
echo "== [4/4] 核对寄存器 =="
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
    got=$(awk -F= -v n="$r" '$1 == n { print $2; exit }' "$log" | tr 'A-Z' 'a-z')
    if [ "$got" = "0x$e" ]; then
        pass=$((pass + 1))
        printf '  [ok]   %-14s %-5s = 0x%s\n' "$t" "$r" "$e"
    else
        bad=$((bad + 1))
        printf '  [FAIL] %-14s %-5s 期望 0x%s 实际 %s\n' "$t" "$r" "$e" "${got:-<没找到>}"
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
printf '  程序运行  : %d 个测试, %d 个有问题（没跑通/没汇编过）\n' \
       "$(echo "$TESTS" | wc -w)" "$run_bad"
if [ "$bad" -eq 0 ] && [ "$run_bad" -eq 0 ]; then
    echo "  ==> 全部 PASS"
    exit 0
else
    echo "  ==> 有失败，日志在 $OUT/"
    exit 1
fi
