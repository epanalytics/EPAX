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
#include "InstrumentationCommand.hpp"
//#include "Instruction.hpp"
#include "OutputFile.hpp"

namespace EPAX {

    class Instruction;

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
        EPAXOut << "COMMAND: " << insnString << ENDL;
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

    CallCommand::CallCommand(InstrumentationPoint* pt, InstrumentationFunction*
      func)
      : InstrumentationCommand(pt),
        function(func)
    {
    }

    void CallCommand::print() {
        EPAXOut << "COMMAND: Call library function " << function->getName() 
          << ENDL;
    }

    uint64_t CallCommand::submitInstructions(uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;

        // To call the function, we need the stub address:
        uint64_t target = function->getStubAddress();
        EPAXAssert(target > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function");
        
        // bl addr
        std::stringstream callStringStream;
        callStringStream << "bl " << HEX(target);
        Instruction* callInsn = Instruction::createInstrumentationInstruction(
          nullptr, callStringStream.str(), startAddr, instPoint, 
          instPoint->getBinary());
        instPoint->addInstrumentationInsn(callInsn);
        return (startAddr + callInsn->getNumBytes());
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      InstrumentationPoint* pt, EPAXRegister reg, InstrumentationVariable* var)
      : InstrumentationCommand(pt),
        loadReg(reg),
        variable(var)
    {
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      InstrumentationPoint* pt, EPAXRegister reg, std::string varName)
      : InstrumentationCommand(pt),
        loadReg(reg),
        variable(INVALID_PTR)
    {
        EPAXAssert(instPoint->getBinary()->isGlobalVariable(varName), "Trying "
          "to load an address from an undefined variable.");
    }

    void LoadAddressIntoRegCommand::print() {
        EPAXOut << "COMMAND: Load address of " << variable->getName() 
          << " into " << EPAXRegisterString[loadReg] << ENDL;
    }

    uint64_t LoadAddressIntoRegCommand::submitInstructions(
      uint64_t startAddr) {
        EPAXAssert(!instructionsSubmitted, "Instructions for this command "
          "were already submitted.");
        instructionsSubmitted = true;
        
        // To load this address, we need the variable address:
        uint64_t varAddress = variable->getStartAddr();
        EPAXAssert(varAddress > 0, "Address not set. Must set address before "
          "submitting command instructions. (This is done with the finalize "
          "instrumentation function");

        // Next find the start of the variables section. We will start with
        // this address, and then add the offset
        uint64_t startOfAllVars = 
          instPoint->getBinary()->getInstrumentedDataStartAddress();
        EPAXAssert(startOfAllVars > 0, "Could not find instrumentation "
          "variables.");
        EPAXAssert(startOfAllVars <= varAddress, "Variable address is lower "              "than the start of the instrumentation variables. Must have wrong "
          " address. Aborting.");

        // mov reg, addr
        std::stringstream movStringStream;
        movStringStream << "mov " << EPAXRegisterString[loadReg] << ", "
          << startOfAllVars;
        Instruction* movInsn = Instruction::createInstrumentationInstruction(
          nullptr, movStringStream.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(movInsn);
        startAddr = startAddr + movInsn->getNumBytes();

        // add reg, reg, offset
        uint64_t offset = varAddress - startOfAllVars;
        while (offset > 4095) {
            std::stringstream addStringStream;
            addStringStream << "add " << EPAXRegisterString[loadReg] << ", "
              << EPAXRegisterString[loadReg] << ", " 
              << 4095;
            Instruction* addInsn = Instruction::createInstrumentationInstruction(
              nullptr, addStringStream.str(), startAddr, instPoint, instPoint->getBinary());
            instPoint->addInstrumentationInsn(addInsn);
            startAddr = startAddr + addInsn->getNumBytes();
            offset = offset - 4095;
        }
        std::stringstream addStringStream;
        addStringStream << "add " << EPAXRegisterString[loadReg] << ", "
          << EPAXRegisterString[loadReg] << ", " 
          << offset;
        Instruction* addInsn = Instruction::createInstrumentationInstruction(
          nullptr, addStringStream.str(), startAddr, instPoint, instPoint->getBinary());
        instPoint->addInstrumentationInsn(addInsn);

        return (startAddr + addInsn->getNumBytes());
    }

    CounterSnippet::CounterSnippet(InstrumentationVariable* var) :
      counterVariable(var),
      counterVariableOffset(0) {}

    CounterSnippet::CounterSnippet(InstrumentationVariable* var, 
      int64_t offset) :
      counterVariable(var),
      counterVariableOffset(offset) {}

    void CounterSnippet::insertInstructions(InstrumentationPoint* pt) {
        /* Incrementing a counter:
         *    x2 <-- address of counterVar
         *    x1 <-- value at x2 (counterVar)
         *    x1 <-- increment by one
         *    store x1 at x2 (counterVar)
         */
        std::stringstream memStream;
        pt->addLoadAddrCommand(EPAXRegister_x2, counterVariable);
        memStream.str("");
        memStream << "ldr x1, [x2, " << std::dec << counterVariableOffset 
          << "]";
        pt->addSimpleCommand(memStream.str());
        pt->addSimpleCommand("add x1, x1, 1");
        memStream.str("");
        memStream << "str x1, [x2, " << std::dec << counterVariableOffset 
          << "]";
        pt->addSimpleCommand(memStream.str());
    }

}; // namespace EPAX
