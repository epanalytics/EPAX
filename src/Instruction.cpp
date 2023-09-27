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

    // create an instrumentation insn from assembly
    InstructionBase* InstructionBase::createInstrumentationInstruction(
      std::string insnString, uint64_t insnAddr, InstrumentationPoint* instPt) {

        std::vector<uint8_t> insnBytes;
        if (insnString.rfind("0x", 0) == 0) {
            // parse string which should be in format:
            // 0xb1b2b3b4 where b1 is the first byte and so on
            insnBytes.push_back(stoi(insnString.substr(2,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(4,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(6,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(8,2), nullptr, 16));
        } else {
            InstructionBase::assembleFromString(insnBytes, insnString,
              insnAddr);
        }

        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t bytesNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin();
          it != insnBytes.end(); it++) {

            uint8_t byte = (uint8_t)(*it);
            buf[bytesNum] = byte;
            bytesNum++;
        }
        InstrumentationInstruction* newInsn = new InstrumentationInstruction(
          insnAddr, buf, instPt);

        delete[] buf;
        EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null"
          "here");
        return newInsn;
    }

    uint64_t InstructionBase::getNumBytes() {
        return getMemorySize();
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

    uint32_t DetailedInstruction::getGroupNames(std::vector<std::string>& cls){
        return 0;
    }
   
//    // INSN-TODO: Move this to Instruction.hpp? Update it to return an 
//    // Instruction not based off of Capstone (and instructionBase)?
//    // create an instrumentation insn from a single instruction
//    DetailedInstruction* DetailedInstruction::createInstrumentationInstruction(
//      InstructionBase* insnParam, uint64_t insnAddr, InstrumentationPoint*
//      instPt) {
//        // if we have an sve op, we need to copy the raw bytes since keystone
//        // doesn't play well with SVE
//        DetailedInstruction* insn = (DetailedInstruction*)insnParam;
//        if (insn && !insn->isAssemblable()) {
//            uint64_t tempAddr = insn->getMemoryAddress();
//            //Maybe check for relative loads and stores too?
//            // if we need to generate PCRelativeOffset, copying the raw bytes
//            // wont work, generatesPCRelativeOffsetEscape is a work around of a
//            // non sve instruction that generates PCRO while the SVE instruction
//            // does not, so if this particular instruction comes up we can short
//            // cut this check
//            if ( insn->generatesPCRelativeOffset() 
//              && !insn->generatesPCRelativeOffsetEscape()) {
//
//                EPAXWarn("insn->addr: " << HEX(tempAddr))
//                EPAXWarn("Have an SVE instruction that needs to be "
//                  << "recreated with an offset from the PC, Keystone can't "
//                  << "handle this at the moment, exiting");
//                EPAXDie("createInstrumentationInstruction, sveop generates"
//                  " PCRelative offset, dieing");
//            } else {
//                // Call the createInstrumentationInstruction that will do the
//                // actually copying of bytes
//                DetailedInstruction* newInsn = 
//                  DetailedInstruction::createInstrumentationInstruction(insnParam,
//                    "", insnAddr, instPt, insn->getFunction()->getBinary());
//                EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be "
//                  "null here");
//                // copy over other information
//                newInsn->function = insn->getFunction();
//                newInsn->basicblock = insn->getBasicBlock();
//                return newInsn;
//            }
//        }
//        std::string insnString;
//        if (insn->generatesPCRelativeOffset()) {
//            insnString = insn->stringForAssembly(insnAddr);
//        } else {
//            insnString = insn->stringForAssembly(insn->getMemoryAddress());
//        }
//        // LDR and STR only allows a label within 0x100000
//        if (insn->isLoad() || insn->isStore()) {
//            if (insn->hasMemImmediate()) {
//                int32_t opImm = insn->getMemOperandImmediate();
//                if (insnAddr - opImm >= 0x100000) {
//                    EPAXErr << "Loads and stores that "
//                      " use a label can only access immediates within 12 bits "
//                      " (4095). Trying to create an inst insn from a load/store " 
//                      " immediate but the new location is greater than 12 bits "
//                      " away. Need to implement a way around this?" << ENDL; 
//                    EPAXErr << "New location = " << HEX(insnAddr) << ENDL;
//                    EPAXErr << "Immediate = " << HEX(opImm) << ENDL;
//                    EPAXErr << "Original instruction:" << ENDL;
//                    insn->print();
//                    EPAXDie("Can't create equivalent insn. Aborting.")
//                }
//            }
//        }
//        DetailedInstruction* newInsn = DetailedInstruction::
//          createInstrumentationInstruction(
//          insnParam, insnString, insnAddr, instPt, insn->getFunction()->getBinary());
//        EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
//          "here");
//        newInsn->function = insn->getFunction();
//        newInsn->basicblock = insn->getBasicBlock();
//        return newInsn;
//    }
//
//    // INSN-TODO: Move this to Instruction.cpp? Should really return a BaseInstruction I think
//    // create an instrumentation insn from assembly
//    DetailedInstruction* DetailedInstruction::createInstrumentationInstruction(
//      InstructionBase* insnParam, std::string insnString, uint64_t insnAddr, 
//      InstrumentationPoint* instPt, BaseBinary* binary) {
//
//        std::vector<uint8_t> insnBytes;
//        // TODO: check what kind of assembly to do
//        //if sve skip below 
//        // INSN-TODO
//        DetailedInstruction* insn = (DetailedInstruction*)insnParam;
//        if (insn && !insn->isAssemblable()) {
//            uint64_t tempAddr = insn->getMemoryAddress();
//            //do stuff
//            //EPAXWarn << "sveOp" << std::endl;
//            if ( insn->generatesPCRelativeOffset() 
//              && !insn->generatesPCRelativeOffsetEscape()) {
//                EPAXWarn("insn->addr: " << HEX(tempAddr));
//                EPAXWarn("Have an SVE instruction that needs to be "
//                  << "recreated with an offset from the PC, Keystone can't "
//                  << "handle this at the moment, exiting");
//                EPAXDie("createInstrumentationInstruction, sveop generates"
//                  " PCRelative offset, dieing");
//            }
//            insn->getBytes(insnBytes);
//        // HACK: Check if passing bytes as string
//        } else if (insnString.rfind("0x", 0) == 0) {
//            // parse string which should be in format:
//            // 0xb1b2b3b4 where b1 is the first byte and so on
//            insnBytes.push_back(stoi(insnString.substr(2,2), nullptr, 16));
//            insnBytes.push_back(stoi(insnString.substr(4,2), nullptr, 16));
//            insnBytes.push_back(stoi(insnString.substr(6,2), nullptr, 16));
//            insnBytes.push_back(stoi(insnString.substr(8,2), nullptr, 16));
//        } else if (insn && !insn->generatesPCRelativeOffset() &&
//          !insn->isBranch()) {
//            insn->getBytes(insnBytes);
//        } else {
//            InstructionBase::assembleFromString(insnBytes, insnString,
//              insnAddr);
//        }
//
//        csh csHandle = binary->getCapstoneHandle();
//        size_t csCount;
//        cs_insn* csInsn = nullptr;
//        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
//        uint32_t bytesNum = 0;
//        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin();
//          it != insnBytes.end(); it++) {
//
//            uint8_t byte = (uint8_t)(*it);
//            buf[bytesNum] = byte;
//            bytesNum++;
//        }
//
//        csCount = cs_disasm(csHandle, (uint8_t*)buf, insnBytes.size(), insnAddr,
//          0, &csInsn);
//        if (csCount != 1) {
//            // FIXME delete after debugging
//            fprintf(stderr, "csCount: %d\n", csCount);
//        }
//        EPAXAssert(csCount == 1, "When creating an instrumentation isntruction "
//          "from one string, there must be exactly one instruction");
//        EPAXAssert(csInsn != nullptr, "Bad csInsn");
//        // INSN-TODO: Gonna need to keep buf around for InstructionBase version
//        delete[] buf;
//
//        // INSN-TODO: Update this to create non-Capstone related insns
//        if (binary->is64Bit()) {
//            diet_cs_insn* diet = new diet_cs_insn;
//            CapstoneInstruction::createDietInsn(csInsn, diet);
//            CapstoneInstructionV8::createDietArm(&(csInsn->detail->arm64),
//              &(diet->detail->arm64));
//            diet->detail->is64 = true;
//            instPt->addToHandlers((void*)diet);
//            instPt->addToHandlers((void*)csCount);
//            InstrumentationCapstoneInsnV8* newInsn = 
//              //new InstrumentationCapstoneInsnV8(csInsn[0].address, buf, instPt);
//              new InstrumentationCapstoneInsnV8(diet, csInsn[0].address,
//                INVALID_PTR, csHandle, instPt);
//
//            cs_free(csInsn, csCount);
//            EPAXAssert(IS_VALID_PTR(newInsn), "Instruction should not be null "
//              "here");
//            // TODO add capstone info to a handler that we can delete!
//            return newInsn;
//        }
//        else {
//            cs_free(csInsn, csCount);
//            ShouldNotArrive;
//        }
//
//        return INVALID_PTR;
//    }

    // INSN-TODO: This should probably be moved to Instruction and inherit from
    // InstrunctionBase. No need to details. Probably.
    InstrumentationInstruction::InstrumentationInstruction(const uint64_t a,
      const rawbyte_t* r, InstrumentationPoint* instPt)
        : InstructionBase(a, r),
          instrumentationPoint(instPt)
    {
        // INSN-TODO this should be take care of by parent class constructors
        //for (uint32_t i = 0; i < 4; i++)
        //    insnBytes[i] = r[i];
    }

}; // namespace EPAX
