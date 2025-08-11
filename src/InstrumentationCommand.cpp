/**
 * @file InstrumentationCommand.cpp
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
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "InstrumentationCommand.hpp"
#include "InstrumentationPoint.hpp"
#include "Instruction.hpp"
#include "OutputFile.hpp"

#ifdef HAVE_EPA_INST_LIBS  // For snippets that use epa-inst-libs
#include "Metasim.hpp"
#include "AddressStreamStats.hpp"
// vecMeter.hpp is not yet part of epa-inst-libs, but probably will be 
// eventually. Also, has references to typedefs in epa-inst libs.
#endif

#ifdef HAVE_EPAX_TOOLS
// offsets to INSN_getPredicateBytes
#include "vecMeter.hpp"
#endif

namespace EPAX {

    InstrumentationCommand::InstrumentationCommand(InstrumentationPoint* pt)
      : IndexBase(0),
        instPoint(pt),
        instructionsSubmitted(false)
    {
    }

    InstrumentationCommand::InstrumentationCommand(InstrumentationCommand& c)
      : IndexBase(c.getIndex()),
        instPoint(INVALID_PTR),
        instructionsSubmitted(false) {}

    InstrumentationCommand::~InstrumentationCommand() {
    }

    uint64_t InstrumentationCommand::submitInstructionFromString(
      std::string insnString, uint64_t startAddr) {
        InstrumentationInstruction* insn = createInstrumentationInstruction(
          insnString, startAddr, instPoint);
        instPoint->addInstrumentationInsn(insn);
        return (startAddr + insn->getMemorySize());
    }

    InstrumentationInstruction* InstrumentationCommand::
      createInstrumentationInstruction(std::string insnString, uint64_t addr,
      InstrumentationPoint* instPt) {
        InstrumentationInstruction* insn = InstrumentationInstruction::
          createInstrumentationInstruction(insnString, addr, instPoint);
        return insn;
    }

    uint64_t InstrumentationCommand::generateCommandInstructions(uint64_t addr){
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;
        return submitInstructions(addr);
    }

    SimpleInstrumentationCommand::SimpleInstrumentationCommand(
      InstrumentationPoint* pt, std::string insnAssembly)
      : InstrumentationCommand(pt),
        insnString(insnAssembly)
    {
    }

    SimpleInstrumentationCommand::SimpleInstrumentationCommand(
      SimpleInstrumentationCommand& c)
      : InstrumentationCommand(c),
        insnString(c.insnString) {}

    InstrumentationCommand* SimpleInstrumentationCommand::makeCopy() {
        return (new SimpleInstrumentationCommand(*this));
    }

    void SimpleInstrumentationCommand::print() {
        EPAXOut("COMMAND: " << insnString);
    }

    uint64_t SimpleInstrumentationCommand::submitInstructions(
      uint64_t startAddr) {
        return submitInstructionFromString(insnString, startAddr);
    }

    void BranchCommand::print() {
        EPAXOut("COMMAND: branch " << std::dec << insnsToJump);
    }

    uint64_t BranchCommand::submitInstructions(uint64_t startAddr) {
        std::stringstream compStr;
        switch (compType) {
        case PredCondition_NE:
            compStr << "NE";
            break;
        case PredCondition_LT:
            compStr << "LT";
            break;
        case PredCondition_LE:
            compStr << "LE";
            break;
        case PredCondition_EQ:
            compStr << "EQ";
            break;
        case PredCondition_GE:
            compStr << "GE";
            break;
        case PredCondition_GT:
            compStr << "GT";
            break;
        default:
            EPAXAssert(false, "Invalid Branch comparison type\n");
            break;
        }
        int32_t jumpBytes = 4 * insnsToJump;
        std::stringstream branchStr;
        branchStr << "b." << compStr.str() << " 0x" << std::hex << jumpBytes;
        return submitInstructionFromString(branchStr.str(), startAddr);
    }

    CallCommand::CallCommand(InstrumentationPoint* pt, InstrumentationFunction*
      func)
      : InstrumentationCommand(pt),
        function(func)
    {
    }

    void CallCommand::print() {
        EPAXOut("COMMAND: Call library function " << function->getName());
    }

    uint64_t CallCommand::submitInstructions(uint64_t startAddr) {
        // To call the function, we need the stub address:
        uint64_t target = function->getStubAddress();
        EPAXAssert(target > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function)");
        
        // bl addr
        std::stringstream callStringStream;
        callStringStream << "bl " << HEX(target);
        return submitInstructionFromString(callStringStream.str(), startAddr);
    }

    AddRegImmCommand::AddRegImmCommand(InstrumentationPoint* pt, EPAXRegister 
      dest, EPAXRegister source, EPAXRegister temp, int64_t imm)
      : InstrumentationCommand(pt),
        destinationReg(dest),
        sourceReg(source),
        tempReg(temp),
        immediate(imm)
    {
    }

    void AddRegImmCommand::print() {
        EPAXOut("COMMAND: Add " << EPAXRegisterString[sourceReg] << " to "
          << HEX(immediate) << " and store in "
          << EPAXRegisterString[destinationReg] << " with help of "
          << EPAXRegisterString[tempReg]);
    }

    uint64_t AddRegImmCommand::submitInstructions(uint64_t startAddr) {
        int64_t subImmediate = -1 * immediate;

        std::stringstream stream;
        // add only has range 0 - 4095, otherwise we have to use the
        // temporary register
        // add dst, src, #0ximm
        if (immediate <= 0xfff && immediate >= 0) {
            stream.str("");
            stream << "add " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", #" << HEX(immediate);
        // can do a 16-bit mov instead
        // mov tmp, #0ximm
        // add dst, src, tmp
        } else if (immediate <= 0xffff && immediate >= 0) {
            stream.str("");
            stream << "movz " << EPAXRegisterString[tempReg] << ", #"
              << HEX(immediate);
            startAddr = submitInstructionFromString(stream.str(), startAddr);
            stream.str("");
            stream << "add " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", "
              << EPAXRegisterString[tempReg];
        // If this is negative number, do a subtraction instead
        // If in range 0 - 4095, then we can use
        // sub dst, src, #0ximm
        } else if (immediate < 0 && subImmediate <= 0xfff) {
            stream.str("");
            stream << "sub " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", #" << HEX(subImmediate);
        // can do a 16-bit mov instead
        // mov tmp, #0ximm
        // sub dst, src, tmp
        } else if (immediate < 0 && subImmediate <= 0xffff) {
            stream.str("");
            stream << "movz " << EPAXRegisterString[tempReg] << ", #"
              << HEX(subImmediate);
            startAddr = submitInstructionFromString(stream.str(), startAddr);
            stream.str("");
            stream << "sub " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", "
              << EPAXRegisterString[tempReg];
        // Otherwise use adrp
        // adrp tmp, #0ximmPage
        // add tmp, tmp, #0ximmOffset
        // add dst, src, tmp
        } else {
            uint32_t immPage = immediate - (immediate % 4096);
            uint32_t immOffset = immediate - immPage;

            // adrp is a PC relative offset
            int64_t addrOffset = startAddr >> 12;
            addrOffset = addrOffset << 12;
            addrOffset = immPage - addrOffset;

            stream.str("");
            stream << "adrp " << EPAXRegisterString[tempReg] << ", #"
              << HEX(addrOffset);
            startAddr = submitInstructionFromString(stream.str(), startAddr);

            stream.str("");
            stream << "add " << EPAXRegisterString[tempReg] << ", "
              << EPAXRegisterString[tempReg] << ", #" << HEX(immOffset);
            startAddr = submitInstructionFromString(stream.str(), startAddr);

            stream.str("");
            stream << "add " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", "
              << EPAXRegisterString[tempReg];
        }
        return submitInstructionFromString(stream.str(), startAddr);
    }

    MoveValueIntoRegCommand::MoveValueIntoRegCommand(InstrumentationPoint* pt,
      EPAXRegister reg, uint64_t val, uint64_t valSize) :
      InstrumentationCommand(pt), value(val), sizeOfValue(valSize) {
        // Set register based on size of value
        // First check to see what kind of register was passed
        bool isXReg = IS_X_REG(reg);
        bool isWReg = IS_W_REG(reg);
        EPAXAssert((isXReg || isWReg), "Passed an invalid register to "
          "MoveValueIntoRegCommand. Must be a W or X register");

        // If value is not small, assert that the passed register is an X
        // register
        if (!valueIsSmall())
            EPAXAssert(isXReg, "The passed value " << std::hex << sizeOfValue
              << "is not small enough to be moved directly into a register. "
              << "The move will require an adrp instruction, which can only "
              << "be used with X registers.");

        // Figure out the register number
        int regNum = 0;
        regNum = isXReg ? GET_X_REG_NUM(reg) : GET_W_REG_NUM(reg);

        EPAXAssert(sizeOfValue <= sizeof(uint64_t), "Cannot use "
          "MoveValueIntoRegCommand to move an integer > 64-bits to a reg.");
        // For a value the fits into 32 bits, use 32-bit reg.
        if (sizeOfValue <= sizeof(uint32_t))
            loadRegister = EPAX_W_REG(regNum);
        // For anything bigger, use the 64-bit register. Error if the user
        // tried to use a W register for such a big value
        else {
            EPAXAssert(isXReg, "User passed a 32-bit register (W), but is "
              "requesting a 64-bit value. Pass a 64-bit register (X) instead.");
            loadRegister = EPAX_X_REG(regNum);
        }
    }

    MoveValueIntoRegCommand::MoveValueIntoRegCommand(
      MoveValueIntoRegCommand& c)
      : InstrumentationCommand(c),
        loadRegister(c.loadRegister),
        value(c.value),
        sizeOfValue(c.sizeOfValue) {}

    uint64_t MoveValueIntoRegCommand::getValue() {
        return value;
    }

    InstrumentationCommand* MoveValueIntoRegCommand::makeCopy() {
        return (new MoveValueIntoRegCommand(*this));
    }

    void MoveValueIntoRegCommand::print() {
        EPAXOut("COMMAND: Move: 0x " << std::hex << value << " into " 
          << EPAXRegisterString[loadRegister]);
    }

    uint64_t MoveValueIntoRegCommand::submitInstructions(uint64_t startAddr) {
        // If the value is small enough, we can do a regular move
        if (valueIsSmall())
           return submitInstructionsForSmallValue(startAddr);

        // If value is too big, can't use adrp
        if (valueIsHuge())
           return submitInstructionsForHugeValue(startAddr);

        // Otherwise, use adrp + add
        uint64_t varAddress = this->getValue();
        std::string loadReg = EPAXRegisterString[loadRegister];

        // adrp reg, <varAddress page>
        // add reg, reg, <offset>
        uint32_t varPage = varAddress - (varAddress % 4096);
        uint32_t varOffset = varAddress - varPage;

        // adrp is a PC relative offset
        int64_t addrOffset = startAddr >> 12;
        addrOffset = addrOffset << 12;
        addrOffset = varPage - addrOffset;

        std::stringstream stream;
        stream.str("");
        stream << "adrp " << loadReg << ", " << HEX(addrOffset);
        startAddr = submitInstructionFromString(stream.str(), startAddr);

        // add reg, reg, offset (offset is < 4096)
        stream.str("");
        stream << "add " << loadReg << ", " << loadReg << ", "
          << DEC(varOffset);
        return submitInstructionFromString(stream.str(), startAddr);
    }

    // Add instructions for a huge value
    // Does NOT check to see that the value is huge. Do this before using
    // this function with valueIsHuge
    uint64_t MoveValueIntoRegCommand::submitInstructionsForHugeValue(
      uint64_t startAddr) {
        // The register was set during construction
        // This is a huge value (greater 32 bits). Break the value up into
        // 4 16-bit chunks, and use movz/movk with shifts to create the final
        // 64-bit value
        uint16_t top = value >> 48;
        uint16_t midTop = (value >> 32) & 0xffff;
        uint16_t midBottom = (value >> 16) & 0xffff;
        uint16_t bottom = value & 0xffff;

        std::stringstream movStream;
        movStream.str("");
        movStream << "movz " << EPAXRegisterString[loadRegister] << ", "
          << HEX(top) << ", LSL #48";
        startAddr = submitInstructionFromString(movStream.str(), startAddr);

        movStream.str("");
        movStream << "movk " << EPAXRegisterString[loadRegister] << ", "
          << HEX(midTop) << ", LSL #32";
        startAddr = submitInstructionFromString(movStream.str(), startAddr);

        movStream.str("");
        movStream << "movk " << EPAXRegisterString[loadRegister] << ", "
          << HEX(midBottom) << ", LSL #16";
        startAddr = submitInstructionFromString(movStream.str(), startAddr);

        movStream.str("");
        movStream << "movk " << EPAXRegisterString[loadRegister] << ", "
          << HEX(bottom);
        return submitInstructionFromString(movStream.str(), startAddr);
    }

    // Add instructions for a small value
    // Does NOT check to see that the value is small. Do this before using
    // this function with valueIsSmall
    uint64_t MoveValueIntoRegCommand::submitInstructionsForSmallValue(
      uint64_t startAddr) {
        // The register was set during construction
        // MOV R, #imm
        std::stringstream movStream;
        movStream.str("");
        movStream << "mov " << EPAXRegisterString[loadRegister] << ", "
          << HEX(value);
        return submitInstructionFromString(movStream.str(), startAddr);
    }

    // ADRP is the ideal method for moving, but it is limited to 4 GB
    bool MoveValueIntoRegCommand::valueIsHuge() {
        // The value can't be > than 4 GB for adrp
        uint64_t fourGB = 0x100000000;
        if (getValue() >= fourGB)
            return true;
        return false;
    }

    // 16-bit values can be moved directly and so are special cases
    bool MoveValueIntoRegCommand::valueIsSmall() {
        // The value needs to be at most 16 bits
        if (getValue() <= 0xffff)
            return true;
        return false;
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand( InstrumentationPoint* 
      pt, EPAXRegister reg, InstrumentationVariable* var, int64_t offset)
      : MoveValueIntoRegCommand(pt, reg, 0), 
      loadOffset(offset), variable(var)
    {
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(InstrumentationPoint* 
      pt, EPAXRegister reg, std::string varName) 
      : MoveValueIntoRegCommand(pt, reg, 0),
        loadOffset(0),
        variable(INVALID_PTR)
    {
        EPAXAssert(instPoint->getBinary()->isGlobalVariable(varName), "Trying "
          "to load an address from an undefined variable.");

        variable = instPoint->getBinary()->getGlobalVariable(varName);
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      LoadAddressIntoRegCommand& c)
      : MoveValueIntoRegCommand(c),
        loadOffset(c.loadOffset),
        variable(c.variable) {}

    uint64_t LoadAddressIntoRegCommand::getValue() {
        // To load this address, we need the variable address:
        uint64_t varAddress = variable->getStartAddr();
        EPAXAssert(varAddress > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function");
        varAddress += loadOffset;

        return varAddress;
    }

    InstrumentationCommand* LoadAddressIntoRegCommand::makeCopy() {
        return (new LoadAddressIntoRegCommand(*this));
    }

    void LoadAddressIntoRegCommand::print() {
        EPAXOut("COMMAND: Load address of " << variable->getName() 
          << " into " << EPAXRegisterString[loadRegister]);
    }

    void PtrueCommand::print() {
        EPAXOut("COMMAND: Ptrue, elemSize: " << elemSize << ", predReg #: "
          << predRegNum);
    }

    uint64_t PtrueCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(elemSize <= sizeof(int64_t), "ptrue requires an element size"
          " that is at most 64 bits/8 bytes but found " << std::dec <<
           elemSize);
        EPAXAssert(elemSize > 0, "ptrue requires an element size "
          "that is at least 8 bits/1 bytes but found " << std::dec << elemSize);

        uint64_t ptrueBits = 0x2519e3e0 | ((elemSize-1) << 22) | predRegNum;
        std::stringstream ptrueStream;
        ptrueStream << "0x" << std::hex << ptrueBits;
        std::string ptrueString = ptrueStream.str();
        std::stringstream ptrueRevStream;
        ptrueRevStream << "0x" << ptrueString.substr(8,2)
          << ptrueString.substr(6,2)
          << ptrueString.substr(4,2)
          << ptrueString.substr(2,2);

        return submitInstructionFromString(ptrueRevStream.str(), startAddr);
    }

    RestoreFromStackCommand::RestoreFromStackCommand(InstrumentationPoint* 
      instPoint, EPAXRegister dRegEnum, EPAXRegister oRegEnum) 
      : InstrumentationCommand(instPoint), destRegEnum(dRegEnum), 
      origRegEnum(oRegEnum) {
        // If this the original reg is a W reg, then upgrade to X
        bool isXReg = IS_X_REG(origRegEnum);
        bool isWReg = IS_W_REG(origRegEnum);

        // If this is not an X or W reg, then we are trying to use the wrong
        // command. Error.
        EPAXAssert((isXReg || isWReg), "RestoreFromStackCommand is only "
          "for X or W registers. Try another command for other registers");

        // If this the original reg is a W reg, then upgrade to X
        if (isWReg) {
            int regNum = GET_W_REG_NUM(origRegEnum);
            origRegEnum = EPAX_X_REG(regNum);
        }

        destRegStr = EPAXRegisterString[destRegEnum];
        origRegStr = EPAXRegisterString[origRegEnum];
    }

    void RestoreFromStackCommand::print() {
        EPAXOut("COMMAND: Restore register " << origRegStr << " into register " 
          << destRegStr);   
    }

    uint64_t RestoreFromStackCommand::loadSPFromOffsetInto(uint64_t startAddr,
      uint64_t offset) {
        EPAXAssert(offset >= 0, "loading from SP here must have a non negative "
          "offset.");
        EPAXAssert(offset <= 32760, "loading from SP here must have an offset "
          "of less than 32760.");
        EPAXAssert((offset % 8) == 0, "loading from SP here must have an offset"
          " evenly divisible by 8.");

        std::stringstream ldStrStr;
        ldStrStr << "ldr " << destRegStr << ", [SP, #" 
          << offset << "]";
        return submitInstructionFromString(ldStrStr.str(), startAddr);
    }

    uint64_t RestoreFromStackCommand::movSPPlusOffsetInto(uint64_t startAddr,
      uint64_t offset) {
        EPAXAssert(offset >= 0, "adding to sp here must have a non negative "
          "offset.");
        EPAXAssert((offset % 8) == 0, "adding to SP here must have an offset "
          "evenly divisible by 8.");
        std::stringstream addStrStr;
        addStrStr << "movz " << destRegStr << ", #" << HEX(offset);
        startAddr = submitInstructionFromString(addStrStr.str(), startAddr);
        addStrStr.str("");
        addStrStr << "add " << destRegStr << ", sp, " << destRegStr;
        return submitInstructionFromString(addStrStr.str(), startAddr);
    }

    uint64_t RestoreFromStackCommand::submitInstructions(uint64_t startAddr) {
        // to restore from the stack we have to figure out how far back it was
        // saved. This changes depending on whether or not we are SVE compatible
        // For reference on how these variables were calculated, refer to
        // save and restore stack located in ElfBinary.cpp at 
        // InstrumentedElfBinary::generateRegisterSave

#ifdef ASSUME_NOT_SVE
        /* stack order
lowMemAddr  NZCV    sp
            q10     sp+16*1
            q9      sp+16*2
            q3      sp+16*3
            q2      sp+16*4
            q1      sp+16*5
            q0      sp+16*6
            x30     sp+16*7 // x30 is sp+(16*7)
            x28,x29 sp+16*8 // x28 is sp+(16*8), x29 is sp+(16*8)+8
            x26,x27 sp+16*9
            x24,x25 sp+16*10
            x22,x23 sp+16*11
            x20,x21 sp+16*12
            x18,x19 sp+16*13
            x16,x17 sp+16*14
            x14,x15 sp+16*15
            x12,x13 sp+16*16
            x10,x11 sp+16*17
            x8,x9   sp+16*18
            x6,x7   sp+16*19
            x4,x5   sp+16*20
            x2,x3   sp+16*21
            x0,x1   sp+16*22
            sp      sp+16*23+128
        */    
        
        if (origRegEnum == EPAXRegiser_x30) {
            // load from sp+16*7
            return loadSPFromOffsetInto(startAddr, 16*7, destRegStr);
        }
        if (origRegEnum >= EPAXRegister_x0 && origRegEnum >= EPAXRegister_x29) {
            // very similar to q0-q3, a little more tricky with the pairs
            uint64_t scaledDown = GET_X_REG_NUM(origRegEnum);
            // luckily with the way they are stacked this next part the math
            // is on our side, 15 pairs, 0-14, scaledDown/2 to find what
            // pair we belong too. 28/2 == 14 29/2 == 14; 
            uint64_t multiple = 14 - (scaledDown/2);
            // x28 >> 14-(28/2)=0;0+8=8; :) x0 >> 14-(0/2)=14;14+8=22; :)
            multiple = multiple + 8;
            uint64_t prelimOffset = 16 * multiple;
            // odd numbers are 8 higher so additionalCharges may apply
            uint64_t additionalCharges = 0;
            if ((scaledDown % 2) == 1) {
                additionalCharges = 8;
            }
            uint64_t finalOffset = prelimOffset + additionalCharges;
            // load from sp+finalOffset
            return loadSPFromOffsetInto(startAddr, finalOffset, destRegStr);
        }
        if (regSrcEnum == EPAXRegister_sp) {
            // load from sp+(16*23)+128
            // we don't load from sp, we just add to it
            return movSPPlusOffsetInto(startAddr, (16*23)+128);
        }
        
