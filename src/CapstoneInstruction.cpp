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
#include "BaseClass.hpp"
#include "Instruction.hpp"

#include "CapstoneInstruction.hpp"
#include "Hash.hpp"
#include "InstructionTable.hpp"
#include "InstrumentationPoint.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

extern "C" {
#include "capstone.h"
};

namespace EPAX {

#define CAT_I(a,b) a##b
#define CAT(a,b) CAT_I(a,b)
// Pass aarch64_reg == operand->reg
#define V8_REG_IN_RANGE(__rg, __typ, __min, __max) (__rg >= CAT(AARCH64_REG_, CAT(__typ, __min)) && __rg <= CAT(AARCH64_REG_, CAT(__typ, __max)))
#define V8_REG_IN_RANGE_P(__rg) V8_REG_IN_RANGE(__rg, P, 0, 15)
#define V8_REG_IN_RANGE_Z(__rg) V8_REG_IN_RANGE(__rg, Z, 0, 31)

    /**********************************************************************
     *
     * DetailedInstruction static functions
     *
     *********************************************************************/

    // ORIG-TODO: ACC: Handlers got changed from reference to pointer so that
    // the original instruction can be deleted without having to delete the 
    // handlers (they are shared between original and instrumented)
    void DetailedInstruction::disassemble(rawbyte_t* buf, uint64_t addr, const 
      uint32_t size, std::vector<DetailedInstruction*>& insns, 
      fastmap<uint64_t, uint32_t>::map& insn_map, DisasmMode mode, Function* 
      func, bool isARMv8){

        csh handle = func->getCapstoneHandle();
        size_t count;
        cs_insn* insn;

        EPAXAssert(isARMv8, "Capstone disassembly for ARMv7 is deprecated.");

        count = cs_disasm(handle, (uint8_t*)buf, size, addr, 0, &insn);
        for (uint32_t i = 0; i < count; i++){
            uint64_t iaddr = insn[i].address;
            CapstoneInstructionV8* ins = new CapstoneInstructionV8(&(insn[i]),
              iaddr, &(buf[iaddr - addr]), func, handle);
            EPAXAssert(IS_VALID_PTR(ins), "Instruction should not be null "
              "here");
            // If we hit an undefined instruction, stop disassembly
            if (ins->isUndefined()) {
                delete ins;
                break;
            }
            insns.push_back(ins);
            insn_map[insn[i].address] = insns.size()-1;
        }

        cs_free(insn, count);
    }

    /**********************************************************************
     *
     * CapstoneInstruction
     *
     *********************************************************************/

    cs_aarch64_op* CapstoneInstruction::getOperand(uint32_t num){
        uint32_t op_cnt = info->detail->aarch64.op_count;
        EPAXAssert(op_cnt > num, "Invalid operand selected");
        return &(info->detail->aarch64.operands[num]);
    }

