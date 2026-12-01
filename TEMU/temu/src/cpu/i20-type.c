#include "helper.h"
#include "monitor.h"
#include "reg.h"

extern uint32_t instr;
extern char assembly[80];

/* decode I20-type instrucion with signed immediate: rd, si20
 * 注意：simm 和 imm 在 Operand 里是同一个 union，只能存一个。
 * 这里存"符号扩展后的值"，需要原始 20 位字段时自己 (instr >> 5) & 0xFFFFF。 */
static void decode_i20_type(uint32_t instr) {

	op_src2->type = OP_TYPE_IMM;
	op_src2->simm = sext_bits(instr >> 5, 20);
	op_src2->val = (uint32_t)op_src2->simm;

	op_dest->type = OP_TYPE_REG;
	op_dest->reg = instr & 0x0000001F;
}

/* lu12i.w rd, si20 : rd = sext(si20) << 12
 * 高 12 位被左移挤掉，所以符号扩展与否结果一样，但统一用 sext 保持干净。 */
make_helper(lu12i_w) {

	decode_i20_type(instr);
	write_gpr(op_dest->reg, op_src2->val << 12);
	sprintf(assembly, "lu12i.w\t%s,\t0x%05x",
			REG_NAME(op_dest->reg), (instr >> 5) & 0xFFFFF);
}

/* pcaddu12i rd, si20 : rd = PC + (sext(si20) << 12)
 * PC 必须是"当前指令的虚拟地址"：exec() 传进来的是物理地址，要补回最高位。
 * 公式里用的是 PC，不是 PC+4。 */
make_helper(pcaddu12i) {

	decode_i20_type(instr);
	write_gpr(op_dest->reg, (pc | 0x80000000) + (op_src2->val << 12));
	sprintf(assembly, "pcaddu12i\t%s,\t0x%05x",
			REG_NAME(op_dest->reg), (instr >> 5) & 0xFFFFF);
}