#else
        /* stack order
lowMemAddr  NZCV    sp
            z10     sp+16
            z9      sp+16+(256*1)
            z8      sp+16+(256*2)
            z7      sp+16+(256*3)
            z6      sp+16+(256*4)
            z5      sp+16+(256*5)
            z4      sp+16+(256*6)
            z3      sp+16+(256*7)
            z2      sp+16+(256*8)
            z1      sp+16+(256*9)
            z0      sp+16+(256*10)
            x30     sp+16+(256*8)
            x28,x29 sp+16+(256*8)+(16*1) (<< is x28) (<<x29 is +8)
            x26,x27 sp+16+(256*8)+(16*2)
            x24,x25 sp+16+(256*8)+(16*3)
            x22,x23 sp+16+(256*8)+(16*4)
            x20,x21 sp+16+(256*8)+(16*5)
            x18,x19 sp+16+(256*8)+(16*6)
            x16,x17 sp+16+(256*8)+(16*7)
            x14,x15 sp+16+(256*8)+(16*8)
            x12,x13 sp+16+(256*8)+(16*9)
            x10,x11 sp+16+(256*8)+(16*10)
            x8,x9   sp+16+(256*8)+(16*11)
            x6,x7   sp+16+(256*8)+(16*12)
            x4,x5   sp+16+(256*8)+(16*13)
            x2,x3   sp+16+(256*8)+(16*14)
            x0,x1   sp+16+(256*8)+(16*15)
            p7      sp+16+(256*8)+(16*16)
            p6      sp+16+(256*8)+(16*16)+(32*1)
            p5      sp+16+(256*8)+(16*16)+(32*2)
            p4      sp+16+(256*8)+(16*16)+(32*3)
            p3      sp+16+(256*8)+(16*16)+(32*4)
            p2      sp+16+(256*8)+(16*16)+(32*5)
            p1      sp+16+(256*8)+(16*16)+(32*6)
            p0      sp+16+(256*8)+(16*16)+(32*7)
            sp      sp+16+(256*8)+(16*16)+(32*8)+128
         */

        uint64_t spaceForFlags = 16;
        uint64_t numZsSaved = 32;  uint64_t spacePerZ = 256;

        // To restore an X register, need to go at least past the flags
        // and the Z registers
        uint64_t offset = spaceForFlags + (numZsSaved * spacePerZ);
        
        if (origRegEnum == EPAXRegister_x30) {
            // x30 is the first one
            return loadSPFromOffsetInto(startAddr, offset);
        }
        if (origRegEnum >= EPAXRegister_x0 && origRegEnum <= EPAXRegister_x29) {
            // more of the same with more stuff
            uint64_t scaledDown = GET_X_REG_NUM(origRegEnum);
            // luckily with the way they are stack this next part the math
            // is on our side, 15 pairs, 0-14, scaledDown/2 to find what
            // pair we belong too. 28/2 == 14 29/2 == 14; 
            uint64_t multiple = 14 - (scaledDown/2);
            // x28 >> 14-(28/2)=0;0+1=1; :) x0 >> 14-(0/2)=14;14+1=15; :)
            // x19 >> 14-(19/2)=5;5+1=6;
            multiple = multiple + 1;
            uint64_t prelimOffset = 16 * multiple;
            // odd numbers are 8 higher, additional additionalCharges may apply
            uint64_t additionalCharges = offset;
            if ((scaledDown % 2) == 1) {
                additionalCharges = additionalCharges + 8;
            }
            uint64_t finalOffset = prelimOffset + additionalCharges;
            // load from sp+finalOffset
            return loadSPFromOffsetInto(startAddr, finalOffset);
        }
        // Predicate registers are not keystone compatible so they are restored
        // in a different way in a different place; 
        // See RestorePredicateFromStackCommand

        if (origRegEnum == EPAXRegister_sp) {
            // load from sp+16+(256*8)+(16*16)+(32*8)+128
            // Pairs of Xs, + single X (x30) = 15 + 1 = 16
            uint64_t numXsSaved = 16; uint64_t spacePerX = 16;
            uint64_t numPsSaved = 8;  uint64_t spacePerP = 32;
            offset += (numXsSaved * spacePerX);
            offset += (numPsSaved * spacePerP);
            // we don't load from sp, we just add to it
            return movSPPlusOffsetInto(startAddr, offset + 128);
        }
