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
#endif

namespace EPAX {

    const char* EPAXRegisterString[EPAXRegister_total] {
        "x0",
        "x1",
        "x2",
        "x3",
        "x4",
        "x5",
        "x6",
        "x7",
        "x8",
        "x9",
        "x10",
        "x11",
        "x12",
        "x13",
        "x14",
        "x15",
        "x16",
        "x17",
        "x18",
        "x19",
        "x20",
        "x21",
        "x22",
        "x23",
        "x24",
        "x25",
        "x26",
        "x27",
        "x28",
        "x29",
        "x30",
        "sp",
        "w0",
        "w1",
        "w2",
        "w3",
        "w4",
        "w5",
        "w6",
        "w7",
        "w8",
        "w9",
        "w10",
        "w11",
        "w12",
        "w13",
        "w14",
        "w15",
        "w16",
        "w17",
        "w18",
        "w19",
        "w20",
        "w21",
        "w22",
        "w23",
        "w24",
        "w25",
        "w26",
        "w27",
        "w28",
        "w29",
        "w30",
        "p0",
        "p1",
        "p2",
        "p3",
        "p4",
        "p5",
        "p6",
        "p7",
        "p8",
        "p9",
        "p10",
        "p11",
        "p12",
        "p13",
        "p14",
        "p15",
        "z0",
        "z1",
        "z2",
        "z3",
        "z4",
        "z5",
        "z6",
        "z7",
        "z8",
        "z9",
        "z10",
        "z11",
        "z12",
        "z13",
        "z14",
        "z15",
        "z16",
        "z17",
        "z18",
        "z19",
        "z20",
        "z21",
        "z22",
        "z23",
        "z24",
        "z25",
        "z26",
        "z27",
        "z28",
        "z29",
        "z30",
        "z31",
        "INVALID"
    };

    InstrumentationCommand::InstrumentationCommand(InstrumentationPoint* pt)
      : IndexBase(0),
        instPoint(pt),
        instructionsSubmitted(false)
    {
    }

    InstrumentationCommand::~InstrumentationCommand() {
    }
    


    SimpleInstrumentationCommand::SimpleInstrumentationCommand(
      InstrumentationPoint* pt, std::string insnAssembly)
      : InstrumentationCommand(pt),
        insnString(insnAssembly)
    {
    }

    void SimpleInstrumentationCommand::print() {
        EPAXOut("COMMAND: " << insnString);
    }

