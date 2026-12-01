#include "helper.h"
#include "monitor.h"
#include "reg.h"

extern uint32_t instr;
extern char assembly[80];

/* decode I12-type instrucion with unsigned immediate: rd, rj, ui12 */
static void decode_ui12_type(uint32_t instr) {

	op_src1->type = OP_TYPE_REG;
	op_src1->reg = (instr >> 5) & 0x0000001F;
	op_src1->val = reg_w(op_src1->reg);

	op_src2->type = OP_TYPE_IMM;
	op_src2->imm = (instr >> 10) & 0x00000FFF;
	op_src2->val = op_src2->imm;

	op_dest->type = OP_TYPE_REG;
	op_dest->reg = instr & 0x0000001F;
}

/* decode I12-type instrucion with signed immediate: rd, rj, si12
 * 注意：simm 和 imm 在 Operand 里是同一个 union，只能存一个。
 * 这里存"符号扩展后的值"，需要原始 12 位字段时自己 (instr >> 10) & 0xFFF。 */
static void decode_si12_type(uint32_t instr) {

	op_src1->type = OP_TYPE_REG;
	op_src1->reg = (instr >> 5) & 0x0000001F;
	op_src1->val = reg_w(op_src1->reg);

	op_src2->type = OP_TYPE_IMM;
	op_src2->simm = sext_bits(instr >> 10, 12);
	op_src2->val = (uint32_t)op_src2->simm;

	op_dest->type = OP_TYPE_REG;
	op_dest->reg = instr & 0x0000001F;
}


/* addi.w rd, rj, si12 : rd = rj + sext(si12) */
make_helper(addi_w) {

	decode_si12_type(instr);
	write_gpr(op_dest->reg, op_src1->val + op_src2->val);
	sprintf(assembly, "addi.w\t%s,\t%s,\t%d",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* andi rd, rj, ui12 : rd = rj & zext(ui12) */
make_helper(andi) {

	decode_ui12_type(instr);
	write_gpr(op_dest->reg, op_src1->val & op_src2->val);
	sprintf(assembly, "andi\t%s,\t%s,\t0x%03x",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->imm);
}

make_helper(ori) {

	decode_ui12_type(instr);
	write_gpr(op_dest->reg, op_src1->val | op_src2->val);
	sprintf(assembly, "ori\t%s,\t%s,\t0x%03x",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->imm);
}

/* 访存地址：虚拟地址最高位清 0 得到物理地址（PDF 第 11 页的固定映射） */
static uint32_t guest_addr(uint32_t base, uint32_t offset) {
	return (base + offset) & 0x7FFFFFFF;
}

/* ld.w rd, rj, si12 : rd = mem[rj + si12], 4 字节 */
make_helper(ld_w) {

	decode_si12_type(instr);
	uint32_t addr = guest_addr(op_src1->val, op_src2->val);
	write_gpr(op_dest->reg, mem_read(addr, 4));
	sprintf(assembly, "ld.w\t%s,\t%s,\t%d",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* st.w rd, rj, si12 : mem[rj + si12] = rd, 4 字节 */
make_helper(st_w) {

	decode_si12_type(instr);
	uint32_t addr = guest_addr(op_src1->val, op_src2->val);
	mem_write(addr, 4, reg_w(op_dest->reg));
	sprintf(assembly, "st.w\t%s,\t%s,\t%d",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* ld.b rd, rj, si12 : rd = sext8(mem[rj + si12]), 1 字节 + 符号扩展到 32 位 */
make_helper(ld_b) {

	decode_si12_type(instr);
	uint32_t addr = guest_addr(op_src1->val, op_src2->val);
	write_gpr(op_dest->reg, (uint32_t)(int32_t)(int8_t)mem_read(addr, 1));
	sprintf(assembly, "ld.b\t%s,\t%s,\t%d",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* st.b rd, rj, si12 : 只写 rd 的低 8 位，绝不能整字覆盖 */
make_helper(st_b) {

	decode_si12_type(instr);
	uint32_t addr = guest_addr(op_src1->val, op_src2->val);
	mem_write(addr, 1, reg_w(op_dest->reg) & 0xFF);
	sprintf(assembly, "st.b\t%s,\t%s,\t%d",
			REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}