#endif
        // if we got here we encountered an unsupported register
        EPAXAssert(false, "Attempting to restore from orignal reg " 
          << std::dec << origRegEnum << " into reg " << destRegEnum << " but "
          << " was not able to find the right reg. if using a sub register "
          << "(eg w0 instead of x0) try using the super register in its place."
          << " If restoring a predicate register there is a different function");
        return (uint64_t)-1;
    }

    RestorePredicateFromStackCommand::RestorePredicateFromStackCommand(
      InstrumentationPoint* instPoint, uint64_t p, EPAXRegister t) :
      InstrumentationCommand(instPoint), predRegNum(p), tempReg(t) {
        EPAXAssert(IS_X_REG(tempReg), "When restoring a predicate register "
          "from the stack, the temporary register for holding the stack "
          "address must be an X register.");
    }

    void RestorePredicateFromStackCommand::print() {
        EPAXOut("COMMAND: Restore P register p" << std::dec << predRegNum 
          << " into register " << EPAXRegisterString[tempReg]);
    }

    uint64_t RestorePredicateFromStackCommand::submitInstructions(uint64_t
      startAddr) {
        uint64_t offset = 0;
        uint64_t tempRegNum = tempReg - EPAXRegister_x0;

        // See RestoreFromStackCommand for calculating the offset but it looks
        // like:
        //    flags
        //    Z regs
        //    X regs
        //    P regs
        uint64_t spaceForFlags = 16;
        uint64_t numZsSaved = 32;  uint64_t spacePerZ = 256;
        // Pairs of Xs, + single X (x30) = 15 + 1 = 16
        uint64_t numXsSaved = 16; uint64_t spacePerX = 16;
        uint64_t numPsSaved = 8;  uint64_t spacePerP = 32;
        EPAXAssert(predRegNum >= 0 && predRegNum < numPsSaved,
          "Found an unsaved predicate register. Can't restore it.");

        offset = spaceForFlags + (numZsSaved * spacePerZ);
        offset += (numXsSaved * spacePerX);
        offset += ((numPsSaved - 1 - predRegNum) * spacePerP);

        // tempReg = stack address that holds the value of the predicate
        // register
        std::stringstream addOp;
        addOp << "movz " << EPAXRegisterString[tempReg] << ", #"
           << HEX(offset);
        startAddr = submitInstructionFromString(addOp.str(), startAddr);
        addOp.str("");
        addOp << "add " << EPAXRegisterString[tempReg] << ", sp, " <<
          EPAXRegisterString[tempReg];
        startAddr = submitInstructionFromString(addOp.str(), startAddr);

        // ldr pN, [tempReg]
        tempRegNum = tempRegNum << 5;
        uint64_t restorePredBits = 0x85800000 | tempRegNum | predRegNum;
        std::stringstream ldrOpStream;
        ldrOpStream << "0x" << std::hex << restorePredBits;
        std::string ldrOpString = ldrOpStream.str();
        std::stringstream ldrOpRevStream;
        ldrOpRevStream << "0x" << ldrOpString.substr(8,2) 
          << ldrOpString.substr(6,2) 
          << ldrOpString.substr(4,2) 
          << ldrOpString.substr(2,2);
        
        return submitInstructionFromString(ldrOpRevStream.str(), startAddr);
    }

    RestoreZRegFromStackCommand::RestoreZRegFromStackCommand(
      InstrumentationPoint* instPoint, int zReg, EPAXRegister t) :
      InstrumentationCommand(instPoint), zRegNum(zReg), tempReg(t) {
        EPAXAssert(IS_X_REG(tempReg), "When restoring a Z register "
          "from the stack, the temporary register for holding the stack "
          "address must be an X register.");
    }

    void RestoreZRegFromStackCommand::print() {
        EPAXOut("COMMAND: Restore Z register z" << std::dec << zRegNum 
          << " back into itself");
    }

    uint64_t RestoreZRegFromStackCommand::loadSPFromOffsetIntoZReg(
      uint64_t startAddr, uint64_t offset) {
        EPAXAssert(offset >= 0, "loading from SP here must have a non negative "
          "offset.");
        EPAXAssert(offset <= 32760, "loading from SP here must have an offset "
          "of less than or equal to 32760.");
        EPAXAssert((offset % 8) == 0, "loading from SP here must have an offset"
          " evenly divisible by 8.");

        // tempReg = stack address that holds the value of the Z register
        std::stringstream addOp;
        addOp << "movz " << EPAXRegisterString[tempReg] << ", #"
           << HEX(offset);
        startAddr = submitInstructionFromString(addOp.str(), startAddr);
        addOp.str("");
        addOp << "add " << EPAXRegisterString[tempReg] << ", sp, " <<
          EPAXRegisterString[tempReg];
        startAddr = submitInstructionFromString(addOp.str(), startAddr);

        // ldr zN, [tempReg]
        uint64_t tempRegNum = tempReg - EPAXRegister_x0;
        tempRegNum = tempRegNum << 5;
        uint64_t restoreRegBits = 0x85804000 | tempRegNum | zRegNum;
        std::stringstream ldrOpStream;
        ldrOpStream << "0x" << std::hex << restoreRegBits;
        std::string ldrOpString = ldrOpStream.str();
        std::stringstream ldrOpRevStream;
        ldrOpRevStream << "0x" << ldrOpString.substr(8,2)
          << ldrOpString.substr(6,2)
          << ldrOpString.substr(4,2)
          << ldrOpString.substr(2,2);
        
        return submitInstructionFromString(ldrOpRevStream.str(), startAddr);
    }

    uint64_t RestoreZRegFromStackCommand::submitInstructions(
      uint64_t startAddr) {
    /* stack order
lowMemAddr  NZCV    sp
            z10     sp+16
            z9      sp+16+(256*1)
            z8      sp+16+(256*2)
            z7      sp+16+(256*3)
            z6      sp+16+(256*4)
            z5      sp+16+(256*5)
            z4      sp+16+(256*6)
            z3      sp+16+(256*7)
            z2      sp+16+(256*8)
            z1      sp+16+(256*9)
            z0      sp+16+(256*10)*/
        uint64_t spaceForFlags = 16;
        uint64_t numZsSaved = 32;  uint64_t spacePerZ = 256;
        uint64_t offset = spaceForFlags;
        EPAXAssert (zRegNum < numZsSaved && zRegNum >= 0, "Trying to restore "
          "a z register that we haven't saved.");
        offset += (spacePerZ * (numZsSaved - 1 - zRegNum));
        return loadSPFromOffsetIntoZReg(startAddr, offset);
    }

    StoreRegAtRegCommand::StoreRegAtRegCommand(InstrumentationPoint* instPoint,
      EPAXRegister srcReg, EPAXRegister destReg) : StoreRegAtRegCommand(
      instPoint, srcReg, destReg, 0) {
    }

    StoreRegAtRegCommand::StoreRegAtRegCommand(InstrumentationPoint* instPoint,
      EPAXRegister sReg, EPAXRegister dReg, uint64_t storeSize) :
      InstrumentationCommand(instPoint), srcReg(sReg), destReg(dReg) {
        // Change the source register and mnemonic based on the size of 
        // the store
        bool isXReg = IS_X_REG(srcReg);
        bool isWReg = IS_W_REG(srcReg);

        // If this is not an X or W reg, then we don't need to do anything
        // (other class constructors will take care of this)
        if (!(isXReg || isWReg))
            return;

        // Figure out the register number
        int regNum = 0;
        regNum = isXReg ? GET_X_REG_NUM(srcReg) : GET_W_REG_NUM(srcReg);

        // If the size is 0, then use the size of the given register
        if (storeSize == 0)
            storeSize = isXReg ? sizeof(uint64_t) : sizeof(uint32_t);

        EPAXAssert(storeSize <= sizeof(uint64_t), "Cannot use "
          "StoreRegAtRegCommand to store a value > 64-bits to a reg.");

        // For a store that fits into 32 bits, use 32-bit reg.
        storeMnemonic = "str";
        if (storeSize <= sizeof(uint32_t)) {
            srcReg = EPAX_W_REG(regNum);
            // For a store that fits into 8 bits, use strb instead
            if (storeSize <= sizeof(uint8_t))
                storeMnemonic = "strb";
            // For a store that fits into 16 bits, use strh instead
            else if (storeSize <= sizeof(uint16_t))
                storeMnemonic = "strh";
        // For anything bigger, use the 64-bit register. Error if the user
        // tried to use a W register for such a big value
        } else {
            EPAXAssert(isXReg, "User passed a 32-bit register (W), but is "
              "requesting a 64-bit value. Pass a 64-bit register (X) instead.");
            srcReg = EPAX_X_REG(regNum);
        }
    }

    void StoreRegAtRegCommand::print() {
        EPAXOut("COMMAND: Store (with " << storeMnemonic << ") " <<
          EPAXRegisterString[srcReg] << " at [" << EPAXRegisterString[destReg]
          << "]");
    }

    uint64_t StoreRegAtRegCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(IS_X_REG(srcReg) || IS_W_REG(srcReg), "Trying to store "
          << "a register that isn't an X or W reg. Try using one of the "
          << "inherited classes");
 
        std::stringstream storeStr;
        storeStr << storeMnemonic << " " << EPAXRegisterString[srcReg] <<
          ", [" << EPAXRegisterString[destReg] << "]";
        return submitInstructionFromString(storeStr.str(), startAddr);
    }

    StorePredicateRegAtRegCommand::StorePredicateRegAtRegCommand(
      InstrumentationPoint* instPoint, EPAXRegister srcReg, EPAXRegister
      destReg) : StoreRegAtRegCommand(instPoint, srcReg, destReg) {
        EPAXAssert(IS_P_REG(srcReg), "The source register for a store "
          "predicate register at register command must be a predicate "
          "register. srcReg: " << std::dec << srcReg);
        EPAXAssert(IS_X_REG(destReg), "The destination register for a store "
          "predicate register at register command must be an X register.");
    }

    uint64_t StorePredicateRegAtRegCommand::submitInstructions(uint64_t
      startAddr) {
        // str srcReg, [destReg]
        uint64_t predRegNum = GET_P_REG_NUM(srcReg);
        uint64_t destRegNum = GET_X_REG_NUM(destReg);
        destRegNum = destRegNum << 5;
        uint64_t storePredBits = 0xe5800000 | destRegNum | predRegNum;
        std::stringstream strOpStream;
        strOpStream << "0x" << std::hex << storePredBits;
        std::string strOpString = strOpStream.str();
        std::stringstream strOpRevStream;
        strOpRevStream << "0x" << strOpString.substr(8,2) 
          << strOpString.substr(6,2) 
          << strOpString.substr(4,2) 
          << strOpString.substr(2,2);
        
        return submitInstructionFromString(strOpRevStream.str(), startAddr);
    }

    StoreZRegAtRegCommand::StoreZRegAtRegCommand(InstrumentationPoint*
      instPoint, EPAXRegister srcReg, EPAXRegister destReg) :
      StoreRegAtRegCommand(instPoint, srcReg, destReg) {
        EPAXAssert(IS_Z_REG(srcReg), "The source register for a store Z "
          "register at register command must be a Z register.");
        EPAXAssert(IS_X_REG(destReg), "The destination register for a store "
          "predicate register at register command must be an X register.");
    }

    // [destReg] <- zN
    uint64_t StoreZRegAtRegCommand::submitInstructions(uint64_t startAddr) {
        // store zreg at address contained in destReg
        // str srcReg, [destReg]  where srcReg is a zRegister
        uint64_t zRegNum = GET_Z_REG_NUM(srcReg);
        uint64_t destRegNum = GET_X_REG_NUM(destReg);
        destRegNum = destRegNum << 5;
        uint64_t storeZRegBits = 0xe5804000 | destRegNum | zRegNum;
        std::stringstream strZStream;
        strZStream << "0x" << std::hex << storeZRegBits;
        std::string strZString = strZStream.str();
        strZStream.str("");
        strZStream.clear();
        strZStream << "0x" << strZString.substr(8,2)
          << strZString.substr(6,2)
          << strZString.substr(4,2)
          << strZString.substr(2,2);
        return submitInstructionFromString(strZStream.str(), startAddr);
    }

    void LoadRegFromRegCommand::print() {
        EPAXOut("COMMAND: LOAD register " << std::dec << (uint64_t) destReg 
          << " from reg " << srcReg);
    }

    uint64_t LoadRegFromRegCommand::submitInstructions(uint64_t startAddr) {
        std::stringstream loadStr;
        loadStr << "ldr " << EPAXRegisterString[destReg] << ", [" <<
          EPAXRegisterString[srcReg] << "]";
        return submitInstructionFromString(loadStr.str(), startAddr);
    }

    void AssignFunctionArgumentSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        EPAXAssert(argumentNumber > 0, "Don't know how to handle the arugment "
          "# " << argumentNumber);
        EPAXAssert(argumentNumber < 4, "Have not tested other arguments");

        // If passing the value of the variable
        if (assignValue) {
            // x16 <-- address of var
            // regNum <-- value at var
            std::stringstream sstream;
            pt->addLoadAddrCommand(EPAXRegister_x16, argumentVariable);

            uint32_t regNum = argumentNumber - 1;
            sstream.str("");
            sstream << "ldr x" << regNum << ", [x16]" << ENDL;
            pt->addSimpleCommand(sstream.str());
        // If passing the reference to the variable
        } else {
            // reg <-- address of var
            // TODO there is probably a better way to implement this
            EPAXRegister reg = EPAXRegister_x0;
            switch(argumentNumber) {
                case 1:
                    reg = EPAXRegister_x0;
                    break;
                case 2:
                    reg = EPAXRegister_x1;
                    break;
                case 3:
                    reg = EPAXRegister_x2;
                    break;
                default:
                    ShouldNotArrive;
            }

            pt->addLoadAddrCommand(reg, argumentVariable);
        }
    }

    void CallFunctionSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* call functionToCall()
         *    bl functionToCall's stub address
         */
        pt->addCallCommand(functionToCall);
    }

    void CallMPICommRankSnippet::insertInstructions(InstrumentationPoint* pt) {
        EPAXAssert(IS_VALID_PTR(MPICommRank), "MPI_Comm_rank not defined.");

        // First, create the string to branch to MPI_Comm_rank
        std::stringstream branchStream;
        branchStream << "bl " << MPICommRank->getMemoryAddress();

        /* Finding the rank #
         *    s2 <-- address of communicator
         *    x1 <-- address of variable (rank number)
         *    x0 <-- value of x2 (MPI_COMM_WORLD)
         *    b MPI_Comm_rank
         */
        pt->addLoadAddrCommand(EPAXRegister_x2, communicator);
        pt->addLoadAddrCommand(EPAXRegister_x1, rank);
        pt->addSimpleCommand("ldr x0, [x2]");
        pt->addLoadAddrCommand(EPAXRegister_x2, error);
        pt->addSimpleCommand(branchStream.str());
    }

#ifdef HAVE_EPA_INST_LIBS
    CheckBufferForFlushSnippet::CheckBufferForFlushSnippet(
      InstrumentationVariable* threadVar, uint64_t numMemops,
      InstrumentationFunction* func, InstrumentationVariable* imageID,
      uint64_t bbID) : threadDataVariable(threadVar),
      numMemopsInBlock(numMemops), flushFunction(func), imageIDVar(imageID),
      bbIndex(bbID) {

        reg1 = EPAXRegister_x1;
        reg2 = EPAXRegister_x2;
        reg3 = EPAXRegister_x3;
        reg1Str = EPAXRegisterString[reg1];
        reg2Str = EPAXRegisterString[reg2];
        reg3Str = EPAXRegisterString[reg3];
    }

    void CheckBufferForFlushSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Check that the buffer is full
         *    1. Get the Thread Data (an AddressStreamStats)
         *    2. Get the start of the buffer
         *    3. Get the current index
         *    4. Add current index to number of memops
         *    5. Get the capacity
         *    6. Compare capacity and new index
         *    7. Branch 11 instructions (making a guess here)
         *    8. Call Function
         *    9. Get the current index and put it in R1
         *    10. Get the address of oldPosition and store R1 there
         *    11. Add number of memops to R1
         *    12. Get the address of current and store R1 there
         */
        std::stringstream command;

        // 1. Get the Thread Data (an AddressStreamStats)
        putStartOfAddressStreamStatsInReg1(pt);
#ifndef SLIMSTATS
        // 1.5 Increment the count for this bb:
        //   R2 <- address of Counters in AddressStreamStats
        //   R3 <- the start of the Counters array
        //   R2 <- the address of Counters[bbIndex]
        //   R3 <- the value at Counters[bbIndex]
        //   R3 <- R3 + 1
        //   store R3 at R2
        //
        //  R2 <- address of Counters = AddressStreamStats* + offsetof(
        //    AddressStreamStats, Counters)
        //  R3 = offsetof(AddressStreamStats, Counters)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(AddressStreamStats,
          Counters));
        //  add R2, R1, R3 (AddressStreamStats* + offsetof())
        command.str("");
        command << "add " << reg2Str << ", " << reg1Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());
        //  R3 <- the start of the counters array (the value at R2)
        //    ldr R3, [R2]
        command.str("");
        command << "ldr " << reg3Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());
        //  R2 <- the address of Counters[bbIndex]
        //  R2 = sizeof(uint64_t) * bbIndex
        pt->addMoveValueIntoRegCommand(reg2, sizeof(uint64_t) * bbIndex);
        //  add R2, R3, R2 (start of Counters + sizeof(uint64_t) * bbIndex)
        command.str("");
        command << "add " << reg2Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        //  R3 <- the value at Counters[bbIndex]
        //    ldr R3, [R2]
        command.str("");
        command << "ldr " << reg3Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());
        //  R3 <- R3 + 1
        //  R3 = R3 + 1 (Pass invalid as temp reg since 1 will not need a temp)
        pt->addAddRegImmCommand(reg3, reg3, EPAXRegister_INVALID, 1);
        //   store R3 at R2
        pt->addStoreRegAtRegCommand(reg3, reg2);
#endif

        // 2. Get the start of the buffer and put it in R2
        putStartOfBufferInReg2(pt);

        // 3. Get the current index and put it in R1
        // TODO could push these repeated values to the stack to optimize asm
        //    R1 <- address of __buf_current = BufferEntry* + offsetof(
        //       BufferEntry, __buf_current)
        // R1 = offsetof(BufferEntry, __buf_current)
        pt->addMoveValueIntoRegCommand(reg1, offsetof(BufferEntry,
          __buf_current));
        // add R1, R2, R1 (BufferEntry* + offsetof())
        command.str("");
        command << "add " << reg1Str << ", " << reg2Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());
        // R1 <- value at R1 (the current index)
        //    ldr R1, [R1]
        command.str("");
        command << "ldr " << reg1Str << ", [" << reg1Str << "]";
        pt->addSimpleCommand(command.str());

        // 4. Add number of memops to R1
        //    R1 <- R1 + numMemopsInBlock (using R3 as temporary reg)
        pt->addAddRegImmCommand(reg1, reg1, reg3, numMemopsInBlock);

        // 5. Get the capacity and put it in R3
        //    R3 <- address of __buf_capacity = BufferEntry* + offsetof(
        //       BufferEntry, __buf_capacity)
        // R3 = offsetof(BufferEntry, __buf_capacity)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, 
          __buf_capacity));
        // add R3, R2, R3 (BufferEntry* + offsetof())
        command.str("");
        command << "add " << reg3Str << ", " << reg2Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());
        // R3 <- value at R3 (the capacity)
        //    ldr R3, [R3]
        command.str("");
        command << "ldr " << reg3Str << ", [" << reg3Str << "]";
        pt->addSimpleCommand(command.str());

        // 6. Compare new index and capacity
        //    cmp R1, R3
        command.str("");
        command << "cmp " << reg1Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());

        // 7. Branch forward 6 instructions
        //    (The function call requires 5 instructions)
        pt->addBranchCommand(PredCondition_LT, 6);

        // 8. Call Function (assign imageID variable to x0)
        //    First save R2 to stack
        //    Then call
        //    Then restore R2
        command.str("");
        command << "str " << reg2Str << ", [sp, #-16]!";
        pt->addSimpleCommand(command.str());
        pt->addLoadAddrCommand(EPAXRegister_x0, imageIDVar);
        pt->addCallCommand(flushFunction);
        command.str("");
        command << "ldr " << reg2Str << ", [sp], #16";
        pt->addSimpleCommand(command.str());

        // 9. Get the current index and put it in R1
        //    R1 <- address of __buf_current = BufferEntry* + offsetof(
        //       BufferEntry, __buf_current)
        // R1 = offsetof(BufferEntry, __buf_current)
        pt->addMoveValueIntoRegCommand(reg1, offsetof(BufferEntry,
          __buf_current));
        // add R1, R2, R1 (BufferEntry* + offsetof())
        command.str("");
        command << "add " << reg1Str << ", " << reg2Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());
        // R1 <- value at R1 (the current index)
        //    ldr R1, [R1]
        command.str("");
        command << "ldr " << reg1Str << ", [" << reg1Str << "]";
        pt->addSimpleCommand(command.str());

        // 10. Get the address of oldPosition and store R1 there
        //    R3 <- address of __buf_oldPosition = BufferEntry* + offsetof(
        //       BufferEntry, __buf_oldPosition)
        // R3 = offsetof(BufferEntry, __buf_oldPosition)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, 
          __buf_oldPosition));
        // add R3, R2, R3 (BufferEntry* + offsetof())
        command.str("");
        command << "add " << reg3Str << ", " << reg2Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());
        // R3 <- R1
        //    str R1, [R3]
        pt->addStoreRegAtRegCommand(reg1, reg3);

        // 11. Add number of memops to R1
        //    R1 <- R1 + numMemopsInBlock (using R3 as temporary reg)
        pt->addAddRegImmCommand(reg1, reg1, reg3, numMemopsInBlock);

        // 12. Get the address of current and store R1 there
        //    R3 <- address of __buf_current = BufferEntry* + offsetof(
        //       BufferEntry, __buf_current)
        // R3 = offsetof(BufferEntry, __buf_current)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, 
          __buf_current));
        // add R3, R2, R3 (BufferEntry* + offsetof())
        command.str("");
        command << "add " << reg3Str << ", " << reg2Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());
        // R3 <- R1
        //    str R1, [R3]
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

    void CheckBufferForFlushSnippet::putStartOfAddressStreamStatsInReg1(
      InstrumentationPoint* pt) {
        /*
         *    1. Get the Thread Data (an AddressStreamStats)
         *    x1 <-- thread id
         *    x1 <-- hash (thread id)
         *    x1 <-- hash * sizeof(ThreadData)  (16)
         *    x1 <-- x1 + 8 (x1 is now index into threadDataTable + 8 (data))
         *    x2 <-- address of ThreadData Table
         *    x2 <-- address of ThreadData[hash].data
         *    x1 <-- value at x2 (AddressStreamStats*)
         */
        std::stringstream command;
        // R1 <-- thread ID
        //    mrs R1, tpidr_el0
        //    sub R1, R1, #0x700
        command.str("");
        command << "mrs " << reg1Str << ", tpidr_el0";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "sub " << reg1Str << ", " << reg1Str << ", #0x700";
        pt->addSimpleCommand(command.str());

        // R1 <-- hash(threadID)
        //    lsr R1, R1, #0x10
        //    and R1, R1, #0x3ffff
        command.str("");
        command << "lsr " << reg1Str << ", " << reg1Str << ", #0x10";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "and " << reg1Str << ", " << reg1Str << ", #0x3ffff";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 * sizeof(ThreadData)
        //    lsl R1, R1, #0x4
        command.str("");
        command << "lsl " << reg1Str << ", " << reg1Str << ", #0x4";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 + 8
        //    add R1, R1, #0x8
        command.str("");
        command << "add " << reg1Str << ", " << reg1Str << ", #0x8";
        pt->addSimpleCommand(command.str());

        // R2 <-- address of ThreadData
        pt->addLoadAddrCommand(reg2, threadDataVariable, 0);

        // R2 <-- address of ThreadData[hash].data
        //    add R2, R2, R1
        command.str("");
        command << "add " << reg2Str << ", " << reg2Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());

        // R1 <-- value at x2 (AddressStreamStats*)
        //    ldr R1, [R2]
        command.str("");
        command << "ldr " << reg1Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());
    }

    void CheckBufferForFlushSnippet::putStartOfBufferInReg2(
      InstrumentationPoint* pt) {
        /*
         *    2. Get the start of the buffer
         *    x2 <-- value at x1 (BufferEntry*)
         */
        std::stringstream command;
        // NOTE: R1 should have been set to start of AddressStreamStats by
        //   putStartOfAddressStreamStatsInReg1
        // R2 <-- value at x1 (BufferEntry*)
        //    ldr R2, [R1]
        command.str("");
        command << "ldr " << reg2Str << ", [" << reg1Str << "]";
        pt->addSimpleCommand(command.str());
    }

