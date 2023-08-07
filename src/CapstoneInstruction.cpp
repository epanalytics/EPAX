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
#include "InstrumentationCommand.hpp"
#include "InstrumentationPoint.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

extern "C" {
#include "capstone.h"
};

namespace EPAX {

    diet_cs_detail* CapstoneInstruction::createDietDetail(cs_detail* detail) {
        diet_cs_detail* diet = new diet_cs_detail;

        diet->regs_read_count = detail->regs_read_count;
        diet->regs_read = new uint16_t[diet->regs_read_count];
        memcpy(diet->regs_read, detail->regs_read, 
          sizeof(uint16_t)*diet->regs_read_count);

        diet->regs_write_count = detail->regs_write_count;
        diet->regs_write = new uint16_t[diet->regs_write_count];
        memcpy(diet->regs_write, detail->regs_write, 
          sizeof(uint16_t)*diet->regs_write_count);

        diet->groups_count = detail->groups_count;
        diet->groups = new uint8_t[diet->groups_count];
        memcpy(diet->groups, detail->groups, sizeof(uint8_t)*diet->groups_count);

        /*bool doAssert = true;
        if (doAssert) {
            EPAXAssert(diet->regs_read_count == detail->regs_read_count, 
              "regs_read_count don't match, diet: " << std::dec << diet->regs_read_count
              << ", detail: " << detail->regs_read_count << std::endl);
            EPAXAssert(diet->regs_write_count == detail->regs_write_count,
              "regs_write_count don't match, diet: " << std::dec 
              << diet->regs_write_count << ", detail: " << detail->regs_write_count 
              << std::endl);
            EPAXAssert(diet->groups_count == detail->groups_count, 
              "groups_count don't match, diet: " << std::dec << diet->groups_count
              << ", detail: " << detail->groups_count << std::endl);

            int i;
            for (i=0;i<diet->regs_read_count;i++) {
                EPAXAssert(diet->regs_read[i] == detail->regs_read[i],
                  "Mismatch in values at index " << std::dec << i 
                  << " in regs_read\n");
            }
            for(i=0;i<diet->regs_write_count;i++) {
                EPAXAssert(diet->regs_write[i] == detail->regs_write[i],
                  "Mismatch in values at index " << std::dec << i 
                  << " in regs_write\n");
            }
            for(i=0;i<diet->groups_count;i++) {
                EPAXAssert(diet->groups[i] == detail->groups[i],
                  "Mismatch in values at index " << std::dec << i
                  << " in groups\n");
            }
        }*/
        return diet;
    };

    void CapstoneInstruction::createDietInsn(epax_cs_insn* insn, 
      diet_cs_insn* diet) {
        memcpy(diet, insn, sizeof(diet_cs_insn));
        diet->detail = createDietDetail(insn->detail);

        /*bool doAssert = true;
        if (doAssert) {
            EPAXAssert(diet->id == insn->id, 
              "cs_insn mismatch for field id, diet: " << std::dec << diet->id
              << ", insn: " << insn->id << std::endl);
            EPAXAssert(diet->address == insn->address, 
              "cs_insn mismatch for field address, diet: " << std::dec 
              << diet->address << ", insn: " << insn->address << std::endl);
            EPAXAssert(diet->size == insn->size, 
              "cs_insn mismatch for field size, diet: " << std::dec 
              << diet->size << ", insn: " << insn->size << std::endl);
            int i;
            for(i=0;i<24;i++) {
                EPAXAssert(diet->bytes[i] == insn->bytes[i],
                  "cs_insn mismatch for field bytes at index " << std::dec << i
                  << ", diet: " << std::hex << diet->bytes[i] << ", insn: "
                  << insn->bytes[i] << std::endl);
            }
            for(i=0;i<CS_MNEMONIC_SIZE;i++) {
                EPAXAssert(diet->mnemonic[i] == insn->mnemonic[i],
                  "cs_insn mismatch for field mnemonic at index " << std::dec << i
                  << ", diet: " << std::hex << diet->mnemonic[i] << ", insn: "
                  << insn->mnemonic[i] << std::endl);
            }
            for(i=0;i<160;i++) {
                EPAXAssert(diet->op_str[i] == insn->op_str[i],
                  "cs_insn mismatch for field op_str at index " << std::dec << i
                  << ", diet: " << std::hex << diet->op_str[i] << ", insn: "
                  << insn->op_str[i] << std::endl);
            }
        }*/
    }