    CapstoneInstruction::CapstoneInstruction(epax_cs_insn* insn, 
      const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
      : DetailedInstruction(a, r, func) {
        EPAXAssert(IS_VALID_PTR(insn), "NULL insn passed to CapstoneInstruction"
          " ctor");
        info = createInfo(insn);
        handle = h;

        EPAXAssert(info->size == 4, "Expecting instruction to be four bytes, "
          << "but it is " << std::dec << info->size);
        setMemorySize(info->size);
        memcpy(instructionBytes, info->bytes, info->size);
    }

    CapstoneInstruction::CapstoneInstruction(const uint64_t a, 
      const rawbyte_t* r, Function* func, size_t h)
        : DetailedInstruction(a, r, func) {
        info = INVALID_PTR;
        handle = h;
    }

    CapstoneInstruction::~CapstoneInstruction(){
        deleteInfo();
    }

    diet_cs_insn* CapstoneInstruction::createInfo(epax_cs_insn* insn) {
        // create and copy insn info
        diet_cs_insn* toRet = new diet_cs_insn;
        memcpy(toRet, insn, sizeof(diet_cs_insn));


        // create and copy detail info
        diet_cs_detail* newDetail = new diet_cs_detail;

        // starting with regs read
        newDetail->regs_read_count = insn->detail->regs_read_count;
        if (newDetail->regs_read_count > 0) {
            newDetail->regs_read = new uint16_t[newDetail->regs_read_count];
            memcpy(newDetail->regs_read, insn->detail->regs_read,
              sizeof(uint16_t)*newDetail->regs_read_count);
        } else {
            newDetail->regs_read = nullptr;
        }

        // then regs write
        newDetail->regs_write_count = insn->detail->regs_write_count;
        if (newDetail->regs_write_count > 0) {
            newDetail->regs_write = new uint16_t[newDetail->regs_write_count];
            memcpy(newDetail->regs_write, insn->detail->regs_write,
              sizeof(uint16_t)*newDetail->regs_write_count);
        } else {
            newDetail->regs_write = nullptr;
        }

        // then groups
        newDetail->groups_count = insn->detail->groups_count;
        if (newDetail->groups_count > 0) {
            newDetail->groups = new uint8_t[newDetail->groups_count];
            memcpy(newDetail->groups, insn->detail->groups,
              sizeof(uint8_t)*newDetail->groups_count);
        } else {
            newDetail->groups = nullptr;
        }

        // then set
        toRet->detail = newDetail;


        // copy aarch64 info
        diet_cs_aarch64* destination = &(newDetail->aarch64);
        memcpy(destination, &(insn->detail->aarch64), sizeof(diet_cs_aarch64));
        if (destination->op_count > 0) {
            destination->operands = new cs_aarch64_op[destination->op_count];
            memcpy(destination->operands, insn->detail->aarch64.operands,
              sizeof(struct cs_aarch64_op)*destination->op_count);
        } else {
            destination->operands = nullptr;
        }

        return toRet;
    }

    void CapstoneInstruction::deleteInfo() {
        if (IS_VALID_PTR(info)) {
            diet_cs_detail* detail = info->detail;
            if (IS_VALID_PTR(detail)) {
                if (IS_VALID_PTR(detail->regs_read)) {
                    delete[] detail->regs_read;
                    detail->regs_read = INVALID_PTR;
                }
                if (IS_VALID_PTR(detail->regs_write)) {
                    delete[] detail->regs_write;
                    detail->regs_write = INVALID_PTR;
                }
                if (IS_VALID_PTR(detail->groups)) {
                    delete[] detail->groups;
                    detail->groups = INVALID_PTR;
                }
                if (IS_VALID_PTR(detail->aarch64.operands)) {
                    delete[] detail->aarch64.operands;
                    detail->aarch64.operands = INVALID_PTR;
                }
                delete detail;
                detail = INVALID_PTR;
            }
            delete info;
            info = INVALID_PTR;
        }
    }

    uint32_t CapstoneInstruction::getId(){
        return info->id;
    }

    // Given a set of bytes, disassemble and replace the instruction
    // info with the new bytes. Can only disassemble and replace one
    // instruction
    void CapstoneInstruction::replaceInstruction(rawbyte_t* insnBuf, const 
      uint32_t size) {
        deleteInfo();

        // Next, disassemble new instruction and set the new instruction 
        // information to this instruction
        csh csHandle = getFunction()->getCapstoneHandle();
        size_t csCount;
        cs_insn* csInsn;

        csCount = cs_disasm(csHandle, (uint8_t*)insnBuf, size,
          getMemoryAddress(), 0, &csInsn);
        EPAXAssert(csCount == 1, "Should only replace one instruction with a"
          " single instruction");
        info = createInfo(csInsn);
        handle = csHandle;
        EPAXAssert(info->size <= 4, "How is instruction more than 4 bytes");
        if (info->size > 0)
            memcpy(instructionBytes, info->bytes, info->size);

        cs_free(csInsn, csCount);
    }

    uint32_t CapstoneInstruction::getGroupNames(std::vector<std::string>& cls) {
        diet_cs_detail* detail = info->detail;
        if (detail->groups_count > 0) {
            for (uint32_t i = 0; i < detail->groups_count; i++) {
                std::string s(cs_group_name(handle, detail->groups[i]));
                cls.push_back(s);
            }
        }
        return cls.size();
    }

    std::string CapstoneInstruction::stringRep() {
        std::string s(info->mnemonic);
        s.append(" ");
        s.append(info->op_str);
        return s;
    }

    /**********************************************************************
     *
     * CapstoneInstructionV8
     *
     *********************************************************************/

    // Protected Functions

    // Get the operand that would represent the memory operand
    // This is not necessarily AARCH64_OP_MEM -- can be of type IMM
    cs_aarch64_op CapstoneInstructionV8::getMemoryOperand() {
        cs_aarch64_op immOp;
        bool foundImmOperand = false;
        uint32_t opCnt = info->detail->aarch64.op_count;
        // Go through and search for a memory operand. Save immediate operand
        // in case we don't find a memory operand
        for (uint32_t opNum = 0; opNum < opCnt; opNum++) {
            cs_aarch64_op* currOp = getOperand(opNum);
            // If this operand is of type mem then return it
            if (currOp->type == AARCH64_OP_MEM)
                return *currOp;

            // If this operand is of type imm, save it in case we need it
            if (currOp->type == AARCH64_OP_IMM) {
                foundImmOperand = true;
                immOp = *currOp;
            }
        }

        // If we didn't return a memory operand, check to see if we have an
        // immediate operand
        if (foundImmOperand)
            return immOp;
        // If we didn't find a memory operand or an immediate, then something
        // went wrong
        EPAXAssert(false, "Could not find a memory operand for instruction "
          "at 0x" << std::hex << getMemoryAddress());
        return immOp; // Should not arrive; placed for compiler
    }

    // Public functions

    CapstoneInstructionV8::CapstoneInstructionV8(epax_cs_insn* insn, 
      const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
      : CapstoneInstruction(insn, a, r, func, h),
        operandIndicesSet(false)
    {
        classification = &(InstructionClassificationTable[
          getEPAXInstruction()]);
        setUseDefRegs(h, insn);
    }

    CapstoneInstructionV8::CapstoneInstructionV8(const uint64_t a, 
      const rawbyte_t* r, Function* func, size_t h)
      : CapstoneInstruction(a, r, func, h),
        operandIndicesSet(false)
    {
        classification = &(InstructionClassificationTable[
          EPAXInstruction_INVALID]);
    }

    PredCondition CapstoneInstructionV8::CapstoneToPredCondition(
      AArch64CC_CondCode ec) {
        PredCondition cond;
#define __cond_case_v8(__cond) case AArch64CC_ ## __cond : cond = PredCondition_ ## __cond; break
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
            case AArch64CC_NV: cond = PredCondition_AL; break;
            // B v B.cond: Capstone seems to differentiate between these
            // two mnemonics by setting B's PredCondition to "INVALID"
            // For EPAX purposes, then, an INVALID pred condition is the
            // the same as always branching.
            case AArch64CC_Invalid: cond = PredCondition_INVALID; break;
        default:
            EPAXDie("Unexpected condition given to conversion method");
        };
        return cond;
    }

    // Only usable by SIMD registers
    int32_t CapstoneInstructionV8::decodeVASNumber(cs_aarch64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == AARCH64_OP_REG, "op must be a register operand");
        EPAXAssert(op->vas != AARCH64LAYOUT_INVALID, "op most have a vector "
          "arrangement specifier");
        if (isIndexedRegister(op))
            return 1;
        // Vector Layout has format: (numElements << 8) | elementSize
        // So, to get numElements, shift the layout 8 bits to the right
        return ((op->vas) >> 8);
    }

// if layout has element size __sz, then return __sz
#define __capstone_vas_has_size(__sz) if ((op->vas & __sz) == __sz) return __sz
    // Only usable by SIMD and SVE registers
    int32_t CapstoneInstructionV8::decodeVASSize(cs_aarch64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == AARCH64_OP_REG || op->type == AARCH64_OP_PRED,
          "op must be a register operand");
        EPAXAssert(op->vas != AARCH64LAYOUT_INVALID, "op most have a vector "
          "arrangement specifier");
        // Vector Layout has format: (numElements << 8) | elementSize
        __capstone_vas_has_size(AARCH64LAYOUT_VL_B);
        __capstone_vas_has_size(AARCH64LAYOUT_VL_H);
        __capstone_vas_has_size(AARCH64LAYOUT_VL_S);
        __capstone_vas_has_size(AARCH64LAYOUT_VL_D);
        __capstone_vas_has_size(AARCH64LAYOUT_VL_Q);
        return -1;
    }

    // Turn a Capstone Register into an EPAX Register
    EPAXRegister CapstoneInstructionV8::getEPAXRegister(aarch64_reg csRegister){
        if (csRegister >= AARCH64_REG_X0 && csRegister <= AARCH64_REG_X28)
            return EPAX_X_REG(csRegister - AARCH64_REG_X0);
        if (csRegister == AARCH64_REG_FP)
            return EPAXRegister_x29;
        if (csRegister == AARCH64_REG_LR)
            return EPAXRegister_x30;
        if (csRegister == AARCH64_REG_SP)
            return EPAXRegister_sp;
        if (csRegister >= AARCH64_REG_W0 && csRegister <= AARCH64_REG_W30)
            return EPAX_W_REG(csRegister - AARCH64_REG_W0);
        if (V8_REG_IN_RANGE_P(csRegister))
            return EPAX_P_REG(csRegister - AARCH64_REG_P0);
        if (V8_REG_IN_RANGE_Z(csRegister))
            return EPAX_Z_REG(csRegister - AARCH64_REG_Z0);
        if (csRegister == AARCH64_REG_WSP)
            return EPAXRegister_wsp;
        if (csRegister == AARCH64_REG_XZR)
            return EPAXRegister_xzr;
        if (csRegister == AARCH64_REG_WZR)
            return EPAXRegister_wzr;
        return EPAXRegister_INVALID;
    }

    // May not be called on SVE (Z) or predicate (P) registers
    uint32_t CapstoneInstructionV8::getLengthOfRegister(cs_aarch64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == AARCH64_OP_REG || op->type == AARCH64_OP_PRED,
          "op must be a register operand");
        uint32_t rg = op->reg;
        uint32_t rgbits = 0;
        if (V8_REG_IN_RANGE(rg, B, 0, 31)) {
            rgbits = 8;
        } else if (V8_REG_IN_RANGE(rg, D, 0, 31)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, H, 0, 31)) {
            rgbits = 16;
        } else if (V8_REG_IN_RANGE(rg, S, 0, 31)) {
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, W, 0, 30)) {
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, X, 0, 28)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, X, 29, 30)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, Q, 0, 31)) {
            rgbits = 128;
        } else if (rg == AARCH64_REG_SP || rg == AARCH64_REG_XZR ||
          rg == AARCH64_REG_NZCV) {
            rgbits = 64;
        } else if (rg == AARCH64_REG_WSP || rg == AARCH64_REG_WZR) {
            rgbits = 32;
        } else {
            EPAXDie("Unexpected register found" << rg);
        }
        return rgbits;
    }

    void CapstoneInstructionV8::getDestinationOperandIndices(std::vector<int>& 
      destIndices) {
        if (!operandIndicesSet)
            setOperandIndices();

        EPAXAssert(destIndices.empty(), "Must pass an empty vector to "
          "getDestinationOperandIndices");
        // Insert the set destination operand indices into the passed vector
        destIndices.insert(destIndices.begin(), dstOperandIndices.begin(),
          dstOperandIndices.end());
    }

    // Should not be used if there is no immediate
    int32_t CapstoneInstructionV8::getImmediate() {
        EPAXAssert(hasImmediate(), "Tried to get the immediate when there "
          "isn't one");

        // Return the first immediate
        for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
            cs_aarch64_op *op = &(info->detail->aarch64.operands[opIdx]);
            if (op->type == AARCH64_OP_IMM) {
                return op->imm;
            }
        }

        ShouldNotArrive;
        return 0;
    }

    void CapstoneInstructionV8::getSourceOperandIndices(std::vector<int>& 
      srcIndices) {
        if (!operandIndicesSet)
            setOperandIndices();

        EPAXAssert(srcIndices.empty(), "Must pass an empty vector to "
          "getSourceOperandIndices");
        // Insert the set source operand indices into the passed vector
        srcIndices.insert(srcIndices.begin(), srcOperandIndices.begin(),
          srcOperandIndices.end());
    }

    // Get operands described by operand type
    void CapstoneInstructionV8::getOperands(EPAXOperands operandType,
      std::vector<cs_aarch64_op*>& operands) {
        // If we are checking the predicate operand
        // NOTE: Need to do this before the call to isPredicated, since that
        // can eventually make its way back here
        if (operandType == EPAXOperands_Predicate) {
            if(classification->canBePredicated !=
              EPAX_PredicatedInstruction_never)
                operands.push_back(getOperand(classification->
                  predicateOperandIndex));
            return;
        }

        bool isPredicatedInsn = isPredicated();
        std::vector<int> operandIndices;
        if (operandType == EPAXOperands_Source ||
            operandType == EPAXOperands_SourceNoPredicate) {
            getSourceOperandIndices(operandIndices);

        } else if (operandType == EPAXOperands_Destination ||
                   operandType == EPAXOperands_DestinationNoPredicate) {
            getDestinationOperandIndices(operandIndices);
        } else if (operandType == EPAXOperands_All) {
            for (auto i = 0; i < getOperandCount(); i++)
                operandIndices.push_back(i);
        } else {
            ShouldNotArrive;
        }
        for (auto itr = operandIndices.begin(); itr !=
          operandIndices.end(); itr++) {
            auto index = (*itr);
            // If this is a predicated instruction and this is the predicate
            // operand, then skip it for the NoPredicate Type
            if (isPredicatedInsn &&
              index == classification->predicateOperandIndex &&
              (operandType == EPAXOperands_SourceNoPredicate ||
              operandType == EPAXOperands_DestinationNoPredicate))
                continue;
            operands.push_back(getOperand(index));
        }
    }

    // Return if this insn has an immediate
    bool CapstoneInstructionV8::hasImmediate() {
        // go through operands and check for an immediate
        for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
            cs_aarch64_op *op = &(info->detail->aarch64.operands[opIdx]);
            if (op->type == AARCH64_OP_IMM)
                return true;
        }

        // If we got this far, then there was no immediate
        return false;
    }

    // Return if this insn has a floating point register in the first operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFirstOperandFPRegister() {
        // If there are no operands, then nope
        if (getOperandCount() < 1)
            return false;

        // The first operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[0]);

        return isFPRegister(op);
    }

    // Return if this insn has an integer register in the first operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFirstOperandIntRegister() {
        // If there are no operands, then nope
        if (getOperandCount() < 1)
            return false;

        // The first operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[0]);

        return isIntRegister(op);
    }

    // Return if this insn has a predicate register in the first operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFirstOperandPredicateRegister() {
        // If there are no operands, then nope
        if (getOperandCount() < 1)
            return false;

        // The first operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[0]);

        // If the first operand is a predicate operand
        if (op->type == AARCH64_OP_PRED)
            return true;

        // Else
        return false;
    }

    // Return if this insn has a V register in the first operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFirstOperandVRegister() {
        // If there are no operands, then nope
        if (getOperandCount() < 1)
            return false;

        // The first operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[0]);

        return isVRegister(op);
    }

    // Return if this insn has a Z register in the first operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFirstOperandZRegister() {
        // If there are no operands, then nope
        if (getOperandCount() < 1)
            return false;

        // The first operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[0]);

        // If the first operand is a register and it is a Z register
        if (op->type == AARCH64_OP_REG && V8_REG_IN_RANGE_Z(op->reg))
            return true;
        // Else
        return false;
    }

    // Return if this insn has a V register in the fourth operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isFourthOperandVRegister() {
        // If there aren't 4 operands, then nope
        if (getOperandCount() < 4)
            return false;

        // The fourth operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[3]);

        return isVRegister(op);
    }

    // Return if the given operand is a floating point register (b, h, s, d, q)
    // Note: Capstone stores V register as B/H/S/D/Q registers
    bool CapstoneInstructionV8::isFPRegister(cs_aarch64_op* operand) {
        // Has to be a register type
        if (operand->type != AARCH64_OP_REG)
            return false;
        // Must have an invalid VAS
        if (operand->vas != AARCH64LAYOUT_INVALID)
            return false;
        // Check for B/H/S/D/Q registers
        if (V8_REG_IN_RANGE(operand->reg, Q, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, D, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, S, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, H, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, B, 0, 31))
            return true;
        return false;
    }

    // Does the given operand have a vector index?
    bool CapstoneInstructionV8::isIndexedRegister(cs_aarch64_op* op) {
        // Capstone sets unindexed registers to -1
        return (op->vector_index != -1);
    }

    // Return if the given operand is a general purpose int register (w, x)
    bool CapstoneInstructionV8::isIntRegister(cs_aarch64_op* operand) {
        // Has to be a register type
        if (operand->type != AARCH64_OP_REG)
            return false;
        // Must have an invalid VAS
        if (operand->vas != AARCH64LAYOUT_INVALID)
            return false;
        // Check for W/X registers
        if (V8_REG_IN_RANGE(operand->reg, W, 0, 30))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, X, 0, 28))
            return true;
        switch (operand->reg) {
            case AARCH64_REG_SP:
            case AARCH64_REG_XZR:
            case AARCH64_REG_NZCV:
            case AARCH64_REG_WSP:
            case AARCH64_REG_WZR:
            case AARCH64_REG_FP:
            case AARCH64_REG_LR:
                return true;
                break;
        }
        return false;
    }

    // Return if this insn uses post-index addressing
    bool CapstoneInstructionV8::isPostIndexed() {
        return info->detail->aarch64.post_index;
    }

    // Return if this insn has a floating point register in the 2nd operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isSecondOperandFPRegister() {
        // If there aren't at least 2 operands, then nope
        if (getOperandCount() < 2)
            return false;

        // The second operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[1]);

        return isFPRegister(op);
    }

    // Return if this insn has an integer register in the 2nd operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isSecondOperandIntRegister() {
        // If there aren't at least 2 operands, then nope
        if (getOperandCount() < 2)
            return false;

        // The second operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[1]);

        return isIntRegister(op);
    }

    // Return if this insn has a V register in the second operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isSecondOperandVRegister() {
        // If there aren't 2 operands, then nope
        if (getOperandCount() < 2)
            return false;

        // The second operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[1]);

        return isVRegister(op);
    }

    // Return if this insn has a predicate register in the third operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isThirdOperandPredicateRegister() {
        // If there aren't 3 operands, then nope
        if (getOperandCount() < 3)
            return false;

        // The third operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[2]);

        // If the third operand is a predicate operand
        if (op->type == AARCH64_OP_PRED)
            return true;

        // Else
        return false;
    }

    // Return if this insn has a V register in the third operand
    // Mostly to be used for determining classification
    bool CapstoneInstructionV8::isThirdOperandVRegister() {
        // If there aren't 3 operands, then nope
        if (getOperandCount() < 3)
            return false;

        // The third operand
        cs_aarch64_op *op = &(info->detail->aarch64.operands[2]);

        return isVRegister(op);
    }

    // Is this a defined instruction?
    bool CapstoneInstructionV8::isUndefined() {
        return (info->id == AARCH64_INS_UDF);
    }

    // Return if the given operand is a SIMD (V) register
    // Note: Capstone stores these as B/H/S/D/Q registers
    bool CapstoneInstructionV8::isVRegister(cs_aarch64_op* operand) {
        // Has to be a register type
        if (operand->type != AARCH64_OP_REG)
            return false;
        // Can't have an invalid VAS
        if (operand->vas == AARCH64LAYOUT_INVALID)
            return false;
        // Check for B/H/S/D/Q registers
        if (V8_REG_IN_RANGE(operand->reg, Q, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, D, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, S, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, H, 0, 31))
            return true;
        if (V8_REG_IN_RANGE(operand->reg, B, 0, 31))
            return true;
        return false;
    }

    // Replace the operand in op_str with the given immediate
    void CapstoneInstructionV8::replaceImmediateInOpStr(cs_aarch64_op*
      opToReplace, uint64_t replacement) {
        EPAXAssert(opToReplace->type == AARCH64_OP_IMM,
          "replaceImmediateInOpStr only replaces immediates");
        // Create a string from op_str
        std::string operandString(info->op_str);

        // Create strings of the immediates
        std::stringstream oldTarget;
        oldTarget << std::hex << opToReplace->imm;
        std::stringstream newTarget;
        newTarget << std::hex << replacement;

        // Find the first occurence of the oldTarget. Replace that string 
        // with the newTarget
        operandString.replace(operandString.find(oldTarget.str()),
          (oldTarget.str()).size(), newTarget.str());

        // Overwrite the old string with the new operand string
        strncpy(info->op_str, operandString.c_str(), operandString.length());
        info->op_str[operandString.length()] = '\0';
    }

    // Should not be used if there is no immediate
    void CapstoneInstructionV8::setImmediate(int32_t imm) {
        EPAXAssert(hasImmediate(), "Tried to get the immediate when there "
          "isn't one");

        // Replace the first immediate
        for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
            cs_aarch64_op *op = &(info->detail->aarch64.operands[opIdx]);
            if (op->type == AARCH64_OP_IMM) {
                op->imm = imm;
                return;
            }
        }

        ShouldNotArrive;
    }

    // Operands are analyzed frequently, especially during static analysis
    // Let's just store the indices for the destination and source operands
    // to save some time
    void CapstoneInstructionV8::setOperandIndices() {
        // If we already set these, done
        if (operandIndicesSet)
            return;
        // If we haven't, then we're about to set them so set the bool to true
        operandIndicesSet = true;

        uint32_t numOperands = getOperandCount();

        // If this doesn't have operands, then there is nothing to set.
        // Just return
        if (numOperands <= 0)
            return;

        // If this is a store, then the destination operands are those after
        // the ones stored from and the source operands are the registers
        // stored from
        if (isStore()) {
            EPAXAssert(classification->numOperandsStoredFrom > 0, "Stores "
              "should have the number of operands stored from");
            for (auto i = 0; i < classification->numOperandsStoredFrom; i++)
                srcOperandIndices.push_back(i);
            for (auto i = classification->numOperandsStoredFrom; i <
              numOperands; i++)
                dstOperandIndices.push_back(i);
            return;
        }

        // If this isn't a store, then the destination operands are the
        // first one, or the number of elements loaded to (if it is a load)
        // and the source operands begin after the destination operand(s).
        uint32_t numDestinations = isLoad() ?
          classification->numOperandsLoadedTo : 1;
        for (auto i = 0; i < numDestinations; i++)
            dstOperandIndices.push_back(i);
        for (auto i = numDestinations; i < numOperands; i++)
            srcOperandIndices.push_back(i);
    }

    // Called during construction, since it uses cs_regs_access
    void CapstoneInstructionV8::setUseDefRegs(csh csHandle, epax_cs_insn*
      info) {
        cs_regs regsRead, regsWrite;
        uint8_t readCount, writeCount;
        std::set<aarch64_reg> usedCSRegs;
        std::set<aarch64_reg> defdCSRegs;

        EPAXAssert(!useDefRegsSet, "Used/Defs registers were already set!");

        // Set the bool so that we only set these once per insn
        useDefRegsSet = true;
        if (cs_regs_access(csHandle, info, regsRead, &readCount, regsWrite,
          &writeCount) == 0) {
            for (auto i = 0; i < readCount; i++)
                usedCSRegs.insert((aarch64_reg)regsRead[i]);
            for (auto i = 0; i < writeCount; i++)
                defdCSRegs.insert((aarch64_reg)regsWrite[i]);
        }

        // Function calls are a special case. They *could* indirectly use any
        // register. So mark them all used
        bool leavesFunction = true;
        if (isBranch()) {
            uint64_t target = getBranchTarget();
            // If there is a target, then check if its within range
            if (target != INVALID_ADDRESS) {
                if (getFunction()->inRange(target))
                    leavesFunction = false;
            }
        } else // not a branch
            leavesFunction = false;
        if (leavesFunction) {
            for (auto i = 0; i <= 28; i ++) {
                aarch64_reg r = (aarch64_reg)(AARCH64_REG_X0 + i);
                usedCSRegs.insert(r);
            }
            usedCSRegs.insert(AARCH64_REG_FP); // x29
            usedCSRegs.insert(AARCH64_REG_LR); // x30
        }

        for (auto itr = usedCSRegs.begin(); itr != usedCSRegs.end(); itr++)
            usedRegs.insert(getEPAXRegister(*itr));
        for (auto itr = defdCSRegs.begin(); itr != defdCSRegs.end(); itr++)
            defdRegs.insert(getEPAXRegister(*itr));
    }

    // getEPAXInstruction() -- auto-generated in CapstoneClassification

    uint32_t CapstoneInstructionV8::getOperandCount() {
        return uint32_t(info->detail->aarch64.op_count);
    }

    void CapstoneInstructionV8::printOperandTypes() {
        EPAXOut("    Op Immediates: ");
        for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
            if (info->detail->aarch64.operands[opIdx].type ==
              AARCH64_OP_IMM) {
                EPAXOut("    "  << info->detail->aarch64.operands[opIdx].imm);
            }
        }
        return;
    }

    void CapstoneInstructionV8::print(std::ostream& stream) {
        diet_cs_detail* detail = info->detail;
        EPAXOut(HEX(getMemoryAddress()) << ": " << stringRep());

        std::vector<uint64_t> tgts;
        getControlTargets(tgts);
        for (uint32_t i = 0; i < tgts.size(); i++) {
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
        if (getOperandCount())
            printf("\tNumber of operands: %u\n", getOperandCount());

        for (n = 0; n < getOperandCount(); n++) {
            cs_aarch64_op *op = getOperand(n);
            switch(op->type) {
            case AARCH64_OP_INVALID:
                EPAXDie("Invalid ARM instruction type");
            case AARCH64_OP_REG:
                printf("\t\toperands[%u].type: REG = %s\n", n, 
                  cs_reg_name(handle, op->reg));
                break;
            case AARCH64_OP_IMM:
                printf("\t\toperands[%u].type: IMM = 0x%lx\n", n, op->imm);
                break;
            case AARCH64_OP_MEM:
                printf("\t\toperands[%u].type: MEM\n", n);
                if (op->mem.base != AARCH64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.base: REG = %s\n", n, 
                      cs_reg_name(handle, op->mem.base));
                if (op->mem.index != AARCH64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.index: REG = %s\n", n, 
                      cs_reg_name(handle, op->mem.index));
                if (op->mem.disp != 0)
                    printf("\t\t\toperands[%u].mem.disp: 0x%x\n", n,
                      op->mem.disp);
                break;
            case AARCH64_OP_FP:
                printf("\t\toperands[%u].type: FP = %f\n", n, op->fp);
                break;
            case AARCH64_OP_CIMM:
                printf("\t\toperands[%u].type: C-IMM = %ld\n", n, op->imm);
                break;
            case AARCH64_OP_REG_MRS:
                printf("\t\toperands[%u].type: REG_MRS = (not implemented)\n",
                  n);
                break;
            case AARCH64_OP_REG_MSR:
                printf("\t\toperands[%u].type: REG_MSR = (not implemented)\n",
                  n);
                break;
            default:
                EPAXDie("Invalid ARM instruction type");
            }

            if (op->vector_index != -1) {
                printf("\t\t\tVECT vector_index %d\n", op->vector_index);
            }
            if (op->vas != AARCH64LAYOUT_INVALID) {
                printf("\t\t\tVECT vas %d\n", op->vas);
            }
        }

        if (detail->aarch64.update_flags)
            printf("\tUpdate-flags: True\n");
    }

    uint64_t CapstoneInstructionV8::getBranchTarget(){
        // TODO: Handle addresses from registers
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");

        uint32_t op_cnt = getOperandCount();
        if (!isReturn()) {
            // If the branch is a return, it may not have an operand. If it is
            // absent, the default is register X30.
            // This function currently doesn't handle register addresses. Until
            // then, we return an INVALID address for returns.
            EPAXAssert(op_cnt == 1 || op_cnt == 2 || op_cnt == 3, "Expected 1 "
            "2, or 3 operands to branch instruction");
  
            cs_aarch64_op* op = getOperand(op_cnt - 1);
            switch (op->type) {
            case AARCH64_OP_IMM:
                return op->imm;
            default:
                return INVALID_ADDRESS;
            }
        }
        return INVALID_ADDRESS;
    }

    // Sets a branch target, with the assumption that the last 
    // operand is the target
    void CapstoneInstructionV8::setBranchTarget(uint64_t t){
        // TODO: Handle addresses from registers
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");
        // Unsure how to handle returns. Warn the user for now. 
        if (isReturn()) {
            EPAXWarn("Attempting to set the target of a return to " << 
              HEX(t) << ". Not sure what to do with that. Skipping.");
            return;
        }

        uint32_t op_cnt = getOperandCount();
        EPAXAssert(op_cnt == 1 || op_cnt == 2 || op_cnt == 3, "Expected 1"
          " 2, or 3 operands to branch instruction");
  
        cs_aarch64_op* op = getOperand(op_cnt - 1);
        switch (op->type) {
        case AARCH64_OP_IMM:
            // need to replace op_str for branches that don't use relative
            // offset
            if (!generatesPCRelativeOffset())
                replaceImmediateInOpStr(op, t);
            op->imm = t;
            break;
        }
    }

    DetailedInstruction* CapstoneInstructionV8::createInstrumentedInstruction(
      Function* newFunction) {

        // This is the original instruction. Create a pointer to an
        // instrumentedInstruction and return it
        // There are a lot of details in the cs_aarch64 struct
        // (now diet_cs_aarch64) (and in particular the cs_aarch64_op struct),
        // so we will just have our new InstrumentedInstruction point to the
        // original diet_cs_aarch64 since
        // we don't modify it and only use it for reference and gathering 
        // important information.
        //
        // To do this, we'll grab the original function, verify we are grabbing
        // the correct handler, and iteratively search via original address
        EPAXAssert(isArmV8(), "Trying to create InstrumentedCapstone"
          "InstructionV8, but the original instruction is not ARMv8");

        csh csHandle = getFunction()->getCapstoneHandle();

        uint64_t origInsnAddr = getMemoryAddress();
        EPAXAssert(origInsnAddr != 0x0, "Trying to find an instruction with an"
          << " original address of 0x0, might want to look into this" << ENDL);
        diet_cs_insn* oldDiet = this->info;
        InstrumentedCapstoneInstructionV8* newInsn = 
          new InstrumentedCapstoneInstructionV8(oldDiet->address,
          instructionBytes, newFunction, csHandle, this);
        EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
          "here");

        // Copy over liveness analysis
        // true means copy dead in registers
        // false means copy dead out registers
        newInsn->copyDeadRegs(deadInRegs, true);
        newInsn->copyDeadRegs(deadOutRegs, false);

        return newInsn;
    }

    // Wedge the instruction by the given amount
    void CapstoneInstructionV8::wedge(int64_t wedgeSize) {
        // Wedge the internal Instruction object
        wedgeMemoryAddress(wedgeSize);

        // If the instruction is a branch, update the address it branches to
        if (isBranch()) {
            if (getBranchTarget() != INVALID_ADDRESS)
                setBranchTarget(getBranchTarget() + wedgeSize);
        }

        // If the instruction is an ADRP instruction, update the address it
        // loads
        if (isADRP())
            setImmediate(getImmediate() + wedgeSize);
    }

    // Returns if this instruction has any registers operands in the given
    // operand type
    bool CapstoneInstructionV8::doCheckForAnyRegister(EPAXOperands
      operandType) {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_aarch64_op* operand = (*itr);
            // Registers after memory operands are for memory indexing
            // Ignore them
            if (operand->type == AARCH64_OP_MEM)
                return false;
            if (operand->type == AARCH64_OP_REG)
                return true;
            if (operand->type == AARCH64_OP_PRED)
                return true;
        }
        return false;
    }

    // Returns if this instruction has any immediate operands in the given
    // operand type
    bool CapstoneInstructionV8::doCheckForImmediate(EPAXOperands operandType) {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for immediate
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_aarch64_op* operand = (*itr);
            if (operand->type == AARCH64_OP_IMM)
                return true;
        }
        return false;
    }

    // Returns if this instruction has any P registers in the given operand type
    bool CapstoneInstructionV8::doCheckForPredicateRegister(EPAXOperands
      operandType) {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for P registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_aarch64_op* operand = (*itr);
            if (operand->type == AARCH64_OP_PRED)
                return true;
        }
        return false;
    }

    // Returns if this instruction has any V registers in the given operand type
    bool CapstoneInstructionV8::doCheckForVRegister(EPAXOperands operandType) {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for V registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_aarch64_op* operand = (*itr);
            if (isVRegister(operand))
                return true;
        }
        return false;
    }

    // Returns if this instruction has any Z registers in the given operand type
    bool CapstoneInstructionV8::doCheckForZRegister(EPAXOperands operandType) {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for Z registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_aarch64_op* operand = (*itr);
            if (operand->type == AARCH64_OP_REG &&
              V8_REG_IN_RANGE_Z(operand->reg))
                return true;
        }
        return false;
    }

    PredCondition CapstoneInstructionV8::getCondition() {
        return CapstoneToPredCondition(info->detail->aarch64.cc);
    }

    // Grabs the appropriate capstone operand and converts it to an
    // EPAXRegister. Returns invalid if the instruction is not predicated
    EPAXRegister CapstoneInstructionV8::getPredicateRegister() {
        // Get the operands to check
        std::vector<cs_aarch64_op*> operandsToCheck;
        getOperands(EPAXOperands_Predicate, operandsToCheck);

        // There should be 1 or zero predicate operands
        EPAXAssert(operandsToCheck.size() <= 1, "Found too many predicate "
          "registers!");

        // If there was a returned operand, verify that it is predicate like
        if (operandsToCheck.size() == 1) {
            cs_aarch64_op* operand = operandsToCheck[0];
            if (operand->type == AARCH64_OP_PRED)
                return getEPAXRegister(operand->reg);
        }

        // Otherwise, return invalid
        return EPAXRegister_INVALID;
    }

    // The passed address is the one you want to offset from
    std::string CapstoneInstructionV8::stringForAssembly(uint64_t addr) {
        if (generatesPCRelativeOffset()) {
            csh csHandle = getFunction()->getCapstoneHandle();
            std::stringstream stream;
            stream << info->mnemonic << " ";
            // add ops until we hit the immediate
            for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
                cs_aarch64_op *op = &(info->detail->aarch64.operands[opIdx]);
                int64_t newImm = 0;
                int64_t pageStart = 0;
                switch(op->type) {
                    case AARCH64_OP_PRED:
                    case AARCH64_OP_REG:
                        stream << cs_reg_name(csHandle, op->reg);
                        break;
                    // For some insn (e.g. tbz) there are multiple imms
                    // I think we only care about the last
                    case AARCH64_OP_IMM:
                        if (opIdx < (getOperandCount() - 1)) {
                            newImm = (op->imm);
                        } else if (isOffsetFromPage()) {
                            pageStart = addr >> 12;
                            pageStart = pageStart << 12;
                            newImm = (op->imm) - pageStart;
                        } else {
                            newImm = (op->imm) - addr;
                        }
                        stream << HEX(newImm);
                        break;
                    default:
                        ShouldNotArrive;
                }
                if (opIdx < (getOperandCount() - 1)) {
                    stream << ", ";
                }
            }
            return stream.str();
        } else {
            return stringRep();
        }
    }

    // Returns -1 if there is an error
    // Cannot be used on SVE or predicate registers
    int32_t CapstoneInstructionV8::getRegisterLengthInBits(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        // TODO: Can we get rid of these checks?
        switch (operandType) {
            case EPAXOperands_Source:
            case EPAXOperands_SourceNoPredicate:
                if (isInputNumberOfElementsScalable()) return -1;
                break;
            case EPAXOperands_Destination:
            case EPAXOperands_DestinationNoPredicate:
                if (isResultNumberOfElementsScalable()) return -1;
                break;
            case EPAXOperands_Predicate:
                return -1;
                break;
        }

        // Get the operands based on the type
        std::vector<cs_aarch64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return -1;

        // If still here, get the register length for the first register operand
        // Note: Annoyingly, there are some instructions that have register
        // operands of different sizes (e.g., add x0, x0, w1, sxtw #2)
        // It is probably safe to assume that the first register we encounter
        // is the appropriate size.
        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_aarch64_op* operand = (*itr); 
            if (operand->type == AARCH64_OP_REG ||
              operand->type ==AARCH64_OP_PRED) {
                uint32_t newLength = getLengthOfRegister(operand);
                return newLength;
            }
        }

        return -1;
    }

    // Returns EPAXNumElements_INVALID if there is an error
    // Should only be used on V registers
    EPAXNumElements CapstoneInstructionV8::getNumberOfSIMDElements(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return EPAXNumElements_INVALID;
        }

        // Get the operands based on the type
        std::vector<cs_aarch64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return EPAXNumElements_INVALID;

        // If still here, get the element number for all V registers
        // Check it against all other V register operands to make sure that it
        // is the correct number
        EPAXNumElements numElements = EPAXNumElements_INVALID;
        bool numIsSet = false;

        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_aarch64_op* operand = (*itr);
            if (isVRegister(operand)) {
                int32_t decoded = decodeVASNumber(operand);
                EPAXAssert(decoded > 0, "There was an error decoding a VAS");
                EPAXNumElements newNum = getEPAXNumElements(decoded, false);
                // Most instructions should have the same number of elements
                // through all the same operand type
                // An exception to this rule are ones that access a vector
                // index, in which case the non-indexed # should be the number
                // of SIMD elements
                if (numIsSet) {
                    // Different element nums are sometimes okay (e.g., SADDW2)
                    if (!isIndexedRegister(operand) && (newNum != numElements))
                        EPAXWarn("Found an operands with different number of "
                          << "SIMD elements, " << DEC(newNum) << " and " <<
                          DEC(numElements) << ". Defaulting to " <<
                          DEC(numElements) << ".");
                } else {
                    numElements = newNum;
                    numIsSet = true;
                }
            }
        }

        EPAXAssert(numIsSet, "# of SIMD elements never set!");
        EPAXAssert(numElements != EPAXNumElements_INVALID, "# of SIMD elements "
          "was set to INVALID");
        return numElements;
    }

    // Returns -1 if there is an error
    // Should only be used on V registers
    int32_t CapstoneInstructionV8::getSIMDElementSizeInBits(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return -1;
        }

        // Get the operands based on the type
        std::vector<cs_aarch64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return -1;

        // If still here, get the element size for all V registers
        // Check it against all other V register operands to make sure that it
        // is the correct size
        uint32_t elementSize = 0;
        bool sizeIsSet = false;

        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_aarch64_op* operand = (*itr);
            if (isVRegister(operand)) {
                int32_t newSize = decodeVASSize(operand);
                EPAXAssert(newSize > 0, "There was an error decoding a VAS");
                if (sizeIsSet) {
                    // Different element sizes are sometimes okay (e.g., SADDW)
                    if (newSize != elementSize)
                        EPAXWarn("Found operands with different SIMD sizes, "
                          << DEC(newSize) << " and " << elementSize << ". "
                          "Defaulting to " << elementSize << ".");
                } else {
                    elementSize = newSize;
                    sizeIsSet = true;
                }
            }
        }

        EPAXAssert(sizeIsSet, "SIMD size never set!");
        EPAXAssert(elementSize > 0, "SIMD size was set to 0");
        return elementSize;
    }

    // Returns -1 if there is an error
    // Should only be used on Z or P registers
    int32_t CapstoneInstructionV8::getSVEElementSizeInBits(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return -1;
        }

        // Get the operands based on the type
        std::vector<cs_aarch64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return -1;

        // If still here, get the element size for all Z or P registers
        // Check it against all other Z/P register operands to make sure that it
        // is the correct size
        uint32_t elementSize = 0;
        bool sizeIsSet = false;

        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_aarch64_op* operand = (*itr);
            if ((operand->type == AARCH64_OP_REG ||
              operand->type == AARCH64_OP_PRED) &&
              (V8_REG_IN_RANGE_Z(operand->reg) ||
              V8_REG_IN_RANGE_P(operand->reg))) {
                int32_t newSize = 0;
                // Decode the VAS
                if (operand->vas != AARCH64LAYOUT_INVALID)
                    newSize = decodeVASSize(operand);
                // If the VAS is invalid, see if there is other information to
                // help determine operand size (STATIC-TODO: Is this the right
                // place for this code?)
                else {
                    if (isLoad() && hasFixedElementSize())
                        newSize = getFixedElementSize();
                    else if (isStore() && hasMemoryElementSize())
                        newSize = getMemoryElementSize();
                }
                EPAXAssert(newSize > 0, "There was an error decoding a VAS");
                if (sizeIsSet) {
                    if (newSize != elementSize)
                        EPAXWarn("Found operands with different SVE sizes, " << 
                          DEC(newSize) << " and " << elementSize << ". "
                          "Defaulting to " << elementSize << ".");
                } else {
                    elementSize = newSize;
                    sizeIsSet = true;
                }
            }
        }

        EPAXAssert(sizeIsSet, "SVE size never set!");
        EPAXAssert(elementSize > 0, "SVE size was set to 0");
        return elementSize;
    }

    // Returns true iff there are Z or V registers AND they are indexed
    bool CapstoneInstructionV8::registersAreIndexed(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return false;
        }

        // Get the operands based on the type
        std::vector<cs_aarch64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return false;

        // If still here, check for V and Z registers
        // If there are any that are not indexed, return false
        bool foundVectorRegister = false;
        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_aarch64_op* operand = (*itr);
            // If this is a Z or V register
            if (operand->type == AARCH64_OP_REG && (V8_REG_IN_RANGE_Z(
              operand->reg) || isVRegister(operand))) {
                foundVectorRegister = true;
                if (!isIndexedRegister(operand))
                    return false;
            }
        }

        // If we encountered V or Z registers and made it here, then they
        // must have been indexed
        if (foundVectorRegister)
            return true;

        // If we are still in this function, we must not have found a V or Z
        // register, so there are no indexed registers.
        return false;
    }

    // Check if the memory operand for the current instruction does an extension
    bool CapstoneInstructionV8::doesMemOperandExtend() {
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == AARCH64_OP_MEM, "Trying to see if an operand "
          "extends that is not of type AARCH64_OP_MEM");
        if (memOp.ext != AARCH64_EXT_INVALID) {
            return true;
        } else {
            return false;
        }
    }

    // Note: this covers all types of shifts, not just the more common LSL
    bool CapstoneInstructionV8::doesMemOperandShift() {
        cs_aarch64_op memOp = getMemoryOperand();
        if (memOp.shift.type == AARCH64_SFT_INVALID) {
            return false;
        } else {
            return true;
        }
    }

    // There are a few different ways to combine registers to get different
    // number of addresses and this function returns an enum telling you
    // what registers to use and how to use them. Please refer to 
    // EPAXCOmmonInternal.hpp for examples of each mode
    EPAXAddressingMode CapstoneInstructionV8::getAddressingMode() {
        // This returns the capstone operand that has the info we need to look
        // into
        cs_aarch64_op memOp = getMemoryOperand();

        // Two new op types in Capstone. It doesn't seem like they get used,
        // but going to put a couple assertions to make sure we update
        // addressing modes if they appear
        EPAXAssert(memOp.type != AARCH64_OP_MEM_REG, "Found an instruction "
          "that is of type OP_MEM_REG. What does this mean?");
        EPAXAssert(memOp.type != AARCH64_OP_MEM_IMM, "Found an instruction "
          "that is of type OP_MEM_REG. What does this mean?");
        
        // first case is very straight forward, if the type is immediate than
        // we are loading an immediate
        if (memOp.type == AARCH64_OP_IMM) {
            return EPAXAddressingMode_Imm;
        }
        // If it is not an immediate the type must be then a memory operand
        EPAXAssert(memOp.type == AARCH64_OP_MEM, "Attempting to get addressing "
          "Mode from an operand that is not of type AARCH64_OP_MEM");
        // All memory operands have a base register and we can narrow it down
        // a little bit from here
        EPAXRegister baseReg = getEPAXRegister(memOp.mem.base);

        // If not an SVE op, then there are three addressing modes: Immediate
        // (already checked for), base, and base + index.
        if (!isScalableMemop()) {
            // Check that the base is register is an X or SP reg
            EPAXAssert(IS_X_OR_SP_REG(baseReg), "Found a non-sve operation, "
              "but the base register is not an X or SP reg");
            // No index register means just base
            if (memOp.mem.index == AARCH64_REG_INVALID)
                return EPAXAddressingMode_Base;
            // Otherwise, it must be base + index
            return EPAXAddressingMode_Base_Plus_Index;
        }

        // Last are the sve addressing modes
        // if the base register is a z register then it has to be vector plus 
        // immediate
        if (IS_Z_REG(baseReg))
            return EPAXAddressingMode_SVE_Vector_Plus_Imm;

        // Check that the base is register is an X or SP reg
        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Found an sve operation that was "
          "not vector + imm, but the base register is not an X or SP reg");

        // If there is no index, then it must be Scalar + immediate
        if (memOp.mem.index == AARCH64_REG_INVALID)
            return EPAXAddressingMode_SVE_Scalar_Plus_Imm;

        // If the index is a Z register, it must be scalar + vector
        EPAXRegister indexReg = getEPAXRegister(memOp.mem.index);
        if (IS_Z_REG(indexReg))
            return EPAXAddressingMode_SVE_Scalar_Plus_Vector;

        // If the index is an X register, it must be Scalar + Scalar
        if (IS_X_REG(indexReg))
            return EPAXAddressingMode_SVE_Scalar_Plus_Scalar;

        // Did not recognize the addressing mode so return INVALID
        return EPAXAddressingMode_INVALID;
    }

    // Return the base register from the memory operand for a given memory 
    // instruction -- This MUST be an instruction with a base register.
    EPAXRegister CapstoneInstructionV8::getMemBaseRegister() {
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == AARCH64_OP_MEM, "Attempting to get base "
          "register from operand that is not of type AARCH64_OP_MEM");
        EPAXRegister convert = getEPAXRegister(memOp.mem.base);
        // The base should be an X register, SP, or a Z register
        // TODO: For SVE scatter/gather vector + immediate instructions, we
        // believe that the z register should be stored as a base. But, we have
        // not encountered this insn type yet, so we have not verified it.
        EPAXAssert(IS_X_OR_SP_REG(convert) || IS_Z_REG(convert), "Base reg "
          "should be an X, SP, or Z register");
        return convert;
    }

    // get the index register from the memory operand of an instruction
    EPAXRegister CapstoneInstructionV8::getMemIndexRegister() {
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == AARCH64_OP_MEM, "Attempting to get index "
          "from an operand that is not of type AARCH64_OP_MEM");
        EPAXRegister convert = getEPAXRegister(memOp.mem.index);
        if (convert == EPAXRegister_INVALID)
            fprintf(stderr, "ACC: Problem insn at %#lx\n", getMemoryAddress());
        EPAXAssert(convert != EPAXRegister_INVALID, "Issue while converting "
          "and grabbing index register\n");
        return convert;
    }

    // Returns the displacement, which can be 0
    int64_t CapstoneInstructionV8::getMemOperandDisplacement() {
        // Capstone now includes the post-index immediate as the dispacement
        // in the memory operand. This function is currently only used for two
        // reasons:
        //    ElfBinary -- detecting the immediate in a regularly indexed ldr
        //                 insn in the PLT section
        //    Address Stream Instrumentation
        //              -- calculating the address that is accessed be a
        //                 memory operation
        // In the first case, post-indexing is not relevant. In the second,
        // we don't want to include the post-index displacement since that
        // will get added AFTER the memory access. Thus, if this is a post-
        // indexed instruction, then return 0
        if (isPostIndexed())
            return 0;
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == AARCH64_OP_MEM, "getMemOperandDisplacement "
          "should only be used on memory operands. Perhaps you want "
          "getMemOperandImmediate?");
        if (memOp.type == AARCH64_OP_MEM) {
            return memOp.mem.disp;
        } else {
            return 0;
        }
    }

    // two types of extensions, signed and unsigned.
    // unsigned means bring a smaller bit sized element to a bigger one,
    // making the higher order bits all 0's
    // signed means we need to check the current most significant bit
    // and make all the higher order bits the same as that. While there is 
    // an extension from 64 bits, since we are only extending to 64 bits, those
    // extensions don't really do anything
    std::string CapstoneInstructionV8::getMemOperandExtendString() {
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == AARCH64_OP_MEM, "Trying to see if an operand "
          "extends that is not of type AARCH64_OP_MEM");
        switch (memOp.ext) {
            // unsigned extend 8 bits to 64 bits
            case AARCH64_EXT_UXTB:
                return "uxtb";
                break;
            // unsigned extend 16 bits to 64 bits
            case AARCH64_EXT_UXTH:
                return "uxth";
                break;
            // unsigned extend 32 bits to 64 bits
            case AARCH64_EXT_UXTW:
                return "uxtw";
                break;
            // unsigned extend 64 bits to 64 bits, doesn't do anything 
            case AARCH64_EXT_UXTX:
                return "uxtx";
                break;
            // signed extend 8 bits to 64 bits
            case AARCH64_EXT_SXTB:
                return "sxtb";
                break;
            // signed extend 16 bits to 64 bits
            case AARCH64_EXT_SXTH:
                return "sxth";
                break;
            // signed extend 32 bits to 64 bits
            case AARCH64_EXT_SXTW:
                return "sxtw";
                break;
            // signed extend 64 bits to 64 bits, doesn't do anything
            case AARCH64_EXT_SXTX:
                return "sxtx";
                break;
            default:
              EPAXAssert(false, "Unimplemented extension type");
        }
        return "";
    }

    // Returns the immediate, which can be 0
    // This should only be used to get immediates (like a label). If you
    // need an offset from a base e.g. ldr x0, [x1, #80] then you want
    // getMemOperandDisplacment
    int64_t CapstoneInstructionV8::getMemOperandImmediate() {
        cs_aarch64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == AARCH64_OP_IMM, "getMemOperandImmediate "
          "should only be used on immediate operands. Perhaps you want "
          "getMemOperandDisplacement?");
        if (memOp.type == AARCH64_OP_IMM) {
            return memOp.imm;
        } else {
            return 0;
        }
    }

    // return 0 if no shift amount
    uint64_t CapstoneInstructionV8::getMemOperandShiftAmnt() {
        cs_aarch64_op memOp = getMemoryOperand();
        if (memOp.shift.type == AARCH64_SFT_INVALID) {
            return 0;
        }
        // value is of type unsigned int
        return (uint64_t) memOp.shift.value;
    }

    bool CapstoneInstructionV8::hasMemBaseRegister() {
        cs_aarch64_op memOp = getMemoryOperand();
        if (memOp.type != AARCH64_OP_MEM) {
            return false;
        }
        return memOp.mem.base != AARCH64_REG_INVALID;
    }

    bool CapstoneInstructionV8::hasMemImmediate() {
        cs_aarch64_op memOp = getMemoryOperand();
        return memOp.type == AARCH64_OP_IMM;
    }

    bool CapstoneInstructionV8::hasMemIndexRegister() {
        cs_aarch64_op memOp = getMemoryOperand();
        if (memOp.type != AARCH64_OP_MEM) {
            return false;
        }
        return memOp.mem.index != AARCH64_REG_INVALID;
    }

    // true means signed false means unsigned
    // default to false if unextended
    bool CapstoneInstructionV8::isMemOperandSignedExtend() {
        cs_aarch64_op memOp = getMemoryOperand();
        if (memOp.type != AARCH64_OP_MEM) {
            return false;
        }
        if (memOp.ext >= AARCH64_EXT_SXTB) {
            return true;
        }
        // invalid should default to false in this code path
        return false;
    }

    // NOTE: BB needs to be set outside this function!
    InstrumentedCapstoneInstructionV8::InstrumentedCapstoneInstructionV8(
      const uint64_t a, const rawbyte_t* r, Function* func,
      size_t h, CapstoneInstructionV8* orig)
        : CapstoneInstructionV8(a, r, func, h),
          original(orig)
    {
        info = original->getInfo();
        original->invalidateInfo();

        EPAXAssert(info->size == 4, "Expecting instruction to be four bytes, "
          << "but it is " << std::hex << info->size);
        setMemorySize(info->size);

        classification = original->getClassification();

        // Set Index
        setIndex(original->getIndex());
        // disasm_res appears to only be used for Darm insns
        // Function set during construction
        // Set BB outside function
    }

    InstrumentedCapstoneInstructionV8::~InstrumentedCapstoneInstructionV8() {
    }

    void InstrumentedCapstoneInstructionV8::deleteOriginals() {
        original = nullptr;
    }

} // namespace EPAX

#endif