#endif // HAVE_EPA_INST_LIBS

#ifdef HAVE_EPAX_TOOLS
    void GetPredicateBytesSnippet::insertInstructions(InstrumentationPoint* pt) {
        // This is coppied from FillBufferEntrySnippet::putStartOfBufferInReg2
        /*
         *    1. Get the Thread Data (a VecMeterData)
         *    x1 <-- thread id
         *    x1 <-- hash (thread id)
         *    x1 <-- hash * sizeof(ThreadData)  (16)
         *    x1 <-- x1 + 8 (x1 is now index into threadDataTable + 8 (data))
         *    x2 <-- address of ThreadData Table
         *    x2 <-- address of ThreadData[hash].data
         *    x1 <-- value at x2 (VecMeterData*)
         */

        std::string reg1Str = "x1";
        std::string reg2Str = "x2";
        std::string reg3Str = "x3";
        std::stringstream command;
        // R1 <-- thread ID
        //    mrs R1, tpidr_el0
        //    sub R1, R1, #0x700
        command.str("");
        command << "mrs " << reg1Str << ", tpidr_el0";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "sub " << reg1Str << ", " << reg1Str << ", #0x700";
        pt->addSimpleCommand(command.str());

        // R1 <-- hash(threadID)
        //    lsr R1, R1, #0x10
        //    and R1, R1, #0x3ffff
        command.str("");
        command << "lsr " << reg1Str << ", " << reg1Str << ", #0x10";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "and " << reg1Str << ", " << reg1Str << ", #0x3ffff";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 * sizeof(ThreadData)
        //    lsl R1, R1, #0x4
        command.str("");
        command << "lsl " << reg1Str << ", " << reg1Str << ", #0x4";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 + 8
        //    add R1, R1, #0x8
        command.str("");
        command << "add " << reg1Str << ", " << reg1Str << ", #0x8";
        pt->addSimpleCommand(command.str());

        // R2 <-- address of ThreadData
        pt->addLoadAddrCommand(EPAXRegister_x2, threadDataVariable, 0);

        // R2 <-- address of ThreadData[hash].data
        //    add R2, R2, R1
        command.str("");
        command << "add " << reg2Str << ", " << reg2Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());

        // R1 <-- value at x2 (VecMeterData*)
        //    ldr R1, [R2]
        command.str("");
        command << "ldr " << reg1Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());

        /*
         * should have our current thread's VecMeterData in x1
         * offset1 is the offset into VecMeterData to predBitsToProcess
         * offset2 is the sub offset into PredBits of predSeq
         * offset3 is the sub offset into PredBits of value
         * we will be storing data to x2+offset1+offset2 (predID) and 
         * x2+offset1+offset3 (actual predicate bytes)
         * Algo:
         * R2 <-- x1 + (offset1+offset2)
         * R3 <-- predID
         * store R3 --> R2
         * R2 <-- x1 + (offset1+offset3)
         */
        // R2 <-- x1 + (offset1+offset2) (&(VecMeterData->predBitsToProcess.predSeq))
        //    add R2, R1, #offsetA
        // offset1
        uint64_t offset1 = offsetof(VecMeterData_s, predBitsToProcess);
        uint64_t offset2 = offsetof(PredBits_s, predSeq);
        uint64_t offset3 = offsetof(PredBits_s, value);
        uint64_t offsetA = offset1+offset2;
        command.str("");
        command << "add " << reg2Str << ", " << reg1Str << ", #" 
          << std::dec << offsetA;
        pt->addSimpleCommand(command.str());
        // move predID into R3
        //     mov R3, predID
        command.str("");
        command << "mov " << reg3Str << ", #" << std::dec << predID;
        pt->addSimpleCommand(command.str());
        // store predID at R2
        //     str predID, [R2]
        command.str("");
        command << "str " << reg3Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());
        // R2 <-- x1 + (offset1+offset3) (&(VecMeterData->predBitsForProcessing.value))
        //    add R2, R1, #offsetB
        uint64_t offsetB = offset1+offset3;
        command.str("");
        command << "add " << reg2Str << ", " << reg1Str << ", #" 
          << std::dec << offsetB;
        pt->addSimpleCommand(command.str());

        /* 
         * get control pred reg number
         * restore that pred back into itself
         * store predicate at R2
         */
        EPAXRegister predReg = insn->getPredicateRegister();
        uint16_t predRegNum = GET_P_REG_NUM(predReg);
        pt->addRestorePredicateFromStackCommand(predRegNum, EPAXRegister_x3);
        pt->addStorePredicateRegAtRegCommand(predReg, EPAXRegister_x2);
    }
#endif

    void CloseFileSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Closing a file with "close()":
         *    x1 <-- address of file descriptor variable
         *    x0 <-- value of x1 (fileDescVar)
         *    x8 <-- close (57)
         *    svc (trigger trap)
         */

        pt->addLoadAddrCommand(EPAXRegister_x1, fileDescriptor);
        pt->addSimpleCommand("ldr x0, [x1]");
        pt->addSimpleCommand("mov x8, #57");
        pt->addSimpleCommand("svc #0");
    }

    AddIntToVarSnippet::AddIntToVarSnippet(InstrumentationVariable* countVar,
      int64_t countVarOffset, uint32_t srcInt, bool storeBack, bool inLine) {
        
        EPAXAssert(srcInt <= 4095, "int to add must be less than 4096");

        this->counterVariable = countVar;
        this->counterVariableOffset = countVarOffset;
        this->srcInt = srcInt;
        this->storeBack = storeBack;
        inlineThis = inLine;
    }

    void AddIntToVarSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Incrementing a counter:
         *    x2 <-- address of counterVar
         *    x1 <-- value at x2 (counterVar)
         *    x1 <-- increment by srcInt
         *    if (storeBack)
         *      store x1 at x2 (counterVar)
         */

        if(inlineThis) {
            pt->setToInline();
        }

        // See if we have any dead registers. If not, store 2
        std::queue<EPAXRegister> deadRegs;
        pt->getDeadGPRs(deadRegs, 2);

        bool saveRegs = false;
        EPAXRegister reg1 = EPAXRegister_x1;
        EPAXRegister reg2 = EPAXRegister_x2;
        // TODO Currently the only code that does not store back is
        // DMETA code which stores specific values in specific registers and
        // thus has to save registers
        if (!storeBack || deadRegs.size() < 2) {
            saveRegs = true;
            pt->setInlineLength(7);
        } else {
            reg1 = deadRegs.front();
            deadRegs.pop();
            reg2 = deadRegs.front();
            pt->setInlineLength(5);
        }

        if (saveRegs && inlineThis) {
            pt->addSimpleCommand("stp x1, x2, [sp, #-16]!");
        }

        pt->addLoadAddrCommand(reg2, counterVariable, counterVariableOffset);
        std::string reg1Str = EPAXRegisterString[reg1];
        std::string reg2Str = EPAXRegisterString[reg2];
        std::stringstream commandStream;
        commandStream.str("");
        commandStream << "ldr " << reg1Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(commandStream.str());

        commandStream.str("");
        commandStream << "add " << reg1Str << ", " << reg1Str << ", "
          << std::dec << this->srcInt;
        pt->addSimpleCommand(commandStream.str());

        // if we are storing back, store back
        if (storeBack) {
            commandStream.str("");
            commandStream << "str " << reg1Str << ", [" << reg2Str << "]";
            pt->addSimpleCommand(commandStream.str());
        }

        if (saveRegs && inlineThis) {
            pt->addSimpleCommand("ldp x1, x2, [sp], #16");
        }
    }

    void ThreadSafeCounterSnippet::insertInstructions(InstrumentationPoint* pt){
        EPAXAssert(counterVariableOffset % 8 == 0, "Offset must be multiple "
          "of 8");
        /* Incrementing a counter:
         *    x1 <-- thread id
         *    x1 <-- hash (thread id)
         *    x1 <-- hash * sizeof(ThreadData)  (16)
         *    x1 <-- x1 + 8 (x1 is now index into threadDataTable + 8 (data))
         *    x2 <-- address of ThreadData Table
         *    x2 <-- address of ThreadData[hash].data
         *    x1 <-- value at x2 (counts)
         *    x2 <-- address of counts[counterOffset]
         *    x1 <-- value at x2
         *    x1 <-- increment by one
         *    store x1 at x2 (counts[counterOffset])
         */
        pt->setToInline();
        pt->setInlineLength(18);
        // save x1 and x2
        pt->addSimpleCommand("stp x1, x2, [sp, #-16]!");
        // x1 <-- thread ID
        pt->addSimpleCommand("mrs x1, tpidr_el0");
        pt->addSimpleCommand("sub x1, x1, #0x700");
        // x1 <-- hash(threadID)
        pt->addSimpleCommand("lsr x1, x1, #0x10");
        pt->addSimpleCommand("and x1, x1, #0x3ffff");
        // x1 <-- x1 * sizeof(ThreadData)
        pt->addSimpleCommand("lsl x1, x1, #0x4");
        // x1 <-- x1 + 8
        pt->addSimpleCommand("add x1, x1, #0x8");
        // x2 <-- address of ThreadData (stored in counterVariable)
        pt->addLoadAddrCommand(EPAXRegister_x2, counterVariable, 0);
        // x2 <-- address of ThreadData[hash].data
        pt->addSimpleCommand("add x2, x2, x1");
        pt->addSimpleCommand("ldr x1, [x2]");
        // x2 <-- address of counts[counterOffset]
        pt->addAddRegImmCommand(EPAXRegister_x2, EPAXRegister_x1,
          EPAXRegister_x2, counterVariableOffset);
        pt->addSimpleCommand("ldr x1, [x2]");
        pt->addSimpleCommand("add x1, x1, 1");
        pt->addSimpleCommand("str x1, [x2]");
        // restore x1 and x2
        pt->addSimpleCommand("ldp x1, x2, [sp], #16");
    }

    void DeadRegSquasherSnippet::insertInstructions(InstrumentationPoint* pt) {
        std::stringstream sstream;
        pt->setToInline();
        pt->setInlineLength(32);

        // See if we have any dead registers
        std::queue<EPAXRegister> deadRegs;
        pt->getDeadGPRs(deadRegs, 32); // Get all 32 GPRs

        // If there are no dead registers, inline a single nop
        // If we try to inline no instructions, the relocation algorithm breaks
        if (deadRegs.empty())
            pt->addSimpleCommand("nop");

        // Zero out all dead registers
        while (!deadRegs.empty()) {
            sstream.str("");
            std::string regName = EPAXRegisterString[deadRegs.front()];
            sstream << "mov " << regName << ", 0" << ENDL;
            pt->addSimpleCommand(sstream.str());
            deadRegs.pop();
        }
    }

