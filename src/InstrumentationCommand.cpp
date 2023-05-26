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

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      InstrumentationPoint* pt, EPAXRegister reg, InstrumentationVariable* var,
      int64_t offset)
      : InstrumentationCommand(pt),
        loadOffset(offset),
        loadReg(EPAXRegisterString[reg]),
        variable(var)
    {
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      InstrumentationPoint* pt, EPAXRegister reg, std::string varName)
      : InstrumentationCommand(pt),
        loadOffset(0),
        loadReg(EPAXRegisterString[reg]),
        variable(INVALID_PTR)
    {
        EPAXAssert(instPoint->getBinary()->isGlobalVariable(varName), "Trying "
          "to load an address from an undefined variable.");
    }

    LoadAddressIntoRegCommand::LoadAddressIntoRegCommand(
      InstrumentationPoint* pt, std::string reg, InstrumentationVariable* var,
      int64_t offset)
      : InstrumentationCommand(pt),
        loadOffset(offset),
        loadReg(reg),
        variable(var)
    {
    }

    void LoadAddressIntoRegCommand::print() {
        EPAXOut("COMMAND: Load address of " << variable->getName() 
          << " into " << loadReg);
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
        varAddress += loadOffset;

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

    void CounterSnippet::insertInstructions(InstrumentationPoint* pt) {
        EPAXAssert(counterVariableOffset % 8 == 0, "Offset must be multiple "
          "of 8");
        /* Incrementing a counter:
         *    x2 <-- address of counterVar
         *    x1 <-- value at x2 (counterVar)
         *    x1 <-- increment by one
         *    store x1 at x2 (counterVar)
         */
        pt->setToInline();
        // See if we have any dead registers. If not, store 2
        std::queue<std::string> deadRegs;
        pt->getDeadGPRs(deadRegs, 2);

        bool saveRegs = false;
        std::string reg1 = "x1";
        std::string reg2 = "x2";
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
        pt->addLoadAddrCommand(reg2, counterVariable, counterVariableOffset);
        std::stringstream commandStream;
        commandStream.str("");
        commandStream << "ldr " << reg1 << ", [" << reg2 << "]";
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "add " << reg1 << ", " << reg1 << ", 1";
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "str " << reg1 << ", [" << reg2 << "]";
        pt->addSimpleCommand(commandStream.str());
        if (saveRegs)
            pt->addSimpleCommand("ldp x1, x2, [sp], #16");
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
        std::queue<std::string> deadRegs;
        pt->getDeadGPRs(deadRegs, 32); // Get all 32 GPRs

        // If there are no dead registers, inline a single nop
        // If we try to inline no instructions, the relocation algorithm breaks
        if (deadRegs.empty())
            pt->addSimpleCommand("nop");

        // Zero out all dead registers
        while (!deadRegs.empty()) {
            sstream.str("");
            std::string regName = deadRegs.front();
            sstream << "mov " << regName << ", 0" << ENDL;
            pt->addSimpleCommand(sstream.str());
            deadRegs.pop();
        }
    }

    InitializeVariableWithIntSnippet::InitializeVariableWithIntSnippet(
      InstrumentationVariable *var, int64_t offset, int64_t val, int64_t size) :
      InitializeVariableSnippet(var, offset), initialValue(val) {
        // For size <= 0, use var's element size
        if (size <= 0)
            intSize = variableToInitialize->getElementSize();
        else
            intSize = size;
    }

    void InitializeVariableWithIntSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initializing a variable:
         *    x1 <-- initial value
         *    x2 <-- address of variable
         *    store x1 at x2 (var + offset)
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
                  << intSize << " for var " << variableToInitialize->getName());
        }
       
        // First create string to store initial value
        // mov x1, initValue
        std::stringstream initStream;
        if (initialValue <= 0xffff) {
            initStream << "mov " << x1Reg << ", " << initialValue;
            pt->addSimpleCommand(initStream.str());
        } else if (initialValue <= 0xffffffff) {
            // FIXME
            // Much better to use ADRP here, but don't have insn PC yet
            uint16_t top = initialValue >> 16;
            uint16_t bottom = initialValue & 0xffff;
            initStream << "movz " << x1Reg << ", #0x" << std::hex << top
              << ", LSL #16";
            pt->addSimpleCommand(initStream.str());
            initStream.str("");
            initStream << "movk " << x1Reg << ", #0x" << std::hex << bottom;
            pt->addSimpleCommand(initStream.str());
        } else {
            EPAXAssert(false, "Need to implement value 0x" << std::hex 
              << initialValue);
        }
        pt->addLoadAddrCommand(EPAXRegister_x2, variableToInitialize,
          variableOffset);
        initStream.str("");
        initStream << strString << " " << x1Reg << ", [x2]";
        pt->addSimpleCommand(initStream.str());
    }

    void InitializeVariableWithPtrSnippet::insertInstructions(
      InstrumentationPoint* pt) {
        /* Initializing a variable:
         *    x1 <-- address of ptr
         *    x2 <-- address of variable
         *    store x1 at x2 (var + offset)
         */

        pt->addLoadAddrCommand(EPAXRegister_x1, initialPtr);
        pt->addLoadAddrCommand(EPAXRegister_x2, variableToInitialize, 
          variableOffset);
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
        std::queue<std::string> deadRegs;
        pt->getDeadGPRs(deadRegs, 2);

        bool saveRegs = false;
        std::string reg1 = "x1";
        std::string reg2 = "x2";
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
        commandStream << "ldr " << reg1 << ", [" << reg2 << "]";
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "sub " << reg1 << ", " << reg1 << ", " << std::dec
          << amountToSubtract;
        pt->addSimpleCommand(commandStream.str());
        commandStream.str("");
        commandStream << "str " << reg1 << ", [" << reg2 << "]";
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

}; // namespace EPAX
