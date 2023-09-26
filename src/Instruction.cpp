/**
 * @file Instruction.cpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2013, EP Analytics, Inc.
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

#include "EPAXCommonInternal.hpp"
#include "BaseClass.hpp"
#include "Binary.hpp"
#include "Instruction.hpp"
// INSN-TODO if this is uncommented i get a weird build error,
// with it commented out, I can't access EPAXRegisterString
//#include "InstrumentationCommand.cpp"
#include "Link.hpp"

#include <keystone/keystone.h>

namespace EPAX {
    const char* PredConditionNames[PredCondition_total] = {
        "EQ",
        "NE",
        "HS",
        "LO",
        "MI",
        "PL",
        "VS",
        "VC",
        "HI",
        "LS",
        "GE",
        "LT",
        "GT",
        "LE",
        "AL",
        "INVALID"
    };

    InstructionBase::InstructionBase(const uint64_t a, const rawbyte_t* r)
         : MemoryBase(a, 0),
           IndexBase(0),
           EPAXExport(EPAXExportClass_INSN),
           linkTo(INVALID_PTR)
    {
        // TODO: Eventually go through and make sure that r is set everywhere
        if (IS_VALID_PTR(r))
            memcpy(instructionBytes, r, 4);
        else
            memset(instructionBytes, 0, 4);

        linkedBy.reserve(0);
    }

    InstructionBase::~InstructionBase() {
        if (IS_VALID_PTR(linkTo))
            delete linkTo;
    }

    // Take the given insn(s) and turn them into a series of bytes. Returns
    // the number of bytes. Needs a starting address
    // NOTE: Please see docs/keystoneAssemblerNotes for a guide on creating
    //       assembly strings
    // NOTE: Unconditional jumps need to be an offset, not an address in 
    //       the instruction string
    uint32_t InstructionBase::assembleFromString(std::vector<uint8_t>& bytes, 
      std::string insnString, uint64_t startAddr) {

        // Using keystone
        ks_engine *ks;
        ks_err err;
        size_t count;
        unsigned char* encoding;
        size_t size;
        ks_arch arch = KS_ARCH_ARM64;
        int mode = KS_MODE_LITTLE_ENDIAN;

        err = ks_open(arch, mode, &ks);
        EPAXAssert(err == KS_ERR_OK, "Failed to open Keystone.");
        bool passed = !(ks_asm(ks, insnString.c_str(), startAddr, &encoding, 
          &size, &count)); 
        EPAXAssert(passed, "Failed to assemble " << insnString << " at "
          << std::hex << startAddr);
        for (uint32_t i = 0; i < size; i++) {
            bytes.push_back(encoding[i]);
        }
        ks_free(encoding);
        ks_close(ks);
        
        return bytes.size();
    }


    uint32_t InstructionBase::getBytes(std::vector<uint8_t>& bytes) {
        for (uint32_t i = 0; i < 4; i++) {
            bytes.push_back(instructionBytes[i]);
        }
        return bytes.size();
    }

    void InstructionBase::replaceInstruction(std::vector<uint8_t>& bytes) {
        EPAXAssert(bytes.size() == 4, "Attempting to replace an instruction "
          "that is not made up of 4 bytes.");
        rawbyte_t buf[4];
        for (uint32_t idx = 0; idx < 4; idx++)
            buf[idx] = bytes[idx];

        replaceInstruction(buf, 4);
    }

    void InstructionBase::replaceInstruction(rawbyte_t* insnBuf, const uint32_t
      size) {
        EPAXAssert(size == 4, "Basic instructions should only be made up of "
          "4 bytes.");
        memcpy(instructionBytes, insnBuf, size);
    }






    DetailedInstruction::DetailedInstruction(const uint64_t a, const rawbyte_t*
      r, Function* func)
         : InstructionBase(a, r),
           basicblock(INVALID_PTR),
           function(func),
           useDefRegsSet(false)
    {}

    uint64_t DetailedInstruction::fallthroughTarget(){
        EPAXAssert(hasFallthrough(), "Cannot call this on an instruction w/o "
          "fallthrough");
        return getMemoryAddress() + getMemorySize();
    }

    const char* const DetailedInstruction::getConditionName() {
        return PredConditionNames[getCondition()];
    }

    uint32_t DetailedInstruction::getControlTargets(std::vector<uint64_t>&
      tgts) {
        if (hasFallthrough()) {
            tgts.push_back(fallthroughTarget());
        }
        if (isBranch()) {
            tgts.push_back(getBranchTarget());
        }
        if (!isReturn()) {
            EPAXAssert(tgts.size() > 0, "This instruction appears to have no "
              "control targets");
        }
        return tgts.size();
    }

    bool DetailedInstruction::hasFallthrough() {
        if (isReturn()) {
            return false;
        }
        if (!isBranch()) {
            return true;
        }
        if (isConditionalBranch()) {
            return true;
        }
        // Function calls are special cases. For the purposes of a control
        // flow graph, a function call would produce a basic block between
        // this insn and the fallthrough insn. On the other hand, CFGs are
        // by function anyway, so maybe we don't care so much for CFGs.
        // For the purposes of instrumentation, we need to know that the 
        // fallthrough insn is the next one to be executed TODO
        if (isCall()) {
            return true;
        }

        return false;
    }

    bool DetailedInstruction::isCall(){
        return isFunctionCall();
    }
    
    bool DetailedInstruction::isOffsetFromPage() { 
        return isADRPInsn();
    }


    bool DetailedInstruction::isALUOp(){
        return (isAddSubOp() || isComparisonOp() || isDivideOp() || isLogicOp()
          || isMinMaxOp() || isMultiplyOp() || isOtherALUOp() || 
          isPermutationOp() || isReductionOp() || isSqrtOp()); 
    }

    bool DetailedInstruction::isBranch(){
        return (isConditionalBranch() || isUnconditionalBranch()); 
    }

    bool DetailedInstruction::isHelperOp(){
        return (isAddrGenHelperOp() || isBitLogicHelperOp() ||
          isConversionHelperOp() || isMoveHelperOp() || isOtherHelperOp()); 
    }

    bool DetailedInstruction::isMemop(){
        return (isLoad() || isStore() || isPrefetch());
    }

    void DetailedInstruction::cleanLiveness() {
        useDefRegsSet = false;
        usedRegs.clear();
        defdRegs.clear();
    }

    void DetailedInstruction::getDefinedRegs(std::set<EPAXRegister>& regs) {
        EPAXAssert(useDefRegsSet, "setUseDefRegs should have been called when "
          "instruction was created");
        regs.insert(defdRegs.begin(), defdRegs.end());
    }

    void DetailedInstruction::getUsedRegs(std::set<EPAXRegister>& regs) {
        EPAXAssert(useDefRegsSet, "setUseDefRegs should have been called when "
          "instruction was created");
        regs.insert(usedRegs.begin(), usedRegs.end());
    }

    std::string DetailedInstruction::getDeadGPR(bool in) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);
        // If there are no dead registers, return ""
        if (deadRegs.empty())
            return "";

        /*csh csHandle = getFunction()->getCapstoneHandle();
        std::string regName(cs_reg_name(csHandle, *(deadRegs.begin())));*/
        std::string regName(EPAXRegisterString[*(deadRegs.begin())]);
        return regName;
    }

    void DetailedInstruction::getDeadGPRs(std::queue<EPAXRegister>& regs,
      bool in, uint32_t numRegs) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);

        // INSN-TODO: x29 and x30 are no longer labeled lower
        //            Should instead use the lowest dead registers
        // If there are no dead registers, return
        // Otherwise, use the highest dead registers (trying to
        // avoid x29 and x30 (fp and lr) since they are more likely
        // to cause huge problems if there was an error in analysis
        // (x29 and x30 are currently labeled lower)
        if (deadRegs.empty())
            return;

        auto it = deadRegs.end();
        uint32_t numDeadRegs = deadRegs.size();
        // Why were we grabbing cs_handle right here???
        //csh csHandle = getFunction()->getCapstoneHandle();
        for (auto i = 0; i < numRegs && i < numDeadRegs; i++) {
            it--;
            regs.push(*it);

            /* // old implementation below
            arm64_reg reg = *(it);
            // Get string for the register
            EPAXRegister epaxReg = getEPAXRegister(reg);
            regs.push(epaxReg);*/
        }
    }

    void DetailedInstruction::getDeadGPRs(std::set<EPAXRegister>& regs, bool
      in) {
        std::set<EPAXRegister> deadRegs;
        if (in)
            deadRegs = deadInRegs;
        else
            deadRegs = deadOutRegs;

        regs.insert(deadRegs.begin(), deadRegs.end());
    }

    void DetailedInstruction::copyDeadInRegs(std::set<EPAXRegister>& deadRegs){
        deadInRegs.insert(deadRegs.begin(), deadRegs.end());
    }

    void DetailedInstruction::copyDeadOutRegs(std::set<EPAXRegister>& deadRegs){
        deadOutRegs.insert(deadRegs.begin(), deadRegs.end());
    }

    // INSN-TODO: condense these two functions cuz we are just doing the same
    // thing twice
    void DetailedInstruction::setDeadInRegs(std::set<EPAXRegister>& liveRegs){
        // Start with 1 since the zero reg can't be written
        for (auto i = 1; i <= 30; i++) {
            // If Wi is live, then it's not dead. Continue
            EPAXRegister wReg = EPAX_W_REG(i);
            if (liveRegs.find(wReg) != liveRegs.end())
                continue;
            // If Xi is live, then not dead. Add it.
            EPAXRegister xReg;
            xReg = EPAX_X_REG(i);
            if (liveRegs.find(xReg) == liveRegs.end())
                deadInRegs.insert(xReg);
        }
    }

    void DetailedInstruction::setDeadOutRegs(std::set<EPAXRegister>& liveRegs) {
        // Start with 1 since the zero reg can't be written
        for (auto i = 1; i <= 30; i++) {
            // If Wi is live, then it's not dead. Continue
            EPAXRegister wReg = EPAX_W_REG(i);
            if (liveRegs.find(wReg) != liveRegs.end())
                continue;
            // If Xi is live, then not dead. Add it.
            EPAXRegister xReg;
            xReg = EPAX_X_REG(i);
            if (liveRegs.find(xReg) == liveRegs.end())
                deadOutRegs.insert(xReg);
        }
    }

    bool DetailedInstruction::isMemOperandScalarImm() {
        return (getAddressingMode() == EPAXAddressingMode_Imm);
    }

    bool DetailedInstruction::isMemOperandScalarScalar() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Scalar_Plus_Scalar);
    }

    bool DetailedInstruction::isMemOperandScalarVector() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Scalar_Plus_Vector);
    }

    bool DetailedInstruction::isMemOperandVectorImm() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Vector_Plus_Imm);
    }



    Link* DetailedInstruction::generateLinkTo() {
        EPAXAssert(!(IS_VALID_PTR(linkTo)), "Already generated a link for this "
          "instruction");
        if (isBranch()) {
            uint64_t addr = getBranchTarget();
            if (addr != 0) {
                linkTo = new BranchLink(0);
                linkTo->setParent(getMemoryAddress(), this);
                linkTo->setLinkAddress(addr);
            }
        }

        return linkTo;
    }

    // INSN-TODO do we maybe want to move this to InstructionBase
    uint64_t DetailedInstruction::getNumBytes(){
        return getMemorySize();
    }

    uint32_t DetailedInstruction::getGroupNames(std::vector<std::string>& cls){
        return 0;
    }

}; // namespace EPAX