#ifdef HAVE_EPA_INST_LIBS
    FillBufferEntrySnippet::FillBufferEntrySnippet(InstrumentationVariable*
      threadVar, int64_t memopInBlock) : threadDataVariable(threadVar),
      memopNumberInBlock(memopInBlock), isInsnCount(false) {
        // TODO hard-code registers and register strings
        reg1 = EPAXRegister_x1;
        reg2 = EPAXRegister_x2;
        reg3 = EPAXRegister_x3;
        sPredReg = EPAXRegister_p1;
        reg1Str = EPAXRegisterString[reg1];
        reg2Str = EPAXRegisterString[reg2];
        reg3Str = EPAXRegisterString[reg3];
    }

    void FillBufferEntrySnippet::insertInstructions(InstrumentationPoint* pt) {
        // TODO Inline this
        // pt->setToInline();
        // pt->setInlineLength(?);
        // Get dead registers

        /* Fill a buffer entry
         *    1. Get the Thread Data (an AddressStreamStats)
         *    2. Get the start of the buffer
         *    3. Get the start of the BufferEntry we need to modify. This is
         *       (__buf_oldPosition + memopNumberInBlock + 1) *
         *       sizeof(BufferEntry)
         *    4. Set entry type
         *    5. Set swprefetchflag
         *    6. Set loadstoreflag
         *    7. Set imageid
         *    8. Set memseq
         *    9. Set regularinsn
         *    10. Set address based on memory operand type
         */
        std::stringstream command;
        // Save registers for use by instrumentation
        // TODO -- Currently not inlined so this is not necessary
        // There are a lot of places where we "restore" regs. That code
        // will break (as of 06/01/2023) if we push more to the stack
        //if (saveRegs) {
        //    command.str("");
        //    command << "stp " << reg1Str << ", " << reg2Str << ", [sp, #-16]!";
        //    pt->addSimpleCommand(command.str());
        //    command.str("");
        //    command << "str " << reg3Str << ", [sp, #-16]!";
        //    pt->addSimpleCommand(command.str());
        //}

        // 2. Get the start of the buffer and put it in R2
        putStartOfBufferInReg2(pt);
        // 3. Get the start of the BufferEntry we need to modify. This is
        //    (__buf_oldPosition + memopNumberInBlock + 1) *
        //    sizeof(BufferEntry)
        putStartOfBufferEntryInReg2(pt);
        // 4. Set entry type -- SVE insns will add this when filling the
        //    SVE entries
        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // First figure out what kind of entry this going to be MEM_ENTRY or
        // something else
        bool multOps = false;
        bool multElements = false;
        if (isLoad) {
            multOps = (memInsn->getNumberOfOperandsLoadedTo() > 1);
            multElements = (memInsn->getInputNumberOfElements() >
              EPAXNumElements_1);
        } else {
            multOps = (memInsn->getNumberOfOperandsStoredFrom() > 1);
            multElements = (memInsn->getResultNumberOfElements() >
              EPAXNumElements_1);
        }

        bool useMemEntry = true;
        // SVE ops, vector ops and those that use multiple ops (e.g. ldp)
        // can't use MEM_ENTRY
        if (memInsn->isScalableMemop()) useMemEntry = false;
        if (multOps) useMemEntry = false;
        if (multElements) useMemEntry = false;
        if (isInsnCount)
            setBufferEntryValue(pt, INSN_COUNT, offsetof(BufferEntry, type),
              sizeof(EntryType));
        else if (useMemEntry)
            setBufferEntryValue(pt, MEM_ENTRY, offsetof(BufferEntry, type),
              sizeof(EntryType));
        // 5. Set isSWPrefetch
        setBufferEntryValue(pt, isSWPrefetch, offsetof(BufferEntry,
          swprefetchflag), sizeof(uint8_t));
        // 6. Set isLoad
        setBufferEntryValue(pt, isLoad, offsetof(BufferEntry,
          loadstoreflag), sizeof(uint8_t));
        // 7. Set imageID
        setBufferEntryValue(pt, imageID, offsetof(BufferEntry, imageid),
          sizeof(uint64_t));

        // insnAddress -> address
        // size -> swprefetchflag
#ifdef SLIMSTATS
        setBufferEntryValue(pt, memInsn->getMemoryAddress(),
          offsetof(BufferEntry, memseq), sizeof(uint64_t));
        // STATIC-TODO: Update this to more accurate size when merging new 
        // static analysis changes
        uint64_t suspectedSize = memInsn->getElementSize();
        uint64_t elemSize = (suspectedSize == 0) ? 64 : suspectedSize;
        setBufferEntryValue(pt, ((uint8_t)elemSize), offsetof(BufferEntry, swprefetchflag),
          sizeof(uint8_t));
#else
        // 8. Set memseq
        setBufferEntryValue(pt, memseq, offsetof(BufferEntry, memseq),
          sizeof(uint64_t));

        // Set regularinsns
        setBufferEntryValue(pt, regularInsns, offsetof(BufferEntry,
          regularinsns), sizeof(uint64_t));
#endif

        if (isInsnCount)
            return;

        // 10. Set address based on addressing mode
        EPAXAddressingMode mode = memInsn->getAddressingMode();
        switch(mode) {
            case EPAXAddressingMode_Imm:
                EPAXWarn("Memory Instruction at 0x" << std::hex << memInsn->
                  getMemoryAddress() << " uses the untested addressing mode "
                  "immediate. Instrumentation could be incorrect.");
                setAddressValueFromImm(pt);
                break;

            case EPAXAddressingMode_Base:
                if (useMemEntry)
                    setAddressValueWithoutIndex(pt);
                else
                    setAddressInfoForVectorWithoutIndex(pt);
                break;

            case EPAXAddressingMode_Base_Plus_Index:
                setAddressValueWithIndex(pt);
                break;

            case EPAXAddressingMode_SVE_Scalar_Plus_Imm: 
            case EPAXAddressingMode_SVE_Scalar_Plus_Scalar: 
                setAddressInfoForContiguousSVE(pt);
                break;

            case EPAXAddressingMode_SVE_Scalar_Plus_Vector: 
            case EPAXAddressingMode_SVE_Vector_Plus_Imm: 
                setAddressInfoForIndirectSVE(pt);
                break;
            default:
                EPAXAssert(false, "Can't handle this AddressingMode: " <<
                  DEC(mode));
        }

        //// Restore Registers!
        //if (saveRegs) {
        //    command.str("");
        //    command << "ldr " << reg3Str << ", [sp], #16";
        //    pt->addSimpleCommand(command.str());
        //    command.str("");
        //    command << "ldp " << reg1Str << ", " << reg2Str << ", [sp], #16";
        //    pt->addSimpleCommand(command.str());
        //}
    }

    // Return true if the given register is one of our saved registers
    bool FillBufferEntrySnippet::isScratchReg(EPAXRegister reg) {
        bool isXReg = IS_X_REG(reg);
        bool isWReg = IS_W_REG(reg);
        bool isPReg = IS_P_REG(reg);
        bool isZReg = IS_Z_REG(reg);

        // Currently, we do not use P or Z regs as scratch registers
        if (isPReg || isZReg)
            return false;

        // We only save X registers. So convert the W register into an X
        // register
        if (isWReg)
            reg = EPAX_X_REG(GET_W_REG_NUM(reg));

        // If the register is one of our scratch registers, return true
        if ((reg == reg1) || (reg == reg2) || (reg == reg3))
            return true;

        // If the register is the register that is used to save/restore from
        // the stack, return true
        if (reg == EPAXRegister_x16)
            return true;

        // Otherwise, return false
        return false;
    }

    void FillBufferEntrySnippet::putStartOfBufferEntryInReg2(
      InstrumentationPoint* pt) {
        /*
         *    3. Get the start of the BufferEntry we need to modify. This is
         *       (__buf_oldPosition + memopNumberInBlock + 1) *
         *       sizeof(BufferEntry)
         *    x1 <- address of __buf_oldPosition = BufferEntry* + offsetof(
         *       BufferEntry, __buf_oldPosition)
         *    x3 <- value at x1 (the index into the Buffer)
         *    x3 <- x3 (bbl index) + memopNumberInBlock + 1
         *    x3 <- x3 (memop index) * sizeof(BufferEntry)
         *    x2 <- address of our BufferEntry = x2 + x3
         */

        // R1 <- address of __buf_oldPosition = BufferEntry* + offsetof(
        //    BufferEntry, __buf_oldPosition)
        //    R3 = offsetof(BufferEntry, __buf_oldPosition)
        //    add R3, R2, R3 (BufferEntry* + offsetof())
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          __buf_oldPosition));
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg2Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());

        // R3 <- value of R3 (__buf_oldPosition, makes R3 index into the Buffer)
        //    ldr R3, [R1]
        command.str("");
        command << "ldr " << reg3Str << ", [" << reg3Str << "]";
        pt->addSimpleCommand(command.str());

        // R3 <- R3 (bbl index) + memopNumberInBlock + 1 using R1 as temporary
        // reg
        pt->addAddRegImmCommand(reg3, reg3, reg1, memopNumberInBlock + 1);

        // R3 <- R3 (memop index) * sizeof(BufferEntry)
        //    R1 = sizeof(BufferEntry)
        //    mul R3, R3, R1
        pt->addMoveValueIntoRegCommand(reg1, sizeof(BufferEntry));
        command.str("");
        command << "mul " << reg3Str << ", " << reg3Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());

        // R2 <- address of our BufferEntry = R2 + R3
        // NOTE: R2 should have been set to start of Buffer by
        //   putStartOfBufferInReg2
        //    add R2, R2, R3
        command.str("");
        command << "add " << reg2Str << ", " << reg2Str << ", " << reg3Str;
        pt->addSimpleCommand(command.str());
    }

    void FillBufferEntrySnippet::putStartOfBufferInReg2(InstrumentationPoint*
      pt) {
        /*
         *    1. Get the Thread Data (an AddressStreamStats)
         *    x1 <-- thread id
         *    x1 <-- hash (thread id)
         *    x1 <-- hash * sizeof(ThreadData)  (16)
         *    x1 <-- x1 + 8 (x1 is now index into threadDataTable + 8 (data))
         *    x2 <-- address of ThreadData Table
         *    x2 <-- address of ThreadData[hash].data
         *    x1 <-- value at x2 (AddressStreamStats*)
         *
         *    2. Get the start of the buffer
         *    x2 <-- value at x1 (BufferEntry*)
         */
        std::stringstream command;
        // R1 <-- thread ID
        //    mrs R1, tpidr_el0
        //    sub R1, R1, #0x700
        command.str("");
        command << "mrs " << reg1Str << ", tpidr_el0";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "sub " << reg1Str << ", " << reg1Str << ", #0x700";
        pt->addSimpleCommand(command.str());

        // R1 <-- hash(threadID)
        //    lsr R1, R1, #0x10
        //    and R1, R1, #0x3ffff
        command.str("");
        command << "lsr " << reg1Str << ", " << reg1Str << ", #0x10";
        pt->addSimpleCommand(command.str());
        command.str("");
        command << "and " << reg1Str << ", " << reg1Str << ", #0x3ffff";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 * sizeof(ThreadData)
        //    lsl R1, R1, #0x4
        command.str("");
        command << "lsl " << reg1Str << ", " << reg1Str << ", #0x4";
        pt->addSimpleCommand(command.str());

        // R1 <-- R1 + 8
        //    add R1, R1, #0x8
        command.str("");
        command << "add " << reg1Str << ", " << reg1Str << ", #0x8";
        pt->addSimpleCommand(command.str());

        // R2 <-- address of ThreadData
        pt->addLoadAddrCommand(reg2, threadDataVariable, 0);

        // R2 <-- address of ThreadData[hash].data
        //    add R2, R2, R1
        command.str("");
        command << "add " << reg2Str << ", " << reg2Str << ", " << reg1Str;
        pt->addSimpleCommand(command.str());

        // R1 <-- value at x2 (AddressStreamStats*)
        //    ldr R1, [R2]
        command.str("");
        command << "ldr " << reg1Str << ", [" << reg2Str << "]";
        pt->addSimpleCommand(command.str());

        // R2 <-- value at x1 (BufferEntry*)
        //    ldr R2, [R1]
        command.str("");
        command << "ldr " << reg2Str << ", [" << reg1Str << "]";
        pt->addSimpleCommand(command.str());
    }

    // Set a value at an offset in BufferEntry which has the size intSize
    void FillBufferEntrySnippet::setBufferEntryValue(InstrumentationPoint* pt,
      int64_t value, int64_t offset, int64_t intSize) {
        // R1 <- value
        pt->addMoveValueIntoRegCommand(reg1, value, intSize);
        // R3 <- offset
        pt->addMoveValueIntoRegCommand(reg3, offset);
        // R3 <- address of BufferEntry member (R2 + R3)
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        //    add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        // Store R1 at R3
        //    str R1, [R3]
        pt->addStoreRegAtRegCommand(reg1, reg3, intSize);
    }

    // For memory instructions that look like ldr x0, #0x400400
    // where there is only an immediate and we don't need to read any regs
    void FillBufferEntrySnippet::setAddressValueFromImm(
      InstrumentationPoint* pt) {
        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        //   R1 <-- immediate
        //   R3 <-- offsetof(BufferEntry, address)
        //   R3 <-- BufferEntry.address  (R2 + R3)
        //   [R3] <-- R1

        // The address we want to write to BufferEntry.address is the 
        // immediate
        
        // Load immediate into R1
        uint64_t immediate = pt->getInstrumentedInsn()->
          getMemOperandImmediate();
        pt->addMoveValueIntoRegCommand(reg1, immediate);

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, address));

        // R3 = BufferEntry.address
        //    add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

    // For memory instructions that look like ldr x0, [x1, x2, #mod]
    void FillBufferEntrySnippet::setAddressValueWithIndex(
      InstrumentationPoint* pt) {
        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // Set BufferEntry.address to baseReg + (indexReg [mod imm])
        //   R1 <-- indexReg [mod imm]
        //   R1 <-- baseReg + (indexReg [mod imm])   (R1 + baseReg)
        //   R3 <-- offsetof(BufferEntry, address)
        //   R3 <-- BufferEntry.address  (R2 + R3)
        //   [R3] <-- R1
        
        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has both an index
        // register and a base register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Regular addressing modes "
          "that have an index register should have a base register too.");
        EPAXAssert(memInsn->hasMemIndexRegister(), "Regular addressing modes "
          "that have an index register should have an index register.");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        EPAXRegister indexReg = memInsn->getMemIndexRegister();

        // Note: if the index register is a W register, then it should be
        // extended, which our code should handle correctly
        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should always be X "
          "registers or sp.");
        EPAXAssert(IS_X_REG(indexReg) || IS_W_REG(indexReg), "Index registers "
          "shoud be X or W registers for the simple addressing mode with an "
          "index. P or Z registers would be an SVE addressing mode.");

        // Is index one of reg1-reg3? If yes, restore from stack and put it
        // into R1. Then, reset index register to R1 for the rest of the
        // algorithm
        if (isScratchReg(indexReg)) {
            pt->restoreFromStack(reg1, indexReg);
            indexReg = reg1;
        }

        // By default we just move the index register into R1. We won't do that
        // if we do an extension or a shift
        bool doMove = true;
        std::stringstream command;
        // If we do an extension (can do extension and a shift)
        if (memInsn->doesMemOperandExtend()) {
            doMove = false;
            std::string extString = memInsn->getMemOperandExtendString();
            if (!extString.compare("sxtw") || !extString.compare("uxtw")) {
                command.str("");
                command << extString << " " << reg1Str << ", " <<
                  EPAXRegisterString[indexReg];
                pt->addSimpleCommand(command.str());
                // Reset indexReg to R1 in case this does a shift
                indexReg = reg1;
            } else if (!extString.compare("sxtx")) {
                ; // Extend 64-bit to 64-bit -- i.e a nop. Do nothing
            } else {
                EPAXAssert(false, "Memory Instruction @ "<< std::hex
                  << memInsn->getMemoryAddress()
                  << " does an extension that we currently don't handle\n");
            }
        }

        // If we do a shift
        if (memInsn->doesMemOperandShift()) {
            doMove = false;
            uint64_t shiftAmount = memInsn->getMemOperandShiftAmnt();
            // lsl R1, indexReg, #shiftAmount
            command.str("");
            command << "lsl " << reg1Str << ", " <<
              EPAXRegisterString[indexReg] << ", #" << DEC(shiftAmount);
            pt->addSimpleCommand(command.str());
        } 

        // If this does not do an extension or a shift
        if (doMove) {
            EPAXAssert(IS_X_REG(indexReg), "If the index register is not an X "
              "register, it should have been extended and we shouldn't have "
              "ended up here.");
            // mov R1, indexReg
            command.str("");
            command << "mov " << reg1Str << ", "<< EPAXRegisterString[indexReg];
            pt->addSimpleCommand(command.str());
        }

        // Is base one of reg1-reg3? If yes, restore from stack and put it
        // into R3. Then, reset base register to R3 for the rest of the
        // algorithm
        if (isScratchReg(baseReg)) {
            pt->restoreFromStack(reg3, baseReg);
            baseReg = reg3;
        }

        // R1 = base + (index [mod imm])
        //    add R1, R1, base
        command.str("");
        // sp is not allowed to be the last register
        // TODO: Update Inst Pts with add command so that we can do this if
        //       everywhere
        EPAXAssert(!(baseReg == EPAXRegister_sp && reg1 == EPAXRegister_sp),
          "Cannot add sp, sp, sp")
        if (baseReg == EPAXRegister_sp && reg1 != EPAXRegister_sp)
            command << "add " << reg1Str << ", " << EPAXRegisterString[baseReg]
              << ", " << reg1Str;
        else
            command << "add " << reg1Str << ", " << reg1Str << ", " <<
              EPAXRegisterString[baseReg];
        pt->addSimpleCommand(command.str());

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, address));

        // R3 = BufferEntry.address
        //    add R3, R3, R2
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

    // For memory instructions that look like ldr x0, [x1, #imm]
    void FillBufferEntrySnippet::setAddressValueWithoutIndex(
      InstrumentationPoint* pt) {
        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        
        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        // but not an index register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Regular addressing modes "
          "that have a base register should have a base register.");
        EPAXAssert(!memInsn->hasMemIndexRegister(), "Regular addressing modes "
          "that have a base register but no index should not have an index "
          "register");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        int64_t immediate = memInsn->getMemOperandDisplacement();
        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should always be X "
          "registers or sp.");

        // Is base one of reg1-reg3? If yes, restore from stack and put it
        // into R1. Then, reset base register to R1 for the rest of the
        // algorithm
        if (isScratchReg(baseReg)) {
            pt->restoreFromStack(reg1, baseReg);
            baseReg = reg1;
        }

        // The address we want to write to BufferEntry.address is the sum of
        // our base reg and the immediate
        // Add our base to immediate and store into R1 (use R3 as temporary reg)
        pt->addAddRegImmCommand(reg1, baseReg, reg3, immediate);

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry, address));

        // R3 = BufferEntry.address
        //    add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

    void FillBufferEntrySnippet::setAddressInfoForVectorWithoutIndex(
      InstrumentationPoint* pt) {

        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        // but not an index register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Regular addressing modes "
          "that have a base register should have a base register.");
        EPAXAssert(!memInsn->hasMemIndexRegister(), "Regular addressing modes "
          "that have a base register but no index should not have an index "
          "register");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        int64_t immediate = memInsn->getMemOperandDisplacement();
        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should always be X "
          "registers or sp.");

        uint64_t elementSize = (memInsn->isLoad() ?
          memInsn->getResultElementSize() : memInsn->getInputElementSize());
        uint64_t memSize = elementSize;
        uint64_t numOperands = 0;
        EPAXNumElements elementsEnum = EPAXNumElements_INVALID;
        if (isLoad) {
            numOperands = memInsn->getNumberOfOperandsLoadedTo();
            elementsEnum = memInsn->getInputNumberOfElements();
        } else {
            numOperands = memInsn->getNumberOfOperandsStoredFrom();
            elementsEnum = memInsn->getResultNumberOfElements();
        }
        EPAXAssert(numOperands > 0, "Found an irregular number of operands");
        EPAXAssert(elementsEnum >= EPAXNumElements_1 && elementsEnum <=
          EPAXNumElements_64, "Found an irregular number of elements");
        uint64_t numElements = 0;
        switch(elementsEnum) {
          case EPAXNumElements_1:
            numElements = 1;
            break;
          case EPAXNumElements_2:
            numElements = 2;
            break;
          case EPAXNumElements_4:
            numElements = 4;
            break;
          case EPAXNumElements_8:
            numElements = 8;
            break;
          case EPAXNumElements_16:
            numElements = 16;
            break;
          case EPAXNumElements_32:
            numElements = 32;
            break;
          case EPAXNumElements_64:
            numElements = 64;
            break;
          default:
            EPAXAssert(false, "Something went wrong with the number of "
              "elements");
        }
        numElements = numElements * numOperands;

        // Fill the entry type with EPAX_VECTOR_ENTRY
        setBufferEntryValue(pt, EPAX_VECTOR_ENTRY, offsetof(BufferEntry, type),
          sizeof(EntryType));

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2

        // Is base one of reg1-reg3? If yes, restore from stack and put it
        // into R1. Then, reset base register to R1 for the rest of the
        // algorithm
        if (isScratchReg(baseReg)) {
            pt->restoreFromStack(reg1, baseReg);
            baseReg = reg1;
        }

        // The address we want to write to
        // BufferEntry.epaxVectorAddress.memaddress is the sum of our base reg
        // and the immediate
        // Add our base to immediate and store into R1 (use R3 as temporary reg)
        pt->addAddRegImmCommand(reg1, baseReg, reg3, immediate);

        // R3 = offsetof(BufferEntry, epaxVectorAddress.memAddress)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxVectorAddress.memAddress));

        // R3 = BufferEntry.epaxVectorAddress.memAddress
        //    add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);


        // Size of Access (in bits) = memSize * #elems
        //    R1 <-- sizeOfAccess
        //    R3 <-- offsetof(BufferEntry, epaxVectorAddress.sizeOfAccess)
        //    R3 <-- BufferEntry.epaxVectorAddress.sizeOfAccess (R3 + R2)
        //    Store R1 at R3
        uint64_t sizeOfAccess = memSize * numElements;
        // R1 = sizeOfAccess
        pt->addMoveValueIntoRegCommand(reg1, sizeOfAccess, sizeof(uint64_t));
        // R3 = offsetof(BufferEntry, epaxVectorAddress.sizeOfAccess)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxVectorAddress.sizeOfAccess));
        // R3 = BufferEntry.epaxVectorAddress.sizeOfAccess
        //   add R3, R3, R2
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint64_t));

        // numElements
        //    R3 already at BufferEntry.epaxVectorAddress.sizeOfAccess
        //    We can save an instruction by adding the difference between the
        //    offsets of numElements and sizeOfAccess
        //    R3 <-- BufferEntry.epaxVectorAddress.numElements (R3 + diffOffset)
        //    R1 <-- numElements
        //    Store R1 at R3
        int64_t diffOffset = offsetof(BufferEntry,
          epaxVectorAddress.numElements) - offsetof(BufferEntry,
          epaxVectorAddress.sizeOfAccess);
        // R3 <-- BufferEntry.epaxVectorAddress.numElements (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- numElements
        pt->addMoveValueIntoRegCommand(reg1, numElements, sizeof(uint16_t));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint16_t));
       
        // predicate register 
        //    R3 already at BufferEntry.epaxVectorAddress.numElements
        //    We can save an instruction by adding the difference between the
        //    offsets of predReg and numElements
        //    R3 <-- BufferEntry.epaxVectorAddress.predReg (R3 + diffOffset)
        //    PN <-- fill with true (set PN to whatever)
        //    Store PN at R3
        diffOffset = offsetof(BufferEntry, epaxVectorAddress.predReg) -
          offsetof(BufferEntry, epaxVectorAddress.numElements);
        // R3 <-- BufferEntry.epaxVectorAddress.predReg (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // PN <-- fill with 1s
        //    ptrue pN.B ALL  (use B to cover all cases)
        pt->addPtrueCommand(sizeof(uint8_t), GET_P_REG_NUM(sPredReg));
        // Store PN at R3
        pt->addStorePredicateRegAtRegCommand(sPredReg, reg3);

    }

    // Fill buffer entry for contiguous memory accesses, or memory
    // instructions that look like:
    //    ld1d z0.d, p0/z, [x0, #imm, MUL VL]
    //    ld1d z0.d, p0/z, [x0, x1, LSL #3]
    // These are contiguous memory accesses, so we fill out the
    // EPAXVectorAddress entry
    void FillBufferEntrySnippet::setAddressInfoForContiguousSVE(
      InstrumentationPoint* pt) {
        // Notes: Each address has the following:
        //    * esize (or element size) is the number of bits for each element
        //        in the destination/source. (i.e. not the memory operand). 
        //        For example, we could load 8-bit elements into 64-bit 
        //        elements (data type conversion). In this case, esize is 64
        //    * msize (or memory size) is the number of bits for each element
        //        being loaded from/stored to memory. (i.e. the memory operand).
        //        For example, we could load 8-bit elements into 64-bit
        //        elements (data type conversion). In this case, msize is 8

        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Contiguous SVE addressing "
          "modes should have a base register.");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        uint64_t elementSize = (memInsn->isLoad() ?
          memInsn->getResultElementSize() : memInsn->getInputElementSize());
        uint64_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = (memInsn->isLoad() ?
          memInsn->getResultNumberOfElements(vectorLength) :
          memInsn->getInputNumberOfElements(vectorLength));

        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should always be X "
          "registers or sp.");

        // Fill the entry type with EPAX_VECTOR_ENTRY
        setBufferEntryValue(pt, EPAX_VECTOR_ENTRY, offsetof(BufferEntry, type),
          sizeof(EntryType));

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2

        // Set the address based on the addressing mode
        if (memInsn->getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Imm)
            setAddressInfoForSVEScalarPlusImm(pt);
        else
            setAddressInfoForSVEScalarPlusScalar(pt);

        // Size of Access (in bits) = memSize * #elems
        //    R1 <-- sizeOfAccess
        //    R3 <-- offsetof(BufferEntry, epaxVectorAddress.sizeOfAccess)
        //    R3 <-- BufferEntry.epaxVectorAddress.sizeOfAccess (R3 + R2)
        //    Store R1 at R3
        uint64_t sizeOfAccess = memSize * numElements;
        // R1 = sizeOfAccess
        pt->addMoveValueIntoRegCommand(reg1, sizeOfAccess, sizeof(uint64_t));
        // R3 = offsetof(BufferEntry, epaxVectorAddress.sizeOfAccess)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxVectorAddress.sizeOfAccess));
        // R3 = BufferEntry.epaxVectorAddress.sizeOfAccess
        //   add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint64_t));

        // numElements
        //    R3 already at BufferEntry.epaxVectorAddress.sizeOfAccess
        //    We can save an instruction by adding the difference between the
        //    offsets of numElements and sizeOfAccess
        //    R3 <-- BufferEntry.epaxVectorAddress.numElements (R3 + diffOffset)
        //    R1 <-- numElements
        //    Store R1 at R3
        int64_t diffOffset = offsetof(BufferEntry,
          epaxVectorAddress.numElements) - offsetof(BufferEntry,
          epaxVectorAddress.sizeOfAccess);
        // R3 <-- BufferEntry.epaxVectorAddress.numElements (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- numElements
        pt->addMoveValueIntoRegCommand(reg1, numElements, sizeof(uint16_t));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint16_t));
       
        // predicate register 
        //    R3 already at BufferEntry.epaxVectorAddress.numElements
        //    We can save an instruction by adding the difference between the
        //    offsets of predReg and numElements
        //    R3 <-- BufferEntry.epaxVectorAddress.predReg (R3 + diffOffset)
        //    if has a predicate register:
        //        PN <-- restore pN from stack with R1 as temp reg
        //    else
        //        PN <-- fill with true (set PN to whatever)
        //    Store PN at R3
        diffOffset = offsetof(BufferEntry, epaxVectorAddress.predReg) -
          offsetof(BufferEntry, epaxVectorAddress.numElements);
        // R3 <-- BufferEntry.epaxVectorAddress.predReg (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        EPAXRegister predReg = memInsn->getPredicateRegister();
        if (IS_VALID_REG(predReg)) {
            // PN <-- restore pN from stack with R1 as temp reg
            pt->addRestorePredicateFromStackCommand(GET_P_REG_NUM(predReg),
              reg1);
        } else {
            // PN <-- fill with 1s
            predReg = sPredReg; // use scratch predicate register
            //    ptrue pN.B ALL  (use B to cover all cases)
            pt->addPtrueCommand(sizeof(uint8_t), GET_P_REG_NUM(predReg));
        }
        // Store PN at R3
        pt->addStorePredicateRegAtRegCommand(predReg, reg3);
    }

    // Fill buffer entry for scatter/gather memory accesses, or memory
    // instructions that look like:
    //    ld1d z0.d, p0/z, [x0, z1.d, <mod>]
    //    ld1d z0.d, p0/z, [z1.d{, #imm}]
    // These are indirect memory accesses, so we fill out the
    // EPAXIndirectAddress entry
    void FillBufferEntrySnippet::setAddressInfoForIndirectSVE(
      InstrumentationPoint* pt) {
        // Notes: Each address has the following:
        //    * esize (or element size) is the number of bits for each element
        //        in the destination/source. (i.e. not the memory operand). 
        //        For example, we could load 8-bit elements into 64-bit 
        //        elements (data type conversion). In this case, esize is 64
        //    * msize (or memory size) is the number of bits for each element
        //        being loaded from/stored to memory. (i.e. the memory operand).
        //        For example, we could load 8-bit elements into 64-bit
        //        elements (data type conversion). In this case, msize is 8

        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Contiguous SVE addressing "
          "modes should have a base register.");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        EPAXRegister ZRegToPass = EPAXRegister_INVALID;
        uint64_t elementSize = (memInsn->isLoad() ?
          memInsn->getResultElementSize() : memInsn->getInputElementSize());
        uint64_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = (memInsn->isLoad() ?
          memInsn->getResultNumberOfElements(vectorLength) :
          memInsn->getInputNumberOfElements(vectorLength));

        EPAXAssert(IS_X_OR_SP_REG(baseReg) || IS_Z_REG(baseReg), "Base "
          "registers should be an X or Z register or sp.");

        // Fill out the entry type
        setBufferEntryValue(pt, EPAX_INDIRECT_ENTRY, offsetof(BufferEntry,
          type), sizeof(EntryType));

        // Set some default variables for filling out the buffer entry
        // doesExtension: 0 if not, 1 if yes
        // signedExtension: 0 if not, 1 if yes (only if doesExtension is
        //  true)
        uint8_t doesExtension = 0;
        uint8_t signedExtension = 0;
        uint8_t shiftAmount = 0;
        // This will return 0 if there is no displacement
        int64_t immediate = memInsn->getMemOperandDisplacement();

        // Next, set the base address. First, set
        //    R3 = BufferEntry.epaxIndirectAddress.baseAddress
        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // R3 = offsetof(BufferEntry, epaxIndirectAddress.baseAddress)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxIndirectAddress.baseAddress));
        // R3 = BufferEntry.epaxIndirectAddress.baseAddress
        //   add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Next, set the base address and reset the default variables (e.g. 
        // shiftAmount) based on the type of indirect access
        // if (memInsn is scalar plus vector) 
        if (memInsn->getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Vector) {
            // Reset doesExtension, signedExtension, and shiftAmount
            if (memInsn->doesMemOperandExtend()) {
                doesExtension = 1;
                if (memInsn->isMemOperandSignedExtend())
                    signedExtension = 1;
            }
            shiftAmount = memInsn->getMemOperandShiftAmnt();

            EPAXRegister indexReg = memInsn->getMemIndexRegister();
            // Double-check that the index register is a Z register
            EPAXAssert(IS_Z_REG(indexReg), "Found an instruction with the SVE "
              "Scalar plus Vector addressing mode, but did not find a Z "
              "register for the index.");

            // The Z register that we will pass in the buffer entry is the
            // index register
            ZRegToPass = indexReg;

            // Set the baseAddress to the value in the base register
            //    Store baseReg at R3
            //  If base register is one of our temporary regs, then the register
            //  must be restored. Restore it into R1 and reset baseReg
            if (isScratchReg(baseReg)) {
                pt->restoreFromStack(reg1, baseReg);
                baseReg = reg1;
            }
            // Store baseReg at R3
            pt->addStoreRegAtRegCommand(baseReg, reg3);
        } else {
            EPAXWarn("Memory Instruction at 0x" << std::hex << memInsn->
              getMemoryAddress() << " uses the untested SVE addressing mode "
              "vector plus immediate. Instrumentation could be incorrect.");

            // Double-check that the base register is a Z register
            EPAXAssert(IS_Z_REG(baseReg), "Found an instruction with the SVE "
              "Vector plus Immediate addressing mode, but did not find a Z "
              "register for the base.");
            // The Z register that we will pass in the buffer entry is the
            // base register
            ZRegToPass = baseReg;

            // Set the base address to 0!
            // R1 <-- 0 (no base address)
            pt->addMoveValueIntoRegCommand(reg1, 0);
            // Store R1 at R3
            pt->addStoreRegAtRegCommand(reg1, reg3);
        }

        // doesExtension
        //    R3 already at BufferEntry.epaxIndirectAddress.baseAddress
        //    We can save an instruction by adding the difference between the
        //    offsets of doesExtension and baseAddress
        //    R3 <-- BufferEntry.epaxIndirectAddress.doesExtension 
        //        (R3 + diffOffset)
        //    R1 <-- 0 or 1
        //    Store R1 at R3
        int64_t diffOffset = offsetof(BufferEntry,
          epaxIndirectAddress.doesExtension) - offsetof(BufferEntry,
          epaxIndirectAddress.baseAddress);
        // R3 <-- BufferEntry.epaxIndirectAddress.doesExtension 
        //    (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- doesExtension
        pt->addMoveValueIntoRegCommand(reg1, doesExtension, sizeof(bool));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(bool));

        // signedExtend
        //    R3 already at BufferEntry.epaxIndirectAddress.doesExtension
        //    We can save an instruction by adding the difference between the
        //    offsets of signedExtend and doesExtension
        //    R3 <-- BufferEntry.epaxIndirectAddress.signedExtend
        //        (R3 + diffOffset)
        //    R1 <-- 0 or 1
        //    Store R1 at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.signedExtend) -
          offsetof(BufferEntry, epaxIndirectAddress.doesExtension);
        // R3 <-- BufferEntry.epaxIndirectAddress.signedExtend
        //    (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- signedExtension
        pt->addMoveValueIntoRegCommand(reg1, signedExtension, sizeof(bool));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(bool));

        // shiftAmount
        //    R3 already at BufferEntry.epaxIndirectAddress.signedExtend
        //    We can save an instruction by adding the difference between the
        //    offsets of shiftAmount and signedExtend
        //    R3 <-- BufferEntry.epaxIndirectAddress.shiftAmount 
        //        (R3 + diffOffset)
        //    R1 <-- shiftAmount
        //    Store R1 at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.shiftAmount) -
          offsetof(BufferEntry, epaxIndirectAddress.signedExtend);
        // R3 <-- BufferEntry.epaxIndirectAddress.shiftAmount 
        //    (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- shiftAmount
        pt->addMoveValueIntoRegCommand(reg1, shiftAmount, sizeof(uint8_t));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint8_t));

        // immediate
        //    R3 already at BufferEntry.epaxIndirectAddress.shiftAmount
        //    We can save an instruction by adding the difference between the
        //    offsets of immediate and shiftAmount
        //    R3 <-- BufferEntry.epaxIndirectAddress.immediate (R3 + diffOffset)
        //    R1 <-- 0  // No immediates for scalar + vector
        //    Store R1 at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.immediate) -
          offsetof(BufferEntry, epaxIndirectAddress.shiftAmount);
        // R3 <-- BufferEntry.epaxIndirectAddress.immediate (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- immediate
        pt->addMoveValueIntoRegCommand(reg1, immediate, sizeof(uint64_t));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint64_t));

        // numElements
        //    R3 already at BufferEntry.epaxIndirectAddress.immediate
        //    We can save an instruction by adding the difference between the
        //    offsets of numElements and immediate
        //    R3 <-- BufferEntry.epaxIndirectAddress.numElements
        //        (R3 + diffOffset)
        //    R1 <-- numElements
        //    Store R1 at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.numElements) -
          offsetof(BufferEntry, epaxIndirectAddress.immediate);
        // R3 <-- BufferEntry.epaxVectorAddress.numElements (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // R1 <-- numElements
        pt->addMoveValueIntoRegCommand(reg1, numElements, sizeof(uint16_t));
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3, sizeof(uint16_t));

        // predicate register 
        //    R3 already at BufferEntry.epaxIndirectAddress.numElements
        //    We can save an instruction by adding the difference between the
        //    offsets of predReg and numElements
        //    R3 <-- BufferEntry.epaxIndirectAddress.predReg (R3 + diffOffset)
        //    if has a predicate register:
        //        PN <-- restore pN from stack with R1 as temp reg
        //    else
        //        PN <-- fill with true (set PN to whatever)
        //    Store PN at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.predReg) -
          offsetof(BufferEntry, epaxIndirectAddress.numElements);
        // R3 <-- BufferEntry.epaxIndirectAddress.predReg (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        EPAXRegister predReg = memInsn->getPredicateRegister();
        if (IS_VALID_REG(predReg)) {
            // PN <-- restore pN from stack with R1 as temp reg
            pt->addRestorePredicateFromStackCommand(GET_P_REG_NUM(predReg),
              reg1);
        } else {
            // PN <-- fill with 1s
            predReg = sPredReg; // use scratch predicate register
            //    ptrue pN.B ALL (use B to cover all cases)
            pt->addPtrueCommand(sizeof(uint8_t), GET_P_REG_NUM(predReg));
        }
        // Store PN at R3
        pt->addStorePredicateRegAtRegCommand(predReg, reg3);

        // baseVector
        //    R3 already at BufferEntry.epaxIndirectAddress.predReg
        //    We can save an instruction by adding the difference between the
        //    offsets of baseVector and predReg
        //    R3 <-- BufferEntry.epaxIndirectAddress.baseVector
        //          (R3 + diffOffset)
        //    ZN <-- restore zN from stack with R1 as temp reg
        //    Store ZN at R3
        EPAXAssert(IS_VALID_REG(ZRegToPass), "We should have a valid Z "
          "register (either the index or the base) by the time we are trying "
          "to write it.");
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.baseVector) -
          offsetof(BufferEntry, epaxIndirectAddress.predReg);
        // R3 <-- BufferEntry.epaxIndirectAddress.baseVector (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // ZN <-- restore zN from stack with R1 as temp reg
        pt->addRestoreZRegFromStackCommand(GET_Z_REG_NUM(ZRegToPass), reg1);
        // Store ZN at R3
        pt->addStoreZRegAtRegCommand(ZRegToPass, reg3);
    }

    // Fill the memAddress for scalar + immediate memory accesses, or memory
    // instructions that look like:
    //    ld1d z0.d, p0/z, [x0, #imm, MUL VL]
    void FillBufferEntrySnippet::setAddressInfoForSVEScalarPlusImm(
      InstrumentationPoint* pt) {
        // Need to calculate the first address accessed
        // addr = base + (offset * #elems)* mbytes
        //    where base = x0   (in example)
        //          offset = imm
        //          #elems = VL / esize = VL / 64
        //          mbytes = msize / 8 = 64 / 8

        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Scalar + imm addressing "
          "modes should have a base register.");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        // Returns imm, not imm * mbytes
        uint64_t offset = memInsn->getMemOperandDisplacement();
        uint64_t elementSize = (memInsn->isLoad() ?
          memInsn->getResultElementSize() : memInsn->getInputElementSize());
        uint64_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = (memInsn->isLoad() ?
          memInsn->getResultNumberOfElements(vectorLength) :
          memInsn->getInputNumberOfElements(vectorLength));
        uint64_t mBytes = memSize / 8;

        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should be an X "
          " register or sp.");

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // Calculate the first address accessed and load it into
        // epaxVectorAddress.memAddress
        //    R1 <-- baseReg + immediate
        //    R3 <-- offsetof(BufferEntry, epaxVectorAddress.memAddress)
        //    R3 <-- BufferEntry.epaxVectorAddress.memAddress (R3 + R2)
        //    Store R1 at R3
        //
        //  If base register is one of our temporary regs, then the register
        //  must be restored. Restore it into R1 and reset baseReg
        if (isScratchReg(baseReg)) {
            pt->restoreFromStack(reg1, baseReg);
            baseReg = reg1;
        }
        // R1 <-- baseReg + immediate (using R3 as temp reg)
        uint64_t immediate = offset * numElements * mBytes;
        pt->addAddRegImmCommand(reg1, baseReg, reg3, immediate);
        // R3 = offsetof(BufferEntry, epaxVectorAddress.memAddress)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxVectorAddress.memAddress));
        // R3 = BufferEntry.epaxVectorAddress.memAddress
        //   add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

    // Fill memAddress for scalar + scalar memory accesses, or memory
    // instructions that look like:
    //    ld1d z0.d, p0/z, [x0, x1, LSL #3]
    void FillBufferEntrySnippet::setAddressInfoForSVEScalarPlusScalar(
      InstrumentationPoint* pt) {
        // addr = base + offset * mbytes
        //    where base = x0   (in example)
        //          offset = x1  (in example)
        //          #elems = VL / esize = VL / 64
        //          mbytes = msize / 8 = 64 / 8

        DetailedInstruction* memInsn = pt->getInstrumentedInsn();
        // Just double-check that this memory instruction has a base register
        // and an index register
        EPAXAssert(memInsn->hasMemBaseRegister(), "Scalar + scalar addressing "
          "modes should have a base register.");
        EPAXAssert(memInsn->hasMemIndexRegister(), "Scalar + scalar addressing "
          "modes should have an index register.");
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        EPAXRegister indexReg = memInsn->getMemIndexRegister();
        uint64_t elementSize = (memInsn->isLoad() ?
          memInsn->getResultElementSize() : memInsn->getInputElementSize());
        uint64_t memSize = memInsn->getMemoryElementSize();

        uint64_t numElements = (memInsn->isLoad() ?
          memInsn->getResultNumberOfElements(vectorLength) :
          memInsn->getInputNumberOfElements(vectorLength));
        uint64_t mBytes = memSize / 8;

        EPAXAssert(IS_X_OR_SP_REG(baseReg), "Base registers should be an X "
          " register or sp.");
        EPAXAssert(IS_X_REG(indexReg), "Index registers should be an X "
          " register.");

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // Calculate the first address accessed and load it into
        // epaxVectorAddress.memAddress
        //    R1 <-- indexReg * mBytes
        //    R1 <-- baseReg + R1
        //    R3 <-- offsetof(BufferEntry, epaxVectorAddress.memAddress)
        //    R3 <-- buffer.BufferEntry.epaxVectorAddress.memAddress (R3 + R2)
        //    Store R1 at R3
        //
        //  If index register is one of our temporary regs, then the register
        //  needs to be restored. Restore it into R1 and reset index Reg
        if (isScratchReg(indexReg)) {
            pt->restoreFromStack(reg1, indexReg);
            indexReg = reg1;
        }
        // R1 <-- indexReg * mBytes
        //   R3 = mBytes
        //   mul R1, indexReg, R3
        pt->addMoveValueIntoRegCommand(reg3, mBytes);
        std::stringstream command;
        command.str("");
        command << "mul " << reg1Str << ", " << EPAXRegisterString[indexReg]
          << ", " << reg3Str;
        pt->addSimpleCommand(command.str());

        //  If base register is one of our temporary regs, then the register
        //  must be restored. Restore it into R3 and reset baseReg
        if (isScratchReg(baseReg)) {
            pt->restoreFromStack(reg3, baseReg);
            baseReg = reg3;
        }
        // R1 <-- baseReg + R1
        //   add R1, baseReg, R1
        command.str("");
        command << "add " << reg1Str << ", " << EPAXRegisterString[baseReg]
          << ", " << reg1Str;
        pt->addSimpleCommand(command.str());

        // R3 = offsetof(BufferEntry, epaxVectorAddress.memAddress)
        pt->addMoveValueIntoRegCommand(reg3, offsetof(BufferEntry,
          epaxVectorAddress.memAddress));
        // R3 = BufferEntry.epaxVectorAddress.memAddress
        //   add R3, R3, R2
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());
        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
    }