    void Instruction::disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t 
      size, std::vector<Instruction*>& insns, fastmap<uint64_t, uint32_t>::map& 
      insn_map, DisasmMode mode, Function* func, std::vector<void*>& handlers, 
      bool isARMv8){

        csh handle = func->getCapstoneHandle();
        size_t count;
        cs_insn* insn;
        diet_cs_insn* diet_insns;

        count = cs_disasm(handle, (uint8_t*)buf, size, addr, 0, &insn);
        diet_insns = new diet_cs_insn[count];
        for (uint32_t i = 0; i < count; i++){
            CapstoneInstruction::createDietInsn(&(insn[i]), &(diet_insns[i]));
            uint64_t iaddr = insn[i].address;
            CapstoneInstruction* ins = INVALID_PTR;
            if (isARMv8){
                CapstoneInstructionV8::createDietArm(&(insn[i].detail->arm64),
                  &(diet_insns[i].detail->arm64));
                diet_insns[i].detail->is64 = true;
                ins = new CapstoneInstructionV8(&(diet_insns[i]), iaddr, 
                  &(buf[iaddr - addr]), func, handle);
            } else {
                CapstoneInstructionV7::createDietArm(&(insn[i].detail->arm),
                  &(diet_insns[i].detail->arm));
                diet_insns[i].detail->is64 = false;
                ins = new CapstoneInstructionV7(&(diet_insns[i]), iaddr, 
                  &(buf[iaddr - addr]), func, handle);
            }
            EPAXAssert(IS_VALID_PTR(ins), "Instruction should not be null "
              "here");
            insns.push_back(ins);
            insn_map[insn[i].address] = insns.size()-1;
        }

        /*fprintf(stderr, "EEO\tsizeof(epax_cs_insn): %u\n", sizeof(epax_cs_insn));
        fprintf(stderr, "\t\tsizeof(cs_detail): %u\n", sizeof(cs_detail));
        fprintf(stderr, "\t\tsizeof(cs_arm64): %u\n", sizeof(cs_arm64));
        fprintf(stderr, "\t\tsizeof(cs_arm): %u\n", sizeof(cs_arm));
        fprintf(stderr, "EEO\tsizeof(diet_cs_insn): %u\n", sizeof(diet_cs_insn));
        fprintf(stderr, "\t\tsizeof(diet_cs_detail): %u\n", sizeof(diet_cs_detail));
        fprintf(stderr, "\t\tsizeof(diet_cs_arm64): %u\n", sizeof(diet_cs_arm64));
        fprintf(stderr, "\t\tsizeof(diet_cs_arm): %u\n", sizeof(diet_cs_arm));*/
        cs_free(insn, count);
        handlers.push_back((void*)diet_insns);
        handlers.push_back((void*)count);
    }

    // EEO FIXME
    void Instruction::freedisasm(std::vector<void*> handlers){
        EPAXAssert(handlers.size() % 2 == 0, "Incorrect number of handlers for "
          "this disassembler");
        for (uint32_t handlerNum = 0; handlerNum < handlers.size(); 
          handlerNum = handlerNum + 2) {
            diet_cs_insn* insn = (diet_cs_insn*)handlers[handlerNum + 0];
            size_t count = (size_t)handlers[handlerNum + 1];
            for (int i=0;i<count;i++) {
                diet_cs_detail* detail = insn[i].detail;
                delete[] detail->regs_read;
                delete[] detail->regs_write;
                delete[] detail->groups;
                if (detail->is64) {
                    delete[] detail->arm64.operands;
                } else {
                    delete[] detail->arm.operands;
                }
                delete detail;
            }
            delete[] insn;
            //cs_free(insn, count);
        }
    }
    
    // create an instrumentation insn from a single instruction
    Instruction* Instruction::createInstrumentationInstruction(
      Instruction* insn, uint64_t insnAddr, InstrumentationPoint* instPt) {
        // if we have an sve op, we need to copy the raw bytes since keystone
        // doesn't play well with SVE
        if (insn && !insn->isAssemblable()) {
            uint64_t tempAddr = insn->getMemoryAddress();
            //Maybe check for relative loads and stores too?
            // if we need to generate PCRelativeOffset, copying the raw bytes
            // wont work, generatesPCRelativeOffsetEscape is a work around of a
            // non sve instruction that generates PCRO while the SVE instruction
            // does not, so if this particular instruction comes up we can short
            // cut this check
            if ( insn->generatesPCRelativeOffset() 
              && !insn->generatesPCRelativeOffsetEscape()) {

                EPAXWarn("insn->addr: " << HEX(tempAddr))
                EPAXWarn("Have an SVE instruction that needs to be "
                  << "recreated with an offset from the PC, Keystone can't "
                  << "handle this at the moment, exiting");
                EPAXDie("createInstrumentationInstruction, sveop generates"
                  " PCRelative offset, dieing");
            } else {
                // Call the createInstrumentationInstruction that will do the
                // actually copying of bytes
                Instruction* newInsn = 
                  Instruction::createInstrumentationInstruction(insn, "", 
                    insnAddr, instPt, insn->getFunction()->getBinary());
                EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be "
                  "null here");
                // copy over other information
                newInsn->function = insn->getFunction();
                newInsn->basicblock = insn->getBasicBlock();
                return newInsn;
            }
        }
        std::string insnString;
        if (insn->generatesPCRelativeOffset()) {
            insnString = insn->stringForAssembly(insnAddr);
        } else {
            insnString = insn->stringForAssembly(insn->getMemoryAddress());
        }
        // LDR and STR only allows a label within 0x100000
        if (insn->isLoad() || insn->isStore()) {
            if (insn->hasMemImmediate()) {
                int32_t opImm = insn->getMemOperandImmediate();
                if (insnAddr - opImm >= 0x100000) {
                    EPAXErr << "Loads and stores that "
                      " use a label can only access immediates within 12 bits "
                      " (4095). Trying to create an inst insn from a load/store " 
                      " immediate but the new location is greater than 12 bits "
                      " away. Need to implement a way around this?" << ENDL; 
                    EPAXErr << "New location = " << HEX(insnAddr) << ENDL;
                    EPAXErr << "Immediate = " << HEX(opImm) << ENDL;
                    EPAXErr << "Original instruction:" << ENDL;
                    insn->print();
                    EPAXDie("Can't create equivalent insn. Aborting.")
                }
            }
        }
        Instruction* newInsn = Instruction::createInstrumentationInstruction(
          insn, insnString, insnAddr, instPt, insn->getFunction()->getBinary());
        EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
          "here");
        newInsn->function = insn->getFunction();
        newInsn->basicblock = insn->getBasicBlock();
        return newInsn;
    }

    // create an instrumentation insn from assembly
    Instruction* Instruction::createInstrumentationInstruction(Instruction* 
      insn, std::string insnString, uint64_t insnAddr, InstrumentationPoint* 
      instPt, BaseBinary* binary) {

        std::vector<uint8_t> insnBytes;
        // TODO: check what kind of assembly to do
        //if sve skip below 
        if (insn && !insn->isAssemblable()) {
            uint64_t tempAddr = insn->getMemoryAddress();
            //do stuff
            //EPAXWarn << "sveOp" << std::endl;
            if ( insn->generatesPCRelativeOffset() 
              && !insn->generatesPCRelativeOffsetEscape()) {
                EPAXWarn("insn->addr: " << HEX(tempAddr));
                EPAXWarn("Have an SVE instruction that needs to be "
                  << "recreated with an offset from the PC, Keystone can't "
                  << "handle this at the moment, exiting");
                EPAXDie("createInstrumentationInstruction, sveop generates"
                  " PCRelative offset, dieing");
            }
            insn->getBytes(insnBytes);
        // HACK: Check if passing bytes as string
        } else if (insnString.rfind("0x", 0) == 0) {
            // parse string which should be in format:
            // 0xb1b2b3b4 where b1 is the first byte and so on
            insnBytes.push_back(stoi(insnString.substr(2,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(4,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(6,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(8,2), nullptr, 16));
        } else if (insn && !insn->generatesPCRelativeOffset() &&
          !insn->isBranch()) {
            insn->getBytes(insnBytes);
        } else {
            Instruction::assembleFromString(insnBytes, insnString, insnAddr);
        }

        csh csHandle = binary->getCapstoneHandle();
        size_t csCount;
        cs_insn* csInsn = nullptr;
        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t bytesNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin();
          it != insnBytes.end(); it++) {

            uint8_t byte = (uint8_t)(*it);
            buf[bytesNum] = byte;
            bytesNum++;
        }

        csCount = cs_disasm(csHandle, (uint8_t*)buf, insnBytes.size(), insnAddr,
          0, &csInsn);
        if (csCount != 1) {
            // FIXME delete after debugging
            fprintf(stderr, "csCount: %d\n", csCount);
        }
        EPAXAssert(csCount == 1, "When creating an instrumentation isntruction "
          "from one string, there must be exactly one instruction");
        EPAXAssert(csInsn != nullptr, "Bad csInsn");
        delete[] buf;

        if (binary->is64Bit()) {
            diet_cs_insn* diet = new diet_cs_insn;
            CapstoneInstruction::createDietInsn(csInsn, diet);
            CapstoneInstructionV8::createDietArm(&(csInsn->detail->arm64),
              &(diet->detail->arm64));
            diet->detail->is64 = true;
            instPt->addToHandlers((void*)diet);
            instPt->addToHandlers((void*)csCount);
            InstrumentationCapstoneInsnV8* newInsn = 
              new InstrumentationCapstoneInsnV8(diet, 
              csInsn[0].address, INVALID_PTR, csHandle, instPt);

            cs_free(csInsn, csCount);
            EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
              "here");
            // TODO add capstone info to a handler that we can delete!
            return newInsn;
        }
        else {
            cs_free(csInsn, csCount);
            ShouldNotArrive;
        }

        //cs_free(csInsn, csCount);
        return INVALID_PTR;
    }

    void Instruction::instrumentWithSnippet(InstrumentationSnippet* snippet,
      bool makeDynamic, uint64_t dynamicKey) {
        //sanity check?
        InstrumentationPoint* instPt = getFunction()->getBinary()->
          instrumentInstruction(this, InsnPosition_after, makeDynamic,
          dynamicKey);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for " << getAddr() 
              << ". Returning.");
            return;
        } 
        snippet->insertInstructions(instPt);
    }

