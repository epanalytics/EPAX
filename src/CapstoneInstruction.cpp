/**
 * @file CapstoneInstruction.cpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2015, EP Analytics, Inc.
 * All rights reserved.
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#if HAVE_CAPSTONE

#include "EPAXCommonInternal.hpp"
#include "CapstoneInstruction.hpp"
#include "Function.hpp"

extern "C" {
#include "capstone.h"
};

namespace EPAX {

    void Instruction::disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t size, std::vector<Instruction*>& insns, fastmap<uint64_t, uint32_t>::map& insn_map, DisasmMode mode, Function* func, std::vector<void*>& handlers, bool isARMv8){
        csh handle;
        size_t count;
        cs_insn* insn;

        cs_mode csmode = CS_MODE_ARM;
        cs_arch csarch = CS_ARCH_ARM;
        if (isARMv8){
            csarch = CS_ARCH_ARM64;
        } else {
            ShouldNotArrive;
            if (DisasmMode_ARM == mode){
                csmode = CS_MODE_ARM;
            } else if (DisasmMode_THUMB2 == mode){
                csmode = CS_MODE_THUMB;
            } else {
                EPAXDie("Unsupported DisasmMode passed to disassembler");
            }
        }

        if (cs_open(csarch, csmode, &handle) != CS_ERR_OK){
            EPAXDie("Cannot open capstone handle");
        }

        cs_option(handle, CS_OPT_DETAIL, CS_OPT_ON);
        count = cs_disasm(handle, (uint8_t*)buf, size, addr, 0, &insn);
        for (uint32_t i = 0; i < count; i++){
            uint64_t iaddr = insn[i].address;
            CapstoneInstruction* ins = INVALID_PTR;
            if (isARMv8){
                ins = new CapstoneInstructionV8(&(insn[i]), iaddr, &(buf[iaddr - addr]), func, handle);
            } else {
                ins = new CapstoneInstructionV7(&(insn[i]), iaddr, &(buf[iaddr - addr]), func, handle);
            }
            EPAXAssert(IS_VALID_PTR(ins), "Instruction should not be null here");
            insns.push_back(ins);
            insn_map[insn[i].address] = insns.size()-1;
        }

        handlers.push_back((void*)handle);
        handlers.push_back((void*)insn);
        handlers.push_back((void*)count);
    }

    void Instruction::freedisasm(std::vector<void*> handlers){
        EPAXAssert(handlers.size() == 3, "Incorrect number of handlers for this disassembler");
        csh handle = (csh)handlers[0];
        cs_insn* insn = (cs_insn*)handlers[1];
        size_t count = (size_t)handlers[2];
        cs_free(insn, count);
        cs_close(&handle);
    }

    uint32_t CapstoneInstructionV7::getOpCount(){
        return uint32_t(info->detail->arm.op_count);
    }

    uint32_t CapstoneInstructionV8::getOpCount(){
        return uint32_t(info->detail->arm64.op_count);
    }

    cs_arm_op* getOperandV7(cs_insn* info, uint32_t num){
        uint32_t op_cnt = info->detail->arm.op_count;
        EPAXAssert(op_cnt > num, "Invalid operand selected");
        return &(info->detail->arm.operands[num]);
    }

    cs_arm64_op* getOperandV8(cs_insn* info, uint32_t num){
        uint32_t op_cnt = info->detail->arm64.op_count;
        EPAXAssert(op_cnt > num, "Invalid operand selected");
        return &(info->detail->arm64.operands[num]);
    }

    uint32_t CapstoneInstruction::getId(){
        return info->id;
    }

    PredCondition CapstoneToPredConditionV7(arm_cc ec){
        PredCondition cond;

#define __cond_case_v7(__cond) case ARM_CC_ ## __cond : cond = PredCondition_ ## __cond; break
        switch (ec){
            __cond_case_v7(EQ);
            __cond_case_v7(NE);
            __cond_case_v7(HS);
            __cond_case_v7(LO);
            __cond_case_v7(MI);
            __cond_case_v7(PL);
            __cond_case_v7(VS);
            __cond_case_v7(VC);
            __cond_case_v7(HI);
            __cond_case_v7(LS);
            __cond_case_v7(GE);
            __cond_case_v7(LT);
            __cond_case_v7(GT);
            __cond_case_v7(LE);
            __cond_case_v7(AL);
            __cond_case_v7(INVALID);
        default:
            EPAXDie("Unexpected condition given to conversion method");
        };
        return cond;
    }

    PredCondition CapstoneToPredConditionV8(arm64_cc ec){
        PredCondition cond;

#define __cond_case_v8(__cond) case ARM64_CC_ ## __cond : cond = PredCondition_ ## __cond; break
        switch (ec){
            __cond_case_v8(EQ);
            __cond_case_v8(NE);
            __cond_case_v8(HS);
            __cond_case_v8(LO);
            __cond_case_v8(MI);
            __cond_case_v8(PL);
            __cond_case_v8(VS);
            __cond_case_v8(VC);
            __cond_case_v8(HI);
            __cond_case_v8(LS);
            __cond_case_v8(GE);
            __cond_case_v8(LT);
            __cond_case_v8(GT);
            __cond_case_v8(LE);
            __cond_case_v8(AL);
            case ARM64_CC_NV: cond = PredCondition_AL; break;
            __cond_case_v8(INVALID);
        default:
            EPAXDie("Unexpected condition given to conversion method");
        };
        return cond;
    }

    CapstoneInstructionV7::CapstoneInstructionV7(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : CapstoneInstruction(insn, a, r, func, h)
    {
    }

    CapstoneInstructionV8::CapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : CapstoneInstruction(insn, a, r, func, h)
    {
    }

    CapstoneInstruction::CapstoneInstruction(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : Instruction(a, r, func)
    {
        EPAXAssert(NULL != insn, "NULL insn passed to CapstoneInstructionV7 ctor");
        info = insn;
        handle = h;

        setMemorySize(info->size);
    }

    CapstoneInstruction::~CapstoneInstruction(){
    }

    CapstoneInstructionV7::~CapstoneInstructionV7(){
    }

    CapstoneInstructionV8::~CapstoneInstructionV8(){
    }

    std::string CapstoneInstruction::stringRep(){
        std::string s(info->mnemonic);
        s.append(" ");
        s.append(info->op_str);
        return s;
    }

    PredCondition CapstoneInstructionV7::getCondition(){
        return CapstoneToPredConditionV7(info->detail->arm.cc);
    }

    PredCondition CapstoneInstructionV8::getCondition(){
        return CapstoneToPredConditionV8(info->detail->arm64.cc);;
    }

    void CapstoneInstructionV7::print(std::ostream& stream){
        cs_detail* detail = info->detail;
        EPAXOut << HEX(getMemoryAddress()) << ": " << stringRep() << ENDL;

        std::vector<uint64_t> tgts;
        getControlTargets(tgts);
        for (uint32_t i = 0; i < tgts.size(); i++){
            printf("\t--> 0x%lx", tgts[i]);
        }
        printf("\n");

        int n;

        if (detail->groups_count > 0) {
            printf("\tGroups: ");
            for (n = 0; n < detail->groups_count; n++) {
                printf("%s ", cs_group_name(handle, detail->groups[n]));
            }
            printf("\n");
        }
        if (detail->regs_read_count > 0) {
            printf("\tImplicit registers read: ");
            for (n = 0; n < detail->regs_read_count; n++) {
                printf("%s ", cs_reg_name(handle, detail->regs_read[n]));
            }
            printf("\n");
        }
        if (detail->regs_write_count > 0) {
            printf("\tImplicit registers write: ");
            for (n = 0; n < detail->regs_write_count; n++) {
                printf("%s ", cs_reg_name(handle, detail->regs_write[n]));
            }
            printf("\n");
        }
        if (detail->arm.op_count)
            printf("\tNumber of operands: %u\n", detail->arm.op_count);

        for (n = 0; n < detail->arm.op_count; n++) {
            cs_arm_op *op = getOperandV7(info, n);
            switch(op->type) {
            case ARM_OP_INVALID:
                EPAXDie("Invalid ARM instruction type");
            case ARM_OP_REG:
                printf("\t\toperands[%u].type: REG = %s\n", n, cs_reg_name(handle, op->reg));
                break;
            case ARM_OP_IMM:
                printf("\t\toperands[%u].type: IMM = 0x%x\n", n, op->imm);
                break;
            case ARM_OP_MEM:
                printf("\t\toperands[%u].type: MEM\n", n);
                if (op->mem.base != ARM_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.base: REG = %s\n", n, cs_reg_name(handle, op->mem.base));
                if (op->mem.index != ARM_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.index: REG = %s\n", n, cs_reg_name(handle, op->mem.index));
                if (op->mem.disp != 0)
                    printf("\t\t\toperands[%u].mem.disp: 0x%x\n", n, op->mem.disp);
                break;
            case ARM_OP_FP:
                printf("\t\toperands[%u].type: FP = %f\n", n, op->fp);
                break;
            case ARM_OP_CIMM:
                printf("\t\toperands[%u].type: C-IMM = %u\n", n, op->imm);
                break;
            case ARM_OP_SETEND:
                printf("\t\toperands[%u].type: SETEND = %u\n", n, op->setend);
                break;
            case ARM_OP_SYSREG:
                printf("\t\toperands[%u].type: SYSREG = %s\n", n, cs_reg_name(handle, op->reg));
                break;
            default:
                EPAXDie("Invalid ARM instruction type");
            }

            if (op->shift.type != ARM_SFT_INVALID && op->shift.value)
                printf("\t\t\tShift: type = %u, value = %u\n", op->shift.type, op->shift.value);
        }

        if (detail->arm.cc != ARM_CC_INVALID)
            printf("\tCode condition: %u\n", detail->arm.cc);

        if (detail->arm.update_flags)
            printf("\tUpdate-flags: True\n");

        if (detail->arm.writeback)
            printf("\tWrite-back: True\n");
    }

    void CapstoneInstructionV8::print(std::ostream& stream){
        cs_detail* detail = info->detail;
        EPAXOut << HEX(getMemoryAddress()) << ": " << stringRep() << ENDL;

        std::vector<uint64_t> tgts;
        getControlTargets(tgts);
        for (uint32_t i = 0; i < tgts.size(); i++){
            printf("\t--> 0x%lx", tgts[i]);
        }
        printf("\n");

        int n;

        if (detail->groups_count > 0) {
            printf("\tGroups: ");
            for (n = 0; n < detail->groups_count; n++) {
                printf("%s ", cs_group_name(handle, detail->groups[n]));
            }
            printf("\n");
        }
        if (detail->regs_read_count > 0) {
            printf("\tImplicit registers read: ");
            for (n = 0; n < detail->regs_read_count; n++) {
                printf("%s ", cs_reg_name(handle, detail->regs_read[n]));
            }
            printf("\n");
        }
        if (detail->regs_write_count > 0) {
            printf("\tImplicit registers write: ");
            for (n = 0; n < detail->regs_write_count; n++) {
                printf("%s ", cs_reg_name(handle, detail->regs_write[n]));
            }
            printf("\n");
        }
        if (getOpCount())
            printf("\tNumber of operands: %u\n", getOpCount());

        for (n = 0; n < getOpCount(); n++) {
            cs_arm64_op *op = getOperandV8(info, n);
            switch(op->type) {
            case ARM64_OP_INVALID:
                EPAXDie("Invalid ARM instruction type");
            case ARM64_OP_REG:
                printf("\t\toperands[%u].type: REG = %s\n", n, cs_reg_name(handle, op->reg));
                break;
            case ARM64_OP_IMM:
                printf("\t\toperands[%u].type: IMM = 0x%lx\n", n, op->imm);
                break;
            case ARM64_OP_MEM:
                printf("\t\toperands[%u].type: MEM\n", n);
                if (op->mem.base != ARM64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.base: REG = %s\n", n, cs_reg_name(handle, op->mem.base));
                if (op->mem.index != ARM64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.index: REG = %s\n", n, cs_reg_name(handle, op->mem.index));
                if (op->mem.disp != 0)
                    printf("\t\t\toperands[%u].mem.disp: 0x%x\n", n, op->mem.disp);
                break;
            case ARM64_OP_FP:
                printf("\t\toperands[%u].type: FP = %f\n", n, op->fp);
                break;
            case ARM64_OP_CIMM:
                printf("\t\toperands[%u].type: C-IMM = %ld\n", n, op->imm);
                break;
            case ARM64_OP_REG_MRS:
                printf("\t\toperands[%u].type: REG_MRS = (not implemented)\n", n);
                break;
            case ARM64_OP_REG_MSR:
                printf("\t\toperands[%u].type: REG_MSR = (not implemented)\n", n);
                break;
            case ARM64_OP_PSTATE:
                printf("\t\toperands[%u].type: PSTATE = (not implemented)\n", n);
                break;
            case ARM64_OP_SYS:
                printf("\t\toperands[%u].type: SYS = (not implemented)\n", n);
                break;
            case ARM64_OP_PREFETCH:
                printf("\t\toperands[%u].type: PREFETCH = (not implemented)\n", n);
                break;
            case ARM64_OP_BARRIER:
                printf("\t\toperands[%u].type: BARRIER = (not implemented)\n", n);
                break;
            default:
                EPAXDie("Invalid ARM instruction type");
            }

            if (op->vector_index != -1){
                printf("\t\t\tVECT vector_index %d\n", op->vector_index);
            }
            if (op->vas != ARM64_VAS_INVALID){
                printf("\t\t\tVECT vas %d\n", op->vas);
            }
            if (op->vess != ARM64_VESS_INVALID){
                printf("\t\t\tVECT vess %d\n", op->vess);
            }
        }

        if (detail->arm.update_flags)
            printf("\tUpdate-flags: True\n");

        if (detail->arm.writeback)
            printf("\tWrite-back: True\n");
    }

    bool CapstoneInstructionV7::isConditionalBranch(){
        return touchesPC() && getCondition() != PredCondition_AL;
    }
    bool CapstoneInstructionV8::isConditionalBranch(){
        return touchesPC() && getCondition() != PredCondition_AL;
    }

    bool CapstoneInstructionV7::touchesPC(){
        unsigned int id = info->id;
        switch (id){
        case ARM_INS_B:
        case ARM_INS_BL:
        case ARM_INS_BX:
        case ARM_INS_BLX:
        case ARM_INS_BXJ:
        case ARM_INS_CBZ:
        case ARM_INS_CBNZ:
            return true;
        }
        // TODO? check for PC in write list?
        return false;
    }

    bool CapstoneInstructionV7::isReturn(){
        // TODO: SRS is a sort of return
        unsigned int id = info->id;
        switch (id){
        case ARM_INS_RFEDA:
        case ARM_INS_RFEDB:
        case ARM_INS_RFEIA:
        case ARM_INS_RFEIB:
            return true;
        // pop {*, pc} is how return is done in ARMv7, so we scan the register write list to see if PC is written
        case ARM_INS_POP:
            cs_detail* detail = info->detail;
            for (uint32_t i = 0; i < detail->regs_write_count; i++){
                if (detail->regs_write[i] == ARM_REG_PC){
                    return true;
                }
            }
            break;
        };
        return false;
    }

    bool CapstoneInstructionV8::isReturn(){
        unsigned int id = info->id;
        switch (id){
        case ARM64_INS_ERET:
        case ARM64_INS_RET:
            return true;
        };
        return false;
    }

    bool CapstoneInstructionV8::touchesPC(){
        unsigned int id = info->id;
        switch (id){
        case ARM64_INS_B:
        case ARM64_INS_BL:
        case ARM64_INS_BLR:
        case ARM64_INS_BR:
        case ARM64_INS_CBNZ:
        case ARM64_INS_CBZ:
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV7::isUnconditionalBranch(){
        return touchesPC() && (CapstoneToPredConditionV7(info->detail->arm.cc) == PredCondition_AL);
    }

    bool CapstoneInstructionV8::isUnconditionalBranch(){
        return touchesPC() && (CapstoneToPredConditionV8(info->detail->arm64.cc) == PredCondition_AL);
    }

    bool CapstoneInstructionV7::isCall(){
        return (info->id == ARM_INS_BL || info->id == ARM_INS_BLX);
    }

    bool CapstoneInstructionV8::isCall(){
        return (info->id == ARM64_INS_BL || info->id == ARM64_INS_BLR);
    }

    uint64_t CapstoneInstructionV7::getBranchTarget(){
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");

        uint32_t op_cnt = getOpCount();
        EPAXAssert(op_cnt == 1 || op_cnt == 2, "Expected 1 or 2 operands to branch instruction");

        cs_arm_op* op = getOperandV7(info, op_cnt - 1);
        switch (op->type){
        case ARM_OP_IMM:
            return op->imm;
        default:
            return INVALID_ADDRESS;
        }
        return INVALID_ADDRESS;
    }

    uint64_t CapstoneInstructionV8::getBranchTarget(){
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");

        uint32_t op_cnt = getOpCount();
        EPAXAssert(op_cnt == 1 || op_cnt == 2, "Expected 1 or 2 operands to branch instruction");

        cs_arm64_op* op = getOperandV8(info, op_cnt - 1);
        switch (op->type){
        case ARM64_OP_IMM:
            return op->imm;
        default:
            return INVALID_ADDRESS;
        }
        return INVALID_ADDRESS;
    }

    bool CapstoneInstruction::hasFallthrough(){
        if (isReturn()){
            return false;
        }
        if (!isBranch()){
            return true;
        }
        if (isConditionalBranch()){
            return true;
        }
        if (isCall()){
            return true;
        }
        return false;
    }

    uint64_t CapstoneInstruction::fallthroughTarget(){
        EPAXAssert(hasFallthrough(), "Cannot call this on an instruction w/o fallthrough");
        return getMemoryAddress() + getMemorySize();
    }

    uint32_t CapstoneInstruction::getControlTargets(std::vector<uint64_t>& tgts){
        if (hasFallthrough()){
            tgts.push_back(fallthroughTarget());
        }
        if (isBranch()){
            tgts.push_back(getBranchTarget());
        }
        if (!isReturn()){
            EPAXAssert(tgts.size() > 0, "This instruction appears to have no control targets");
        }
        return tgts.size();
    }

    bool CapstoneInstructionV7::isFpop(){

        // is it better just to check all the operand types for FP regs? or do both?
        for (int i = 0; i < info->detail->groups_count; i++){
            uint8_t grp = info->detail->groups[i];
            switch (grp){
            case ARM_GRP_FPARMV8:
            case ARM_GRP_VFP2:
            case ARM_GRP_VFP3:
            case ARM_GRP_VFP4:
            case ARM_GRP_FPVMLX:
            case ARM_GRP_DPVFP:
                return true;
            }
        }
        return false;
    }

    bool CapstoneInstructionV8::isFpop(){
        // is it better just to check all the operand types for FP regs? or do both?
        for (int i = 0; i < info->detail->groups_count; i++){
            uint8_t grp = info->detail->groups[i];
            switch (grp){
            case ARM64_GRP_FPARMV8:
            case ARM64_GRP_NEON:
                return true;
            }
        }
        return false;
    }

    bool CapstoneInstructionV7::isLoad(){

        uint32_t id = getId();
        switch(id){
        case ARM_INS_POP:
        case ARM_INS_VPOP:
        case ARM_INS_LDA:
        case ARM_INS_LDAB:
        case ARM_INS_LDAEX:
        case ARM_INS_LDAEXB:
        case ARM_INS_LDAEXD:
        case ARM_INS_LDAEXH:
        case ARM_INS_LDAH:
        case ARM_INS_LDC2L:
        case ARM_INS_LDC2:
        case ARM_INS_LDCL:
        case ARM_INS_LDC:
        case ARM_INS_LDMDA:
        case ARM_INS_LDMDB:
        case ARM_INS_LDM:
        case ARM_INS_LDMIB:
        case ARM_INS_LDRBT:
        case ARM_INS_LDRB:
        case ARM_INS_LDRD:
        case ARM_INS_LDREX:
        case ARM_INS_LDREXB:
        case ARM_INS_LDREXD:
        case ARM_INS_LDREXH:
        case ARM_INS_LDRH:
        case ARM_INS_LDRHT:
        case ARM_INS_LDRSB:
        case ARM_INS_LDRSBT:
        case ARM_INS_LDRSH:
        case ARM_INS_LDRSHT:
        case ARM_INS_LDRT:
        case ARM_INS_LDR:
            return true;
        }

        return false;
    }

    bool CapstoneInstructionV8::isLoad(){
        uint32_t id = getId();

        switch(id){
        case ARM64_INS_LD1:
        case ARM64_INS_LD1R:
        case ARM64_INS_LD2R:
        case ARM64_INS_LD2:
        case ARM64_INS_LD3R:
        case ARM64_INS_LD3:
        case ARM64_INS_LD4:
        case ARM64_INS_LD4R:
        case ARM64_INS_LDARB:
        case ARM64_INS_LDARH:
        case ARM64_INS_LDAR:
        case ARM64_INS_LDAXP:
        case ARM64_INS_LDAXRB:
        case ARM64_INS_LDAXRH:
        case ARM64_INS_LDAXR:
        case ARM64_INS_LDNP:
        case ARM64_INS_LDP:
        case ARM64_INS_LDPSW:
        case ARM64_INS_LDRB:
        case ARM64_INS_LDR:
        case ARM64_INS_LDRH:
        case ARM64_INS_LDRSB:
        case ARM64_INS_LDRSH:
        case ARM64_INS_LDRSW:
        case ARM64_INS_LDTRB:
        case ARM64_INS_LDTRH:
        case ARM64_INS_LDTRSB:
        case ARM64_INS_LDTRSH:
        case ARM64_INS_LDTRSW:
        case ARM64_INS_LDTR:
        case ARM64_INS_LDURB:
        case ARM64_INS_LDUR:
        case ARM64_INS_LDURH:
        case ARM64_INS_LDURSB:
        case ARM64_INS_LDURSH:
        case ARM64_INS_LDURSW:
        case ARM64_INS_LDXP:
        case ARM64_INS_LDXRB:
        case ARM64_INS_LDXRH:
        case ARM64_INS_LDXR:
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV7::isStore(){
        uint32_t id = getId();

        switch(id){
        case ARM_INS_PUSH:
        case ARM_INS_VPUSH:
        case ARM_INS_STC2L:
        case ARM_INS_STC2:
        case ARM_INS_STCL:
        case ARM_INS_STC:
        case ARM_INS_STL:
        case ARM_INS_STLB:
        case ARM_INS_STLEX:
        case ARM_INS_STLEXB:
        case ARM_INS_STLEXD:
        case ARM_INS_STLEXH:
        case ARM_INS_STLH:
        case ARM_INS_STMDA:
        case ARM_INS_STMDB:
        case ARM_INS_STM:
        case ARM_INS_STMIB:
        case ARM_INS_STRBT:
        case ARM_INS_STRB:
        case ARM_INS_STRD:
        case ARM_INS_STREX:
        case ARM_INS_STREXB:
        case ARM_INS_STREXD:
        case ARM_INS_STREXH:
        case ARM_INS_STRH:
        case ARM_INS_STRHT:
        case ARM_INS_STRT:
        case ARM_INS_STR:
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV8::isStore(){
        uint32_t id = getId();
        switch (id){
	case ARM64_INS_ST1:
	case ARM64_INS_ST2:
	case ARM64_INS_ST3:
	case ARM64_INS_ST4:
	case ARM64_INS_STLRB:
	case ARM64_INS_STLRH:
	case ARM64_INS_STLR:
	case ARM64_INS_STLXP:
	case ARM64_INS_STLXRB:
	case ARM64_INS_STLXRH:
	case ARM64_INS_STLXR:
	case ARM64_INS_STNP:
	case ARM64_INS_STP:
	case ARM64_INS_STRB:
	case ARM64_INS_STR:
	case ARM64_INS_STRH:
	case ARM64_INS_STTRB:
	case ARM64_INS_STTRH:
	case ARM64_INS_STTR:
	case ARM64_INS_STURB:
	case ARM64_INS_STUR:
	case ARM64_INS_STURH:
	case ARM64_INS_STXP:
	case ARM64_INS_STXRB:
	case ARM64_INS_STXRH:
	case ARM64_INS_STXR:
            return true;
        }
        return false;
    }

    uint32_t CapstoneInstructionV7::getSourceRegisterSizeInBits(){
        return 0;
    }


#define CAT_I(a,b) a##b
#define CAT(a,b) CAT_I(a,b)
#define V8_REG_IN_RANGE(__rg, __typ, __min, __max) (__rg >= CAT(ARM64_REG_, CAT(__typ, __min)) && __rg <= CAT(ARM64_REG_, CAT(__typ, __max)))

    uint32_t getRegisterBitsV8(cs_arm64_op* op){
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        uint32_t rg = op->reg;
        uint32_t rgbits = 0;
        if (V8_REG_IN_RANGE(rg, B, 0, 31)){
            rgbits = 8;
        } else if (V8_REG_IN_RANGE(rg, D, 0, 31)){
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, H, 0, 31)){
            rgbits = 16;
        } else if (V8_REG_IN_RANGE(rg, Q, 0, 31)){
            rgbits = 128;
        } else if (V8_REG_IN_RANGE(rg, S, 0, 31)){
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, W, 0, 30)){
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, X, 0, 28)){
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, X, 29, 30)){
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, V, 0, 31)){
            rgbits = 128;
        } else if (rg == ARM64_REG_SP || rg == ARM64_REG_XZR || rg == ARM64_REG_NZCV){
            rgbits = 64;
        } else if (rg == ARM64_REG_WSP || rg == ARM64_REG_WZR){
            rgbits = 32;
        } else {
            EPAXDie("Unexpected register found" << rg);
        }
        return rgbits;
    }

    uint32_t CapstoneInstructionV8::getSourceRegisterSizeInBits(){
        if (getOpCount() > 1){
            cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 1);
            if (op->type == ARM64_OP_REG){
                return getRegisterBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstructionV7::getSourceDatatypeSizeInBits(){
        return 0;
    }


    uint32_t getDatatypeBitsV8(cs_arm64_op* op){
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        if (op->vess != ARM64_VESS_INVALID){
            EPAXAssert(op->vas == ARM64_VAS_INVALID, "Cannot have vas and vess set");
            switch (op->vess){
            case ARM64_VESS_B:
                return 8;
            case ARM64_VESS_H:
                return 16;
            case ARM64_VESS_S:
                return 32;
            case ARM64_VESS_D:
                return 64;
            default:
                EPAXDie("Unknown vector element size specifier used");
            }
        }
        if (op->vas != ARM64_VAS_INVALID){
            EPAXAssert(op->vess == ARM64_VESS_INVALID, "Cannot have vas and vess set");
            switch (op->vas){
            case ARM64_VAS_8B:
            case ARM64_VAS_16B:
                return 8;
            case ARM64_VAS_4H:
            case ARM64_VAS_8H:
                return 16;
            case ARM64_VAS_2S:
            case ARM64_VAS_4S:
                return 32;
            case ARM64_VAS_1D:
            case ARM64_VAS_2D:
                return 64;
            case ARM64_VAS_1Q:
                return 128;
            default:
                EPAXDie("Unknown vector arrangement specifier used");
            }
        }
        return getRegisterBitsV8(op);
    }

    uint32_t CapstoneInstructionV8::getSourceDatatypeSizeInBits(){
        if (getOpCount() > 1){
            cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 1);
            if (op->type == ARM64_OP_REG){
                return getDatatypeBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstruction::getGroupNames(std::vector<std::string>& cls){
        cs_detail* detail = info->detail;
        if (detail->groups_count > 0) {
            for (uint32_t i = 0; i < detail->groups_count; i++) {
                std::string s(cs_group_name(handle, detail->groups[i]));
                cls.push_back(s);
            }
        }
        return cls.size();
    }

} // namespace EPAX

#endif