#endif // HAVE_EPA_INST_LIBS

    InitializeFieldWithIntSnippet::InitializeFieldWithIntSnippet(
      InstrumentationVariable *destVar, int64_t destOffset, int64_t val,
      int64_t size) : InitializeFieldSnippet(destVar, destOffset),
      srcVal(val) {
        // For size <= 0, use var's element size
        if (size <= 0) {
            intSize = destVar->getElementSize();
        }
        else
            intSize = size;
    }

    void InitializeFieldWithIntSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initializing a variable:
         *    x1 <-- initial value
         *    x2 <-- address of var
         *    store x1 at x2 (var + offset)
         *    dest var now holds an int
         */

        std::string x1Reg = "x1";
        std::string strString = "str";
        switch (intSize) {
            case 8:
                break;
            case 4:
                x1Reg = "w1";
                break;
            case 1:
                x1Reg = "w1";
                strString = "strb";
                break;
            default:
                EPAXAssert(false, "Unsure how to initialize element size "
                  << intSize << " for var " << destVar->getName());
        }
       
        // First create string to store initial value
        // mov x1, initValue
        std::stringstream initStream;
        if (srcVal <= 0xffff) {
            initStream << "mov " << x1Reg << ", " << srcVal;
            pt->addSimpleCommand(initStream.str());
        } else if (srcVal <= 0xffffffff) {
            // FIXME
            // Use MoveValueIntoRegCommand so that we can use ADRP
            uint16_t top = srcVal >> 16;
            uint16_t bottom = srcVal & 0xffff;
            initStream << "movz " << x1Reg << ", #0x" << std::hex << top
              << ", LSL #16";
            pt->addSimpleCommand(initStream.str());
            initStream.str("");
            initStream << "movk " << x1Reg << ", #0x" << std::hex << bottom;
            pt->addSimpleCommand(initStream.str());
        } else {
            EPAXAssert(false, "Need to implement value 0x" << std::hex 
              << srcVal);
        }
        pt->addLoadAddrCommand(EPAXRegister_x2, destVar, destOffset);
        initStream.str("");
        initStream << strString << " " << x1Reg << ", [x2]";
        pt->addSimpleCommand(initStream.str());
    }

    void InitializeFieldWithFieldSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* srcVar[srcOffset] or srcVar.field or *((&srcVar)+srcOffset)
         * x2 <-- (&srcVar) + srcOffset 
         * load x2 into x1  // x1 now has underlying value
         * x2 <-- (&destVar) + destOffset
         * destVar[destOffset] = srcVar[srcOffset]
         * *((&destVar)+destOffset) = *((&srcVar)+srcOffset)
         * store x1 into x2
         * dest var now has the same underlying value as src var
         */

        pt->addLoadAddrCommand(EPAXRegister_x2, srcVar, srcOffset);
        pt->addSimpleCommand("ldr x1, [x2]"); 
        pt->addLoadAddrCommand(EPAXRegister_x2, destVar, destOffset);
        pt->addSimpleCommand("str x1, [x2]");
    }

    void InitializeFieldWithVariablePtrSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initializing a variable:
         *    x1 <-- (&srcVar) + 0
         *    x2 <-- (&destVar) + destOffset
         *    store x1 at x2 (var + offset)
         *    dest Var now holds a ptr to srcVar
         */

        pt->addLoadAddrCommand(EPAXRegister_x1, srcVar);
        pt->addLoadAddrCommand(EPAXRegister_x2, destVar, destOffset);
        pt->addSimpleCommand("str x1, [x2]");
    }

    void InitializeVariableWithFieldPtrSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initializing a variable:
         * x1 <-- (&srcVar) + srcOffset
         * x2 <-- (&destVar) + 0
         * store x1 at x2 (var + 0)
         * destVar now holds a ptr to srcVar + offset
         */

        pt->addLoadAddrCommand(EPAXRegister_x1, srcVar, srcOffset);
        pt->addLoadAddrCommand(EPAXRegister_x2, destVar);
        pt->addSimpleCommand("str x1, [x2]");
    }

    void InitializeFieldWithRegSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initialize a field
         * srcReg contains the value we want to store
         * destVar holds a pointer, so we need to dereference into x2
         * x2 <-- (*destVar) + destOffset
         * store srcReg at x2 (destVar + offset)
         * destVar now holds the value that was inside the source register
         */

        pt->addLoadAddrCommand(EPAXRegister_x1, destVar);
        pt->addSimpleCommand("ldr x2, [x1]");

        std::stringstream addOp;
        addOp << "add x2, x2, #" << destOffset;
        pt->addSimpleCommand(addOp.str());

        pt->addStoreRegAtRegCommand(srcReg, EPAXRegister_x2);
    }

    void StoreValAtPtrFieldSnippet::insertInstructions(InstrumentationPoint* pt) {
        // x1 <-- &destVar 
        // load x1 into x0 (ldr x0, [x1])
        // x1 <-- srcVal
        // store srcVal at x2+destOffset (str srcVal, [x0+destOffset])

        pt->addLoadAddrCommand(EPAXRegister_x1, destVar);
        pt->addSimpleCommand("ldr x0, [x1]");
        pt->addMoveValueIntoRegCommand(EPAXRegister_x1, srcVal);
        std::stringstream storeOp;
        storeOp << "str x1, [x0, #" << destOffset << "]";
        pt->addSimpleCommand(storeOp.str());
    }

    void InitializeVariableWithVariableOffsetPtrSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initialize a variable with the address of an element in an array
         * taking into account element size
         * x1 <-- (&srcVar)
         * x3 <-- (&srcOffset)
         * x2 <-- (*x3)
         * x0 <-- elemSize
         * x2 <-- x2 * x0
         * x1 <-- x1 + x2
         * x2 <-- (&destVar) + 0 
         * store x1 at x2
         * destVar now holds a ptr to srcVar + (*offset)*elemSize
         */
        pt->addLoadAddrCommand(EPAXRegister_x1, src);
        pt->addLoadAddrCommand(EPAXRegister_x3, srcOffset);
        pt->addSimpleCommand("ldr x2, [x3]");
        std::stringstream movOp;
        // TODO size checking
        movOp << "mov x0, #" << elemSize;
        pt->addSimpleCommand(movOp.str());
        pt->addSimpleCommand("mul x2, x2, x0");
        pt->addSimpleCommand("add x1, x1, x2");
        pt->addLoadAddrCommand(EPAXRegister_x2, destVar);
        pt->addSimpleCommand("str x1, [x2]");
    }

    void NopSnippet::insertInstructions(InstrumentationPoint* pt) {
        pt->addSimpleCommand("nop");
    }

    void OpenFileSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Opening a file with "openat()":
         *    x0 <-- AT_FDCWD (-100) (relative to current working dir)
         *    x1 <-- address of file name
         *    x2 <-- flags (577 = O_CREAT | O_WRONLY | O_TRUNC)
         *    x3 <-- mode (0x1c0 = read/write/execute permissions for user)
         *    x8 <-- openat (56)
         *    svc (trigger trap)
         *    x0 --> will contain file descriptor
         *    x1 <-- address of file descriptor variable
         *    store x0 at x1 (fileDescVar)
         */

        pt->addSimpleCommand("mov x0, #-100");
        pt->addLoadAddrCommand(EPAXRegister_x1, fileName);
        pt->addSimpleCommand("mov x2, #577");
        pt->addSimpleCommand("mov x3, #0x1c0");
        pt->addSimpleCommand("mov x8, #56");
        pt->addSimpleCommand("svc #0");
        pt->addLoadAddrCommand(EPAXRegister_x1, fileDescriptor);
        pt->addSimpleCommand("str x0, [x1]");
    }

    void OpenFileForMPISnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Opening a file with "openat()" and modifying file name to be 
         * unique:
         *    x1 <-- address of file name
         *    x3 <-- address of rank #
         *    x4 <-- value of rank #
         *    x4 <-- x4 + 'a'
         *    x5 <-- value of file name?
         *    x5 <-- x5 + x4?
         *    store x5 at x1
         *
         *    Then open file as usual
         */
        std::stringstream loadStream, storeStream;
        loadStream << "ldr w5, [x1, #" << byteToOverwrite << "]";      
        storeStream << "str w5, [x1, #" << byteToOverwrite << "]";      
        
        pt->addLoadAddrCommand(EPAXRegister_x1, fileName);
        pt->addLoadAddrCommand(EPAXRegister_x3, rank);
        pt->addSimpleCommand("ldr w4, [x3]");
        pt->addSimpleCommand(loadStream.str());
        pt->addSimpleCommand("add x5, x5, x4");
        pt->addSimpleCommand(storeStream.str());

        OpenFileSnippet::insertInstructions(pt);
    }

    void PrintVariableSnippet::insertInstructions(InstrumentationPoint* pt) {
        EPAXAssert(IS_VALID_PTR(printFunction), "Print function not defined.");

        // First, create the string to branch to printf
        std::stringstream branchStream;
        branchStream << "bl " << printFunction->getMemoryAddress();

        if (printFunction->isName("printf")) {
            /* Printing a variable:
             *    x2 <-- address of variable
             *    x1 <-- value at x2 (variable)
             *    x0 <-- address of format string
             *    b printf
             */
            if (isString) {
                /* Printing a string:
                 *    x1 <-- address of string variable
                 */
                pt->addLoadAddrCommand(EPAXRegister_x1, varToPrint);
            } else {
                pt->addLoadAddrCommand(EPAXRegister_x2, varToPrint);
                pt->addSimpleCommand("ldr x1, [x2]");
            }
            pt->addLoadAddrCommand(EPAXRegister_x0, formatString);
            pt->addSimpleCommand(branchStream.str());
        } else {
            /* Printing a variable:
             *    x3 <-- address of variable
             *    x2 <-- value at x2 (variable)
             *    x1 <-- address of format string
             *    b print function
             */
            if (isString) {
                /* Printing a string:
                 *    x2 <-- address of string variable
                 */
                pt->addLoadAddrCommand(EPAXRegister_x2, varToPrint);
            } else {
                pt->addLoadAddrCommand(EPAXRegister_x3, varToPrint);
                pt->addSimpleCommand("ldr x2, [x3]");
            }
            pt->addLoadAddrCommand(EPAXRegister_x1, formatString);
            pt->addSimpleCommand(branchStream.str());
        }
    }

    void RetSnippet::insertInstructions(InstrumentationPoint* pt) {
        pt->setToInline();
        pt->setInlineLength(1);
        pt->addSimpleCommand("ret");
    }

    void StateSquasherSnippet::insertInstructions(InstrumentationPoint* pt) {
        std::stringstream sstream;

        // Zero out all registers
        for (uint32_t regNum = 0; regNum <= 30; regNum++) {
          sstream.str("");
          sstream << "mov x" << regNum << ", 0" << ENDL;
          pt->addSimpleCommand(sstream.str());
//          sstream.str("");
//          sstream << "fmov d" << regNum << ", 0.0" << ENDL;
//          pt->addSimpleCommand(sstream.str());
        }
        // Zero out flags
        pt->addSimpleCommand("msr nzcv, x0");
    }

    void SubIntFromVarSnippet::insertInstructions(InstrumentationPoint* pt) {
        EPAXAssert(variableOffset % 8 == 0, "Offset must be multiple of 8");
        /* Incrementing a counter:
         *    x2 <-- address of variable
         *    x1 <-- value at x2 (variable)
         *    x1 <-- subtract by amountToSubtract
         *    store x1 at x2 (variable)
         */
        pt->setToInline();
        // See if we have any dead registers. If not, store 2
        std::queue<EPAXRegister> deadRegs;
        pt->getDeadGPRs(deadRegs, 2);

        bool saveRegs = false;
        EPAXRegister reg1 = EPAXRegister_x1;
        EPAXRegister reg2 = EPAXRegister_x2;
        if (deadRegs.size() < 2) {
            saveRegs = true;
            pt->setInlineLength(7);
        } else {
            reg1 = deadRegs.front();
            deadRegs.pop();
            reg2 = deadRegs.front();
            pt->setInlineLength(5);
        }

        if (saveRegs)
            pt->addSimpleCommand("stp x1, x2, [sp, #-16]!");
        pt->addLoadAddrCommand(reg2, variable, variableOffset);
        std::stringstream commandStream;
        commandStream.str("");
        commandStream << "ldr " << EPAXRegisterString[reg1] << ", ["
          << EPAXRegisterString[reg2] << "]";
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "sub " << EPAXRegisterString[reg1] << ", "
          << EPAXRegisterString[reg1] << ", " << std::dec << amountToSubtract;
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "str " << EPAXRegisterString[reg1] << ", ["
          << EPAXRegisterString[reg2] << "]";
        pt->addSimpleCommand(commandStream.str());
        if (saveRegs)
            pt->addSimpleCommand("ldp x1, x2, [sp], #16");
    }

    void ThreadSafeSubIntFromVarSnippet::insertInstructions(
      InstrumentationPoint* pt){
        EPAXAssert(variableOffset % 8 == 0, "Offset must be multiple of 8");
        /* Incrementing a counter:
         *    x1 <-- thread id
         *    x1 <-- hash (thread id)
         *    x1 <-- hash * sizeof(ThreadData)  (16)
         *    x1 <-- x1 + 8 (x1 is now index into threadDataTable + 8 (data))
         *    x2 <-- address of ThreadData Table
         *    x2 <-- address of ThreadData[hash].data
         *    x1 <-- value at x2 (counts)
         *    x2 <-- address of counts[variableOffset]
         *    x1 <-- value at x2
         *    x1 <-- subtract by amountToSubtract
         *    store x1 at x2 (counts[variableOffset])
         */
        pt->setToInline();
        pt->setInlineLength(18);
        // save x1 and x2
        pt->addSimpleCommand("stp x1, x2, [sp, #-16]!");
        // x1 <-- thread ID
        pt->addSimpleCommand("mrs x1, tpidr_el0");
        pt->addSimpleCommand("sub x1, x1, #0x700");
        // x1 <-- hash(threadID)
        pt->addSimpleCommand("lsr x1, x1, #0x10");
        pt->addSimpleCommand("and x1, x1, #0x3ffff");
        // x1 <-- x1 * sizeof(ThreadData)
        pt->addSimpleCommand("lsl x1, x1, #0x4");
        // x1 <-- x1 + 8
        pt->addSimpleCommand("add x1, x1, #0x8");
        // x2 <-- address of ThreadData (stored in variable)
        pt->addLoadAddrCommand(EPAXRegister_x2, variable, 0);
        // x2 <-- address of ThreadData[hash].data
        pt->addSimpleCommand("add x2, x2, x1");
        pt->addSimpleCommand("ldr x1, [x2]");
        // x2 <-- address of counts[variableOffset]
        pt->addAddRegImmCommand(EPAXRegister_x2, EPAXRegister_x1,
          EPAXRegister_x2, variableOffset);
        pt->addSimpleCommand("ldr x1, [x2]");
        std::stringstream commandStream;
        commandStream.str("");
        commandStream << "sub x1, x1, " << std::dec << amountToSubtract;
        pt->addSimpleCommand(commandStream.str());
        pt->addSimpleCommand("str x1, [x2]");
        // restore x1 and x2
        pt->addSimpleCommand("ldp x1, x2, [sp], #16");
    }

    void StoreMPICommWorldSnippet::insertInstructions(InstrumentationPoint* pt)
    {
        /* Storing the commworld address (should be where x1 was saved to stack)
         *    x2 <-- sp + 512
         *    x0, x1 <-- ldp at x2 
         *    x1 <-- address of MPI_COMM_WORLD
         *    store x0 at x1
         */
        pt->addSimpleCommand("add x2, sp, #512");
        pt->addSimpleCommand("ldp x0, x1, [x2]");
        pt->addLoadAddrCommand(EPAXRegister_x1, commWorldVariable);
        pt->addSimpleCommand("str x0, [x1]");
    }

    void AssemblyTimerSnippet::insertInstructions(InstrumentationPoint* pt) { 
        /* Call "clock_gettime()" and store the value in a timespec variable
         *    x1 <-- address of timespec variable (timerVar)
         *    x0 <-- pass CLOCK_REALTIME (0)
         *    x8 <-- clock_gettime() (113)
         *    svc (trigger trap)
         *    Done! clock_gettime stores the variable for us
         */
  
        pt->addLoadAddrCommand(EPAXRegister_x1, timeVariable);
        pt->addSimpleCommand("mov x0, #0");
        pt->addSimpleCommand("mov x8, #113");
        pt->addSimpleCommand("svc #0");
    }

    void TimespecDifferenceSnippet::insertInstructions(InstrumentationPoint* 
      pt) { 
        /* Calculate the difference between two timespecs and accumulate
         * the time. To do this, get the difference between the nsecs and 
         * covert it to seconds. They get the difference between the secs
         * and add this to the converted nsec difference. Add to the diff.
         *    x0 <-- address of the start variable (startVar)
         *    x9 <-- get start.tv_nsecs
         *    x0 <-- address of the end variable (endVar)
         *    x10 <-- get end.tv_nsecs
         *    x9 <-- x10 - x9
         *    d9 <-- convert x9 to floating point
         *    x1 <-- 1 billion
         *    d1 <-- convert x1 to floating point
         *    d9 <-- d9 / d1
         *    
         *    x0 <-- address of the start variable (startVar)
         *    x10 <-- get start.tv_secs
         *    x0 <-- address of the end variable (endVar)
         *    x11 <-- get end.tv_secs
         *    x10 <-- x11 - x10
         *    d10 <-- convert x10 to floating point
         *
         *    d9 <-- d9 + d10
         *    x0 <-- address of the diff variable (diffVar)
         *    d10 <-- value of diffVar
         *    d9 <-- d9 + d10
         *    store d9 in at x0 (diffVar)
         */
        pt->addLoadAddrCommand(EPAXRegister_x0, startTimeVariable);
        pt->addSimpleCommand("ldr x9, [x0,#8]");
        pt->addLoadAddrCommand(EPAXRegister_x0, endTimeVariable);
        pt->addSimpleCommand("ldr x10, [x0,#8]");
        pt->addSimpleCommand("sub x9, x10, x9");
        pt->addSimpleCommand("scvtf d9, x9");
        // Split 1 billion in half because the immediate is too big
        pt->addSimpleCommand("mov x0, #0x3b9a0000");
        pt->addSimpleCommand("mov x1, #0x0000ca00");
        pt->addSimpleCommand("add x1, x1, x0");
        pt->addSimpleCommand("scvtf d1, x1");
        pt->addSimpleCommand("fdiv d9, d9, d1");

        pt->addLoadAddrCommand(EPAXRegister_x0, startTimeVariable);
        pt->addSimpleCommand("ldr x10, [x0]");
        pt->addLoadAddrCommand(EPAXRegister_x0, endTimeVariable);
        pt->addSimpleCommand("ldr x11, [x0]");
        pt->addSimpleCommand("sub x10, x11, x10");
        pt->addSimpleCommand("scvtf d10, x10");
  
        pt->addSimpleCommand("fadd d9, d9, d10");
        pt->addLoadAddrCommand(EPAXRegister_x0, timeDifferenceVariable, 
          timeDifferenceOffset);
        pt->addSimpleCommand("ldr d10, [x0]");
        pt->addSimpleCommand("fadd d9, d9, d10");
        pt->addSimpleCommand("str d9, [x0]");
    }

    void WriteVariableToFileSnippet::insertInstructions(InstrumentationPoint* 
      pt) { 
        /* Writing a variable to a file with "write()":
         *    x1 <-- address of file descriptor variable
         *    x0 <-- value of x1 (fileDescriptor)
         *    x1 <-- address of variable to write
         *    x2 <-- number of bytes to write
         *    x8 <-- write (64)
         *    svc (trigger trap)
         */

        // First figure out how many bytes will be written
        std::stringstream numBytesStream;
        numBytesStream << "mov x2, " << varToWrite->getNumBytes();

        pt->addLoadAddrCommand(EPAXRegister_x1, fileDescriptor);
        pt->addSimpleCommand("ldr x0, [x1]");
        pt->addLoadAddrCommand(EPAXRegister_x1, varToWrite);
        pt->addSimpleCommand(numBytesStream.str());
        pt->addSimpleCommand("mov x8, #64");
        pt->addSimpleCommand("svc #0");
    }

    void CompareRegIntSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Compare Reg x1 to an int
         */
        std::stringstream compareStream;
        compareStream << "cmp x1, #" << theInt;
        pt->addSimpleCommand(compareStream.str());
    }

    void BranchLESnippet::insertInstructions(InstrumentationPoint* pt) {
        // Branch if the previous compare was a less than or equal
        // for arm, the branch instructions look like b.le 86b488 so unless we
        // know where we are currently in the code it will not be possible to
        // create the string. Since we have experience with manual encoding
        // instructions this wasn't to hard to implement
        //std::stringstream branchStream;
        //int32_t jumpSize = insnsToJump;
        //uint32_t opcodeBits = 0x54000000; // the stuff thats hard coded
        //uint32_t condCode = 0xD; //LE
        // TODO EEO imm19
        // get the lower 19 bits of jump size
        // and then move to the correct spot
        //uint32_t imm19low = (jumpSize &   0x7ffff) << 5; // lower 19
        // get the sign of insnToJump, should always be 0 for our current case
        // then move to the correct spot
        //uint32_t imm19high = (jumpSize & 0x80000000) >> 9;
        //uint32_t insn = opcodeBits | imm19high | imm19low | condCode;
        //branchStream << "0x" << std::hex << insn;

        //std::string bigEndianString = branchStream.str();
        //std::stringstream littleEndianStream;
        // flip the endianess eg 0xb4b3b2b1 >> 0xb1b2b3b4
        //littleEndianStream << "0x" << bigEndianString.substr(8,2) 
        //  << bigEndianString.substr(6,2) 
        //  << bigEndianString.substr(4,2) << bigEndianString.substr(2,2) << "\n";
        //std::string littleEndianString = littleEndianStream.str();

        //pt->addSimpleCommand(littleEndianStream.str());
        pt->addBranchCommand(PredCondition_LT, 11);
    }

    void StoreRegAtVarSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Value should be in x0 already. 
         * x0 <-- address of var
         * store x1 into x0
         */
        pt->addLoadAddrCommand(EPAXRegister_x0, destVar);
        pt->addSimpleCommand("str x1, [x0]");
    }

    void SimpleSnippet::insertInstructions(InstrumentationPoint* pt) {
        pt->addSimpleCommand(passThrough);
    }

}; // namespace EPAX
