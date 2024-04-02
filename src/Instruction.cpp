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
#include "InstructionTable.hpp"
#include "InstrumentationCommand.hpp"
#include "Link.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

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

    /**********************************************************************
     *
     * InstructionBase
     *
     *********************************************************************/

    // Create an instruction from a rawbyte_t array
    InstructionBase::InstructionBase(const uint64_t a, const rawbyte_t* r)
         : MemoryBase(a, 0),
           IndexBase(0),
           EPAXExport(EPAXExportClass_INSN),
           linkTo(INVALID_PTR)
    {
        if (IS_VALID_PTR(r)) {
            memcpy(instructionBytes, r, 4);
            setMemorySize(4);
        // If not passed bytes to copy, then set the bytes to 0
        // Assume a size of 0 until the bytes are set
        } else
            memset(instructionBytes, 0, 4);

        linkedBy.reserve(0);
    }

    // Create an instruction from vector of bytes
    InstructionBase::InstructionBase(const uint64_t a, std::vector<uint8_t>&
      insnBytes)
        : MemoryBase(a, 0),
          IndexBase(0),
          EPAXExport(EPAXExportClass_INSN),
          linkTo(INVALID_PTR)
    {
        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t bytesNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin();
          it != insnBytes.end(); it++) {

            uint8_t byte = (uint8_t)(*it);
            buf[bytesNum] = byte;
            bytesNum++;
        }
        memcpy(instructionBytes, buf, bytesNum);
        setMemorySize(bytesNum);
        delete[] buf;
    }

    InstructionBase::~InstructionBase() {
        if (IS_VALID_PTR(linkTo))
            delete linkTo;
    }

    uint32_t InstructionBase::getBytes(std::vector<uint8_t>& bytes) {
        for (uint32_t i = 0; i < getMemorySize(); i++) {
            bytes.push_back(instructionBytes[i]);
        }
        return bytes.size();
    }

    void InstructionBase::replaceBytes(std::vector<uint8_t>& bytes) {
        EPAXAssert(bytes.size() == 4, "Attempting to replace an instruction "
          "that is not made up of 4 bytes.");
        rawbyte_t buf[4];
        for (uint32_t idx = 0; idx < 4; idx++)
            buf[idx] = bytes[idx];

        InstructionBase::replaceInstruction(buf, 4);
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

    /**********************************************************************
     *
     * DetailedInstruction
     *
     *********************************************************************/

    // Set hasPredication:
    // Is this instruction predicated? i.e., is there a predicate register
    // that predicates (or masks) the execution of this instruction?
    bool DetailedInstruction::getHasPredication() {
        // If we have already done this check, return the result
        if (checkedForPredication)
            return hasPredication;

        // Otherwise, set the bool and return it
        switch (classification->canBePredicated) {
        case EPAX_PredicatedInstruction_never:
            hasPredication = false;
            break;
        case EPAX_PredicatedInstruction_maybe:
            hasPredication = doCheckForPredicateRegister(
              EPAXOperands_Predicate);
            break;
        case EPAX_PredicatedInstruction_always:
            hasPredication = true;
            break;
        default:
            ShouldNotArrive;
        }
        checkedForPredication = true;
        return hasPredication;
    }

    // Set hasVRegistersInDestination
    // Does this instruction use a V register at the destination operand(s)?
    // This is important for determining vector length
    bool DetailedInstruction::getHasVRegistersInDestination() {
        // If we have already done this check, return the result
        if (checkedDestinationForVRegisters)
            return hasVRegistersInDestination;

        // Otherwise, set the bool and return it
        switch (classification->destinationCanBeSIMDRegister) {
        case EPAX_UseSIMDRegister_never:
            hasVRegistersInDestination = false;
            break;
        case EPAX_UseSIMDRegister_maybe:
            hasVRegistersInDestination = doCheckForVRegister(
              EPAXOperands_Destination);
            break;
        case EPAX_UseSIMDRegister_always:
            hasVRegistersInDestination = true;
            break;
        default:
            ShouldNotArrive;
        }

        checkedDestinationForVRegisters = true;
        return hasVRegistersInDestination;
    }

    // Set hasVRegistersInSource
    // Does this instruction use a V register at the source operand(s)?
    // This is important for determining vector length
    bool DetailedInstruction::getHasVRegistersInSource() {
        // If we have already done this check, return the result
        if (checkedSourceForVRegisters)
            return hasVRegistersInSource;

        // Otherwise, set the bool and return it
        switch (classification->sourceCanBeSIMDRegister) {
        case EPAX_UseSIMDRegister_never:
            hasVRegistersInSource = false;
            break;
        case EPAX_UseSIMDRegister_maybe:
            hasVRegistersInSource = doCheckForVRegister(
              EPAXOperands_Source);
            break;
        case EPAX_UseSIMDRegister_always:
            hasVRegistersInSource = true;
            break;
        default:
            ShouldNotArrive;
        }

        checkedSourceForVRegisters = true;
        return hasVRegistersInSource;
    }

    // Set hasZRegistersInDestination
    // Does this instruction use a Z register at the destination operand(s)?
    // This is important for determining vector length
    bool DetailedInstruction::getHasZRegistersInDestination() {
        // If we have already done this check, return the result
        if (checkedDestinationForZRegisters)
            return hasZRegistersInDestination;

        // Otherwise, set the bool and return it
        switch (classification->destinationCanBeSVERegister) {
        case EPAX_UseSVERegister_never:
            hasZRegistersInDestination = false;
            break;
        case EPAX_UseSVERegister_maybe:
            hasZRegistersInDestination = doCheckForZRegister(
              EPAXOperands_DestinationNoPredicate);
            break;
        case EPAX_UseSVERegister_always:
            hasZRegistersInDestination = true;
            break;
        default:
            ShouldNotArrive;
        }

        checkedDestinationForZRegisters = true;
        return hasZRegistersInDestination;
    }

    // Set hasZRegistersInSource
    // Does this instruction use a Z register at the source operand(s)?
    // This is important for determining vector length
    bool DetailedInstruction::getHasZRegistersInSource() {
        // If we have already done this check, return the result
        if (checkedSourceForZRegisters)
            return hasZRegistersInSource;

        // Otherwise, set the bool and return it
        switch (classification->sourceCanBeSVERegister) {
        case EPAX_UseSVERegister_never:
            hasZRegistersInSource = false;
            break;
        case EPAX_UseSVERegister_maybe:
            hasZRegistersInSource = doCheckForZRegister(
              EPAXOperands_SourceNoPredicate);
            break;
        case EPAX_UseSVERegister_always:
            hasZRegistersInSource = true;
            break;
        default:
            ShouldNotArrive;
        }

        checkedSourceForZRegisters = true;
        return hasZRegistersInSource;
    }

    DetailedInstruction::DetailedInstruction(const uint64_t a, const rawbyte_t*
      r, Function* func)
         : InstructionBase(a, r),
           classification(INVALID_PTR),
           basicblock(INVALID_PTR),
           function(func),
           useDefRegsSet(false),
           checkedForPredication(false),
           hasPredication(false),
           checkedDestinationForVRegisters(false),
           hasVRegistersInDestination(false),
           checkedSourceForVRegisters(false),
           hasVRegistersInSource(false),
           checkedDestinationForZRegisters(false),
           hasZRegistersInDestination(false),
           checkedSourceForZRegisters(false),
           hasZRegistersInSource(false)
    {}

    void DetailedInstruction::cleanLiveness() {
        useDefRegsSet = false;
        usedRegs.clear();
        defdRegs.clear();
    }

    // Copy over dead registers from a set of dead registers
    void DetailedInstruction::copyDeadRegs(std::set<EPAXRegister>& deadRegs,
      bool in) {
        std::set<EPAXRegister>* toFill;
        if (in) {
            toFill = &deadInRegs;
        } else {
            toFill = &deadOutRegs;
        }
        toFill->insert(deadRegs.begin(), deadRegs.end());
    }

    std::string DetailedInstruction::getDeadGPR(bool in) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);
        // If there are no dead registers, return ""
        if (deadRegs.empty())
            return "";

        std::string regName(EPAXRegisterString[*(deadRegs.begin())]);
        return regName;
    }

    void DetailedInstruction::getDeadGPRs(std::queue<EPAXRegister>& regs,
      bool in, uint32_t numRegs) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);

        // If there are no dead registers, return
        // Otherwise, use the lowest dead registers (trying to
        // avoid x29 and x30 (fp and lr) since they are more likely
        // to cause huge problems if there was an error in analysis
        // (x29 and x30 are now labeled higher)
        if (deadRegs.empty())
            return;

        auto it = deadRegs.begin();
        uint32_t numDeadRegs = deadRegs.size();
        // Why were we grabbing cs_handle right here???
        //csh csHandle = getFunction()->getCapstoneHandle();
        for (auto i = 0; i < numRegs && i < numDeadRegs; i++) {
            regs.push(*it);
            it++;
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

    // Set dead registers based on live ones
    void DetailedInstruction::setDeadRegs(std::set<EPAXRegister>& liveRegs,
      bool in) {
        std::set<EPAXRegister>* deadRegs;
        if (in) {
            deadRegs = &deadInRegs;
        } else {
            deadRegs = &deadOutRegs;
        }

        for (auto i = 0; i <= 30; i++) {
            // If Wi is live, then it's not dead. Continue
            EPAXRegister wReg = EPAX_W_REG(i);
            if (liveRegs.find(wReg) != liveRegs.end())
                continue;
            // If Xi is live, then not dead. Add it.
            EPAXRegister xReg;
            xReg = EPAX_X_REG(i);
            if (liveRegs.find(xReg) == liveRegs.end())
                deadRegs->insert(xReg);
        }
    }

    uint64_t DetailedInstruction::fallthroughTarget() {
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
        // Returns don't fall through
        if (isReturn())
            return false;

        // Unconditional jumps don't fall through
        if (isUnconditionalJump())
            return false;

        // Everything else has a fall through:
        //   - non-branches fallthrough (by definition)
        //   - conditional jumps may fall through, so they have a fallthrough
        //   - function calls are special cases. Currently we use this
        //     routine for instrumentation purposes, where we need to know
        //     which instruction will be the next one executed. In this
        //     case, function calls will have a fallthrough
        return true;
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

    // STATIC-TODO: Delete this
    bool DetailedInstruction::isValid() {
        return (classification->mnemonic != EPAXInstruction_INVALID);
    }

    bool DetailedInstruction::isALUOp() {
        return classification->isALU;
    }

    // Any branch (jump, call, return)
    bool DetailedInstruction::isBranch() {
        return (isConditionalJump() || isUnconditionalBranch()); 
    }

    bool DetailedInstruction::isCall(){
        return classification->isCall;
    }

    bool DetailedInstruction::isCompare(){
        return classification->isCompare;
    }

    bool DetailedInstruction::isConditionalJump() {
        return classification->isConditionalJump;
    }

    // Only jumps (no calls or returns)
    bool DetailedInstruction::isJump() {
        return (isConditionalJump() || isUnconditionalJump()); 
    }

    bool DetailedInstruction::isLoad() {
        return classification->isLoad;
    }

    // STATIC-TODO: Update this function
    bool DetailedInstruction::isMemop(){
        return (isLoad() || isStore());
    }

    bool DetailedInstruction::isReturn(){
        return classification->isReturn;
    }

    bool DetailedInstruction::isStore() {
        return classification->isStore;
    }

    bool DetailedInstruction::isUnconditionalBranch() {
        return (classification->isUnconditionalJump || classification->isCall
          || classification->isReturn);
    }

    bool DetailedInstruction::isUnconditionalJump() {
        return classification->isUnconditionalJump;
    }

    bool DetailedInstruction::isADRP() {
        return (classification->mnemonic == EPAXInstruction_adrp);
    }

    bool DetailedInstruction::isNop() {
        return (classification->mnemonic == EPAXInstruction_nop);
    }

    // STATIC-TODO: Update this function
    bool DetailedInstruction::isOffsetFromPage() {
        return isADRP();
    }

    bool DetailedInstruction::isPredicated() {
        return getHasPredication();
    }

    // STATIC-TODO: Get rid of this
    bool DetailedInstruction::isSVE() {
        ShouldNotArrive;
        return true;
    }

    bool DetailedInstruction::isConversion() {
        return classification->isConversion;
    }

    bool DetailedInstruction::isInputFP() {
        return (classification->endingType == EPAXDataType_fp);
    }

    bool DetailedInstruction::isInputInt() {
        return (classification->endingType == EPAXDataType_int);
    }

    bool DetailedInstruction::isInputPolynomial() {
        return (classification->endingType == EPAXDataType_predicate);
    }

    bool DetailedInstruction::isInputPredicate() {
        return (classification->endingType == EPAXDataType_predicate);
    }

    bool DetailedInstruction::isInputVector() {
        // if always SIMD or always SVE, then this is a vector insn
        if (classification->destinationCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_always ||
          classification->destinationCanBeSVERegister ==
          EPAX_UseSVERegister_always)
            return true;

        // if never SIMD AND never SVE, then this is not a vector insn
        if (classification->destinationCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_never &&
          classification->destinationCanBeSVERegister ==
          EPAX_UseSVERegister_never)
            return false;

        // If this can be SVE, check if destination operands are SVE
        if (classification->destinationCanBeSVERegister ==
          EPAX_UseSVERegister_maybe) {
            if (getHasZRegistersInDestination())
                return true;
        }

        // If not SVE and if this can be SIMD, check if destination operands
        // are SIMD
        if (classification->destinationCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_maybe) {
            if (getHasVRegistersInDestination())
            return true;
        }

        return false;
    }

    bool DetailedInstruction::isResultFP() {
        EPAXAssert(isConversion(), "isResultFP can only be used on conversion "
          "instructions");
        return (classification->startingType == EPAXDataType_fp);
    }

    bool DetailedInstruction::isResultInt() {
        EPAXAssert(isConversion(), "isResultInt can only be used on conversion "
          "instructions");
        return (classification->startingType == EPAXDataType_int);
    }

    bool DetailedInstruction::isResultPolynomial() {
        EPAXAssert(isConversion(), "isResultPolynomial can only be used on "
          "conversion instructions");
        return (classification->startingType == EPAXDataType_polynomial);
    }

    bool DetailedInstruction::isResultPredicate() {
        EPAXAssert(isConversion(), "isResultPredicate can only be used on "
          "conversion instructions");
        return (classification->startingType == EPAXDataType_predicate);
    }

    bool DetailedInstruction::isResultVector() {
        EPAXAssert(isConversion() || isStore(), "isResultVector can only be "
          "used on conversion or store instructions");
        // if always SIMD or always SVE, then this is a vector insn
        if (classification->sourceCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_always || classification->sourceCanBeSVERegister
          == EPAX_UseSVERegister_always)
            return true;

        // if never SIMD AND never SVE, then this is not a vector insn
        if (classification->sourceCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_never && classification->sourceCanBeSVERegister
          == EPAX_UseSVERegister_never)
            return false;

        // If this can be SVE, check if source operands are SVE
        if (classification->sourceCanBeSVERegister ==
          EPAX_UseSVERegister_maybe) {
            if (getHasZRegistersInSource())
                return true;
        }

        // If not SVE and if this can be SIMD, check if source operands are SIMD
        if (classification->sourceCanBeSIMDRegister ==
          EPAX_UseSIMDRegister_maybe) {
            if (getHasVRegistersInSource())
            return true;
        }

        return false;
    }

    // Get the size of the elements in the destination operands
    int64_t DetailedInstruction::getInputElementSize() {
        // STATIC-TODO: Probably should return memory element size for stores?

        // If this is a mask instruction the size probably depends on
        // the mnemonic
        if (isInputPredicate()) {
            ShouldNotArrive;  // STATIC-TODO: implement
        }
        // If it is a vector, get the element size
        if (isInputVector()) {
            if (getHasVRegistersInDestination())
                return getSIMDElementSizeInBits(
                  EPAXOperands_DestinationNoPredicate);
            if (getHasZRegistersInDestination())
                return getSVEElementSizeInBits(
                  EPAXOperands_DestinationNoPredicate);
            ShouldNotArrive;
        }
        // If this is a regular GPR or FP register, we just need the register
        // size
        return getRegisterLengthInBits(EPAXOperands_DestinationNoPredicate);
    }

    // Get the size of the elements in the source operands
    int64_t DetailedInstruction::getResultElementSize() {
        EPAXAssert(isConversion() || isStore(), "getResultElementSize can only "
          "be used on conversion or store instructions");
        // If this is a mask instruction the size probably depends on
        // the mnemonic
        if (isResultPredicate()) {
            ShouldNotArrive;  // STATIC-TODO: implement
        }

        // If it is a vector, get the element size
        if (isResultVector()) {
            if (getHasVRegistersInSource())
                return getSIMDElementSizeInBits(EPAXOperands_SourceNoPredicate);
            if (getHasZRegistersInSource())
                return getSVEElementSizeInBits(EPAXOperands_SourceNoPredicate);
            ShouldNotArrive;
        }
        // If this is a regular GPR or FP register, we just need the register
        // size
        return getRegisterLengthInBits(EPAXOperands_SourceNoPredicate);
    }

    // Get msize -- size of the element being loaded/stored
    int64_t DetailedInstruction::getMemoryElementSize() {
        EPAXAssert(classification->memoryElementSize > 0, "Memory element "
          "size was not set by classification.");
        return classification->memoryElementSize;
    }


    // Cannot be called on a Z or P register
    uint64_t DetailedInstruction::getInputNumberOfElements() {
        EPAXAssert(!isInputNumberOfElementsScalable(), "Can't get number of "
          "elements from a scalable instruction");
        if (isInputVector()) {
            EPAXAssert(getHasVRegistersInDestination(), "Only SIMD registers "
              "should statically have multiple elements");
            return getNumberOfSIMDElements(EPAXOperands_DestinationNoPredicate);
        }
        // If this is not a vector then there is only one element
        return 1;
    }

    // Cannot be called on a Z or P register
    uint64_t DetailedInstruction::getResultNumberOfElements() {
        EPAXAssert(isConversion() || isStore(), "getResultNumberOfElements can "
          "only be used on conversion or store instructions");
        EPAXAssert(!isResultNumberOfElementsScalable(), "Can't get number of "
          "elements from a scalable instruction");
        if (isResultVector()) {
            EPAXAssert(getHasVRegistersInSource(), "Only SIMD registers "
              "should statically have multiple elements");
            return getNumberOfSIMDElements(EPAXOperands_SourceNoPredicate);
        }
        // If this is not a vector then there is only one element
        return 1;
    }

    // Does the number of elements in the destination scale depending on system?
    bool DetailedInstruction::isInputNumberOfElementsScalable() {
        // if destination is Z or P register
        if (getHasZRegistersInDestination())
            return true;
        if (isInputPredicate())
            return true;
        return false;
    }

    // Does the number of elements in the source scale depending on system?
    bool DetailedInstruction::isResultNumberOfElementsScalable() {
        EPAXAssert(isConversion() || isStore(),
          "isResultNumberOfElementsScalable can only be used on conversion or "
          "store instructions");
        // if source is Z or P register
        if (getHasZRegistersInSource())
            return true;
        if (isResultPredicate())
            return true;
        return false;
    }

    bool DetailedInstruction::isMemOperandScalarImm() {
        return (getAddressingMode() == EPAXAddressingMode_Imm);
    }

    bool DetailedInstruction::isMemOperandScalarScalar() {
        return (getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Scalar);
    }

    bool DetailedInstruction::isMemOperandScalarVector() {
        return (getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Vector);
    }

    bool DetailedInstruction::isMemOperandVectorImm() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Vector_Plus_Imm);
    }

    // Does this memory instruction load/store a scalable number of elements?
    // i.e., does this load to/store from a Z register?
    bool DetailedInstruction::isScalableMemop() {
        EPAXAssert(isMemop(), "This function should only be called on memops");
        EPAXAssert(!(isLoad() && isStore()), "This algorithm does not "
          "handle memops that are both loads and stores");

        // If this is a load, check if the instruction ends with scalable
        // elements
        if (isLoad())
            return (isInputNumberOfElementsScalable() ? true : false);

        // If this is a store, check if the instruction begins with scalable
        // elements
        if (isStore())
            return (isResultNumberOfElementsScalable() ? true : false);

        ShouldNotArrive;
        return false;
    }

    void DetailedInstruction::instrumentWithSnippet(InstrumentationSnippet*
      snippet, bool makeDynamic, uint64_t dynamicKey) {
        //sanity check?
        InstrumentationPoint* instPt = getFunction()->getBinary()->
          instrumentInstruction(this, InsnPosition_after, makeDynamic,
          dynamicKey);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for " << getMemoryAddress()
              << ". Returning.");
            return;
        }
        snippet->insertInstructions(instPt);
    }

    /**********************************************************************
     *
     * InstrumentationInstruction
     *
     *********************************************************************/

    // Create Instrumentation Instruction from raw bytes
    InstrumentationInstruction::InstrumentationInstruction(const uint64_t a,
      const rawbyte_t* r, InstrumentationPoint* instPt)
        : InstructionBase(a, r),
          instrumentationPoint(instPt),
          relocatedInstruction(INVALID_PTR)
    {}

    // Create Instrumentation Instruction from vector of bytes
    InstrumentationInstruction::InstrumentationInstruction(const uint64_t a,
      std::vector<uint8_t>& insnBytes, InstrumentationPoint* instPt)
        : InstructionBase(a, insnBytes),
          instrumentationPoint(instPt),
          relocatedInstruction(INVALID_PTR)
    {}

    // Create an instrumentation insn from assembly
    InstrumentationInstruction* InstrumentationInstruction::
      createInstrumentationInstruction(std::string insnString, uint64_t
      insnAddr, InstrumentationPoint* instPt) {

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

        return new InstrumentationInstruction(insnAddr, insnBytes, instPt);
    }

    // Create an instrumentation insn from a single instruction
    // For certain instruction types, we can just copy bytes over.
    // For other instruction types, we will have to regenerate assembly and
    // create the instruction from that.
    InstrumentationInstruction* InstrumentationInstruction::
      createInstrumentationInstruction(DetailedInstruction* insn, uint64_t
      insnAddr, InstrumentationPoint* instPt) {
        EPAXAssert(IS_VALID_PTR(insn), "Can't create instruction from another "
          "instruction if not given one.");

        // First, see if we can just copy the bytes over (or if we *have to* --
        // we currently cannot assemble SVE instructions).
        std::vector<uint8_t> insnBytes;

        // If the instruction cannot be assembled then we have to just copy the
        // bytes over
        if (!insn->isAssemblable()) {
            uint64_t tempAddr = insn->getMemoryAddress();
            // Maybe check for relative loads and stores too?
            // if we need to generate PCRelativeOffset, copying the raw bytes
            // wont work, generatesPCRelativeOffsetEscape is a work around of a
            // non sve instruction that generates PCRO while the SVE instruction
            // does not, so if this particular instruction comes up we can short
            // cut this check
            if (insn->generatesPCRelativeOffset() 
              && !insn->generatesPCRelativeOffsetEscape()) {
                EPAXWarn("insn->addr: " << HEX(tempAddr))
                EPAXWarn("Have an SVE instruction that needs to be "
                  << "recreated with an offset from the PC, Keystone can't "
                  << "handle this at the moment, exiting");
                EPAXDie("createInstrumentationInstruction, sveop generates"
                  " PCRelative offset, dieing");
            } else {
                insn->getBytes(insnBytes);
            }
        } else if (!insn->generatesPCRelativeOffset() && !insn->isBranch())
            insn->getBytes(insnBytes);

        // If we copied bytes over, then create the instrumentation instruction
        // from that
        if (!insnBytes.empty()) {
            InstrumentationInstruction* newInsn = new 
              InstrumentationInstruction(insnAddr, insnBytes, instPt);
            newInsn->setRelocatedInstruction(insn);
            return newInsn;
        }

        // If we are still in this function, then we have to generate a string
        // and create the instruction from that string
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
        InstrumentationInstruction* newInsn = InstrumentationInstruction::
          createInstrumentationInstruction(insnString, insnAddr, instPt);
        newInsn->setRelocatedInstruction(insn);
        return newInsn;
    }

    DetailedInstruction* InstrumentationInstruction::getDetailedInstruction() {
        if (!isDetailed())
            ShouldNotArrive;
        return relocatedInstruction;
    }
}; // namespace EPAX
