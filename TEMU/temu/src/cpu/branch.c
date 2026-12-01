#include "helper.h"
#include "monitor.h"
#include "reg.h"

extern uint32_t instr;
extern char assembly[80];

/* decode 2RI16-type instrucion: rj, rd, offs16
 * LoongArch 的分支目标是 PC + sext(offs16) << 2，
 * 偏移的基准是"当前指令的 PC"，不是 PC + 4（没有延迟槽）。 */
static void decode_2ri16_type(uint32_t instr) {

	op_src1->type = OP_TYPE_REG;
	op_src1->reg = (instr >> 5) & 0x0000001F;
	op_src1->val = reg_w(op_src1->reg);

	op_src2->type = OP_TYPE_REG;
	op_src2->reg = instr & 0x0000001F;
	op_src2->val = reg_w(op_src2->reg);

	op_dest->type = OP_TYPE_JUMP;
	op_dest->simm = sext_bits(instr >> 10, 16);
	op_dest->val = (uint32_t)op_dest->simm;
}

/* 跳转：exec() 收到的是物理地址，先补回虚拟地址；置 pc_updated，
 * 让 cpu_exec() 的循环体跳过那条无条件的 `cpu.pc += 4`。 */
static void branch_to(uint32_t pc, int32_t offs16) {

	cpu.pc = (pc | 0x80000000) + ((uint32_t)offs16 << 2);
	pc_updated = true;
}

/* beq rj, rd, offs16 : rj == rd 则跳转 */
make_helper(beq) {

	decode_2ri16_type(instr);
	if (op_src1->val == op_src2->val) {
		branch_to(pc, op_dest->simm);
	}
	sprintf(assembly, "beq\t%s,\t%s,\t%d",
			REG_NAME(op_src1->reg), REG_NAME(op_src2->reg), op_dest->simm);
}

/* bne rj, rd, offs16 : rj != rd 则跳转 */
make_helper(bne) {

	decode_2ri16_type(instr);
	if (op_src1->val != op_src2->val) {
		branch_to(pc, op_dest->simm);
	}
	sprintf(assembly, "bne\t%s,\t%s,\t%d",
			REG_NAME(op_src1->reg), REG_NAME(op_src2->reg), op_dest->simm);
}