    uint64_t SimpleInstrumentationCommand::submitInstructions(
      uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;
        Instruction* insn = Instruction::createInstrumentationInstruction(
          nullptr, insnString, startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(insn);
        return (startAddr + insn->getNumBytes());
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
        Instruction* branchInsn = Instruction::createInstrumentationInstruction(
          nullptr, branchStr.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(branchInsn);
        return (startAddr + branchInsn->getNumBytes());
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
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;

        // To call the function, we need the stub address:
        uint64_t target = function->getStubAddress();
        EPAXAssert(target > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function)");
        
        // bl addr
        std::stringstream callStringStream;
        callStringStream << "bl " << HEX(target);
        Instruction* callInsn = Instruction::createInstrumentationInstruction(
          nullptr, callStringStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(callInsn);
        return (startAddr + callInsn->getNumBytes());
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
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;

        int64_t subImmediate = -1 * immediate;

        std::stringstream stream;
        Instruction* addInsn;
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
            Instruction* movInsn =
              Instruction::createInstrumentationInstruction(nullptr,
              stream.str(), startAddr, instPoint, instPoint->getBinary());
            instPoint->addInstrumentationInsn(movInsn);
            startAddr = startAddr + movInsn->getNumBytes();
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
        // add dst, src, tmp
        } else if (immediate < 0 && subImmediate <= 0xffff) {
            stream.str("");
            stream << "movz " << EPAXRegisterString[tempReg] << ", #"
              << HEX(immediate);
            Instruction* movInsn =
              Instruction::createInstrumentationInstruction(nullptr,
              stream.str(), startAddr, instPoint, instPoint->getBinary());
            instPoint->addInstrumentationInsn(movInsn);
            startAddr = startAddr + movInsn->getNumBytes();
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
            Instruction* adrpInsn = 
              Instruction::createInstrumentationInstruction(nullptr,
                stream.str(), startAddr, instPoint, instPoint->getBinary());
            instPoint->addInstrumentationInsn(adrpInsn);
            startAddr = startAddr + adrpInsn->getNumBytes();

            stream.str("");
            stream << "add " << EPAXRegisterString[tempReg] << ", "
              << EPAXRegisterString[tempReg] << ", #" << HEX(immOffset);
            Instruction* addInsn = 
              Instruction::createInstrumentationInstruction(nullptr,
              stream.str(), startAddr, instPoint, instPoint->getBinary());
            instPoint->addInstrumentationInsn(addInsn);
            startAddr = startAddr + addInsn->getNumBytes();

            stream.str("");
            stream << "add " << EPAXRegisterString[destinationReg] << ", "
              << EPAXRegisterString[sourceReg] << ", "
              << EPAXRegisterString[tempReg];
        }
        addInsn = Instruction::createInstrumentationInstruction(nullptr,
          stream.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);
        return (startAddr + addInsn->getNumBytes());
    }

    // TODO Fix this! adrp requires an X register. So, passed W regs must be
    // upgraded to x regs. Perhaps we need to verify that the value is
    // contained in valSize?
    MoveAddressIntoRegCommand::MoveAddressIntoRegCommand(InstrumentationPoint*
      pt, EPAXRegister reg, uint64_t val, uint64_t valSize) :
      InstrumentationCommand(pt), value(val), sizeOfValue(valSize) {
        // Set register based on size of value
        // First check to see what kind of register was passed
        bool isXReg = (reg <= EPAXRegister_x30 && reg >= EPAXRegister_x0);
        bool isWReg = (reg <= EPAXRegister_w30 && reg >= EPAXRegister_w0);
        EPAXAssert((isXReg || isWReg), "Passed an invalid register to "
          "MoveAddressIntoRegCommand. Must be a W or X register");
        int regNum = 0;
        // Figure out the register number
        if (isXReg)
          regNum = reg - EPAXRegister_x0;
        else
          regNum = reg - EPAXRegister_w0;

        EPAXAssert(sizeOfValue <= sizeof(uint64_t), "Cannot use "
          "MoveAddressIntoRegCommand to move an integer > 64-bits to a reg.");
        // For a value the fits into 32 bits, use 32-bit reg.
        if (sizeOfValue <= sizeof(uint32_t))
            loadRegister = (EPAXRegister) (EPAXRegister_w0 + regNum);
        // For anything bigger, use the 64-bit register. Error if the user
        // tried to use a W register for such a big value
        else {
            EPAXAssert(isXReg, "User passed a 32-bit register (W), but is "
              "requesting a 64-bit value. Pass a 64-bit register (X) instead.");
            loadRegister = (EPAXRegister) (EPAXRegister_x0 + regNum);
        }
    }

    uint64_t MoveAddressIntoRegCommand::getValue() {
        return value;
    }

    // TODO: Change based on sizeOfValue
    void MoveAddressIntoRegCommand::print() {
        EPAXOut("COMMAND: Move: 0x " << std::hex << value << " into " 
          << EPAXRegisterString[loadRegister]);
    }

    uint64_t MoveAddressIntoRegCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;

        // If the value is small enough, we can do a regular move
        if (valueIsSmall())
           return submitInstructionsForSmallValue(startAddr);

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
        Instruction* adrpInsn = Instruction::createInstrumentationInstruction(
          nullptr, stream.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(adrpInsn);
        startAddr = startAddr + adrpInsn->getNumBytes();

        // add reg, reg, offset (offset is < 4096)
        stream.str("");
        stream << "add " << loadReg << ", " << loadReg << ", "
          << DEC(varOffset);
        Instruction* addInsn = Instruction::createInstrumentationInstruction(
          nullptr, stream.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);

        return (startAddr + addInsn->getNumBytes());
    }

    uint64_t MoveAddressIntoRegCommand::submitInstructionsForSmallValue(
      uint64_t startAddr) {
        // TODO assert that value is small?
        // The register was set during construction
        // MOV R, #imm
        std::stringstream movStream;
        movStream.str("");
        movStream << "mov " << EPAXRegisterString[loadRegister] << ", "
          << HEX(value);
        Instruction* movInsn = Instruction::createInstrumentationInstruction(
          nullptr, movStream.str(), startAddr, instPoint,
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(movInsn);
        return (startAddr + movInsn->getNumBytes());
    }

    bool MoveAddressIntoRegCommand::valueIsSmall() {
        // The value needs to be at most 16 bits
        if (getValue() <= 0xffff)
            return true;
        return false;
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand( InstrumentationPoint* 
      pt, EPAXRegister reg, InstrumentationVariable* var, int64_t offset)
      : MoveAddressIntoRegCommand(pt, reg, 0), 
      loadOffset(offset), variable(var)
    {
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(InstrumentationPoint* 
      pt, EPAXRegister reg, std::string varName) 
      : MoveAddressIntoRegCommand(pt, reg, 0),
        loadOffset(0),
        variable(INVALID_PTR)
    {
        EPAXAssert(instPoint->getBinary()->isGlobalVariable(varName), "Trying "
          "to load an address from an undefined variable.");

        variable = instPoint->getBinary()->getGlobalVariable(varName);
    }

    uint64_t LoadAddressIntoRegCommand::getValue() {
        // To load this address, we need the variable address:
        uint64_t varAddress = variable->getStartAddr();
        EPAXAssert(varAddress > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function");
        varAddress += loadOffset;

        return varAddress;
    }

    void LoadAddressIntoRegCommand::print() {
        EPAXOut("COMMAND: Load address of " << variable->getName() 
          << " into " << EPAXRegisterString[loadRegister]);
    }

    RestoreFromStackCommand::RestoreFromStackCommand(InstrumentationPoint* 
      instPoint, EPAXRegister dRegEnum, EPAXRegister oRegEnum) 
      : InstrumentationCommand(instPoint), destRegEnum(dRegEnum), 
      origRegEnum(oRegEnum) {
        // If this the original reg is a W reg, then upgrade to X
        bool isXReg = (origRegEnum <= EPAXRegister_x30 && origRegEnum >=
          EPAXRegister_x0);
        bool isWReg = (origRegEnum <= EPAXRegister_w30 && origRegEnum >=
          EPAXRegister_w0);

        // If this is not an X or W reg, then we are trying to use the wrong
        // command. Error.
        EPAXAssert((isXReg || isWReg), "RestoreFromStackCommand is only "
          "for X or W registers. Try another command for other registers");

        // If this the original reg is a W reg, then upgrade to X
        if (isWReg) {
            int regNum = origRegEnum - EPAXRegister_w0;
            origRegEnum = (EPAXRegister)(EPAXRegister_x0 + regNum);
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
        EPAXAssert(offset>=0, "loading from SP here must have a non negative "
          "offset.");
        EPAXAssert(offset<=32760, "loading from SP here must have an offset of "
          "less than 32760.");
        EPAXAssert((offset%8)==0, "loading from SP here must have an offset "
          "evenly divisible by 8.");

        std::stringstream ldStrStr;
        ldStrStr << "ldr " << destRegStr << ", [SP, #" 
          << offset << "]";
        Instruction* ldInsn = Instruction::createInstrumentationInstruction(
          nullptr, ldStrStr.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(ldInsn);
        return startAddr + ldInsn->getNumBytes();
    }

    uint64_t RestoreFromStackCommand::movSPPlusOffsetInto(uint64_t startAddr,
      uint64_t offset) {
        EPAXAssert(offset>=0, "adding to sp here must have a non negative "
          "offset.");
        EPAXAssert((offset%8)==0, "adding to SP here must have an offset "
          "evenly divisible by 8.");
        std::stringstream addStrStr;
        addStrStr << "add " << destRegStr << ", SP, #" 
          << offset;
        Instruction* addInsn = Instruction::createInstrumentationInstruction(
          nullptr, addStrStr.str(), startAddr, instPoint,
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);
        return startAddr + addInsn->getNumBytes();
    }

    uint64_t RestoreFromStackCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command were"
          " already submitted.");
        instructionsSubmitted = true;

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
            uint64_t scaledDown = origRegEnum;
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
            z5      sp+16+(256*2)
            z4      sp+16+(256*3)
            z3      sp+16+(256*4)
            z2      sp+16+(256*5)
            z1      sp+16+(256*6)
            z0      sp+16+(256*7)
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
            
        if (origRegEnum == EPAXRegister_x30) {
            // load from sp+16+(256*8)
            return loadSPFromOffsetInto(startAddr, (256*8)+16);
        }
        if (origRegEnum >= EPAXRegister_x0 && origRegEnum <= EPAXRegister_x29) {
            // more of the same with more stuff
            uint64_t scaledDown = origRegEnum;
            // luckily with the way they are stack this next part the math
            // is on our side, 15 pairs, 0-14, scaledDown/2 to find what
            // pair we belong too. 28/2 == 14 29/2 == 14; 
            uint64_t multiple = 14 - (scaledDown/2);
            // x28 >> 14-(28/2)=0;0+1=1; :) x0 >> 14-(0/2)=14;14+1=15; :)
            // x19 >> 14-(19/2)=5;5+1=6;
            multiple = multiple + 1;
            uint64_t prelimOffset = 16 * multiple;
            // odd numbers are 8 higher, additional additionalCharges may apply
            uint64_t additionalCharges = 16+(256*8);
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
            // we don't load from sp, we just add to it
            return movSPPlusOffsetInto(startAddr, 16+(256*8)+(16*16)+(32*8)+128);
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

    void RestorePredicateFromStackCommand::print() {
        EPAXOut("COMMAND: Restore P register p" << std::dec << predRegNum 
          << " into register " << EPAXRegisterString[tempReg]);
    }

    uint64_t RestorePredicateFromStackCommand::submitInstructions(uint64_t
      startAddr) {
        uint64_t offset = 0;
        uint64_t tempRegNum = tempReg - EPAXRegister_x0;
        switch(predRegNum) {
        case 0:
            offset = 16+(256*8)+(16*16)+(32*7);
            break;
        case 1:
            offset = 16+(256*8)+(16*16)+(32*6);
            break;
        case 2:
            offset = 16+(256*8)+(16*16)+(32*5);
            break;
        case 3:
            offset = 16+(256*8)+(16*16)+(32*4);
            break;
        case 4:
            offset = 16+(256*8)+(16*16)+(32*3);
            break;
        case 5:
            offset = 16+(256*8)+(16*16)+(32*2);
            break;
        case 6:
            offset = 16+(256*8)+(16*16)+(32*1);
            break;
        case 7:
            offset = 16+(256*8)+(16*16);
            break;
        // TODO add error handling
        default:
            break;
        }

        // tempReg = stack address that holds the value of the predicate
        // register
        std::stringstream addOp;
        addOp << "add " << EPAXRegisterString[tempReg] << ", sp, #" <<
          std::dec << offset;
        Instruction* addInsn = Instruction::createInstrumentationInstruction(
          nullptr, addOp.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);
        startAddr = startAddr + addInsn->getNumBytes();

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
        
        Instruction* ldrRegInsn = Instruction::createInstrumentationInstruction(
          nullptr, ldrOpRevStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(ldrRegInsn);
        return startAddr + ldrRegInsn->getNumBytes();
    } 

    void RestoreZRegFromStackCommand::print() {
        EPAXOut("COMMAND: Restore Z register z" << std::dec << zRegNum 
          << " back into itself");
    }

    //    a. tempReg <- stack addr that hold value of z reg
    //    b. zN <- [tempReg] (original value of zN)
    uint64_t RestoreZRegFromStackCommand::loadSPFromOffsetIntoZReg(
      uint64_t startAddr, uint64_t offset) {

        EPAXAssert(offset>=0, "loading from SP here must have a non negative "
          "offset.");
        EPAXAssert(offset<=32760, "loading from SP here must have an offset of "
          "less than or equal to 32760.");
        EPAXAssert((offset%8)==0, "loading from SP here must have an offset "
          "evenly divisible by 8.");

        std::stringstream addOp;
        addOp << "add " << EPAXRegisterString[tempReg] << ", sp, #" <<
          std::dec << offset;
        Instruction* addInsn = Instruction::createInstrumentationInstruction(
          nullptr, addOp.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);
        startAddr = startAddr + addInsn->getNumBytes();

        // TODO Add tempRegNum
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
        
        Instruction* ldrRegInsn = Instruction::createInstrumentationInstruction(
          nullptr, ldrOpRevStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(ldrRegInsn);
        return startAddr + ldrRegInsn->getNumBytes();
    }

    uint64_t RestoreZRegFromStackCommand::submitInstructions(
      uint64_t startAddr) {
    /* stack order
lowMemAddr  NZCV    sp
            z10     sp+16
            z9      sp+16+(256*1)
            z5      sp+16+(256*2)
            z4      sp+16+(256*3)
            z3      sp+16+(256*4)
            z2      sp+16+(256*5)
            z1      sp+16+(256*6)
            z0      sp+16+(256*7)*/
        if (zRegNum == 10) {
            // load from sp+16
            return loadSPFromOffsetIntoZReg(startAddr, 16);
        }
        if (zRegNum == 9) {
            // load from sp+16+(256*1)
            return loadSPFromOffsetIntoZReg(startAddr, 16+256);
        }
        if (zRegNum >= 0 && zRegNum <= 5) {
            // z5 is sp+16+(256*2);
            // z0 is sp+16+(256*7)
            // since we are going in decreasing order, the multiple should go 
            // down as zRegNum goes up, limits are 0 to 5
            uint64_t multiple = 5 - zRegNum;
            // z5 >> 5-5=0;0+2=2; :) z0 >> 5-0=5;5+2=7; :)
            multiple = multiple + 2;
            uint64_t prelimOffset = 256*multiple;
            uint64_t additionalCharges = 16;
            uint64_t finalOffset = prelimOffset + additionalCharges;
            // load from sp+finalOffset
            return loadSPFromOffsetIntoZReg(startAddr, finalOffset);
        }
        // Did not save this register. Warn? and return
        EPAXWarn("Found a z reg we need that we haven't saved: " << 
          std::dec << zRegNum);
        return startAddr;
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
        bool isXReg = (srcReg <= EPAXRegister_x30 && srcReg >= EPAXRegister_x0);
        bool isWReg = (srcReg <= EPAXRegister_w30 && srcReg >= EPAXRegister_w0);

        // If this is not an X or W reg, then we don't need to do anything
        // (other class constructors will take care of this)
        if (!(isXReg || isWReg))
            return;

        int regNum = 0;
        // Figure out the register number
        if (isXReg)
          regNum = srcReg - EPAXRegister_x0;
        else
          regNum = srcReg - EPAXRegister_w0;

        // If the size is 0, then use the size of the given register
        if (storeSize == 0)
            storeSize = isXReg ? sizeof(uint64_t) : sizeof(uint32_t);

        EPAXAssert(storeSize <= sizeof(uint64_t), "Cannot use "
          "StoreRegAtRegCommand to store a value > 64-bits to a reg.");

        // For a store that fits into 32 bits, use 32-bit reg.
        storeMnemonic = "str";
        if (storeSize <= sizeof(uint32_t)) {
            srcReg = (EPAXRegister)(EPAXRegister_w0 + regNum);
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
            srcReg = (EPAXRegister)(EPAXRegister_x0 + regNum);
        }
    }

    void StoreRegAtRegCommand::print() {
        EPAXOut("COMMAND: Store (with " << storeMnemonic << ") " <<
          EPAXRegisterString[srcReg] << " at [" << EPAXRegisterString[destReg]
          << "]");
    }

    uint64_t StoreRegAtRegCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command were"
          " already submitted.");
        instructionsSubmitted = true;
        
        std::stringstream storeStr;
        storeStr << storeMnemonic << " " << EPAXRegisterString[srcReg] <<
          ", [" << EPAXRegisterString[destReg] << "]";
        Instruction* storeInsn = Instruction::createInstrumentationInstruction(
          nullptr, storeStr.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(storeInsn);
        return startAddr + storeInsn->getNumBytes();
    }

    uint64_t StorePredicateRegAtRegCommand::submitInstructions(uint64_t
      startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command were"
          " already submitted.");
        instructionsSubmitted = true;

        // str srcReg, [destReg]
        uint64_t predRegNum = srcReg - EPAXRegister_p0;
        uint64_t destRegNum = destReg - EPAXRegister_x0;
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
        
        Instruction* strRegInsn = Instruction::createInstrumentationInstruction(
          nullptr, strOpRevStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(strRegInsn);
        return startAddr + strRegInsn->getNumBytes();
    }

    // [destReg] <- zN
    uint64_t StoreZRegAtRegCommand::submitInstructions(uint64_t startAddr) {
        // store zreg at address contained in destReg
        // str srcReg, [destReg]  where srcReg is a zRegister
        uint64_t zRegNum = srcReg - EPAXRegister_z0;
        uint64_t destRegNum = destReg - EPAXRegister_x0;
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
        Instruction* strRegInsn = Instruction::createInstrumentationInstruction(
          nullptr, strZStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(strRegInsn);
        return startAddr + strRegInsn->getNumBytes();
    }

    void LoadRegFromRegCommand::print() {
        EPAXOut("COMMAND: LOAD register " << std::dec << (uint64_t) destReg 
          << " from reg " << srcReg);
    }

    uint64_t LoadRegFromRegCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command were "
          " already submitted.");
        instructionsSubmitted = true;

        std::stringstream loadStr;
        loadStr << "ldr " << EPAXRegisterString[destReg] << ", [" <<
          EPAXRegisterString[srcReg] << "]";
        Instruction* loadInsn = Instruction::createInstrumentationInstruction(
          nullptr, loadStr.str(), startAddr, instPoint, instPoint->getBinary());
          instPoint->addInstrumentationInsn(loadInsn);
        startAddr = startAddr + loadInsn->getNumBytes();
        return startAddr;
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
        // FIXME hard-code registers and register strings
        reg1 = EPAXRegister_x1;
        reg2 = EPAXRegister_x2;
        reg3 = EPAXRegister_x3;
        reg1Str = EPAXRegisterString[reg1];
        reg2Str = EPAXRegisterString[reg2];
        reg3Str = EPAXRegisterString[reg3];
    }

    void CheckBufferForFlushSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        // TODO -- Shouldn't inline this since it calls a function
        // Which means it probably can be rewritten to:
        // a) not save registers
        // b) use more registers and save values to optimize assembly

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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(AddressStreamStats,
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
        pt->addMoveAddressIntoRegCommand(reg2, sizeof(uint64_t) * bbIndex);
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



        // 2. Get the start of the buffer and put it in R2
        putStartOfBufferInReg2(pt);


        // 3. Get the current index and put it in R1
        // TODO could push these repeated values to the stack to optimize asm
        //    R1 <- address of __buf_current = BufferEntry* + offsetof(
        //       BufferEntry, __buf_current)
        // R1 = offsetof(BufferEntry, __buf_current)
        pt->addMoveAddressIntoRegCommand(reg1, offsetof(BufferEntry,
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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, 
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
        pt->addMoveAddressIntoRegCommand(reg1, offsetof(BufferEntry,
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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, 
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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, 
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
      memopNumberInBlock(memopInBlock) {
        // FIXME hard-code registers and register strings
        reg1 = EPAXRegister_x1;
        reg2 = EPAXRegister_x2;
        reg3 = EPAXRegister_x3;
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
         *    9. Set address based on memory operand type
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
        Instruction* memInsn = pt->getInstrumentedInsn();
        fprintf(stderr, "ACC: fill buffer for addr %llx\n", memInsn->getMemoryAddress());
        if (!(memInsn->isSveOp()))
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
        // 8. Set memseq
        setBufferEntryValue(pt, memseq, offsetof(BufferEntry, memseq),
          sizeof(uint64_t));

        // 9. Set address based on addressing mode
        // TODO Assert/die if SIMD instruction since we don't know how to 
        // handle these yet
        EPAXAddressingMode mode = memInsn->getAddressingMode();
        fprintf(stderr, "ACC: mode = %d\n", mode);
        switch(mode) {
            case EPAXAddressingMode_Imm:
                setAddressValueFromImm(pt);
                break;

            case EPAXAddressingMode_Base:
                setAddressValueWithoutIndex(pt);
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
        bool isXReg = (reg <= EPAXRegister_x30 && reg >= EPAXRegister_x0);
        bool isWReg = (reg <= EPAXRegister_w30 && reg >= EPAXRegister_w0);
        bool isPReg = (reg <= EPAXRegister_p15 && reg >= EPAXRegister_p0);
        bool isZReg = (reg <= EPAXRegister_z31 && reg >= EPAXRegister_z0);

        // Currently, we do not use P or Z regs as scratch registers
        if (isPReg || isZReg)
            return false;

        // We only save X registers. So convert the W register into an X
        // register
        if (isWReg)
            reg = (EPAXRegister)(EPAXRegister_x0 + (reg - EPAXRegister_w0));

        // If the register is one of our scratch registers, return true
        if ((reg == reg1) || (reg == reg2) || (reg == reg3))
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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry,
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
        pt->addMoveAddressIntoRegCommand(reg1, sizeof(BufferEntry));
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
        pt->addMoveAddressIntoRegCommand(reg1, value, intSize);
        // R3 <- offset
        pt->addMoveAddressIntoRegCommand(reg3, offset);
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
        pt->addMoveAddressIntoRegCommand(reg1, immediate);

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, address));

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
        
        Instruction* memInsn = pt->getInstrumentedInsn();
        // TODO assert that that this is memory instruction that does have 
        // an index register and a base register
        // TODO: implement
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        std::string baseRegStr = EPAXRegisterString[baseReg];
        EPAXRegister indexReg = memInsn->getMemIndexRegister();
        // TODO double-check that base is an x reg for now
        //if (baseReg is W reg) {
        //    // Might need to treat differently...not sure
        //} else if (baseReg is Z reg) {
        //    // Error
        //}
        // if (indexReg is Z reg) {
        //    // Error
        //}
        //
        // Is index one of reg1-reg3? If yes, restore from stack and put it
        // into R1. Then, reset index register to R1 for the rest of the
        // algorithm
        if (isScratchReg(indexReg)) {
            pt->restoreFromStack(reg1, indexReg);
            indexReg = reg1;
        }

        std::stringstream command;
        if (memInsn->doesMemOperandExtend()) {
            std::string extString = memInsn->getMemOperandExtendString();
            command.str("");
            command << extString << reg1Str << ", " <<
              EPAXRegisterString[indexReg];
            // FIXME This be super ugly
            if (memInsn->doesMemOperandShift()) {
                uint64_t shiftAmount = memInsn->getMemOperandShiftAmnt();
                // lsl R1, R1, #shiftAmount
                command.str("");
                command << "lsl " << reg1Str << ", " << reg1Str <<
                  ", #" << DEC(shiftAmount);
                pt->addSimpleCommand(command.str());
            }
        } else if (memInsn->doesMemOperandShift()) {
            uint64_t shiftAmount = memInsn->getMemOperandShiftAmnt();
            // lsl R1, indexReg, #shiftAmount
            command.str("");
            command << "lsl " << reg1Str << ", " <<
              EPAXRegisterString[indexReg] << ", #" << DEC(shiftAmount);
            pt->addSimpleCommand(command.str());
        // Otherwise just move index reg into R1
        } else {
            // mov R1, indexReg
            command.str("");
            command << "mov " << reg1Str << ", " <<
              EPAXRegisterString[indexReg];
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
        //    add R1, R1, R3
        command.str("");
        command << "add " << reg1Str << ", " << reg1Str << ", " <<
          EPAXRegisterString[baseReg];
        pt->addSimpleCommand(command.str());

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, address));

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
        
        Instruction* memInsn = pt->getInstrumentedInsn();
        // TODO assert that that this is memory instruction that does not have 
        // an index but does have a base register
        // TODO: implement
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        std::string baseRegStr = EPAXRegisterString[baseReg];
        // TODO double-check that base is an x reg for now
        //if (baseReg is W reg) {
        //    // Might need to treat differently...not sure
        //} else if (baseReg is Z reg)
        //    // Error because we probably don't want to be in this function
        //}
        int64_t immediate = memInsn->getMemOperandDisplacement();

        // Is base one of reg1-reg3? If yes, restore from stack and put it
        // into R1. Then, reset base register to R1 for the rest of the
        // algorithm
        if (isScratchReg(baseReg)) {
            // FIXME Restore baseReg into R1
            pt->restoreFromStack(reg1, baseReg);
            baseReg = reg1;
        }

        // The address we want to write to BufferEntry.address is the sum of
        // our base reg plus the immediate

        // Add our base to immediate and store into R1 (use R3 as temporary reg)
        pt->addAddRegImmCommand(reg1, baseReg, reg3, immediate);

        // R3 = offsetof(BufferEntry, address)
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry, address));

        // R3 = BufferEntry.address
        //    add R3, R3, R2
        std::stringstream command;
        command.str("");
        command << "add " << reg3Str << ", " << reg3Str << ", " << reg2Str;
        pt->addSimpleCommand(command.str());

        // Store R1 at R3
        pt->addStoreRegAtRegCommand(reg1, reg3);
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

        // TODO implement these functions
        Instruction* memInsn = pt->getInstrumentedInsn();
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        // TODO -- should return imm, not imm * mbytes
        //int64_t offset = memInsn->getMemOperandDisplacement();
        // TODO I'm assuming that these should be in bits
        uint8_t elementSize = memInsn->getElementSize();
        uint8_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = vectorLength / elementSize;

        fprintf(stderr, "ACC: Instrumenting insn %lx\n",
          memInsn->getMemoryAddress());
        fprintf(stderr, "ACC: , elementSize = %d, memSize = %d\n", elementSize, memSize);
        fprintf(stderr, "ACC: , vectorLentgh = %d, numElements = %d\n", vectorLength, numElements);

        // Fill the entry type with EPAX_VECTOR_ENTRY
        setBufferEntryValue(pt, EPAX_VECTOR_ENTRY, offsetof(BufferEntry, type),
          sizeof(EntryType));

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2

        // TODO -- implement these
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
        fprintf(stderr, "ACC: sizeOfAccess = %u\n", sizeOfAccess);
        // R1 = sizeOfAccess
        pt->addMoveAddressIntoRegCommand(reg1, sizeOfAccess, sizeof(uint64_t));
        // R3 = offsetof(BufferEntry, epaxVectorAddress.sizeOfAccess)
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry,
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
        pt->addMoveAddressIntoRegCommand(reg1, numElements, sizeof(uint16_t));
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
        // TODO Push this earlier?
        EPAXRegister predReg = EPAXRegister_p1;
        // TODO implement
        // //could do just getPredicateRegister and have it return invalid for 
        // no register?
        if (memInsn->hasPredicateRegister()) {
            // PN <-- restore pN from stack with R1 as temp reg
            predReg = memInsn->getPredicateRegister();
            pt->addRestorePredicateFromStackCommand(predReg - EPAXRegister_p0,
              reg1);
        } else {
            // PN <-- fill with 1s
            //    ptrue p1.B   (use B to cover all cases)
            command.str("");
            command << "ptrue " << EPAXRegisterString[predReg] << ".B";
            pt->addSimpleCommand(command.str());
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

        // TODO implement these functions
        Instruction* memInsn = pt->getInstrumentedInsn();
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        EPAXRegister indexReg = memInsn->getMemIndexRegister();
        uint8_t elementSize = memInsn->getElementSize();
        uint8_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = vectorLength / elementSize;

        // Fill out the entry type
        setBufferEntryValue(pt, EPAX_INDIRECT_ENTRY, offsetof(BufferEntry,
          type), sizeof(EntryType));

        // Set some default variables for filling out the buffer entry
        // TODO maybe change bool to uint8_t since that's just easier for
        // assembly?
        // doesExtension: 0 if not, 1 if yes
        // signedExtension: 0 if not, 1 if yes (only if doesExtension is
        //  true)
        uint8_t doesExtension = 0;
        uint8_t signedExtension = 0;
        uint8_t shiftAmount = 0;
        int64_t immediate = 0;

        // Next, set the base address. First, set
        //    R3 = BufferEntry.epaxIndirectAddress.baseAddress
        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // R3 = offsetof(BufferEntry, epaxIndirectAddress.baseAddress)
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry,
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
        // FIXME
        if (memInsn->getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Vector) {
            // Reset doesExtension, signedExtension, and shiftAmount
            // TODO implement
            if (memInsn->doesMemOperandExtend()) {
                doesExtension = 1;
                if (memInsn->isMemOperandSignedExtend())
                    signedExtension = 1;
            }
            // TODO implement -- 0 for no shift
            shiftAmount = memInsn->getMemOperandShiftAmnt();

            // Make sure we found an index register (or maybe assert that it
            // is a z reg?)
            EPAXAssert(indexReg >= EPAXRegister_z0 && indexReg <=
              EPAXRegister_z31, "Found an instruction with the SVE Scalar "
              "plus Vector addressing mode, but did not find a Z register for "
              "the index.");

            // Set the baseAddress to the value in the base register
            //    Store baseReg at R3
            EPAXRegister baseReg = memInsn->getMemBaseRegister();
            //  If base register is one of our temporary regs, then the register
            //  must be restored. Restore it into R1 and reset baseReg
            if (isScratchReg(baseReg)) {
                pt->restoreFromStack(reg1, baseReg);
                baseReg = reg1;
            }
            // Store baseReg at R3
            pt->addStoreRegAtRegCommand(baseReg, reg3);
        } else {
            // Reset immediate
            immediate = memInsn->getMemOperandDisplacement();

            // Set the base address to 0!
            // R1 <-- 0 (no base address)
            pt->addMoveAddressIntoRegCommand(reg1, 0);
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
        pt->addMoveAddressIntoRegCommand(reg1, doesExtension, sizeof(bool));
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
        pt->addMoveAddressIntoRegCommand(reg1, signedExtension, sizeof(bool));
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
        pt->addMoveAddressIntoRegCommand(reg1, shiftAmount, sizeof(uint8_t));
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
        pt->addMoveAddressIntoRegCommand(reg1, immediate, sizeof(uint64_t));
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
        pt->addMoveAddressIntoRegCommand(reg1, numElements, sizeof(uint16_t));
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
        // TODO Push this earlier?
        EPAXRegister predReg = EPAXRegister_p1;
        // TODO implement
        if (memInsn->hasPredicateRegister()) {
            // PN <-- restore pN from stack with R1 as temp reg
            predReg = memInsn->getPredicateRegister();
            pt->addRestorePredicateFromStackCommand(predReg - EPAXRegister_p0,
              reg1);
        } else {
            // PN <-- fill with 1s
            //    ptrue p1.B   (use B to cover all cases)
            command.str("");
            command << "ptrue " << EPAXRegisterString[predReg] << ".B";
            pt->addSimpleCommand(command.str());
        }
        // Store PN at R3
        pt->addStorePredicateRegAtRegCommand(predReg, reg3);

        // indexVector
        //    R3 already at BufferEntry.epaxIndirectAddress.predReg
        //    We can save an instruction by adding the difference between the
        //    offsets of indexVector and predReg
        //    R3 <-- BufferEntry.epaxIndirectAddress.indexVector
        //          (R3 + diffOffset)
        //    ZN <-- restore zN from stack with R1 as temp reg
        //    Store ZN at R3
        diffOffset = offsetof(BufferEntry, epaxIndirectAddress.baseVector) -
          offsetof(BufferEntry, epaxIndirectAddress.predReg);
        // R3 <-- BufferEntry.epaxIndirectAddress.indexVector (R3 + diffOffset)
        pt->addAddRegImmCommand(reg3, reg3, reg1, diffOffset);
        // ZN <-- restore zN from stack with R1 as temp reg
        pt->addRestoreZRegFromStackCommand(indexReg - EPAXRegister_z0,
          reg1);
        // Store ZN at R3
        pt->addStoreZRegAtRegCommand(indexReg, reg3);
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

        // TODO implement these functions
        Instruction* memInsn = pt->getInstrumentedInsn();
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        // TODO -- should return imm, not imm * mbytes
        uint64_t offset = memInsn->getMemOperandDisplacement();
        // TODO I'm assuming that these should be in bits
        uint8_t elementSize = memInsn->getElementSize();
        uint8_t memSize = memInsn->getMemoryElementSize();
        uint64_t numElements = vectorLength / elementSize;
        uint64_t mBytes = memSize / 8;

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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry,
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

        // TODO implement these functions
        Instruction* memInsn = pt->getInstrumentedInsn();
        EPAXRegister baseReg = memInsn->getMemBaseRegister();
        EPAXRegister indexReg = memInsn->getMemIndexRegister();
        uint8_t elementSize = memInsn->getElementSize();
        uint8_t memSize = memInsn->getMemoryElementSize();

        uint64_t numElements = vectorLength / elementSize;
        uint64_t mBytes = memSize / 8;

        // R2 is start of BufferEntry
        // NOTE: R2 should have been set to start of this BufferEntry by
        //   putStartOfBufferEntryInReg2
        // Calculate the first address accessed and load it into
        // epaxVectorAddress.memAddress
        //    R1 <-- indexReg * mBytes
        //    R1 <-- baseReg + R1
        //    R3 <-- offsetof(BufferEntry, epaxVectorAddress.memAddress)
        //    R3 <-- BufferEntry.epaxVectorAddress.memAddress (R3 + R2)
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
        pt->addMoveAddressIntoRegCommand(reg3, mBytes);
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
        pt->addMoveAddressIntoRegCommand(reg3, offsetof(BufferEntry,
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
        if (size <= 0)
            intSize = destVar->getElementSize();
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
            // Use MoveAddressIntoRegCommand so that we can use ADRP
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
        pt->addMoveAddressIntoRegCommand(EPAXRegister_x1, srcVal);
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

//    void InstrumentMemOpMemSnippet::insertInstructions(
//      InstrumentationPoint* pt) {
//        //convert from arm64_reg to EPAXRegister
//        if ( (base > ARM64_REG_X30 || base < ARM64_REG_X0) &&
//          !((base != ARM64_REG_SP) || (base != ARM64_REG_FP) || 
//          (base != ARM64_REG_LR)) ) {
//            // error condition
//            EPAXAssert(false, "memop is not instrumenting an x register or sp.");
//        }
//
//        EPAXRegister epaxBase = EPAXRegister_INVALID;
//        if (base == ARM64_REG_SP) {
//            epaxBase = EPAXRegister_sp;
//        } else if (base == ARM64_REG_FP) {
//            epaxBase = EPAXRegister_x29;
//        } else if (base == ARM64_REG_LR) {
//            epaxBase = EPAXRegister_x30;
//        } else if (base >= ARM64_REG_X0 && base <= ARM64_REG_X28) {
//            uint64_t scaledDown = base - ARM64_REG_X0;
//            epaxBase = (EPAXRegister) scaledDown;
//        }  
//        
//        pt->restoreFromStack(destReg, epaxBase);
//
//        if (!zReg) {
//            std::stringstream movOp;
//            movOp << "mov " << EPAXRegisterString[scratchReg] << ", #" 
//              << std::to_string(disp);
//            pt->addSimpleCommand(movOp.str());
//
//            std::stringstream addOp;
//            addOp << "add " << EPAXRegisterString[destReg] << ", " << 
//              EPAXRegisterString[destReg] << ", " << EPAXRegisterString[scratchReg];
//            pt->addSimpleCommand(addOp.str());
//        } else {
//            // just use destReg
//            return;
//        }
//    }

//    void InstrumentMemOpImmSnippet::insertInstructions(
//      InstrumentationPoint* pt) {
//        uint64_t disp = static_cast<uint64_t>(dispSigned);
//        // [d]ource[R]eg [str]ing
//        std::string drStr = EPAXRegisterString[destReg];
//        // [s]ource[R]eg [str]ing
//        std::string srStr = EPAXRegisterString[scratchReg];
//        // zero dest
//        // disp >> 48 into scratch
//        // and scratch scratch 0xffff
//        // orr dest dest scratch
//        // lsl dest 16
//        // disp >> 32 into scratch
//        // and scratch scratch 0xffff
//        // orr dest dest scratch
//        // lsl dest 16
//        // disp >> 16 into scratch
//        // and scratch scratch 0xffff
//        // orr dest dest scratch
//        // lsl dest 16
//        // disp into scratch
//        // and scratch scratch 0xffff
//        // orr dest dest scratch
//
//        // zero dest
//        std::string op = "mov " + drStr + ", xzr";
//        pt->addSimpleCommand(op);
//        // disp >> 48 into scratch 
//        // and scratch scratch 0xffff
//        uint64_t top16 = disp >> 48;
//        top16 = top16 & 0xffff;
//        op = "movz " + srStr + ", #" + std::to_string(top16);
//        pt->addSimpleCommand(op);
//        // orr dest dest scratch
//        // lsl dest 16
//        op = "orr " + drStr + ", " + drStr + ", " + srStr + ", lsl #16";
//        pt->addSimpleCommand(op);
//        // disp >> 32 into scratch 
//        // and scratch scratch 0xffff
//        uint64_t second16 = disp >> 32;
//        second16 = second16 & 0xffff;
//        op = "movz " + srStr + ", #" + std::to_string(second16);
//        pt->addSimpleCommand(op);
//        // orr dest dest scratch 
//        // lsl dest 16
//        op = "orr " + drStr + ", " + drStr + ", " + srStr + ", lsl #16";
//        pt->addSimpleCommand(op);
//        // disp >> 16 into scratch
//        // and scratch scratch 0xffff
//        uint64_t third16 = disp >> 16;
//        third16 = third16 & 0xffff;
//        op = "movz " + srStr + ", #" + std::to_string(third16);
//        pt->addSimpleCommand(op);
//        // orr dest dest scratch
//        // lsl dest 16
//        op = "orr " + drStr + ", " + drStr + ", " + srStr + ", lsl #16";
//        pt->addSimpleCommand(op);
//        // disp into scratch
//        // and scratch scratch 0xffff
//        uint64_t bottom16 = disp & 0xffff;
//        op = "movz " + srStr + ", #" + std::to_string(bottom16);
//        pt->addSimpleCommand(op);
//        // orr dest dest scratch
//        op = "orr x4, x4, x5";
//        op = "orr " + drStr + ", " + drStr + ", " + srStr;
//        pt->addSimpleCommand(op);
//    }

//    void InstrumentMemOpRegSnippet::insertInstructions(
//      InstrumentationPoint* pt) {
//        // logic check
//        if ( (base > ARM64_REG_X30 || base < ARM64_REG_X0) &&
//          !((base != ARM64_REG_SP) || (base != ARM64_REG_FP) || 
//          (base != ARM64_REG_LR)) ) {
//            // error condition
//            EPAXAssert(false, "memop is not instrumenting an x register or sp.");
//        }
//        // convert from capstone reg enum to epax reg enum
//        EPAXRegister epaxBase;
//        if (base == ARM64_REG_SP) {
//            epaxBase = EPAXRegister_sp;
//        } else if (base == ARM64_REG_FP) {
//            epaxBase = EPAXRegister_x29;
//        } else if (base == ARM64_REG_LR) {
//            epaxBase = EPAXRegister_x30;
//        } else if (base >= ARM64_REG_X0 && base <= ARM64_REG_X28) {
//            uint64_t scaledDown = base - ARM64_REG_X0;
//            epaxBase = (EPAXRegister) scaledDown;
//        } else {
//            epaxBase = EPAXRegister_INVALID;
//        }
//
//        if (zReg) {
//            // restore base into dest
//            // TODO save shift value out for use in library
//            pt->restoreFromStack(destReg, epaxBase);
//            return;
//        }
//
//        // check if index is a w register and promote to x reg if so
//        if( (index >= ARM64_REG_W0) && (index <= ARM64_REG_W30) ) {
//            index += ARM64_REG_X0 - ARM64_REG_W0;
//            EPAXWarn("promoting w reg to x reg without regard to extend or "
//              "shift type at addr: 0x" << std::hex << 
//              pt->getInstrumentedInsn()->getAddr());
//        } 
//
//        // now check if index is an x register
//        if ( (index > ARM64_REG_X30 || index < ARM64_REG_X0) &&
//          !((index != ARM64_REG_SP) || (index != ARM64_REG_FP) || 
//          (index != ARM64_REG_LR)) ) {
//            // error condition
//            EPAXAssert(false, "memop is not instrumenting an x register or sp.");
//        }
//
//        // convert from capstone reg enum to epax reg enum
//        EPAXRegister epaxIndex;
//        if (index == ARM64_REG_SP) {
//            epaxIndex = EPAXRegister_sp;
//        } else if (index == ARM64_REG_FP) {
//            epaxIndex = EPAXRegister_x29;
//        } else if (index == ARM64_REG_LR) {
//            epaxIndex = EPAXRegister_x30;
//        } else if (index >= ARM64_REG_X0 && index <= ARM64_REG_X28) {
//            uint64_t scaledDown = index - ARM64_REG_X0;
//            epaxIndex = (EPAXRegister) scaledDown;
//        } else {
//            epaxIndex = EPAXRegister_INVALID;
//        }
//
//        // restore base into dest
//        // restore index into scratch
//        // scratch lsl shift
//        // add dest to scratch into dest 
//        // [d]ource[R]eg [str]ing
//        std::string drStr = EPAXRegisterString[destReg];
//        // [s]ource[R]eg [str]ing
//        std::string srStr = EPAXRegisterString[scratchReg];
//        pt->restoreFromStack(destReg, epaxBase);
//        pt->restoreFromStack(scratchReg, epaxIndex);
//
//        std::string op = "lsl " + srStr + ", " + srStr + ", #" 
//          + std::to_string(shift);
//        pt->addSimpleCommand(op);
//        pt->addSimpleCommand("add " + drStr + ", " + drStr + ", " + srStr);
//    }

    void InstrumentSveMemOpSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        // x0 <--&(MetaData.predBitsArray) (giant array in MetaData)
        // pt->addLoadAddrCommand(EPAXRegister_x0, dest, destOffset);

        pt->addLoadAddrCommand(EPAXRegister_x0, dest);
        // first parameter is src, second is dest
        // x1 <- [x0]   (x1 is now MetaData.predBitsArr )
        pt->addLoadRegFromRegCommand(EPAXRegister_x0, EPAXRegister_x1);

        // x2 <- offset into predBitsArr that we want to start writing
        // So this should be bufferEntryNumber * sizeof(predicate reg)
        std::stringstream movOp;
        movOp << "mov x2, #" << destOffset;
        pt->addSimpleCommand(movOp.str());
        
        // x1 <- &(predBitsArr[bufferEntryNum * predReg])
        pt->addSimpleCommand("add x1, x1, x2");
        // [x1] <- pN
        pt->addSimpleCommand(storePredString);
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
