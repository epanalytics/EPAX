/**
 * @file Function.cpp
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

#include "BasicBlock.hpp"
#include "ControlFlow.hpp"
#include "Function.hpp"
#include "InputFile.hpp"
#include "OutputFile.hpp"
#include "Instruction.hpp"
#include "InstrumentationPoint.hpp"
#include "Symbol.hpp"

namespace EPAX {

    DetachedText::DetachedText(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t i)
        : FileBase(b, o, s),
          MemoryBase(a, s),
          IndexBase(i)
    {
    }

    DisasmMode Function::disassembleMode(){
        Symbol* sym = getSymbol();
        if (IS_VALID_PTR(sym) && sym->isThumbFunction()){
            return DisasmMode_THUMB2;
        }
        return DisasmMode_ARM;
    }

    void Function::disasm(std::vector<BasicBlock*>& bbs){
        if (getFileOffset() == 0){
            return;
        }

        uint32_t limit = getMemorySize();
        rawbyte_t* buf = new rawbyte_t[limit];
        getInputFile()->getBytes(getFileOffset(), limit, buf);

        std::vector<Instruction*> insns;
        fastmap<uint64_t, uint32_t>::map insn_map;

        DisasmMode mode = disassembleMode();

        // TODO: seems like this should be a member of Function instead
        if (isARMv8){
            Instruction::disassemble(buf, getMemoryAddress(), limit, insns, insn_map, mode, this, handlers, isARMv8);
        }  else {
            Instruction::disassemble(buf, getMemoryAddress(), limit, insns, insn_map, mode, this, handlers, isARMv8);
        }

        delete[] buf;

        // no instructions found
        if (insns.size() == 0){
            return;
        }

        // find block leaders
        std::vector<bool> leaders;
        leaders.push_back(true);
        for (uint32_t i = 1; i < insns.size(); i++){
            leaders.push_back(false);
        }
        for (std::vector<Instruction*>::const_iterator it = insns.begin(); it != insns.end(); it++){
            Instruction* insn = (*it);

            if (insn->isBranch()){

                // the instruction after a branch is a leader
                uint64_t ft = insn->getMemoryAddress() + insn->getMemorySize();

                if (inRange(ft)){
                    leaders[insn_map[ft]] = true;
                } 

                // branch target is a leader
                uint64_t tgt = insn->getBranchTarget();
                if (inRange(tgt)){
                    leaders[insn_map[tgt]] = true;
                } 
            }
        }

        // partition instructions into basic blocks
        BasicBlock* bb = new BasicBlock(this, insns.front()->getMemoryAddress(), 0);
        EPAXAssert(leaders.front() == true, "First instruction in function "
          "should head a BB");
        bb->addInstruction(insns.front());
        insns.front()->setBasicBlock(bb);
        for (uint32_t i = 1; i < insns.size(); i++){
            if (leaders[i]){
                bbs.push_back(bb);
                bb = new BasicBlock(this, insns[i]->getMemoryAddress(), bbs.size());
            }
            bb->addInstruction(insns[i]);
            insns[i]->setBasicBlock(bb);
        }
        if (bb->countInstructions() == 0){
            delete bb;
        } else {
            bbs.push_back(bb);
        }
    }

    Function::Function(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t i, Symbol* y, bool isv8)
        : DetachedText(b, o, s, a, i),
          SymbolBase(y),
          EPAXExport(EPAXExportClass_FUNC),
          controlflow(INVALID_PTR),
          isARMv8(isv8)
    {
        if (IS_VALID_PTR(getSymbol())){
            EPAXAssert(getSymbol()->isFunction(), "Functions have to be tied to"
              " function symbols");
        }
    }

    Function::~Function(){
        Instruction::freedisasm(handlers);
        if (IS_VALID_PTR(controlflow)){
            delete controlflow;
        }
    }

    void Function::disassemble(){
        std::vector<BasicBlock*> bbs;
        disasm(bbs);
        controlflow = new ControlFlow(this, bbs);
        //print();
    }

    void Function::emit(){
        // Instructions/BBs do not have FileBase's associated with them
        // Instead of passing a file and OutputFile, just grab the bytes for 
        // each instruction and then emit them
        // TODO: Probably could be optimized a bit
        std::vector<uint8_t> bytesInFunction;
        for (uint32_t i = 0; i < countInstructions(); i++) {
            Instruction* insn = getInstruction(i);
            insn->getBytes(bytesInFunction);
        }

        // Not all functions are implemented in the binary (e.g. library calls)
        if (bytesInFunction.size() > 0) {
            uint64_t currentOffset = getFileOffset();
            EPAXAssert(sizeof(rawbyte_t) == sizeof(uint8_t), "Can't convert \
              file bytes to rawbyte_t");
            uint64_t byteSize = sizeof(uint8_t);
            for (std::vector<uint8_t>::const_iterator it = 
              bytesInFunction.begin(); it != bytesInFunction.end(); it++) {
                rawbyte_t byte = (rawbyte_t)(*it);
                getOutputFile()->putBytes(currentOffset, byteSize, &byte);
                currentOffset += byteSize;
            }
        }
    }

    void Function::printHeader(std::ostream& stream){
        stream << "FUNC [" << std::setw(2) << "ID" << "]"
               << TAB << "VIRTADDR"
               << TAB << "SYM_SIZE"
               << TAB << "NAME"
               << ENDL;
    }

    void Function::print(std::ostream& stream){
        stream << "FUNC [" << std::setw(2) << DEC(getIndex()) << "]"
               << TAB << HEX(getMemoryAddress())
               << TAB << HEX(getMemorySize()) << "|" << HEX(getFileSize())
               << TAB << getName() //std::setw(40) << getName().substr(0,40)
               << ENDL;

        if (IS_VALID_PTR(controlflow)){
            controlflow->print(stream);
        }
    }

    void Function::printFunctionEntry(std::ostream& stream){
        stream << getName() << ": " << HEX(getMemoryAddress()) 
          << ENDL;
    }

    void Function::printFunctionExits(std::ostream& stream){
        stream << getName() << ":";
        std::vector<BasicBlock*> exitBlocks = controlflow->getExitBlocks();
        for (std::vector<BasicBlock*>::const_iterator it = exitBlocks.begin();
          it != exitBlocks.end(); it++) {
            BasicBlock* block = (*it);
            stream << " " << block->tail()->getMemoryAddress();
        }
        stream << ENDL;
    }

    uint32_t Function::countBasicBlocks(){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->countBasicBlocks();
        }
        return 0;
    }

  

    BasicBlock* Function::findBasicBlock(uint64_t addr){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->findBasicBlock(addr);
        }

        return INVALID_PTR;
    }

    BasicBlock* Function::getBasicBlock(uint32_t idx){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->getBasicBlock(idx);
        }
        return INVALID_PTR;
    }

    uint32_t Function::countInstructions(){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->countInstructions();
        }
        return 0;
    }

    Instruction* Function::findInstruction(uint64_t addr){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->findInstruction(addr);
        }
        return INVALID_PTR;
    }

    Instruction* Function::getFunctionEntryInsn(){
        return findInstruction(getMemoryAddress());
    }

    std::vector<Instruction*> Function::getFunctionExitInsns(){
        std::vector<Instruction*> exitInsns;
        std::vector<BasicBlock*> exitBlocks = controlflow->getExitBlocks();
        for (std::vector<BasicBlock*>::const_iterator it = exitBlocks.begin();
          it != exitBlocks.end(); it++) {
            BasicBlock* block = (*it);
            exitInsns.push_back(block->tail());
        }
        return exitInsns;
    }

    Instruction* Function::getInstruction(uint32_t idx){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->getInstruction(idx);
        }
        return INVALID_PTR;
    }

    std::vector<Instruction*> Function::getNextInstructions(Instruction* insn) {
        return getControlFlow()->getNextInstructions(insn);
    }

    InstrumentedFunction::InstrumentedFunction(BaseBinary* b, uint64_t o, 
      uint64_t s, uint64_t a, uint32_t i, Symbol* y, bool isv8, Function* orig)
        : Function(b, o, s, a, i, y, isv8),
          original(orig)
    {
        // Once we've set up the new InstrumentedFunction, 
        // we need to make a copy of the ControlFlow
        // object and so on. 
        // Pass an empty vector of bbs
        std::vector<BasicBlock*> bbs;
        EPAXAssert(IS_VALID_PTR(original), "Control Flow was not set. Can't "
          "create an instrumented version of it.");
        InstrumentedControlFlow* newFlow = new InstrumentedControlFlow(this,
          bbs, original->getControlFlow());
        setControlFlow(newFlow);
    }

    // first argument of function == argNum 1
    void InstrumentedFunction::assignArgumentWithVariableAddress(uint64_t 
      argNum, InstrumentationVariable* var) {
        EPAXAssert(argNum > 0, "Don't know how to handle the arugment # "
          << argNum);
        EPAXAssert(argNum < 3, "Have not tested other arguments");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        // reg <-- address of var
        // TODO there is probably a better way to implement this
        EPAXRegister reg = EPAXRegister_x0;
        switch(argNum) {
            case 1:
                reg = EPAXRegister_x0;
                break;
            case 2:
                reg = EPAXRegister_x1;
                break;
            default:
                ShouldNotArrive;
        }

        instPt->addLoadAddrCommand(reg, var);
    }

    // first argument of function == argNum 1
    void InstrumentedFunction::assignArgumentWithVariableAddressReturn(uint64_t 
      argNum, InstrumentationVariable* var) {
        EPAXAssert(argNum > 0, "Don't know how to handle the arugment # "
          << argNum);
        EPAXAssert(argNum < 3, "Have not tested other arguments");
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }
            // reg <-- address of var
            EPAXRegister reg = EPAXRegister_x0;
            if (argNum == 1)
                reg = EPAXRegister_x0;

            instPt->addLoadAddrCommand(reg, var);

        }
    }

    // first argument of function == argNum 1
    void InstrumentedFunction::assignArgumentWithVariableValue(uint64_t argNum,
      InstrumentationVariable* var) {
        EPAXAssert(argNum > 0, "Don't know how to handle the arugment # "
          << argNum);
        EPAXAssert(argNum < 3, "Have not tested other arguments");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        // x16 <-- address of var
        // regNum <-- value at var
        std::stringstream sstream;
        instPt->addLoadAddrCommand(EPAXRegister_x16, var);

        uint32_t regNum = argNum - 1;
        sstream.str("");
        sstream << "ldr x" << regNum << ", [x16]" << ENDL;
        instPt->addSimpleCommand(sstream.str());
    }

    // first argument of function == argNum 1
    void InstrumentedFunction::assignArgumentWithVariableValueReturn(uint64_t 
      argNum, InstrumentationVariable* var) {
        EPAXAssert(argNum > 0, "Don't know how to handle the arugment # "
          << argNum);
        EPAXAssert(argNum < 3, "Have not tested other arguments");
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }

            // x16 <-- address of var
            // regNum <-- value at var
            std::stringstream sstream;
            instPt->addLoadAddrCommand(EPAXRegister_x16, var);

            uint32_t regNum = argNum - 1;
            sstream.str("");
            sstream << "ldr x" << regNum << ", [x16]" << ENDL;
            instPt->addSimpleCommand(sstream.str());
        }
    }

    void InstrumentedFunction::callLibraryFunction(InstrumentationFunction* 
      instFunc) {

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* call instFunc()
         *    bl instFunc's stub address
         */
        instPt->addCallCommand(instFunc);
    }

    void InstrumentedFunction::callLibraryFunctionReturn(
      InstrumentationFunction* instFunc) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }

            /* call instFunc()
             *    bl instFunc's stub address
             */
            instPt->addCallCommand(instFunc);
        }
    }

    void InstrumentedFunction::closeFile(InstrumentationVariable* fileDescVar) {
        EPAXAssert(countInstructions() > 0, "functions that close files "
          "must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Closing a file with "close()":
         *    x1 <-- address of file descriptor variable
         *    x0 <-- value of x1 (fileDescVar)
         *    x8 <-- close (57)
         *    svc (trigger trap)
         */

        instPt->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        instPt->addSimpleCommand("ldr x0, [x1]");
        instPt->addSimpleCommand("mov x8, #57");
        instPt->addSimpleCommand("svc #0");
        
    }

    bool InstrumentedFunction::entryIsInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0) {
            return false;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        return insnIsInstrumentable(entryInsn, pos);
    }

    bool InstrumentedFunction::returnsAreInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0) {
            return false;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        
        if (exitInsns.size() <= 0) {
            return false;
        }
            
        // If there were no returns we should return false
        bool foundAReturn = false;
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            if (!(exitInsn->isReturn())) {
                continue;
            }
            foundAReturn = true;
            if(!insnIsInstrumentable(exitInsn, pos)) {
                return false;
            }
        }
   
        return foundAReturn;
    }

    void InstrumentedFunction::getRankNumber(Function* commRankFunc, 
      InstrumentationVariable* worldVar, InstrumentationVariable* var,
      InstrumentationVariable* errVar) {
        EPAXAssert(countInstructions() > 0, "functions that get rank # "
          "variables must have instructions.");
        EPAXAssert(IS_VALID_PTR(commRankFunc), "MPI_Comm_rank not defined.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        // First, create the string to branch to MPI_Comm_rank
        std::stringstream branchStream;
        branchStream << "bl " << commRankFunc->getMemoryAddress();

//        if (printFunction->isName("MPI_rank")) {
            /* Finding the rank #
             *    s2 <-- address of worldVar
             *    x1 <-- address of variable (rank number)
             *    x0 <-- value of x2 (MPI_COMM_WORLD)
             *    b MPI_Comm_rank
             */
            instPt->addLoadAddrCommand(EPAXRegister_x2, worldVar);
            instPt->addLoadAddrCommand(EPAXRegister_x1, var);
            instPt->addSimpleCommand("ldr x0, [x2]");
            instPt->addLoadAddrCommand(EPAXRegister_x2, errVar);
            instPt->addSimpleCommand(branchStream.str());
//        } else {
//            /* Printing a variable:
//             *    x3 <-- address of variable
//             *    x2 <-- value at x2 (variable)
//             *    x1 <-- address of format string
//             *    b printf
//             */
//            instPt->addLoadAddrCommand(EPAXRegister_x3, var);
//            instPt->addSimpleCommand("ldr x2, [x3]");
//            instPt->addLoadAddrCommand(EPAXRegister_x1, formatStr);
//            instPt->addSimpleCommand(branchStream.str());
//      }
        
    }

    bool InstrumentedFunction::insnIsInstrumentable(Instruction* insn,
      InsnPosition pos) {
        if (!IS_VALID_PTR(insn)) {
            return false;
        }
        if (insn->isReturn() && pos != InsnPosition_after) {
            return false;
        }
        if (insn->isCall() && pos != InsnPosition_after) {
            return false;
        }
        std::vector<Instruction*> nextInsns;
        if (insn->isCall()) {
            if(insn->hasFallthrough()) {
                Instruction* FTInsn = insn->getFunction()->findInstruction(
                  insn->fallthroughTarget());
                if (!IS_VALID_PTR(FTInsn)) {
                    return false;
                }
                nextInsns.push_back(FTInsn);
            }
        } else {
            nextInsns = insn->getFunction()->getNextInstructions(insn);
            if (nextInsns.size() > 1) {
                return false;
            }
            if (nextInsns.size() == 0 && !insn->isReturn()) {
                return false;
            }
        } 

        return true;
    }

    void InstrumentedFunction::initializeVariableAtOffsetWithAddress(
      InstrumentationVariable* var, InstrumentationVariable* ptr, int64_t 
      offset) {
        EPAXAssert(countInstructions() > 0, "functions that initialize "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Initializing a variable:
         *    x1 <-- address of ptr
         *    x2 <-- address of variable
         *    store x1 at x2 (var + offset)
         */
       

        instPt->addLoadAddrCommand(EPAXRegister_x1, ptr);
        instPt->addLoadAddrCommand(EPAXRegister_x2, var);
        std::stringstream initStream;
        initStream.str("");
        initStream << "str x1, [x2, " << offset << "]";
        instPt->addSimpleCommand(initStream.str());
    }

    void InstrumentedFunction::initializeVariableAtOffsetWithInt(
      InstrumentationVariable* var, int64_t initValue, int64_t offset) {
        EPAXAssert(countInstructions() > 0, "functions that initialize "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Initializing a variable:
         *    x1 <-- initial value
         *    x2 <-- address of variable
         *    store x1 at x2 (var + offset)
         */
       
        // First create string to store initial value
        // mov x1, initValue
        std::stringstream initStream;
        if (initValue <= 0xffff) {
            initStream << "mov x1, " << initValue;
            instPt->addSimpleCommand(initStream.str());
        } else if (initValue <= 0xffffffff) {
            // FIXME
            // Much better to use ADRP here, but don't have insn PC yet
            uint16_t top = initValue >> 16;
            uint16_t bottom = initValue & 0xffff;
            initStream << "movz x1, #0x" << std::hex << top << ", LSL #16";
            instPt->addSimpleCommand(initStream.str());
            initStream.str("");
            initStream << "movk x1, #0x" << std::hex << bottom;
            instPt->addSimpleCommand(initStream.str());
        } else {
            EPAXAssert(false, "Need to implement value 0x" << std::hex 
              << initValue);
        }
        instPt->addLoadAddrCommand(EPAXRegister_x2, var);
        initStream.str("");
        initStream << "str x1, [x2, " << std::dec << offset << "]";
        instPt->addSimpleCommand(initStream.str());
    }

    void InstrumentedFunction::initializeVariableWithInt(
      InstrumentationVariable* var, int64_t initValue) {
        EPAXAssert(countInstructions() > 0, "functions that initialize "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Initializing a variable:
         *    x1 <-- initial value
         *    x2 <-- address of variable
         *    store x1 at x2 (var)
         */
       
        // First create string to store initial value
        // mov x1, initValue
        std::stringstream initStream;
        initStream << "mov x1, " << initValue;

        instPt->addSimpleCommand(initStream.str());
        instPt->addLoadAddrCommand(EPAXRegister_x2, var);
        instPt->addSimpleCommand("str x1, [x2]");
    }

    void InstrumentedFunction::instrumentEntryWithCounter(
      InstrumentationVariable* counterVar, int64_t offset) {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }
        
        /* Incrementing a counter:
         *    x2 <-- address of counterVar
         *    x1 <-- value at x2 (counterVar)
         *    x1 <-- increment by one
         *    store x1 at x2 (counterVar)
         */

        std::stringstream memStream;
        instPt->addLoadAddrCommand(EPAXRegister_x2, counterVar);
        memStream.str("");
        memStream << "ldr x1, [x2, " << std::dec << offset << "]";
        instPt->addSimpleCommand(memStream.str());
        instPt->addSimpleCommand("add x1, x1, 1");
        memStream.str("");
        memStream << "str x1, [x2, " << std::dec << offset << "]";
        instPt->addSimpleCommand(memStream.str());
    }

    void InstrumentedFunction::instrumentEntryWithCounterBB(BasicBlock* bbl,
      InstrumentationVariable* counterVar, int64_t offset) {
        if (countInstructions() <= 0  or bbl->countInstructions() <= 0) {
            return; 
        }
        Instruction* entryInsn = bbl->head();
    
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName()
                << " and block: " << HEX(entryInsn->getMemoryAddress())
                << ". Returning." << ENDL;
            return;
        }

        EPAXAssert(offset % 8 == 0, "Offset must be multiple of 8");
        EPAXAssert(offset <= 32760, "Instrumenting too many BBs");
    
        /* Incrementing a counter:
         *    x2 <-- address of counterVar
         *    x1 <-- value at x2 (counterVar)
         *    x1 <-- increment by one
         *    store x1 at x2 (counterVar)
         */

        std::stringstream memStream;
        instPt->addLoadAddrCommand(EPAXRegister_x2, counterVar);
        memStream.str("");
        memStream << "ldr x1, [x2, " << std::dec << offset << "]";
        instPt->addSimpleCommand(memStream.str());
        instPt->addSimpleCommand("add x1, x1, 1");
        memStream.str("");
        memStream << "str x1, [x2, " << std::dec << offset << "]";
        instPt->addSimpleCommand(memStream.str());
        
        // Debug
        //instPt->addLoadAddrCommand(EPAXRegister_x3, counterVar);
        //instPt->addSimpleCommand("ldr x2, [x3]");
        //instPt->addSimpleCommand("mov x1, 0x420000");
        //instPt->addSimpleCommand("bl 0x400490");
    
    }

  
    void InstrumentedFunction::instrumentEntryWithHWCRead(
      InstrumentationVariable* hwcVar, InstrumentationVariable* fdVar) {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }
        
        /* Read the hardware counter
         *    x2 <-- address of file descriptor (fdVar)
         *    x0 <-- value at x2 (fdVar)
         *    x1 <-- address to read HWC value at (hwcVar)
         *    x2 <-- move size of HWC value (long long = 8)
         *    x8 <-- read() (63)
         *    svc (trigger trap)
         */
  
        instPt->addLoadAddrCommand(EPAXRegister_x2, fdVar);
        instPt->addSimpleCommand("ldr x0, [x2]");
        instPt->addLoadAddrCommand(EPAXRegister_x1, hwcVar);
        instPt->addSimpleCommand("mov x2, #8");
        instPt->addSimpleCommand("mov x8, #63");
        instPt->addSimpleCommand("svc #0");

    }

    void InstrumentedFunction::instrumentEntryWithHWCDiff(
      InstrumentationVariable* startVar, InstrumentationVariable* endVar,
      InstrumentationVariable* diffVar) {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }
            
        /* Calculate the difference between two long longs and accumulate
         * the value.
         *    x0 <-- address of the start variable (startVar)
         *    x1 <-- value at x0 (startVar)
         *    x0 <-- address of the end variable (endVar)
         *    x2 <-- value at x0 (endVar)
         *    x2 <-- x2 - x1
         *
         *    x0 <-- address of the diff variable (diffVar)
         *    x1 <-- value at x0 (diffVar)
         *    x2 <-- x1 + x2
         *    store x2 in at x0 (diffVar)
         */
  
        instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
        instPt->addSimpleCommand("ldr x1, [x0]");
        instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
        instPt->addSimpleCommand("ldr x2, [x0]");
        instPt->addSimpleCommand("sub x2, x2, x1");

        instPt->addLoadAddrCommand(EPAXRegister_x0, diffVar);
        instPt->addSimpleCommand("ldr x1, [x0]");
        instPt->addSimpleCommand("add x2, x1, x2");
        instPt->addSimpleCommand("str x2, [x0]");
    }

    void InstrumentedFunction::instrumentReturnsWithHWCRead(
      InstrumentationVariable* hwcVar, InstrumentationVariable* fdVar) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }

            /* Read the hardware counter
             *    x2 <-- address of file descriptor (fdVar)
             *    x0 <-- value at x2 (fdVar)
             *    x1 <-- address to read HWC value at (hwcVar)
             *    x2 <-- move size of HWC value (long long = 8)
             *    x8 <-- read() (63)
             *    svc (trigger trap)
             */
      
            instPt->addLoadAddrCommand(EPAXRegister_x2, fdVar);
            instPt->addSimpleCommand("ldr x0, [x2]");
            instPt->addLoadAddrCommand(EPAXRegister_x1, hwcVar);
            instPt->addSimpleCommand("mov x2, #8");
            instPt->addSimpleCommand("mov x8, #63");
            instPt->addSimpleCommand("svc #0");
        
        }

    }

    void InstrumentedFunction::instrumentReturnsWithHWCDiff(
      InstrumentationVariable* startVar, InstrumentationVariable* endVar,
      InstrumentationVariable* diffVar) {

        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }
        
            /* Calculate the difference between two long longs and accumulate
             * the value.
             *    x0 <-- address of the start variable (startVar)
             *    x1 <-- value at x0 (startVar)
             *    x0 <-- address of the end variable (endVar)
             *    x2 <-- value at x0 (endVar)
             *    x2 <-- x2 - x1
             *
             *    x0 <-- address of the diff variable (diffVar)
             *    x1 <-- value at x0 (diffVar)
             *    x2 <-- x1 + x2
             *    store x2 in at x0 (diffVar)
             */
  
            instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
            instPt->addSimpleCommand("ldr x1, [x0]");
            instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
            instPt->addSimpleCommand("ldr x2, [x0]");
            instPt->addSimpleCommand("sub x2, x2, x1");

            instPt->addLoadAddrCommand(EPAXRegister_x0, diffVar);
            instPt->addSimpleCommand("ldr x1, [x0]");
            instPt->addSimpleCommand("add x2, x1, x2");
            instPt->addSimpleCommand("str x2, [x0]");
  
        }

    }

    void InstrumentedFunction::instrumentEntryWithNop() {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        instPt->addSimpleCommand("nop");
    }

    void InstrumentedFunction::instrumentExitsWithNop() {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }
            instPt->addSimpleCommand("nop");
        }
    }

    void InstrumentedFunction::instrumentEntryWithStateSquash() {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        std::stringstream sstream;

        // Zero out all registers
        for (uint32_t regNum = 0; regNum <= 30; regNum++) {
          sstream.str("");
          sstream << "mov x" << regNum << ", 0" << ENDL;
          instPt->addSimpleCommand(sstream.str());
          sstream.str("");
          sstream << "fmov d" << regNum << ", 0.0" << ENDL;
          instPt->addSimpleCommand(sstream.str());
        }
        // Zero out flags
        instPt->addSimpleCommand("msr nzcv, x0");
    }

    void InstrumentedFunction::instrumentExitsWithStateSquash() {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }

            instPt->addSimpleCommand("nop");

            // Zero out all registers
            for (uint32_t regNum = 0; regNum <= 30; regNum++) {
              sstream.str("");
              sstream << "mov x" << regNum << ", 0" << ENDL;
              instPt->addSimpleCommand(sstream.str());
              sstream.str("");
              sstream << "fmov d" << regNum << ", 0.0" << ENDL;
              instPt->addSimpleCommand(sstream.str());
            }
            // Zero out flags
            instPt->addSimpleCommand("msr nzcv, x0");
        }
    }

    void InstrumentedFunction::instrumentEntryWithTauPrintEntry(
      Function* entryFunction, InstrumentationVariable* funcNameVar) {
        if (countInstructions() <= 0) {
            return;
        }
        EPAXAssert(IS_VALID_PTR(entryFunction), "Tau Entry function not defined.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        // First, create the string to branch to tau_print_entry_
        std::stringstream branchStream;
        branchStream << "bl " << entryFunction->getMemoryAddress();

        // Then, create the string with the string size to tau_print_entry_
        std::stringstream sizeStream;
        sizeStream << "mov x1, " << funcNameVar->getVariableSize();

        /* Passing string vary to tau_print_entry:
         *    x0 <-- address of string variable
     *    x1 <-- length of string variable
         *    b tau_print_entry_
         */
        instPt->addLoadAddrCommand(EPAXRegister_x0, funcNameVar);
        instPt->addSimpleCommand(sizeStream.str());
        instPt->addSimpleCommand(branchStream.str());
        
    }

    void InstrumentedFunction::instrumentReturnsWithTauPrintExit(
      Function* exitFunction, InstrumentationVariable* funcNameVar) {
        if (countInstructions() <= 0) {
            return;
        }
        EPAXAssert(IS_VALID_PTR(exitFunction), "Tau exit function not defined.");

        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;

        // First, create the string to branch to tau_print_entry_
        std::stringstream branchStream;
        branchStream << "bl " << exitFunction->getMemoryAddress();

        // Then, create the string with the string size to tau_print_entry_
        std::stringstream sizeStream;
        sizeStream << "mov x1, " << funcNameVar->getVariableSize();
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }

            /* Passing string vary to tau_print_exit:
             *    x0 <-- address of string variable
         *    x1 <-- length of string variable
             *    b tau_print_exit_
             */
            instPt->addLoadAddrCommand(EPAXRegister_x0, funcNameVar);
            instPt->addSimpleCommand(sizeStream.str());
            instPt->addSimpleCommand(branchStream.str());
        
        }
        
    }


    void InstrumentedFunction::instrumentEntryWithTimer(
      InstrumentationVariable* timerVar) {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }
        
        /* Call "clock_gettime()" and store the value in a timespec variable
         *    x1 <-- address of timespec variable (timerVar)
         *    x0 <-- pass CLOCK_REALTIME (0)
         *    x8 <-- clock_gettime() (113)
         *    svc (trigger trap)
         *    Done! clock_gettime stores the variable for us
         */
  
        instPt->addLoadAddrCommand(EPAXRegister_x1, timerVar);
        instPt->addSimpleCommand("mov x0, #0");
        instPt->addSimpleCommand("mov x8, #113");
        instPt->addSimpleCommand("svc #0");

    }

    void InstrumentedFunction::instrumentEntryWithTimeDiff(
      InstrumentationVariable* startVar, InstrumentationVariable* endVar,
      InstrumentationVariable* diffVar, int64_t diffOffset) {
        if (countInstructions() <= 0) {
            return;
        }
        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }
            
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
        std::stringstream commandStream;
        instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
        instPt->addSimpleCommand("ldr x9, [x0,#8]");
        instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
        instPt->addSimpleCommand("ldr x10, [x0,#8]");
        instPt->addSimpleCommand("sub x9, x10, x9");
        instPt->addSimpleCommand("scvtf d9, x9");
        // Split 1 billion in half because the immediate is too big
        instPt->addSimpleCommand("mov x0, #0x3b9a0000");
        instPt->addSimpleCommand("mov x1, #0x0000ca00");
        instPt->addSimpleCommand("add x1, x1, x0");
        instPt->addSimpleCommand("scvtf d1, x1");
        instPt->addSimpleCommand("fdiv d9, d9, d1");

        instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
        instPt->addSimpleCommand("ldr x10, [x0]");
        instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
        instPt->addSimpleCommand("ldr x11, [x0]");
        instPt->addSimpleCommand("sub x10, x11, x10");
        instPt->addSimpleCommand("scvtf d10, x10");
  
        instPt->addSimpleCommand("fadd d9, d9, d10");
        instPt->addLoadAddrCommand(EPAXRegister_x0, diffVar);
        commandStream << "ldr d10, [x0, #" << std::dec << diffOffset
          << "]";
        instPt->addSimpleCommand(commandStream.str());
        instPt->addSimpleCommand("fadd d9, d9, d10");
        commandStream.str("");
        commandStream << "str d9, [x0, #" << std::dec << diffOffset
          << "]";
        instPt->addSimpleCommand(commandStream.str());
    }

    void InstrumentedFunction::instrumentReturnsWithTimer(
      InstrumentationVariable* timerVar) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }
        
            /* Call "clock_gettime()" and store the value in a timespec variable
             *    x1 <-- address of timespec variable (timerVar)
             *    x0 <-- pass CLOCK_REALTIME (0)
             *    x8 <-- clock_gettime() (113)
             *    svc (trigger trap)
             *    Done! clock_gettime stores the variable for us
             */
  
            instPt->addLoadAddrCommand(EPAXRegister_x1, timerVar);
            instPt->addSimpleCommand("mov x0, #0");
            instPt->addSimpleCommand("mov x8, #113");
            instPt->addSimpleCommand("svc #0");
        }

    }

    void InstrumentedFunction::instrumentReturnsWithTimeDiff(
      InstrumentationVariable* startVar, InstrumentationVariable* endVar,
      InstrumentationVariable* diffVar, int64_t diffOffset) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<Instruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;
            
        for (std::vector<Instruction*>::const_iterator it = exitInsns.begin();
          it != exitInsns.end(); it++) {
            
            Instruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut << "Didn't find inst point for " << getName() 
                  << ". Returning." << ENDL;
                return;
            }
        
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
  
            std::stringstream commandStream;
            instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
            instPt->addSimpleCommand("ldr x9, [x0,#8]");
            instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
            instPt->addSimpleCommand("ldr x10, [x0,#8]");
            instPt->addSimpleCommand("sub x9, x10, x9");
            instPt->addSimpleCommand("scvtf d9, x9");
            // Split 1 billion in half because the immediate is too big
            instPt->addSimpleCommand("mov x0, #0x3b9a0000");
            instPt->addSimpleCommand("mov x1, #0x0000ca00");
            instPt->addSimpleCommand("add x1, x1, x0");
            instPt->addSimpleCommand("scvtf d1, x1");
            instPt->addSimpleCommand("fdiv d9, d9, d1");

            instPt->addLoadAddrCommand(EPAXRegister_x0, startVar);
            instPt->addSimpleCommand("ldr x10, [x0]");
            instPt->addLoadAddrCommand(EPAXRegister_x0, endVar);
            instPt->addSimpleCommand("ldr x11, [x0]");
            instPt->addSimpleCommand("sub x10, x11, x10");
            instPt->addSimpleCommand("scvtf d10, x10");
  
            instPt->addSimpleCommand("fadd d9, d9, d10");
            instPt->addLoadAddrCommand(EPAXRegister_x0, diffVar);
            commandStream << "ldr d10, [x0, #" << std::dec << diffOffset
              << "]";
            instPt->addSimpleCommand(commandStream.str());
            instPt->addSimpleCommand("fadd d9, d9, d10");
            commandStream.str("");
            commandStream << "str d9, [x0, #" << std::dec << diffOffset
              << "]";
            instPt->addSimpleCommand(commandStream.str());
  
        }

    }

    // TODO: can we know how many insns we will need before this?
    InstrumentationPoint* InstrumentedFunction::instrumentInstruction(
      Instruction* insn, InsnPosition pos) {

        EPAXAssert(IS_VALID_PTR(insn), "Can't instrument a NULL instruction.");
    
        if (insn->isReturn() && pos != InsnPosition_after) {
            EPAXErr << "    Instrumenting instruction @ " 
              << insn->getMemoryAddress() << " which is a return. "
              "Instrumentation instructions must be executed before the "
              "return...skipping it." << ENDL;
            return INVALID_PTR;
        }
        if (insn->isCall() && pos != InsnPosition_after) {
            EPAXErr << "    Instrumenting instruction @ " 
              << insn->getMemoryAddress() << " which is a function call. "
              "Instrumentation instructions must be executed before the "
              "function call...skipping it." << ENDL;
            return INVALID_PTR;
        }
        std::vector<Instruction*> nextInsns;
        // Branches can only be 1 MB apart...//TODO is there a better way to
        // handle this?
        if (insn->isCall()) {
            // Calls with links (those that will have an associated return
            // statement) are going to return back to the instrumentation. 
            // Therefore, the instrumentation will need to branch back to
            // the fallthrough instrumction
            // Conditional branches will either leave or go to the fallthrough
            // instruction
            if (insn->hasFallthrough()) {
                Instruction* FTInsn = insn->getFunction()->findInstruction(
                  insn->fallthroughTarget());
                if (!IS_VALID_PTR(FTInsn)) {
                  EPAXOut << "  Could not find fallthrough instruction for "
                    "the instrumented function call @ " << 
                    insn->getMemoryAddress() << "... skipping..." << ENDL;
                  return INVALID_PTR;
                }
                nextInsns.push_back(FTInsn);
            }
        } else {
            nextInsns = insn->getFunction()->getNextInstructions(insn);
        }
        if (nextInsns.size() > 1) {
            return INVALID_PTR;
        }
        if (nextInsns.size() == 0 && !insn->isReturn()) {
            EPAXOut << "  Insn has 0 next insn and is not a return..."
              "skipping..." << ENDL;
            return INVALID_PTR;
        }
 
        InstrumentationPoint* instPt = new InstrumentationPoint(
          getBinary(), insn, pos);

        // Next set the instruction that the instrumentation point will
        // be going back to
        if (nextInsns.size() == 0) {
            // TODO: handle case where functions end...weirdly
            EPAXAssert(insn->isReturn(), "Currently can't handle 0 next "
              "instructions if original instruction isn't a return.");
            instPt->setTrampolineBackInsn(INVALID_PTR);
        } else {            
            instPt->setTrampolineBackInsn(nextInsns.front());
        }
/*    
        // We're going to need addresses before we can assemble the 
        // instructions. Thus, we will just store the assembly strings we 
        // want to put in the instrumentation code and we will assemble
        // later
        for (std::vector<std::vector<std::string>>::const_iterator it = 
          assembly.begin(); it != assembly.end(); it++) {
            std::vector<std::string> insnString = (*it);
            EPAXAssert(insnString.size() > 0, "Attempting to add an "
              "instrumentation insn with no assembly!");
            instPt->addAssembly(insnString);
        }
*/
        getBinary()->addInstrumentationPoint(instPt);
        return instPt;
    }

    void InstrumentedFunction::openHWCFD(InstrumentationVariable* perfAttrVar, 
      InstrumentationVariable* hwcFd) {
        EPAXAssert(countInstructions() > 0, "functions that open files "
          "(descriptors) must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Use "perf_event_open()" to initialize hardware counters and get
         * a file descriptor 
         *    x0 <-- address perfAttr
         *    w1 <-- 0 (pid = 0 --> calling process/thread)
         *    w2 <-- -1 (cpu = -1 --> any cpu)
         *    w3 <-- -1 (for event groups, -1 is leader)
         *    w4 <-- 0 (flags)
         *    x8 <-- perf_event_open (241)
         *    svc (trigger trap)
         *    x0 --> will contain file descriptor
         *    x1 <-- address of file descriptor variable
         *    store x0 at x1 (hwcFd)
         */

        instPt->addLoadAddrCommand(EPAXRegister_x0, perfAttrVar);
        instPt->addSimpleCommand("mov w1, #0");
        instPt->addSimpleCommand("mov w2, #-1");
        instPt->addSimpleCommand("mov w3, #-1");
        instPt->addSimpleCommand("mov w4, #0");
        instPt->addSimpleCommand("mov x8, #241");
        instPt->addSimpleCommand("svc #0");
        instPt->addLoadAddrCommand(EPAXRegister_x1, hwcFd);
        instPt->addSimpleCommand("str x0, [x1]");
    }

    void InstrumentedFunction::openTruncatedFile(
      InstrumentationVariable* fileNameVar, 
      InstrumentationVariable* fileDescVar) {
        EPAXAssert(countInstructions() > 0, "functions that open files "
          "must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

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

        instPt->addSimpleCommand("mov x0, #-100");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileNameVar);
        instPt->addSimpleCommand("mov x2, #577");
        instPt->addSimpleCommand("mov x3, #0x1c0");
        instPt->addSimpleCommand("mov x8, #56");
        instPt->addSimpleCommand("svc #0");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        instPt->addSimpleCommand("str x0, [x1]");
        
    }

    void InstrumentedFunction::openTruncatedFileForMPI(
      InstrumentationVariable* fileNameVar, 
      InstrumentationVariable* fileDescVar,
      InstrumentationVariable* rankAddr, uint64_t byteToOverwrite) {
        EPAXAssert(countInstructions() > 0, "functions that open files "
          "must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Opening a file with "openat()" and modifying file name to be 
         * unique:
         *    x1 <-- address of file name
         *    x2 <-- address of rank address
         *    x3 <-- address of rank #
         *    x4 <-- value of rank #
         *    x4 <-- x4 + 'a'
         *    x5 <-- value of file name?
         *    x5 <-- x5 + x4?
         *    store x5 at x1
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
/*
        // Want to load/store from byte provided by user
        std::stringstream loadStream, storeStream;
        loadStream << "ldr w5, [x1, #" << byteToOverwrite << "]";      
        storeStream << "str w5, [x1, #" << byteToOverwrite << "]";      
        
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileNameVar);
        instPt->addLoadAddrCommand(EPAXRegister_x2, rankAddr);
        instPt->addSimpleCommand("ldr x3, [x2]");
        instPt->addSimpleCommand("ldr w4, [x3]");
        instPt->addSimpleCommand(loadStream.str());
        instPt->addSimpleCommand("add x5, x5, x4");
        instPt->addSimpleCommand(storeStream.str());


        instPt->addSimpleCommand("mov x0, #-100");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileNameVar);
        instPt->addSimpleCommand("mov x2, #577");
        instPt->addSimpleCommand("mov x3, #0x1c0");
        instPt->addSimpleCommand("mov x8, #56");
        instPt->addSimpleCommand("svc #0");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        instPt->addSimpleCommand("str x0, [x1]");
  */      
        std::stringstream loadStream, storeStream;
        loadStream << "ldr w5, [x1, #" << byteToOverwrite << "]";      
        storeStream << "str w5, [x1, #" << byteToOverwrite << "]";      
        
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileNameVar);
        instPt->addLoadAddrCommand(EPAXRegister_x3, rankAddr);
        //instPt->addSimpleCommand("ldr x3, [x2]");
        instPt->addSimpleCommand("ldr w4, [x3]");
        instPt->addSimpleCommand(loadStream.str());
        instPt->addSimpleCommand("add x5, x5, x4");
        instPt->addSimpleCommand(storeStream.str());


        instPt->addSimpleCommand("mov x0, #-100");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileNameVar);
        instPt->addSimpleCommand("mov x2, #577");
        instPt->addSimpleCommand("mov x3, #0x1c0");
        instPt->addSimpleCommand("mov x8, #56");
        instPt->addSimpleCommand("svc #0");
        instPt->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        instPt->addSimpleCommand("str x0, [x1]");
    }

    void InstrumentedFunction::printNonStringVariable(
      Function* printFunction, InstrumentationVariable* formatStr, 
      InstrumentationVariable* var) {
        EPAXAssert(countInstructions() > 0, "functions that print "
          "variables must have instructions.");
        EPAXAssert(IS_VALID_PTR(printFunction), "Print function not defined.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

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
            instPt->addLoadAddrCommand(EPAXRegister_x2, var);
            instPt->addSimpleCommand("ldr x1, [x2]");
            instPt->addLoadAddrCommand(EPAXRegister_x0, formatStr);
            instPt->addSimpleCommand(branchStream.str());
        } else {
            /* Printing a variable:
             *    x3 <-- address of variable
             *    x2 <-- value at x2 (variable)
             *    x1 <-- address of format string
             *    b printf
             */
            instPt->addLoadAddrCommand(EPAXRegister_x3, var);
            instPt->addSimpleCommand("ldr x2, [x3]");
            instPt->addLoadAddrCommand(EPAXRegister_x1, formatStr);
            instPt->addSimpleCommand(branchStream.str());
      }
        
    }
    

    void InstrumentedFunction::printStringVariable(
      Function* printFunction, InstrumentationVariable* formatStr, 
      InstrumentationVariable* var) {
        EPAXAssert(countInstructions() > 0, "functions that print "
          "variables must have instructions.");
        EPAXAssert(IS_VALID_PTR(printFunction), "Print function not defined.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        // First, create the string to branch to printf
        std::stringstream branchStream;
        branchStream << "bl " << printFunction->getMemoryAddress();

        if (printFunction->isName("printf")) {
            /* Printing a variable:
             *    x1 <-- address of string variable
             *    x0 <-- address of format string
             *    b printf
             */
            instPt->addLoadAddrCommand(EPAXRegister_x1, var);
            instPt->addLoadAddrCommand(EPAXRegister_x0, formatStr);
            instPt->addSimpleCommand(branchStream.str());
        } else {
            /* Printing a variable:
             *    x2 <-- address of string variable
             *    x1 <-- address of format string
             *    b printf
             */
            instPt->addLoadAddrCommand(EPAXRegister_x2, var);
            instPt->addLoadAddrCommand(EPAXRegister_x1, formatStr);
            instPt->addSimpleCommand(branchStream.str());
        }
        
    }

    void InstrumentedFunction::setHWCConfig(InstrumentationVariable* 
      perfAttrVar, uint64_t newConfig) {
        EPAXAssert(countInstructions() > 0, "functions that set HWC "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Set perfAttr.config = newConfig
         *    x0 <-- address perfAttr
         *    x1 <-- newConfig
         *    store x1 at [x0 + 8]
         */

        // Create string to store config #
        std::stringstream configNumStr;
        configNumStr << "mov x1, " << newConfig;

        instPt->addLoadAddrCommand(EPAXRegister_x0, perfAttrVar);
        instPt->addSimpleCommand(configNumStr.str());
        instPt->addSimpleCommand("str x1, [x0,#8]");
    }

    void InstrumentedFunction::setHWCType(InstrumentationVariable* 
      perfAttrVar, uint32_t newType) {
        EPAXAssert(countInstructions() > 0, "functions that set HWC "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Set perfAttr.type = newType
         *    x0 <-- address perfAttr
         *    x1 <-- newType
         *    store x1 at [x0]
         */

        // Create string to store type #
        std::stringstream typeNumStr;
        typeNumStr << "mov x1, " << newType;

        instPt->addLoadAddrCommand(EPAXRegister_x0, perfAttrVar);
        instPt->addSimpleCommand(typeNumStr.str());
        instPt->addSimpleCommand("str x1, [x0]");
    }

    void InstrumentedFunction::storeMPIWorldAddress(
      InstrumentationVariable* worldVar) {
        EPAXAssert(countInstructions() > 0, "functions that store MPI "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Storing the rank address (should be where x1 was saved to stack)
         *    x2 <-- sp + 512
         *    x0, x1 <-- ldp at x2 
         *    x1 <-- address of MPI_COMM_WORLD
         *    store x0 at x1
         */
        instPt->addSimpleCommand("add x2, sp, #512");
        instPt->addSimpleCommand("ldp x0, x1, [x2]");
        instPt->addLoadAddrCommand(EPAXRegister_x1, worldVar);
        instPt->addSimpleCommand("str x0, [x1]");
    }

    void InstrumentedFunction::storeRankAddress(
      InstrumentationVariable* rankAddrVar) {
        EPAXAssert(countInstructions() > 0, "functions that store a rank addr "
          "variables must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Storing the rank address (should be where x1 was saved to stack)
         *    x2 <-- sp + 512
         *    x0, x1 <-- ldp at x2 
         *    x0 <-- address of rankAddrVar
         *    store x1 at x0
         */
        instPt->addSimpleCommand("add x2, sp, #512");
        instPt->addSimpleCommand("ldp x0, x1, [x2]");
        instPt->addLoadAddrCommand(EPAXRegister_x0, rankAddrVar);
        instPt->addSimpleCommand("str x1, [x0]");
    }
    
    void InstrumentedFunction::writeVariableToFile(
      InstrumentationVariable* fileDescVar,
      InstrumentationVariable* var) {
        EPAXAssert(countInstructions() > 0, "functions that write to files "
          "must have instructions.");

        Instruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut << "Didn't find inst point for " << getName() 
              << ". Returning." << ENDL;
            return;
        }

        /* Writing a variable to a file with "write()":
         *    x1 <-- address of file descriptor variable
         *    x0 <-- value of x1 (fileDescVar)
         *    x1 <-- address of variable to write
         *    x2 <-- number of bytes to write
         *    x8 <-- write (64)
         *    svc (trigger trap)
         */

        // First figure out how many bytes will be written
        std::stringstream numBytesStream;
        numBytesStream << "mov x2, " << var->getNumBytes();

        instPt->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        instPt->addSimpleCommand("ldr x0, [x1]");
        instPt->addLoadAddrCommand(EPAXRegister_x1, var);
        instPt->addSimpleCommand(numBytesStream.str());
        instPt->addSimpleCommand("mov x8, #64");
        instPt->addSimpleCommand("svc #0");
        
    }

} // namespace EPAX