//    void Instruction::createInstrumentationInstructions(
//      std::vector<uint8_t>& bytes, std::vector<Instruction*>& insns,
//      bool isARMv8){
//        csh handle = func->getCapstoneHandle();
//        size_t count;
//        cs_insn* insn;
//
//        count = cs_disasm(handle, (uint8_t*)buf, size, addr, 0, &insn);
//        for (uint32_t i = 0; i < count; i++){
//            uint64_t iaddr = insn[i].address;
//            CapstoneInstruction* ins = INVALID_PTR;
//            if (isARMv8){
//                ins = new CapstoneInstructionV8(&(insn[i]), iaddr, &(buf[iaddr - addr]), func, handle);
//            } else {
//                ins = new CapstoneInstructionV7(&(insn[i]), iaddr, &(buf[iaddr - addr]), func, handle);
//            }
//            EPAXAssert(IS_VALID_PTR(ins), "Instruction should not be null "
//              "here");
//            insns.push_back(ins);
//            insn_map[insn[i].address] = insns.size()-1;
//        }
//
//        handlers.push_back((void*)insn);
//        handlers.push_back((void*)count);
//    }

    uint32_t CapstoneInstructionV7::getOpCount(){
        return uint32_t(info->detail->arm.op_count);
    }

    uint32_t CapstoneInstructionV8::getOpCount(){
        return uint32_t(info->detail->arm64.op_count);
    }

    void CapstoneInstructionV8::printOperandTypes(){
        EPAXOut("    Op Immediates: ");
        for (uint32_t opIdx = 0; opIdx < getOpCount(); opIdx++) {
            if (info->detail->arm64.operands[opIdx].type == 
              ARM64_OP_IMM) {
                EPAXOut("    "  << info->detail->arm64.operands[opIdx].imm);
            }
        }
        return;
    }

    cs_arm_op* getOperandV7(diet_cs_insn* info, uint32_t num){
        uint32_t op_cnt = info->detail->arm.op_count;
        EPAXAssert(op_cnt > num, "Invalid operand selected");
        return &(info->detail->arm.operands[num]);
    }

    cs_arm64_op* getOperandV8(diet_cs_insn* info, uint32_t num){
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

    void CapstoneInstructionV7::createDietArm(cs_arm* arm, diet_cs_arm* dest) {
        memcpy(dest, arm, sizeof(diet_cs_arm));
        dest->operands = new cs_arm_op[dest->op_count];
        memcpy(dest->operands, arm->operands, 
          sizeof(struct cs_arm64_op)*dest->op_count);
    }

    void CapstoneInstructionV8::createDietArm(cs_arm64* arm, 
      diet_cs_arm64* dest) {

        memcpy(dest, arm, sizeof(diet_cs_arm64));
        dest->operands = new cs_arm64_op[dest->op_count];
        memcpy(dest->operands, arm->operands, 
          sizeof(struct cs_arm64_op)*dest->op_count);

        /*bool doAssert = true;
        if (doAssert) {
            EPAXAssert(dest->cc == arm->cc, "cs_arm64 mismatch at field cc, dest: "
              << std::dec << dest->cc << ", arm: " << arm->cc << std::endl);
            EPAXAssert(dest->update_flags == arm->update_flags, 
              "cs_arm64 mismatch at field update_flags, dest: "
              << std::dec << dest->update_flags << ", arm: " << arm->update_flags 
              << std::endl);
            EPAXAssert(dest->writeback == arm->writeback, 
              "cs_arm64 mismatch at field writeback, dest: "
              << std::dec << dest->writeback << ", arm: " << arm->writeback 
              << std::endl);
            EPAXAssert(dest->group == arm->group, 
              "cs_arm64 mismatch at field group, dest: "
              << std::dec << dest->group << ", arm: " << arm->group << std::endl);
            EPAXAssert(dest->op_count == arm->op_count, 
              "cs_arm64 mismatch at field op_count, dest: "
              << std::dec << dest->op_count << ", arm: " << arm->op_count 
              << std::endl);
            //for(int i=0;i<dest->op_count;i++) {
            //    EPAXAssert(dest->operands[i] == arm->operands[i], 
            //      "cs_arm64 mismatch at field operands at index " << std::dec << i
            //      << std::endl);
            //}
        }*/
    }

    CapstoneInstructionV7::CapstoneInstructionV7(diet_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : CapstoneInstruction(insn, a, r, func, h)
    {
    }

    CapstoneInstructionV8::CapstoneInstructionV8(diet_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : CapstoneInstruction(insn, a, r, func, h)
    {
        // HACK: Set some SVE insns to the SVE group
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
        //fprintf(stdout, "Insn %s has id %llu\n", insn->mnemonic, insn->id);
    }

    CapstoneInstruction::CapstoneInstruction(diet_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h)
        : Instruction(a, r, func), useDefRegsSet(false)
    {
        EPAXAssert(NULL != insn, "NULL insn passed to CapstoneInstructionV7 "
          "ctor");
        info = insn;
        handle = h;

        setMemorySize(insn->size);
    }

    CapstoneInstruction::~CapstoneInstruction(){
    }

    CapstoneInstructionV7::~CapstoneInstructionV7(){
    }

    CapstoneInstructionV8::~CapstoneInstructionV8(){
    }

    // Return if this insn has an immediate
    bool CapstoneInstructionV8::hasImmediate() {
        // go through operands and check for an immediate
        for (uint32_t opIdx = 0; opIdx < getOpCount(); opIdx++) {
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

    // TODO: Given a set of bytes, disassemble and replace the instruction
    // info with the new bytes. Can only disassemble and replace one
    // instruction
    void CapstoneInstruction::replaceInstruction(rawbyte_t* insnBuf, const 
      uint32_t size) {

        //EPAXOut << "Address: " << getMemoryAddress() << ENDL;
        //EPAXOut << "Size: " << size  << ENDL;
        //EPAXOut << "Bytes: ";
        //for (uint32_t i = 0; i < size; i++)
        //{
        //  EPAXOut << " " << HEX((int)insnBuf[i]);
        //}
        //EPAXOut << ENDL;
        // Next, disassemble new instruction and set the new instruction 
        // information to this instruction
        csh csHandle = getFunction()->getCapstoneHandle();
        size_t csCount;
        cs_insn* csInsn;
        diet_cs_insn* diet = new diet_cs_insn;

        csCount = cs_disasm(csHandle, (uint8_t*)insnBuf, size, getMemoryAddress(), 0, &csInsn);
        EPAXAssert(csCount == 1, "Should only replace one instruction with a"
          " single instruction");
        CapstoneInstruction::createDietInsn(&(csInsn[0]), diet);
        if (this->isArmV8()) {
            CapstoneInstructionV8::createDietArm(&(csInsn[0].detail->arm64),
              &(diet->detail->arm64));
            diet->detail->is64 = true;
        } else {
            CapstoneInstructionV7::createDietArm(&(csInsn[0].detail->arm),
              &(diet->detail->arm));
            diet->detail->is64 = false;
        }
        info = diet;
        handle = csHandle;

        cs_free(csInsn, csCount);
        getFunction()->addToHandlers((void*)diet);
        getFunction()->addToHandlers((void*)csCount);

    }

    // The passed address is the one you want to offset from
    std::string CapstoneInstructionV8::stringForAssembly(uint64_t addr){
        if (generatesPCRelativeOffset()) {
            csh csHandle = getFunction()->getCapstoneHandle();
            std::stringstream stream;
            stream << info->mnemonic << " ";
            // add ops until we hit the immediate
            for (uint32_t opIdx = 0; opIdx < getOpCount(); opIdx++) {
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
                        if (opIdx < (getOpCount() - 1)) {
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
                if (opIdx < (getOpCount() - 1)) {
                    stream << ", ";
                }
            }
            return stream.str();
        } else {
            return stringRep();
        }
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

    void CapstoneInstructionV8::getDefinedRegs(std::set<arm64_reg>& regs) {
        if (!useDefRegsSet)
            setUseDefRegs();
        regs.insert(defdRegs.begin(), defdRegs.end());
    }

    void CapstoneInstructionV8::getUsedRegs(std::set<arm64_reg>& regs) {
        if (!useDefRegsSet)
            setUseDefRegs();
        regs.insert(usedRegs.begin(), usedRegs.end());
    }

    std::string CapstoneInstructionV8::getDeadGPR(bool in) {
        std::set<arm64_reg> deadRegs;
        getDeadGPRs(deadRegs, in);
        // If there are no dead registers, return ""
        if (deadRegs.empty())
            return "";

        csh csHandle = getFunction()->getCapstoneHandle();
        std::string regName(cs_reg_name(csHandle, *(deadRegs.begin())));
        return regName;
    }

    void CapstoneInstructionV8::getDeadGPRs(std::queue<EPAXRegister>& regs,
      bool in, uint32_t numRegs) {
        std::set<arm64_reg> deadRegs;
        getDeadGPRs(deadRegs, in);

        // If there are no dead registers, return
        // Otherwise, use the highest dead registers (trying to
        // avoid x29 and x30 (fp and lr) since they are more likely
        // to cause huge problems if there was an error in analysis
        // (x29 and x30 are currently labeled lower)
        if (deadRegs.empty())
            return;

        auto it = deadRegs.end();
        uint32_t numDeadRegs = deadRegs.size();
        csh csHandle = getFunction()->getCapstoneHandle();
        for (auto i = 0; i < numRegs && i < numDeadRegs; i++) {
            it--;
            arm64_reg reg = *(it);
            // Get string for the register
            EPAXRegister epaxReg = getEPAXRegister(reg);
            regs.push(epaxReg);
        }
    }

    void CapstoneInstructionV8::getDeadGPRs(std::set<arm64_reg>& regs, bool in){
        std::set<arm64_reg> liveRegs;
        if (in)
            liveRegs = liveInRegs;
        else
            liveRegs = liveOutRegs;

        // Start with 1 since the zero reg can't be written
        for (auto i = 1; i <= 30; i++) {
            // If Wi is live, then it's not dead. Continue
            arm64_reg wReg = (arm64_reg)(ARM64_REG_W0 + i);
            if (liveRegs.find(wReg) != liveRegs.end())
                continue;
            // If Xi is live, then not dead. Add it.
            arm64_reg xReg;
            if (i == 29)
                xReg = ARM64_REG_FP;
            else if (i == 30)
                xReg = ARM64_REG_LR;
            else
                xReg = (arm64_reg)(ARM64_REG_X0 + i);
            if (liveRegs.find(xReg) == liveRegs.end())
                regs.insert(xReg);
        }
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
        if (csRegister >= ARM64_REG_P0 && csRegister <= ARM64_REG_P15)
            return EPAX_P_REG(csRegister - ARM64_REG_P0);
        if (csRegister >= ARM64_REG_Z0 && csRegister <= ARM64_REG_Z31)
            return EPAX_Z_REG(csRegister - ARM64_REG_Z0);
        EPAXAssert(csRegister != ARM64_REG_WSP, "Trying to convert Capstone "
          "WSP reg to EPAX; EPAX doesn't have that register yet.");
        return EPAXRegister_INVALID;
    }

    void CapstoneInstructionV8::setUseDefRegs() {
        cs_regs regsRead, regsWrite;
        uint8_t readCount, writeCount;

        // Set the bool so that we only set these once per insn
        useDefRegsSet = true;
        csh csHandle = getFunction()->getCapstoneHandle();
        /*if (cs_regs_access(csHandle, info, regsRead, &readCount, regsWrite,
          &writeCount) == 0) {*/
        if (info->detail->regs_read_count > 0 || 
            info->detail->regs_write_count > 0) {
            for (auto i = 0; i < readCount; i++)
                usedRegs.insert((arm64_reg)regsRead[i]);
            for (auto i = 0; i < writeCount; i++)
                defdRegs.insert((arm64_reg)regsWrite[i]);
        }

        // Capstone doesn't set the uses for "compares" correctly. It sets the
        // destination register as "defined" instead of used. (The manual does
        // say that these are similar to add/sub, but that the result is
        // discarded)
        if (isComparisonOp()) {
            std::set<arm64_reg> moveRegs;
            for (auto itr = defdRegs.begin(); itr != defdRegs.end(); itr++) {
                // Used to only move the non-special regs, but came across
                // a cmp x30, x1 (the LR reg). So let's move all of them.
                moveRegs.insert(*itr);
            }
            for (auto itr = moveRegs.begin(); itr != moveRegs.end(); itr++) {
                defdRegs.erase(*itr);
                usedRegs.insert(*itr);
            }
        }

        // Capstone doesn't set the uses for "while*" instructions
        if (isSVELoopInsn()) {
            for (int i = 0; i < 3; i++) {
                cs_arm64_op* op = getOperandV8(info, i);
                if (op->type == ARM64_OP_REG) {
                    if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15)
                        usedRegs.insert(op->reg);
                    else if (op->reg >= ARM64_REG_W0 && op->reg <=
                      ARM64_REG_W30)
                        usedRegs.insert(op->reg);
                    else if (op->reg >= ARM64_REG_X0 && op->reg <=
                      ARM64_REG_X28)
                        usedRegs.insert(op->reg);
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
                usedRegs.insert(r);
            }
            usedRegs.insert(ARM64_REG_FP); // x29
            usedRegs.insert(ARM64_REG_LR); // x30
        }

        // If the used/defs include alias registers (in remove) , set them to 
        // the main value (alias)
        arm64_reg remove[4] = {ARM64_REG_IP0, ARM64_REG_IP1, ARM64_REG_X29, 
          ARM64_REG_X30};
        arm64_reg alias[4] = {ARM64_REG_X16, ARM64_REG_X17, ARM64_REG_FP, 
          ARM64_REG_LR};
        for (auto i = 0; i < 4; i++) {
            auto search = usedRegs.find(remove[i]);
            if (search != usedRegs.end()) {
                usedRegs.erase(search);
                usedRegs.insert(alias[i]);
            }

            search = defdRegs.find(remove[i]);
            if (search != defdRegs.end()) {
                defdRegs.erase(search);
                defdRegs.insert(alias[i]);
            }
        }

    }

    void CapstoneInstructionV8::setLiveInRegs(std::set<arm64_reg>& regs) {
        liveInRegs.insert(regs.begin(), regs.end());
    }

    void CapstoneInstructionV8::setLiveOutRegs(std::set<arm64_reg>& regs) {
        liveOutRegs.insert(regs.begin(), regs.end());
    }

    // TODO: Maybe move this to Instruction?
    // A return of 0 means this is sve dependant and the calling function needs
    // to take a return of 0 into account and handle it appropriately.
    uint8_t CapstoneInstructionV7::getWriteSize() {
        uint8_t amount = (uint8_t) -1;
        cs_arm64_op* op0 = getOperandV8(info, 0);
        if (op0->type != ARM64_OP_REG) {
            EPAXWarn("READ/WRITE FROM NON REG AT ADDR: " 
              << HEX(getMemoryAddress()));
            EPAXWarn("EXITING");
            exit(1);
        }
        switch (info->id) {
            // 8
            case ARM64_INS_LDPSW:
                amount = 8;
                break;

            // 4
            case ARM64_INS_LDRSW:
            case ARM64_INS_LDTRSW:
            case ARM64_INS_LDURSW:
                amount = 4;
                break;

            // 2
            case ARM64_INS_LDARH:
            case ARM64_INS_LDAXRH:
            case ARM64_INS_LDRH:
            case ARM64_INS_LDRSH:
            case ARM64_INS_LDTRH:
            case ARM64_INS_LDTRSH:
            case ARM64_INS_LDURH:
            case ARM64_INS_LDURSH:
            case ARM64_INS_LDXRH:
            case ARM64_INS_STLRH:
            case ARM64_INS_STLXRH:
            case ARM64_INS_STRH:
            case ARM64_INS_STTRH:
            case ARM64_INS_STURH:
            case ARM64_INS_STXRH:
                amount = 2;
                break;

            // 1
            case ARM64_INS_LDARB:
            case ARM64_INS_LDAXRB:
            case ARM64_INS_LDRB:
            case ARM64_INS_LDRSB:
            case ARM64_INS_LDTRB:
            case ARM64_INS_LDTRSB:
            case ARM64_INS_LDURB:
            case ARM64_INS_LDURSB:
            case ARM64_INS_LDXRB:
            case ARM64_INS_STLRB:
            case ARM64_INS_STLXRB:
            case ARM64_INS_STRB:
            case ARM64_INS_STTRB:
            case ARM64_INS_STURB:
            case ARM64_INS_STXRB:
                amount = 1;
                break;

            //case depends on destination register x is 8, w is 4
            case ARM64_INS_LDAR:
            case ARM64_INS_LDAXR:
            case ARM64_INS_LDR:
            case ARM64_INS_LDTR:
            case ARM64_INS_LDUR:
            case ARM64_INS_LDXR:
            case ARM64_INS_STLR:
            case ARM64_INS_STLXR:
            case ARM64_INS_STR:
            case ARM64_INS_STTR:
            case ARM64_INS_STUR:
            case ARM64_INS_STXR:
                if ( (op0->reg >= ARM64_REG_X0 && op0->reg <= ARM64_REG_X28)
                  || (op0->reg == ARM64_REG_FP || op0->reg == ARM64_REG_LR) 
                  || (op0->reg == ARM64_REG_XZR) ) {
                    amount = 8;
                } else if ((op0->reg >= ARM64_REG_W0 && op0->reg <= 
                  ARM64_REG_W30) || (op0->reg == ARM64_REG_WZR) ) { 
                    amount = 4;
                } else if (op0->reg >= ARM64_REG_Q0 && op0->reg <= 
                  ARM64_REG_Q31) {
                    amount = 16;
                } else if (op0->reg >= ARM64_REG_D0 && op0->reg <= 
                  ARM64_REG_D31) {
                    amount = 8;
                } else if (op0->reg >= ARM64_REG_S0 && op0->reg <= 
                  ARM64_REG_S31) {
                    amount = 4;
                } else if (op0->reg >= ARM64_REG_H0 && op0->reg <= 
                  ARM64_REG_H31) {
                    amount = 2;
                } else if (op0->reg >= ARM64_REG_B0 && op0->reg <= 
                  ARM64_REG_B31) {
                    amount = 1;
                } else if (op0->reg >= ARM64_REG_Z0 && op0->reg <=
                  ARM64_REG_Z31) {
                    // a return of 0 must be handled by the calling function.
                    // TODO test this with this case being false, v7 shouldn't
                    // have sve registers?
                    amount = 0;
                } else {
                    EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
                      "] Unknown register in stxr: " << DEC(op0->reg));
                }
                break;

            //case depends on destination register x is 16, w is 8
            case ARM64_INS_LDAXP:
            case ARM64_INS_LDNP:
            case ARM64_INS_LDP:
            case ARM64_INS_LDXP:
            case ARM64_INS_STLXP:
            case ARM64_INS_STNP:
            case ARM64_INS_STP:
            case ARM64_INS_STXP:
                if ( (op0->reg >= ARM64_REG_X0 && op0->reg <= ARM64_REG_X28)
                  || (op0->reg == ARM64_REG_FP || op0->reg == ARM64_REG_LR) 
                  || (op0->reg == ARM64_REG_XZR) ){
                    amount = 16;
                } else if ((op0->reg >= ARM64_REG_W0 && op0->reg <= 
                  ARM64_REG_W30) || (op0->reg == ARM64_REG_WZR) ){ 
                    amount = 8;
                } else if(op0->reg >= ARM64_REG_Q0 && op0->reg <= ARM64_REG_Q31){
                    amount = 16; // add in case for z, v, s, h, and b floating point regs?
                } else if(op0->reg >= ARM64_REG_D0 && op0->reg <= ARM64_REG_D31){
                    amount = 8;
                } else if(op0->reg >= ARM64_REG_S0 && op0->reg <= ARM64_REG_S31){
                    amount = 4; 
                } else if(op0->reg >= ARM64_REG_H0 && op0->reg <= ARM64_REG_H31){
                    amount = 2;
                } else if(op0->reg >= ARM64_REG_B0 && op0->reg <= ARM64_REG_B31){
                    amount = 1;
                } else {
                    EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
                      "] Unknown register in stxp: " << DEC(op0->reg));
                }
                break;
        };
        if (amount == ((uint8_t) -1)) {
            EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
              "] Unknown mneumonic in getWriteSize: " << DEC(info->id));
        }
        return amount;
    }

    // TODO: Maybe move this to Instruction?
    // A return of 0 means this is sve dependant and the calling function needs
    // to take a return of 0 into account and handle it appropriately.
    uint8_t CapstoneInstructionV8::getWriteSize() {
        uint8_t amount = (uint8_t) -1;
        cs_arm64_op* op0 = getOperandV8(info, 0);
        if (op0->type != ARM64_OP_REG) {
            EPAXWarn("READ/WRITE FROM NON REG AT ADDR: " 
              << HEX(getMemoryAddress()));
            EPAXWarn("EXITING");
            exit(1);
        }
        switch (info->id) {
            // 8
            case ARM64_INS_LD1:
            case ARM64_INS_LD1RD:
            case ARM64_INS_LDPSW:
                amount = 8;
                break;

            // 4
            case ARM64_INS_LDRSW:
            case ARM64_INS_LDTRSW:
            case ARM64_INS_LDURSW:
                amount = 4;
                break;

            // 2
            case ARM64_INS_LDARH:
            case ARM64_INS_LDAXRH:
            case ARM64_INS_LDRH:
            case ARM64_INS_LDRSH:
            case ARM64_INS_LDTRH:
            case ARM64_INS_LDTRSH:
            case ARM64_INS_LDURH:
            case ARM64_INS_LDURSH:
            case ARM64_INS_LDXRH:
            case ARM64_INS_STLRH:
            case ARM64_INS_STLXRH:
            case ARM64_INS_STRH:
            case ARM64_INS_STTRH:
            case ARM64_INS_STURH:
            case ARM64_INS_STXRH:
                amount = 2;
                break;

            // 1
            case ARM64_INS_LDARB:
            case ARM64_INS_LDAXRB:
            case ARM64_INS_LDRB:
            case ARM64_INS_LDRSB:
            case ARM64_INS_LDTRB:
            case ARM64_INS_LDTRSB:
            case ARM64_INS_LDURB:
            case ARM64_INS_LDURSB:
            case ARM64_INS_LDXRB:
            case ARM64_INS_STLRB:
            case ARM64_INS_STLXRB:
            case ARM64_INS_STRB:
            case ARM64_INS_STTRB:
            case ARM64_INS_STURB:
            case ARM64_INS_STXRB:
                amount = 1;
                break;

            //case depends on destination register x is 8, w is 4
            case ARM64_INS_LD1D:
            case ARM64_INS_LDAR:
            case ARM64_INS_LDAXR:
            case ARM64_INS_LDR:
            case ARM64_INS_LDTR:
            case ARM64_INS_LDUR:
            case ARM64_INS_LDXR:
            case ARM64_INS_ST1D:
            case ARM64_INS_STLR:
            case ARM64_INS_STLXR:
            case ARM64_INS_STR:
            case ARM64_INS_STTR:
            case ARM64_INS_STUR:
            case ARM64_INS_STXR:
                if ( (op0->reg >= ARM64_REG_X0 && op0->reg <= ARM64_REG_X28)
                  || (op0->reg == ARM64_REG_FP || op0->reg == ARM64_REG_LR) 
                  || (op0->reg == ARM64_REG_XZR) ) {
                    amount = 8;
                } else if ((op0->reg >= ARM64_REG_W0 && op0->reg <= 
                  ARM64_REG_W30) || (op0->reg == ARM64_REG_WZR) ) { 
                    amount = 4;
                } else if (op0->reg >= ARM64_REG_Q0 && op0->reg <= 
                  ARM64_REG_Q31) {
                    amount = 16;
                } else if (op0->reg >= ARM64_REG_D0 && op0->reg <= 
                  ARM64_REG_D31) {
                    amount = 8;
                } else if (op0->reg >= ARM64_REG_S0 && op0->reg <= 
                  ARM64_REG_S31) {
                    amount = 4;
                } else if (op0->reg >= ARM64_REG_H0 && op0->reg <= 
                  ARM64_REG_H31) {
                    amount = 2;
                } else if (op0->reg >= ARM64_REG_B0 && op0->reg <= 
                  ARM64_REG_B31) {
                    amount = 1;
                } else if (op0->reg >= ARM64_REG_Z0 && op0->reg <= 
                  ARM64_REG_Z31) {
                    // a return of 0 must be handled by the calling function.
                    amount = 0;
                } else {
                    EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
                      "] Unknown register in stxr: " << DEC(op0->reg));
                }
                break;

            //case depends on destination register x is 16, w is 8
            case ARM64_INS_LDAXP:
            case ARM64_INS_LDNP:
            case ARM64_INS_LDP:
            case ARM64_INS_LDXP:
            case ARM64_INS_STLXP:
            case ARM64_INS_STNP:
            case ARM64_INS_STP:
            case ARM64_INS_STXP:
                if ( (op0->reg >= ARM64_REG_X0 && op0->reg <= ARM64_REG_X28)
                  || (op0->reg == ARM64_REG_FP || op0->reg == ARM64_REG_LR) 
                  || (op0->reg == ARM64_REG_XZR) ){
                    amount = 16;
                } else if ((op0->reg >= ARM64_REG_W0 && op0->reg <= 
                  ARM64_REG_W30) || (op0->reg == ARM64_REG_WZR) ){ 
                    amount = 8;
                } else if(op0->reg >= ARM64_REG_Q0 && op0->reg <= ARM64_REG_Q31){
                    // add in case for z, v, s, h, and b floating point regs?
                    amount = 16; 
                } else if(op0->reg >= ARM64_REG_D0 && op0->reg <= ARM64_REG_D31){
                    amount = 8;
                } else if(op0->reg >= ARM64_REG_S0 && op0->reg <= ARM64_REG_S31){
                    amount = 4; 
                } else if(op0->reg >= ARM64_REG_H0 && op0->reg <= ARM64_REG_H31){
                    amount = 2;
                } else if(op0->reg >= ARM64_REG_B0 && op0->reg <= ARM64_REG_B31){
                    amount = 1;
                } else {
                    EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
                      "] Unknown register in stxp: " << DEC(op0->reg));
                }
                break;
        };
        if (amount == ((uint8_t) -1)) {
            fprintf(stderr, "ARM64_INS_LD1: %d\n", ARM64_INS_LD1);
            EPAXAssert(false, "[" << HEX(getMemoryAddress()) << 
              "] Unknown mneumonic in getWriteSize: " << DEC(info->id));
        }
        return amount;
    }

    void CapstoneInstructionV7::print(std::ostream& stream){
        diet_cs_detail* detail = info->detail;
        EPAXOut(HEX(getMemoryAddress()) << ": " << stringRep());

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
        diet_cs_detail* detail = info->detail;
        EPAXOut(HEX(getMemoryAddress()) << ": " << stringRep());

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
        }

        if (detail->arm.update_flags)
            printf("\tUpdate-flags: True\n");

        if (detail->arm.writeback)
            printf("\tWrite-back: True\n");
    }

    bool CapstoneInstructionV7::generatesPCRelativeOffset(){
        ShouldNotArrive;
    }

    // See Section C6.3 of ARM reference manual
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
    // is return false
    bool CapstoneInstructionV8::generatesPCRelativeOffsetEscape(){
        unsigned int id = info->id;
        switch (id){
        case ARM64_INS_ADR:
            return true;
            break;
        }
        return false;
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
            diet_cs_detail* detail = info->detail;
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
        case ARM64_INS_TBNZ:
        case ARM64_INS_TBZ:
        case ARM64_INS_RET:
            return true;
        }
        return false;
    }
    
    bool CapstoneInstructionV8::isOffsetFromPage() { 
        if (info->id == ARM64_INS_ADRP) {
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV7::isCall(){
        return (info->id == ARM_INS_BL || info->id == ARM_INS_BLX);
    }

    bool CapstoneInstructionV8::isCall(){
        return isFunctionCall();
    }

    uint64_t CapstoneInstructionV7::getBranchTarget(){
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");

        uint32_t op_cnt = getOpCount();
        EPAXAssert(op_cnt == 1 || op_cnt == 2, "Expected 1 or 2 operands to "
          "branch instruction");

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
        // TODO: Handle addresses from registers
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");

        uint32_t op_cnt = getOpCount();
        if (!isReturn()){
            // If the branch is a return, it may not have an operand. If it is
            // absent, the default is register X30.
            // This function currently doesn't handle register addresses. Until
            // then, we return an INVALID address for returns.
            EPAXAssert(op_cnt == 1 || op_cnt == 2 || op_cnt == 3, "Expected 1 "
            "2, or 3 operands to branch instruction");
  
            cs_arm64_op* op = getOperandV8(info, op_cnt - 1);
            switch (op->type){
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

        uint32_t op_cnt = getOpCount();
        EPAXAssert(op_cnt == 1 || op_cnt == 2 || op_cnt == 3, "Expected 1"
          " 2, or 3 operands to branch instruction");
  
        cs_arm64_op* op = getOperandV8(info, op_cnt - 1);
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
        // Function calls are special cases. For the purposes of a control
        // flow graph, a function call would produce a basic block between
        // this insn and the fallthrough insn. On the other hand, CFGs are
        // by function anyway, so maybe we don't care so much for CFGs.
        // For the purposes of instrumentation, we need to know that the 
        // fallthrough insn is the next one to be executed TODO
        if (isCall()){
            return true;
        }

        return false;
    }

    uint64_t CapstoneInstruction::fallthroughTarget(){
        EPAXAssert(hasFallthrough(), "Cannot call this on an instruction w/o "
          "fallthrough");
        return getMemoryAddress() + getMemorySize();
    }

    uint32_t CapstoneInstruction::getControlTargets(std::vector<uint64_t>& tgts){
        if (hasFallthrough()){
//            EPAXOut << "  " << HEX(getMemoryAddress()) << " has Fallthrough "
//              "with addr " << fallthroughTarget() << ENDL;
            tgts.push_back(fallthroughTarget());
        }
        if (isBranch()){
//            EPAXOut << "  " << HEX(getMemoryAddress()) << " has branch with "
//              "addr " << getBranchTarget() << ENDL;
            tgts.push_back(getBranchTarget());
        }
        if (!isReturn()){
            EPAXAssert(tgts.size() > 0, "This instruction appears to have no "
              "control targets");
        }
        return tgts.size();
    }

    bool CapstoneInstructionV8::isAlias(){
        return isAliasHelper();
    }

    bool CapstoneInstructionV8::isSveOp(){
        if (info->detail->arm64.group == ARM64_GRP_SVE) {
            return true;
        }
        return false;
    }

    // Workaround for insns that are not in the assembler yet
    bool CapstoneInstructionV8::isAssemblable() {
        if (isSveOp())
            // EEO TODO good deubgging spot sve ops with no predicate reg
            return false;

        if (info->id == ARM64_INS_LDADDAL || info->id == ARM64_INS_CASAL)
            return false;

        return true;
    }

    bool CapstoneInstructionV7::isFpOp(){
        // is it better just to check all the operand types for FP regs? 
        // or do both?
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

    bool CapstoneInstructionV8::isFpOp(){
        // is it better just to check all the operand types for FP regs? 
        // or do both?
      /*  for (int i = 0; i < info->detail->groups_count; i++){
            uint8_t grp = info->detail->groups[i];
            switch (grp){
            case ARM64_GRP_FPARMV8:
            case ARM64_GRP_NEON:
                return true;
            }
        } ORIGINAL CODE */
        return isFPTypeHelper();
    }

    bool CapstoneInstructionV8::isPolyOp(){
        return isPolyTypeHelper();
    }

    bool CapstoneInstructionV8::isAddSubOp(){
        return isAddSubHelper();
    }

    bool CapstoneInstructionV8::isComparisonOp(){
        return isCompareHelper();
    }

    bool CapstoneInstructionV8::isDivideOp(){
        return isDivideHelper();
    }

    bool CapstoneInstructionV8::isLogicOp(){
        return isLogicHelper();
    }

    bool CapstoneInstructionV8::isMinMaxOp(){
        return isMinMaxHelper();
    }

    bool CapstoneInstructionV8::isMultiplyOp(){
        return isMultiplyHelper();
    }

    bool CapstoneInstructionV8::isOtherALUOp(){
        return isOtherALUOpHelper();
    }

    bool CapstoneInstructionV8::isPermutationOp(){
        return isPermuteHelper();
    }

    bool CapstoneInstructionV8::isReductionOp(){
        return isReductionHelper();
    }

    bool CapstoneInstructionV8::isSqrtOp(){
        return isSqrtHelper();
    }

    bool CapstoneInstructionV7::isConditionalBranch(){
        return touchesPC() && getCondition() != PredCondition_AL;
    }

    bool CapstoneInstructionV8::isConditionalBranch(){
        if (isConditionalBranchHelper()) {
            unsigned int id = info->id;
            // B v B.cond: Capstone seems to differentiate between these
            // two mnemonics by setting B's PredCondition to "INVALID"
            // For EPAX purposes, then, an INVALID pred condition is the
            // the same as always branching.
            if (id == ARM64_INS_B) {
                PredCondition condition = CapstoneToPredConditionV8(
                  info->detail->arm64.cc);
                if (condition == PredCondition_AL || 
                  condition == PredCondition_INVALID) {
                    return false;
                }
            }
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV7::isUnconditionalBranch(){
        return touchesPC() && (CapstoneToPredConditionV7(info->detail->arm.cc) == PredCondition_AL);
    }

    bool CapstoneInstructionV8::isUnconditionalBranch(){
        // Capstone's detail->arm64.cc condition detail is only collected for
        // B.cond branches. Thus, we have to label these by hand (2017)
        if (isUnconditionalBranchHelper()) {
            unsigned int id = info->id;
            // B v B.cond: Capstone seems to differentiate between these
            // two mnemonics by setting B's PredCondition to "INVALID"
            // For EPAX purposes, then, an INVALID pred condition is the
            // the same as always branching.
            if (id == ARM64_INS_B) {
                PredCondition condition = CapstoneToPredConditionV8(
                  info->detail->arm64.cc);
                if (condition == PredCondition_AL || 
                  condition == PredCondition_INVALID) {
                    return true;
                } else {
                    return false;
                }
            }
            return true;
        }
        return false;
    }

    bool CapstoneInstructionV8::isFunctionCall(){
        return isFunctionCallHelper();
    }

    bool CapstoneInstructionV8::isAddrGenHelperOp(){
        return isAddrGenHelperOpHelper();
    }

    bool CapstoneInstructionV8::isBitLogicHelperOp(){
        return isBitLogicHelperOpHelper();
    }

    bool CapstoneInstructionV8::isConversionHelperOp(){
        return isConversionHelperOpHelper();
    }

    bool CapstoneInstructionV8::isMoveHelperOp(){
        return isMoveHelperOpHelper();
    }

    bool CapstoneInstructionV8::isOtherHelperOp(){
        return isOtherHelperOpHelper();
    }

    bool CapstoneInstructionV8::isAtomicMemop(){
        return isAtomicMemopHelper();
    }

    bool CapstoneInstructionV8::isHintingMemop(){
        return isHintMemopHelper();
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
        return isLoadHelper();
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
        return isStoreHelper();
    }

    bool CapstoneInstructionV8::isPrefetch(){
        return isPrefetchHelper();
    }

    bool CapstoneInstructionV8::isSingleMemop(){
        return isSingleMemopHelper();
    }

    bool CapstoneInstructionV8::isPairMemop(){
        return isPairMemopHelper();
    }

    bool CapstoneInstructionV8::isMultipleMemop(){
        return isMultipleMemopHelper();
    }

    // FIXME Not all instructions that have a predicate register, are predicated
    // They do work on predicate registers but are unpredictated.
    bool CapstoneInstructionV8::isPredicated() {
        if (!isSveOp())
            return false;
        uint32_t op_cnt = info->detail->arm64.op_count;
        for (uint32_t opNum = 0; opNum < op_cnt; opNum++) {
            cs_arm64_op* currOp = getOperandV8(info, opNum);
            // If this operand is a register and the register is a P reg
            if (currOp->type == ARM64_OP_REG && (
              currOp->reg >= ARM64_REG_P0 && currOp->reg <= ARM64_REG_P15))
                return true;
        }
        return false;
    }

    // Get the operand that would represent the memory operand
    // This is not necessarily ARM64_OP_MEM -- can be of type IMM
    cs_arm64_op CapstoneInstructionV8::getMemoryOperand() {
        cs_arm64_op immOp;
        bool foundImmOperand = false;
        uint32_t opCnt = info->detail->arm64.op_count;
        // Go through and search for a memory operand. Save immediate operand
        // in case we don't find a memory operand
        for (uint32_t opNum = 0; opNum < opCnt; opNum++) {
            cs_arm64_op* currOp = getOperandV8(info, opNum);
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

    bool CapstoneInstructionV8::hasMemBaseRegister() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.type != ARM64_OP_MEM) {
            return false;
        }
        return memOp.mem.base != ARM64_REG_INVALID;
    }

    bool CapstoneInstructionV8::hasMemIndexRegister() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.type != ARM64_OP_MEM) {
            return false;
        }
        return memOp.mem.index != ARM64_REG_INVALID;
    }

    bool CapstoneInstructionV8::hasMemImmediate() {
        cs_arm64_op memOp = getMemoryOperand();
        return memOp.type == ARM64_OP_IMM;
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

    // Note: this covers all types of shifts, not just the more common LSL
    bool CapstoneInstructionV8::doesMemOperandShift() {
        cs_arm64_op memOp = getMemoryOperand();
        if (memOp.shift.type == ARM64_SFT_INVALID) { 
            return false;
        } else {
            return true;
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

    // Get esize -- final size of the element being loaded/stored
    // TODO this will need to get changed with static analysis revamp
    // DOES NOT work for ldr and str on storing z reg since it will return
    // the sve length (instead of 8). This also will not work for the p
    // registers since it will return 0.
    uint64_t CapstoneInstructionV8::getElementSize() {
        // This grabs element size for the 0th operand
        return getDestinationDatatypeSizeInBits();
        // use VAS Specifier
    }

    // Get msize -- original size of the element being loaded/stored
    uint64_t CapstoneInstructionV8::getMemoryElementSize() {
        EPAXAssert(isSveOp(), "getMemoryElementSize is supposed to return "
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

    bool CapstoneInstructionV8::isMemOperandScalarImm() {
        return (getAddressingMode() == EPAXAddressingMode_Imm);
    }

    bool CapstoneInstructionV8::isMemOperandScalarScalar() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Scalar_Plus_Scalar);
    }

    bool CapstoneInstructionV8::isMemOperandScalarVector() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Scalar_Plus_Vector);
    }

    bool CapstoneInstructionV8::isMemOperandVectorImm() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Vector_Plus_Imm);
    }

    // grabs the appropriate capstone operand and converts it to an 
    // EPAXRegister
    EPAXRegister CapstoneInstructionV8::getPredicateRegister() {
        if (!isPredicated()) {
            return EPAXRegister_INVALID;
        }
        // FIXME make more robust -- see isPredicated
        uint32_t opCnt = info->detail->arm64.op_count;
        for (int opNum = 0 ; opNum < opCnt; opNum++) {
            cs_arm64_op* currOp = getOperandV8(info, opNum);
            EPAXRegister currReg = getEPAXRegister(currOp->reg);
            if (currOp->type == ARM64_OP_REG && IS_P_REG(currReg)) {
                return currReg;
            }
        }
        return EPAXRegister_INVALID;
    }

    bool CapstoneInstructionV7::isNop() {
        ShouldNotArrive;
    }

    bool CapstoneInstructionV8::isNop() {
        uint32_t id = getId();
        if (id == ARM64_INS_NOP) {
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
        if (!isSveOp()) {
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

    // TODO clean up and comment this function.
    // TODO verify use case for this function, if there is one.
    uint32_t CapstoneInstructionV8::getDestinationRegisterSizeInBits(){
        if (getOpCount() > 0){
            diet_cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 0);
            if (op->type == ARM64_OP_REG){
                if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                    return 0;
                }
                if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
                    // SVELength will not be set by this time
                    uint32_t sveLength = this->getFunction()->getBinary()->
                      getSVELength();
                    return sveLength; 
                    //return getDatatypeBitsV8(op);
                } 
                return getRegisterBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstructionV8::getSourceRegisterSizeInBits(){
        uint32_t sveLength = this->getFunction()->getBinary()->getSVELength();
        if (getOpCount() > 1){
            diet_cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 1);
            if (op->type == ARM64_OP_REG){
                // normally we check the second operand, but in the case that
                // it is a p register we check the first operand
                if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                    op = getOperandV8(info, 0);
                    if (op->type != ARM64_OP_REG) {
                        return 0;
                    }
                    if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                        return 0;
                    }
                }
                // now that we have the operand we are checking, check if it is
                // a z register and if so, return the sve register length
                if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
                    return sveLength; 
                }
                // otherwise get the register size in bits
                return getRegisterBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstructionV7::getSourceDatatypeSizeInBits(){
        return 0;
    }

    uint32_t CapstoneInstructionV7::getSourceNumberOfElements(){
        return 0;//EMMET not sure if we should implement this
    }


    uint32_t getDatatypeBitsV8(cs_arm64_op* op){
        EPAXAssert(IS_VALID_PTR(op), "op must be valid");
        EPAXAssert(op->type == ARM64_OP_REG, "op must be a register operand");
        if (op->vas != ARM64_VAS_INVALID){
            switch (op->vas){
            case ARM64_VAS_1B:
            case ARM64_VAS_8B:
            case ARM64_VAS_16B:
                return 8;
            case ARM64_VAS_1H:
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
        }
        // if this is a z reg, return 256 as a value to catch when this is
        // called to return the sve register length
        if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
            return 256;
        }
        //EMMET
        return getRegisterBitsV8(op);
    }

    uint32_t CapstoneInstructionV8::getSourceDatatypeSizeInBits(){
        if (getOpCount() > 1){
            diet_cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 1);
            if (op->type == ARM64_OP_REG){
                if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                    op = getOperandV8(info, 0);
                    if (op->type != ARM64_OP_REG) {
                        return 0;
                    }
                    if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                        return 0;
                    }
                } 
                if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
                    // TODO is this right? make sure this gets tested
                    // if this returns 256, we are signifying that we want to 
                    // return the sve register length, anything else is assumed
                    // to be the value we actually want to return
                    uint32_t datatypeBits = getDatatypeBitsV8(op);
                    if (datatypeBits == 256) {
                        return this->getFunction()->getBinary()->getSVELength();
                    } else {
                        return datatypeBits;
                    }
                }
                return getDatatypeBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstructionV8::getDestinationDatatypeSizeInBits(){
        if (getOpCount() > 1){
            diet_cs_detail* detail = info->detail;
            cs_arm64_op* op = getOperandV8(info, 0);
            if (op->type == ARM64_OP_REG){
                if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                    // This seems like it should be updated to be more robust.
                    // If we are looking at a P reg we should be trying to find
                    // out if there is a different register that we are actually
                    // looking at to get the size of the destination datatype
                    // If just P regs in instruction, there is no explicit data
                    // type that can be found from the instruction so return 0
                    // indicating there is no element size
                    // TODO harden this section of code
                    // EEO TODO good debugging spot for sve op with no
                    // predicate register
                    return 0;
                } 
                if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
                    // TODO harden this section of code
                    // if this returns 256, we are signifying that we want to 
                    // return the sve register length, anything else is assumed
                    // to be the value we actually want to return
                    uint32_t datatypeBits = getDatatypeBitsV8(op);
                    if (datatypeBits == 256) {
                        return this->getFunction()->getBinary()->getSVELength();
                    } else {
                        return datatypeBits;
                    }
                }
                return getDatatypeBitsV8(op);
            }
        }
        return 0;
    }

    uint32_t CapstoneInstructionV8::getSourceNumberOfElements(){
        uint32_t sveLength = this->getFunction()->getBinary()->getSVELength();
        // if we have only one operand we return 0 as an error out value
        if (getOpCount() <= 1) {
            return 0;
        }
        diet_cs_detail* detail = info->detail;
        cs_arm64_op* op = getOperandV8(info, 1);
        // if our operand isn't a reg we return 0 as an error out value
        if (op->type != ARM64_OP_REG) {
            return 0;
        }
        // we have the special case were the 2nd operand is a p register we
        // need to check the first operand to figure out the number of elements
        if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
            op = getOperandV8(info, 0);
            // if the first register is not a reg and second register is a p
            // register we return 0 as an error out value
            if (op->type != ARM64_OP_REG) {
                return 0;
            }
            // if both the first and second registers are p registers we cannot
            // determine number of elements and return 0 as an error out val
            if (op->reg >= ARM64_REG_P0 && op->reg <= ARM64_REG_P15) {
                return 0;
            }
        }
        // special case of zero register, we return 0 as an error out value
        if ( op->reg == ARM64_REG_WZR || op->reg == ARM64_REG_XZR) {
            return 0;
        }
        // TODO this was originall return 0, but after looking at it and playing
        // around with it, I belive it should be 1
        // if any of the standard registers, return number of elements as 1
        if ( (op->reg >= ARM64_REG_X0 && op->reg <= ARM64_REG_X28)
          || (op->reg >= ARM64_REG_FP && op->reg <= ARM64_REG_SP) 
          || (op->reg >= ARM64_REG_B0 && op->reg <= ARM64_REG_H31) //b,d,h regs
          || (op->reg >= ARM64_REG_Q0 && op->reg <= ARM64_REG_W30) //q,s,w regs
        ) { //end of if statement logic
            return 1;
            //return 0;
        }
        if (op->vas == ARM64_VAS_INVALID) {
            //EPAXWarn << "Found instruction with unknown element size at "
              //<< "address: " << HEX(this->getAddr()) << std::endl;
            return 0;
        }
        // get element bits number and divide by assumed sve register length to 
        // get number of elements if we are looking at a z register
        uint32_t datatypeBits = getDatatypeBitsV8(op);
        if (op->reg >= ARM64_REG_Z0 && op->reg <= ARM64_REG_Z31) {
            return sveLength/datatypeBits;
        }
        // lastly check vas for number of elements that are to be specified
        // and return the number of elements indicated
        switch (op->vas) {
            case ARM64_VAS_16B:
                return 16;
            case ARM64_VAS_8B:
            case ARM64_VAS_8H:
                return 8;
            case ARM64_VAS_4B:
            case ARM64_VAS_4H:
            case ARM64_VAS_4S:
                return 4;
            case ARM64_VAS_2H:
            case ARM64_VAS_2S:
            case ARM64_VAS_2D:
                return 2;
            case ARM64_VAS_1H:
            case ARM64_VAS_1S:
            case ARM64_VAS_1D: 
            case ARM64_VAS_1Q:
                return 1;
            // at this point if vas isn't set correctly, return 0 as an error
            default:
                //EPAXWarn << "Found instruction with unknown element size at "
                  //<< "address: " << HEX(this->getAddr()) << std::endl;
                return 0;
        }
    }

    // Returns 0 
    int32_t CapstoneInstructionV8::getADRPImmediate() {
        if (!(isADRPInsn())) {
            return 0;
        }
        // Immediate is in operand 1
        cs_arm64_op *op = getOperandV8(info, 1);
        if (op->type == ARM64_OP_IMM){
            return op->imm;
        }
        return 0;
    }

    bool CapstoneInstructionV7::isADRPInsn() {
        ShouldNotArrive;
    }

    bool CapstoneInstructionV8::isADRPInsn() {
        uint32_t id = getId();
        if (id == ARM64_INS_ADRP) {
            return true;
        }
        return false;
        
    }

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


    Instruction* CapstoneInstructionV7::createInstrumentedInstruction(
      Function* newFunction){
        ShouldNotArrive;
    }

    Instruction* CapstoneInstructionV8::createInstrumentedInstruction(
      Function* newFunction){
        // This is the original instruction. Create a pointer to an
        // instrumentedInstruction and return it
        // There are a lot of details in the cs_arm64 struct (in particular
        // the cs_arm64_op struct). It is probably just easier to disassemble
        // the instruction again (not seeing an easy copy function in 
        // capstone)
        // To do this, we'll disassemble the function right here
        EPAXAssert(isArmV8(), "Trying to create InstrumentedCapstone"
          "InstructionV8, but the original instruction is not ARMv8");

        csh csHandle = getFunction()->getCapstoneHandle();
        size_t csCount;
        cs_insn* csInsn;
        diet_cs_insn* diet = new diet_cs_insn;

        csCount = cs_disasm(csHandle, (uint8_t*)info->bytes, info->size, getMemoryAddress(), 0, &csInsn);
        EPAXAssert(csCount == 1, "When creating an instrumented isntruction "
          "from another instruction, there must be exactly one instruction");
        EPAXAssert(csInsn[0].address == getMemoryAddress(), "Our instrumented "
          "instruction should be at the same location as the original");

        CapstoneInstruction::createDietInsn(csInsn, diet);
        CapstoneInstructionV8::createDietArm(&(csInsn->detail->arm64), 
          &(diet->detail->arm64));
        diet->detail->is64 = true;
        InstrumentedCapstoneInstructionV8* newInsn = 
          new InstrumentedCapstoneInstructionV8(diet, 
          csInsn[0].address, INVALID_PTR, newFunction, csHandle, this);
        EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
          "here");

        // Copy over liveness analysis
        newInsn->setLiveInRegs(liveInRegs);
        newInsn->setLiveOutRegs(liveOutRegs);

        //InstrumentedCapstoneInstructionV8* newInsn = 
        //  new InstrumentedCapstoneInstructionV8(info, 
        //  getMemoryAddress(), INVALID_PTR, newFunction, handle, this);
        //EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
        //  "here");

        cs_free(csInsn, csCount);
        newFunction->addToHandlers((void*)diet);
        newFunction->addToHandlers((void*)csCount);

        return newInsn;
    }

    // Check if this instruction can be relocated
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

    uint32_t CapstoneInstruction::getBytes(std::vector<uint8_t>& bytes){
        if (info->size > 0) {
            for (uint32_t i = 0; i < info->size; i++) {
                bytes.push_back(info->bytes[i]);
            }
        }
        return bytes.size();
    }

    uint64_t CapstoneInstruction::getNumBytes(){
        return info->size;
    }

    uint32_t CapstoneInstruction::getGroupNames(std::vector<std::string>& cls){
        diet_cs_detail* detail = info->detail;
        if (detail->groups_count > 0) {
            for (uint32_t i = 0; i < detail->groups_count; i++) {
                std::string s(cs_group_name(handle, detail->groups[i]));
                cls.push_back(s);
            }
        }
        return cls.size();
    }

    // NOTE: BB needs to be set outside this function!
    InstrumentedCapstoneInstructionV8::InstrumentedCapstoneInstructionV8(
      diet_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func,
      size_t h, CapstoneInstructionV8* orig)
        : CapstoneInstructionV8(insn, a, r, func, h),
          original(orig)
    {
        // Copy over necessary information from original instruction. 
        // Set memory base (address set during construction)
        setMemorySize(original->getMemorySize());
        // Set Index
        setIndex(original->getIndex());
        // disasm_res appears to only be used for Darm insns
        // Function set during construction
        // Set BB outside function
        // epax_cs_insn must be set before construction
        // handle set during construction
        // Done with copy. I think.
    }

    InstrumentationCapstoneInsnV8::InstrumentationCapstoneInsnV8(
      diet_cs_insn* insn, const uint64_t a, const rawbyte_t* r, size_t h, 
      InstrumentationPoint* instPt)
        : CapstoneInstructionV8(insn, a, r, INVALID_PTR, h),
          instrumentationPoint(instPt)
    {
    }

} // namespace EPAX

#endif
