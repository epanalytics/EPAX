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
// Pass arm64_reg == operand->reg
#define V8_REG_IN_RANGE(__rg, __typ, __min, __max) (__rg >= CAT(ARM64_REG_, CAT(__typ, __min)) && __rg <= CAT(ARM64_REG_, CAT(__typ, __max)))
#define V8_REG_IN_RANGE_P(__rg) V8_REG_IN_RANGE(__rg, P, 0, 15)
#define V8_REG_IN_RANGE_V(__rg) V8_REG_IN_RANGE(__rg, V, 0, 31)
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
            ins->setUseDefRegs(handle, (epax_cs_insn*)&(insn[i]));
            EPAXAssert(IS_VALID_PTR(ins), "Instruction should not be null "
              "here");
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

    cs_arm64_op* CapstoneInstruction::getOperand(uint32_t num){
        uint32_t op_cnt = info->detail->arm64.op_count;
        EPAXAssert(op_cnt > num, "Invalid operand selected");
        return &(info->detail->arm64.operands[num]);
    }

    CapstoneInstruction::CapstoneInstruction(epax_cs_insn* insn, 
      const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
      : DetailedInstruction(a, r, func) {
        EPAXAssert(IS_VALID_PTR(insn), "NULL insn passed to CapstoneInstruction"
          " ctor");
        info = createInfo(insn);
        handle = h;

        EPAXAssert(info->size == 4, "Expecting instruction to be four bytes, "
          << "but it is " << std::hex << info->size);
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


        // copy arm64 info
        diet_cs_arm64* destination = &(newDetail->arm64);
        memcpy(destination, &(insn->detail->arm64), sizeof(diet_cs_arm64));
        if (destination->op_count > 0) {
            destination->operands = new cs_arm64_op[destination->op_count];
            memcpy(destination->operands, insn->detail->arm64.operands,
              sizeof(struct cs_arm64_op)*destination->op_count);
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
                if (IS_VALID_PTR(detail->arm64.operands)) {
                    delete[] detail->arm64.operands;
                    detail->arm64.operands = INVALID_PTR;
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
    // This is not necessarily ARM64_OP_MEM -- can be of type IMM
    cs_arm64_op CapstoneInstructionV8::getMemoryOperand() {
        cs_arm64_op immOp;
        bool foundImmOperand = false;
        uint32_t opCnt = info->detail->arm64.op_count;
        // Go through and search for a memory operand. Save immediate operand
        // in case we don't find a memory operand
        for (uint32_t opNum = 0; opNum < opCnt; opNum++) {
            cs_arm64_op* currOp = getOperand(opNum);
            // If this operand is of type mem then return it
            if (currOp->type == ARM64_OP_MEM)
                return *currOp;

            // If this operand is of type imm, save it in case we need it
            if (currOp->type == ARM64_OP_IMM) {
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
      : CapstoneInstruction(insn, a, r, func, h)
    {
        // HACK: Set some SVE insns to the SVE group
        // STATIC-TODO: Implement better?
        switch(insn->id) {
            case ARM64_INS_ADDPL:
            case ARM64_INS_ADDVL:
            case ARM64_INS_CNTB:
            case ARM64_INS_CNTD:
            case ARM64_INS_CNTH:
            case ARM64_INS_CNTW:
            case ARM64_INS_DECB:
            case ARM64_INS_DECD:
            case ARM64_INS_DECH:
            case ARM64_INS_DECP:
            case ARM64_INS_DECW:
            case ARM64_INS_INCB:
            case ARM64_INS_INCD:
            case ARM64_INS_INCH:
            case ARM64_INS_INCP:
            case ARM64_INS_INCW:
            case ARM64_INS_RDVL:
                insn->detail->arm64.group = ARM64_GRP_SVE;
                break;
            // default is empty
        }

        classification = &(InstructionClassificationTable[
          getEPAXInstruction()]);
    }

    CapstoneInstructionV8::CapstoneInstructionV8(const uint64_t a, 
      const rawbyte_t* r, Function* func, size_t h)
      : CapstoneInstruction(a, r, func, h)
    {
        classification = &(InstructionClassificationTable[
          EPAXInstruction_INVALID]);
    }

    PredCondition CapstoneInstructionV8::CapstoneToPredCondition(arm64_cc ec) {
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
            // B v B.cond: Capstone seems to differentiate between these
            // two mnemonics by setting B's PredCondition to "INVALID"
            // For EPAX purposes, then, an INVALID pred condition is the
            // the same as always branching.
            __cond_case_v8(INVALID);
        default:
            EPAXDie("Unexpected condition given to conversion method");
        };
        return cond;
    }

    // Only usable by SIMD registers
    int32_t CapstoneInstructionV8::decodeVASNumber(cs_arm64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        EPAXAssert(op->vas != ARM64_VAS_INVALID, "op most have a vector "
          "arrangement specifier");
        switch (op->vas) {
        case ARM64_VAS_1B:
        case ARM64_VAS_1H:
        case ARM64_VAS_1S:
        case ARM64_VAS_1D:
        case ARM64_VAS_1Q:
            return 1;
        case ARM64_VAS_2H:
        case ARM64_VAS_2S:
        case ARM64_VAS_2D:
            return 2;
        case ARM64_VAS_4B:
        case ARM64_VAS_4H:
        case ARM64_VAS_4S:
            return 4;
        case ARM64_VAS_8B:
        case ARM64_VAS_8H:
            return 8;
        case ARM64_VAS_16B:
            return 16;
        default:
            EPAXDie("Unknown vector arrangement specifier used");
        }
        return -1;
    }

    // Only usable by SIMD and SVE registers
    int32_t CapstoneInstructionV8::decodeVASSize(cs_arm64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        EPAXAssert(op->vas != ARM64_VAS_INVALID, "op most have a vector "
          "arrangement specifier");
        switch (op->vas) {
        case ARM64_VAS_1B:
        case ARM64_VAS_4B:
        case ARM64_VAS_8B:
        case ARM64_VAS_16B:
            return 8;
        case ARM64_VAS_1H:
        case ARM64_VAS_2H:
        case ARM64_VAS_4H:
        case ARM64_VAS_8H:
            return 16;
        case ARM64_VAS_1S:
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
        return -1;
    }

    // Turn a Capstone Register into an EPAX Register
    EPAXRegister CapstoneInstructionV8::getEPAXRegister(arm64_reg csRegister) {
        if (csRegister >= ARM64_REG_X0 && csRegister <= ARM64_REG_X28)
            return EPAX_X_REG(csRegister - ARM64_REG_X0);
        if (csRegister == ARM64_REG_FP)
            return EPAXRegister_x29;
        if (csRegister == ARM64_REG_LR)
            return EPAXRegister_x30;
        if (csRegister == ARM64_REG_SP)
            return EPAXRegister_sp;
        if (csRegister >= ARM64_REG_W0 && csRegister <= ARM64_REG_W30)
            return EPAX_W_REG(csRegister - ARM64_REG_W0);
        if (V8_REG_IN_RANGE_P(csRegister))
            return EPAX_P_REG(csRegister - ARM64_REG_P0);
        if (V8_REG_IN_RANGE_Z(csRegister))
            return EPAX_Z_REG(csRegister - ARM64_REG_Z0);
        EPAXAssert(csRegister != ARM64_REG_WSP, "Trying to convert Capstone "
          "WSP reg to EPAX; EPAX doesn't have that register yet.");
        return EPAXRegister_INVALID;
    }

    // May not be called on SVE (Z) or predicate (P) registers
    uint32_t CapstoneInstructionV8::getLengthOfRegister(cs_arm64_op* op) {
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        uint32_t rg = op->reg;
        uint32_t rgbits = 0;
        if (V8_REG_IN_RANGE(rg, B, 0, 31)) {
            rgbits = 8;
        } else if (V8_REG_IN_RANGE(rg, D, 0, 31)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, H, 0, 31)) {
            rgbits = 16;
        } else if (V8_REG_IN_RANGE(rg, Q, 0, 31)) {
            rgbits = 128;
        } else if (V8_REG_IN_RANGE(rg, S, 0, 31)) {
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, W, 0, 30)) {
            rgbits = 32;
        } else if (V8_REG_IN_RANGE(rg, X, 0, 28)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, X, 29, 30)) {
            rgbits = 64;
        } else if (V8_REG_IN_RANGE(rg, V, 0, 31)) {
            rgbits = 128;
        } else if (rg == ARM64_REG_SP || rg == ARM64_REG_XZR || 
          rg == ARM64_REG_NZCV) {
            rgbits = 64;
        } else if (rg == ARM64_REG_WSP || rg == ARM64_REG_WZR) {
            rgbits = 32;
        } else {
            EPAXDie("Unexpected register found" << rg);
        }
        return rgbits;
    }

    // STATIC-TODO: Probably want to store these
    void CapstoneInstructionV8::getDestinationOperandIndices(std::vector<int>& 
      destIndices) {
        EPAXAssert(destIndices.empty(), "Must pass an empty vector to "
          "getSourceOperandIndices");
        uint32_t numOperands = getOperandCount();

        // Set destination operands to all operands that aren't sources
        std::vector<int> srcIndices;
        getSourceOperandIndices(srcIndices);

        auto srcIndex = 0;
        for (auto i = 0; i < numOperands; i++) {
            // If we have seen all src operands, add it
            if (srcIndex >= srcIndices.size()) {
                destIndices.push_back(i);
                continue;
            }

            // if this isn't a src operand, add it
            if (srcIndices[srcIndex] != i) {
                destIndices.push_back(i);
                continue;
            }

            // If this is a src operand, don't add it and move up the
            // source index.
            srcIndex++;
        } 

        // If the destination was a source operand, then add operand 0 if it
        // exists
        if (classification->destinationIsASource && numOperands > 0)
            destIndices.push_back(0);
    }

    // STATIC-TODO: Probably want to store these
    void CapstoneInstructionV8::getSourceOperandIndices(std::vector<int>& 
      srcIndices) {
        EPAXAssert(srcIndices.empty(), "Must pass an empty vector to "
          "getSourceOperandIndices");
        uint32_t numOperands = getOperandCount();

        // If this is a load, then the source operands are the registers
        // loaded to
        if (isLoad()) {
            EPAXAssert(classification->numOperandsLoadedTo > 0, "Loads should "
              "have the number of operands loaded to");
            for (auto i = 0; i < classification->numOperandsLoadedTo; i++)
                srcIndices.push_back(i);
            return;
        }

        // If the destination register is also a source, add operand 0 if it
        // exists
        if (classification->destinationIsASource && numOperands > 0)
            srcIndices.push_back(0);

        // If this isn't a load, then the source operands begin after the 
        // destination operand(s). For stores, this is the number of elements
        // stored to. For all others, it's 1
        uint32_t firstSrc = isStore() ? classification->numOperandsStoredTo : 1;
        for (auto i = firstSrc; i < numOperands; i++)
            srcIndices.push_back(i);
    }

    // Get operands described by operand type
    void CapstoneInstructionV8::getOperands(EPAXOperands operandType,
      std::vector<cs_arm64_op*>& operands) {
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
            cs_arm64_op *op = &(info->detail->arm64.operands[opIdx]);
            if (op->type == ARM64_OP_IMM)
                return true;
        }

        // If we got this far, then there was no immediate
        return false;
    }

    // Replace the operand in op_str with the given immediate
    void CapstoneInstructionV8::replaceImmediateInOpStr(cs_arm64_op* 
      opToReplace, uint64_t replacement) {
        EPAXAssert(opToReplace->type == ARM64_OP_IMM, "replaceImmediateInOpStr "
          "only replaces immediates");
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

    // Check for while* instructions -- used for setting used/defs
    // STATIC-TODO: Better way to do this?
    bool CapstoneInstructionV8::isSVELoopInsn() {
        uint32_t id = getId();
        switch (id) {
            case ARM64_INS_WHILELE:
            case ARM64_INS_WHILELO:
            case ARM64_INS_WHILELS:
            case ARM64_INS_WHILELT:
                return true;
                break;
        }
        return false;
    }

    // getEPAXInstruction() -- auto-generated in CapstoneClassification

    uint32_t CapstoneInstructionV8::getOperandCount() {
        return uint32_t(info->detail->arm64.op_count);
    }

    void CapstoneInstructionV8::printOperandTypes() {
        EPAXOut("    Op Immediates: ");
        for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
            if (info->detail->arm64.operands[opIdx].type == 
              ARM64_OP_IMM) {
                EPAXOut("    "  << info->detail->arm64.operands[opIdx].imm);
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
            cs_arm64_op *op = getOperand(n);
            switch(op->type) {
            case ARM64_OP_INVALID:
                EPAXDie("Invalid ARM instruction type");
            case ARM64_OP_REG:
                printf("\t\toperands[%u].type: REG = %s\n", n, 
                  cs_reg_name(handle, op->reg));
                break;
            case ARM64_OP_IMM:
                printf("\t\toperands[%u].type: IMM = 0x%lx\n", n, op->imm);
                break;
            case ARM64_OP_MEM:
                printf("\t\toperands[%u].type: MEM\n", n);
                if (op->mem.base != ARM64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.base: REG = %s\n", n, 
                      cs_reg_name(handle, op->mem.base));
                if (op->mem.index != ARM64_REG_INVALID)
                    printf("\t\t\toperands[%u].mem.index: REG = %s\n", n, 
                      cs_reg_name(handle, op->mem.index));
                if (op->mem.disp != 0)
                    printf("\t\t\toperands[%u].mem.disp: 0x%x\n", n,
                      op->mem.disp);
                break;
            case ARM64_OP_FP:
                printf("\t\toperands[%u].type: FP = %f\n", n, op->fp);
                break;
            case ARM64_OP_CIMM:
                printf("\t\toperands[%u].type: C-IMM = %ld\n", n, op->imm);
                break;
            case ARM64_OP_REG_MRS:
                printf("\t\toperands[%u].type: REG_MRS = (not implemented)\n",
                  n);
                break;
            case ARM64_OP_REG_MSR:
                printf("\t\toperands[%u].type: REG_MSR = (not implemented)\n",
                  n);
                break;
            case ARM64_OP_PSTATE:
                printf("\t\toperands[%u].type: PSTATE = (not implemented)\n",
                  n);
                break;
            case ARM64_OP_SYS:
                printf("\t\toperands[%u].type: SYS = (not implemented)\n", n);
                break;
            case ARM64_OP_PREFETCH:
                printf("\t\toperands[%u].type: PREFETCH = (not implemented)\n",
                  n);
                break;
            case ARM64_OP_BARRIER:
                printf("\t\toperands[%u].type: BARRIER = (not implemented)\n",
                  n);
                break;
            default:
                EPAXDie("Invalid ARM instruction type");
            }

            if (op->vector_index != -1) {
                printf("\t\t\tVECT vector_index %d\n", op->vector_index);
            }
            if (op->vas != ARM64_VAS_INVALID) {
                printf("\t\t\tVECT vas %d\n", op->vas);
            }
        }

        if (detail->arm.update_flags)
            printf("\tUpdate-flags: True\n");

        if (detail->arm.writeback)
            printf("\tWrite-back: True\n");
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
  
            cs_arm64_op* op = getOperand(op_cnt - 1);
            switch (op->type) {
            case ARM64_OP_IMM:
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
  
        cs_arm64_op* op = getOperand(op_cnt - 1);
        switch (op->type) {
        case ARM64_OP_IMM:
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
        // There are a lot of details in the cs_arm64 struct (now diet_cs_arm64)
        // (and in particular the cs_arm64_op struct), so we will just have our
        // new InstrumentedInstruction point to the original diet_cs_arm64 since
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

    // See Section C6.3 of ARM reference manual -- STATIC-TODO
    bool CapstoneInstructionV8::generatesPCRelativeOffset(){
        unsigned int id = info->id;
        switch (id){
        case ARM64_INS_ADR:
//        case ARM64_INS_ADRL:
        case ARM64_INS_ADRP:
        case ARM64_INS_CBNZ:
        case ARM64_INS_CBZ:
        case ARM64_INS_TBNZ:
        case ARM64_INS_TBZ:
            return true;
            break;
        case ARM64_INS_B:
            if (getCondition() == PredCondition_AL ||
              getCondition() == PredCondition_INVALID) {
                  return false;
            } else {
                  return true;
            }
            break;
        }
        return false;
    }

    // there is a non sve instruction version of the ADR instruction
    // that generates a PCRO, however the SVE version does not generate a 
    // PCRO, in the case of this instruction, and any others that might crop up
    // in the future, if the non sve version generates a PCRO but the SVE
    // version does not, we put them in here as a return true, everything else
    // is return false  -- STATIC-TODO
    bool CapstoneInstructionV8::generatesPCRelativeOffsetEscape(){
        unsigned int id = info->id;
        switch (id){
        case ARM64_INS_ADR:
            return true;
            break;
        }
        return false;
    }

    // Workaround for insns that are not in the assembler yet
    // STATIC-TODO: This should maybe go to DetailedInstruction
    bool CapstoneInstructionV8::isAssemblable() {
        if (info->detail->arm64.group == ARM64_GRP_SVE)
            return false;;

        if (info->id == ARM64_INS_LDADDAL || info->id == ARM64_INS_CASAL)
            return false;

        return true;
    }


    // Check if this instruction can be relocated
    // STATIC-TODO: DetailedInstruction?
    bool CapstoneInstructionV8::isRelocatable() {
        // adr/l instructions cannot be relocated that load an immediate
        // 0x425ec0: ...
        // .
        // .
        // .
        // 0x425ec4: put data ref in register x2 (via adr)
        // 0x425ec8: load value from [x2 + index] (index unknown)
        // 0x425ecc: x0 <-- 0x425ed8
        // 0x425ed0: x2 <-- x0 + x2  (0x425ec0)
        // 0x425ed4: br x2
        // 0x425ed8: nop
        // ...
        // return false if ADR/L instruction that has an immediate
        return (info->id == ARM64_INS_ADR && hasImmediate()) ? false : true;
    }

    // Returns if this instruction has any P registers in the given operand type
    bool CapstoneInstructionV8::doCheckForPredicateRegister(EPAXOperands
      operandType) {
        // Get the operands to check
        std::vector<cs_arm64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for P registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_arm64_op* operand = (*itr);
            if (operand->type == ARM64_OP_REG &&
                V8_REG_IN_RANGE_P(operand->reg))
                    return true;
        }
        return false;
    }

    // Returns if this instruction has any V registers in the given operand type
    bool CapstoneInstructionV8::doCheckForVRegister(EPAXOperands operandType) {
        // Get the operands to check
        std::vector<cs_arm64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for V registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_arm64_op* operand = (*itr);
            if (operand->type == ARM64_OP_REG &&
              V8_REG_IN_RANGE_V(operand->reg))
                    return true;
        }
        return false;
    }

    // Returns if this instruction has any Z registers in the given operand type
    bool CapstoneInstructionV8::doCheckForZRegister(EPAXOperands operandType) {
        // Get the operands to check
        std::vector<cs_arm64_op*> operandsToCheck;
        getOperands(operandType, operandsToCheck);

        // Go through each operand. Check for Z registers
        for (auto itr = operandsToCheck.begin(); itr != operandsToCheck.end();
          itr++) {
            cs_arm64_op* operand = (*itr);
            if (operand->type == ARM64_OP_REG &&
              V8_REG_IN_RANGE_Z(operand->reg))
                    return true;
        }
        return false;
    }

    // Returns 0 
    int32_t CapstoneInstructionV8::getADRPImmediate() {
        if (!(isADRP())) {
            return 0;
        }
        // Immediate is in operand 1
        cs_arm64_op *op = getOperand(1);
        if (op->type == ARM64_OP_IMM){
            return op->imm;
        }
        return 0;
    }

    PredCondition CapstoneInstructionV8::getCondition() {
        return CapstoneToPredCondition(info->detail->arm64.cc);
    }

    // STATIC-TODO: What to do with this function
    uint16_t CapstoneInstructionV8::getControlPredicate() {
        // isPredicated will only return true for instructions with one 
        // predicate register, more than one and everything after the assert 
        // will not be run.
        EPAXAssert(this->isPredicated(), "Attempting to get control "
          << "predicate register from an unpredicated instruction");

        uint32_t op_cnt = info->detail->arm64.op_count;
        for (uint32_t opNum = 0; opNum < op_cnt; opNum++) {
            cs_arm64_op* currOp = getOperand(opNum);
            if (currOp->type == ARM64_OP_REG && (
              currOp->reg >= ARM64_REG_P0 && currOp->reg <= ARM64_REG_P15)) {
                EPAXRegister pReg = getEPAXRegister(currOp->reg);
                uint16_t pRegNum = GET_P_REG_NUM(pReg);
                return pRegNum;
            } // if the operand we are looking for
        } // for operand in operands
        // We should have found it by now, if not fail an assert
        EPAXAssert(false, "failed to find control predicate register\n");
    }

    // grabs the appropriate capstone operand and converts it to an 
    // EPAXRegister STATIC-TODO
    EPAXRegister CapstoneInstructionV8::getPredicateRegister() {
        if (!isPredicated()) {
            return EPAXRegister_INVALID;
        }
        // FIXME make more robust -- see isPredicated
        uint32_t opCnt = info->detail->arm64.op_count;
        for (int opNum = 0 ; opNum < opCnt; opNum++) {
            cs_arm64_op* currOp = getOperand(opNum);
            EPAXRegister currReg = getEPAXRegister(currOp->reg);
            if (currOp->type == ARM64_OP_REG && IS_P_REG(currReg)) {
                return currReg;
            }
        }
        return EPAXRegister_INVALID;
    }

    // STATIC-TODO: Remove from Instruction?
    void CapstoneInstructionV8::setUseDefRegs(csh csHandle, epax_cs_insn*
      info) {
        cs_regs regsRead, regsWrite;
        uint8_t readCount, writeCount;
        std::set<arm64_reg> usedCSRegs;
        std::set<arm64_reg> defdCSRegs;

        // Set the bool so that we only set these once per insn
        useDefRegsSet = true;
        if (cs_regs_access(csHandle, info, regsRead, &readCount, regsWrite,
          &writeCount) == 0) {
            for (auto i = 0; i < readCount; i++)
                usedCSRegs.insert((arm64_reg)regsRead[i]);
            for (auto i = 0; i < writeCount; i++)
                defdCSRegs.insert((arm64_reg)regsWrite[i]);
        }

        // Capstone doesn't set the uses for "compares" correctly. It sets the
        // destination register as "defined" instead of used. (The manual does
        // say that these are similar to add/sub, but that the result is
        // discarded)
        if (isCompare()) {
            std::set<arm64_reg> moveRegs;
            for (auto itr = defdCSRegs.begin(); itr != defdCSRegs.end(); itr++){
                // Used to only move the non-special regs, but came across
                // a cmp x30, x1 (the LR reg). So let's move all of them.
                moveRegs.insert(*itr);
            }
            for (auto itr = moveRegs.begin(); itr != moveRegs.end(); itr++) {
                defdCSRegs.erase(*itr);
                usedCSRegs.insert(*itr);
            }
        }

        // Capstone doesn't set the uses for "while*" instructions
        if (isSVELoopInsn()) {
            for (int i = 0; i < 3; i++) {
                cs_arm64_op* op = getOperand(i);
                if (op->type == ARM64_OP_REG) {
                    if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15)
                        usedCSRegs.insert(op->reg);
                    else if (op->reg >= ARM64_REG_W0 && op->reg <=
                      ARM64_REG_W30)
                        usedCSRegs.insert(op->reg);
                    else if (op->reg >= ARM64_REG_X0 && op->reg <=
                      ARM64_REG_X28)
                        usedCSRegs.insert(op->reg);
                }
            }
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
                arm64_reg r = (arm64_reg)(ARM64_REG_X0 + i);
                usedCSRegs.insert(r);
            }
            usedCSRegs.insert(ARM64_REG_FP); // x29
            usedCSRegs.insert(ARM64_REG_LR); // x30
        }

        // If the used/defs include alias registers (in remove) , set them to 
        // the main value (alias)
        arm64_reg remove[4] = {ARM64_REG_IP0, ARM64_REG_IP1, ARM64_REG_X29, 
          ARM64_REG_X30};
        arm64_reg alias[4] = {ARM64_REG_X16, ARM64_REG_X17, ARM64_REG_FP, 
          ARM64_REG_LR};
        for (auto i = 0; i < 4; i++) {
            auto search = usedCSRegs.find(remove[i]);
            if (search != usedCSRegs.end()) {
                usedCSRegs.erase(search);
                usedCSRegs.insert(alias[i]);
            }

            search = defdCSRegs.find(remove[i]);
            if (search != defdCSRegs.end()) {
                defdCSRegs.erase(search);
                defdCSRegs.insert(alias[i]);
            }
        }

        for (auto itr = usedCSRegs.begin(); itr != usedCSRegs.end(); itr++)
            usedRegs.insert(getEPAXRegister(*itr));
        for (auto itr = defdCSRegs.begin(); itr != defdCSRegs.end(); itr++)
            defdRegs.insert(getEPAXRegister(*itr));
    }

    // The passed address is the one you want to offset from
    std::string CapstoneInstructionV8::stringForAssembly(uint64_t addr) {
        if (generatesPCRelativeOffset()) {
            csh csHandle = getFunction()->getCapstoneHandle();
            std::stringstream stream;
            stream << info->mnemonic << " ";
            // add ops until we hit the immediate
            for (uint32_t opIdx = 0; opIdx < getOperandCount(); opIdx++) {
                cs_arm64_op *op = &(info->detail->arm64.operands[opIdx]);
                int64_t newImm = 0;
                int64_t pageStart = 0;
                switch(op->type) {
                    case ARM64_OP_REG:
                        stream << cs_reg_name(csHandle, op->reg);
                        break;
                    // For some insn (e.g. tbz) there are multiple imms
                    // I think we only care about the last
                    case ARM64_OP_IMM:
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
                if (numberOfElementsIsScalable()) return -1;
                break;
            case EPAXOperands_Destination:
            case EPAXOperands_DestinationNoPredicate:
                if (numberOfElementsIsScalableAfter()) return -1;
                break;
            case EPAXOperands_Predicate:
                return -1;
                break;
        }

        // Get the operands based on the type
        std::vector<cs_arm64_op*> operands;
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
            cs_arm64_op* operand = (*itr); 
            if (operand->type == ARM64_OP_REG) {
                uint32_t newLength = getLengthOfRegister(operand);
                return newLength;
            }
        }

        EPAXAssert(false, "Register length never set!");
        return -1;
    }

    // Returns 0 if there is an error
    // Should only be used on V registers
    uint32_t CapstoneInstructionV8::getNumberOfSIMDElements(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return 0;
        }

        // Get the operands based on the type
        std::vector<cs_arm64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return 0;

        // If still here, get the element number for all V registers
        // Check it against all other V register operands to make sure that it
        // is the correct number
        uint32_t numElements = 0;
        bool numIsSet = false;

        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_arm64_op* operand = (*itr); 
            if (operand->type == ARM64_OP_REG && V8_REG_IN_RANGE_V(
              operand->reg)) {
                int32_t newNum = decodeVASNumber(operand);
                EPAXAssert(newNum > 0, "There was an error decoding a VAS");
                if (numIsSet) {
                    EPAXAssert(newNum == numElements, "Found an operand "
                      "with different number of SIMD elements");
                } else {
                    numElements = newNum;
                    numIsSet = true;
                }
            }
        }

        EPAXAssert(numIsSet, "# of SIMD elements never set!");
        EPAXAssert(numElements > 0, "# of SIMD elements was set to 0");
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
        std::vector<cs_arm64_op*> operands;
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
            cs_arm64_op* operand = (*itr); 
            if (operand->type == ARM64_OP_REG && V8_REG_IN_RANGE_V(
              operand->reg)) {
                int32_t newSize = decodeVASSize(operand);
                EPAXAssert(newSize > 0, "There was an error decoding a VAS");
                if (sizeIsSet) {
                    EPAXAssert(newSize == elementSize, "Found an operand "
                      "with different SIMD sizes");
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
    // Should only be used on Z registers
    int32_t CapstoneInstructionV8::getSVEElementSizeInBits(EPAXOperands
      operandType) {
        // First, check that this is not function is not being used improperly
        if (operandType == EPAXOperands_Predicate) {
            return -1;
        }

        // Get the operands based on the type
        std::vector<cs_arm64_op*> operands;
        getOperands(operandType, operands);

        // If there are no operands
        if (operands.empty())
            return -1;

        // If still here, get the element size for all Z registers
        // Check it against all other Z register operands to make sure that it
        // is the correct size
        uint32_t elementSize = 0;
        bool sizeIsSet = false;

        for (auto itr = operands.begin(); itr != operands.end(); itr++) {
            cs_arm64_op* operand = (*itr); 
            if (operand->type == ARM64_OP_REG && V8_REG_IN_RANGE_Z(
              operand->reg)) {
                int32_t newSize = decodeVASSize(operand);
                EPAXAssert(newSize > 0, "There was an error decoding a VAS");
                if (sizeIsSet) {
                    EPAXAssert(newSize == elementSize, "Found an operand "
                      "with different SVE sizes");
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

    // Check if the memory operand for the current instruction does an extension
    bool CapstoneInstructionV8::doesMemOperandExtend() {
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == ARM64_OP_MEM, "Trying to see if an operand "
          "extends that is not of type ARM64_OP_MEM");
        if (memOp.ext != ARM64_EXT_INVALID) {
            return true;
        } else {
            return false;
        }
    }

    // Note: this covers all types of shifts, not just the more common LSL
    bool CapstoneInstructionV8::doesMemOperandShift() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.shift.type == ARM64_SFT_INVALID) { 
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
        cs_arm64_op memOp = getMemoryOperand();
        // first case is very straight forward, if the type is immediate than
        // we are loading an immediate
        if (memOp.type == ARM64_OP_IMM) {
            return EPAXAddressingMode_Imm;
        }
        // If it is not an immediate the type must be then a memory operand
        EPAXAssert(memOp.type == ARM64_OP_MEM, "Attempting to get addressing "
          "Mode from an operand that is not of type ARM64_OP_MEM");
        // All memory operands have a base register and we can narrow it down
        // a little bit from here
        EPAXRegister baseReg = getEPAXRegister(memOp.mem.base);

        // If not an SVE op, then there are three addressing modes: Immediate
        // (already checked for), base, and base + index.
        if (!isSVE()) {
            // Check that the base is register is an X or SP reg
            EPAXAssert(IS_X_OR_SP_REG(baseReg), "Found a non-sve operation, "
              "but the base register is not an X or SP reg");
            // No index register means just base
            if (memOp.mem.index == ARM64_REG_INVALID)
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
        if (memOp.mem.index == ARM64_REG_INVALID)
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

    // STATIC-TODO
    // Maybe turn into DetailedInstruction::getMSize
    // Get msize -- original size of the element being loaded/stored
    uint64_t CapstoneInstructionV8::getMemoryElementSize() {
        EPAXAssert(isSVE(), "getMemoryElementSize is supposed to return "
          "the size of the element being loaded/stored. We have only "
          "implemented this for SVE instructions. This will need to be "
          "rewritten for SIMD instructions (like ldr d1, [MEM]) or other "
          "non-sve instructions (like ldp), if this is desired.");
        // 06/15/2023:
        // HACK until static analysis is updated to get us this information
        // look at mnemonic, if ends in b,h,w,d, return 8,16,32,64
        int length = 0;
        for (int index=0;index<32;index++) {
            if (info->mnemonic[index] != '\0') {
                length++;
            } else {
                break;
            }
        }
        char lastChar = info->mnemonic[length-1];
        uint32_t bitCount;
        switch(lastChar) {
        case 'b':
            bitCount = 8;
            return 8;
            break;
        case 'h':
            bitCount = 16;
            return 16;
            break;
        case 'w':
            bitCount = 32;
            return 32;
            break;
        case 'd':
            bitCount = 64;
            return 64;
            break;
        default:
            if (!strcmp(info->mnemonic, "ldr") ||
              !strcmp(info->mnemonic, "str")) {
                return 8;
            }
            if (!strcmp(info->mnemonic, "ldp") ||
              !strcmp(info->mnemonic, "stp")) {
                return 16;
            }
            EPAXAssert(false, "Bad mnemonic ending: " << info->mnemonic 
              << std::endl);
            return 0;
        }
    }

    // Return the base register from the memory operand for a given memory 
    // instruction -- This MUST be an instruction with a base register.
    EPAXRegister CapstoneInstructionV8::getMemBaseRegister() {
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == ARM64_OP_MEM, "Attempting to get base register"
          " from operand that is not of type ARM64_OP_MEM");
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
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == ARM64_OP_MEM, "Attempting to get index "
          "from an operand that is not of type ARM64_OP_MEM");
        EPAXRegister convert = getEPAXRegister(memOp.mem.index);
        EPAXAssert(convert != EPAXRegister_INVALID, "Issue while converting "
          "and grabbing index register\n");
        return convert;
    }

    // Returns the displacement, which can be 0
    int64_t CapstoneInstructionV8::getMemOperandDisplacement() {
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == ARM64_OP_MEM, "getMemOperandDisplacement "
          "should only be used on memory operands. Perhaps you want "
          "getMemOperandImmediate?");
        if (memOp.type == ARM64_OP_MEM) {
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
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert (memOp.type == ARM64_OP_MEM, "Trying to see if an operand "
          "extends that is not of type ARM64_OP_MEM");
        switch (memOp.ext) {
            // unsigned extend 8 bits to 64 bits
            case ARM64_EXT_UXTB:
                return "uxtb";
                break;
            // unsigned extend 16 bits to 64 bits
            case ARM64_EXT_UXTH:
                return "uxth";
                break;
            // unsigned extend 32 bits to 64 bits
            case ARM64_EXT_UXTW:
                return "uxtw";
                break;
            // unsigned extend 64 bits to 64 bits, doesn't do anything 
            case ARM64_EXT_UXTX:
                return "uxtx";
                break;
            // signed extend 8 bits to 64 bits
            case ARM64_EXT_SXTB:
                return "sxtb";
                break;
            // signed extend 16 bits to 64 bits
            case ARM64_EXT_SXTH:
                return "sxth";
                break;
            // signed extend 32 bits to 64 bits
            case ARM64_EXT_SXTW:
                return "sxtw";
                break;
            // signed extend 64 bits to 64 bits, doesn't do anything
            case ARM64_EXT_SXTX:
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
        cs_arm64_op memOp = getMemoryOperand();
        EPAXAssert(memOp.type == ARM64_OP_IMM, "getMemOperandImmediate "
          "should only be used on immediate operands. Perhaps you want "
          "getMemOperandDisplacement?");
        if (memOp.type == ARM64_OP_IMM) {
            return memOp.imm;
        } else {
            return 0;
        }
    }

    // return 0 if no shift amount
    uint64_t CapstoneInstructionV8::getMemOperandShiftAmnt() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.shift.type == ARM64_SFT_INVALID) { 
            return 0;
        }
        // value is of type unsigned int
        return (uint64_t) memOp.shift.value;
    }

    bool CapstoneInstructionV8::hasMemBaseRegister() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.type != ARM64_OP_MEM) {
            return false;
        }
        return memOp.mem.base != ARM64_REG_INVALID;
    }

    bool CapstoneInstructionV8::hasMemImmediate() {
        cs_arm64_op memOp = getMemoryOperand();
        return memOp.type == ARM64_OP_IMM;
    }

    bool CapstoneInstructionV8::hasMemIndexRegister() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.type != ARM64_OP_MEM) {
            return false;
        }
        return memOp.mem.index != ARM64_REG_INVALID;
    }

    // true means signed false means unsigned
    // default to false if unextended
    bool CapstoneInstructionV8::isMemOperandSignedExtend() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.type != ARM64_OP_MEM) { 
            return false;
        }
        if (memOp.ext >= ARM64_EXT_SXTB) {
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
        
        // HACK: Set some SVE insns to the SVE group
        switch(info->id) {
            case ARM64_INS_ADDPL:
            case ARM64_INS_ADDVL:
            case ARM64_INS_CNTB:
            case ARM64_INS_CNTD:
            case ARM64_INS_CNTH:
            case ARM64_INS_CNTW:
            case ARM64_INS_DECB:
            case ARM64_INS_DECD:
            case ARM64_INS_DECH:
            case ARM64_INS_DECP:
            case ARM64_INS_DECW:
            case ARM64_INS_INCB:
            case ARM64_INS_INCD:
            case ARM64_INS_INCH:
            case ARM64_INS_INCP:
            case ARM64_INS_INCW:
            case ARM64_INS_RDVL:
                info->detail->arm64.group = ARM64_GRP_SVE;
                break;
            // default is empty
        }
    }

    InstrumentedCapstoneInstructionV8::~InstrumentedCapstoneInstructionV8() {
    }

    void InstrumentedCapstoneInstructionV8::deleteOriginals() {
        original = nullptr;
    }

} // namespace EPAX

#endif
