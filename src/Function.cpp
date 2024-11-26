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
#include "BaseClass.hpp"

#include "BasicBlock.hpp"
#include "ControlFlow.hpp"
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "InputFile.hpp"
#include "OutputFile.hpp"
#include "Instruction.hpp"
#include "InstrumentationCommand.hpp"
#include "InstrumentationPoint.hpp"

namespace EPAX {

    DetachedText::DetachedText(BaseBinary* b, uint64_t o, uint64_t s, 
      uint64_t a, uint32_t i)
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

        std::vector<DetailedInstruction*> insns;
        fastmap<uint64_t, uint32_t>::map insn_map;

        DisasmMode mode = disassembleMode();

        // TODO: seems like this should be a member of Function instead
        DetailedInstruction::disassemble(buf, getMemoryAddress(), limit, insns,
          insn_map, mode, this, isARMv8);

        delete[] buf;

        // no instructions found
        if (insns.size() == 0){
            return;
        }

        // find block leaders, the first instruction in a basic block
        // Simultaneously check for and create links
        // this vector is the length of the number of instructions in the func
        std::vector<bool> leaders;
        leaders.push_back(true);
        for (uint32_t i = 1; i < insns.size(); i++){
            leaders.push_back(false);
        }
        for (auto it = insns.begin(); it != insns.end(); it++) {
            DetailedInstruction* insn = (*it);

            Link* insnLink = insn->generateLinkTo();
            if (IS_VALID_PTR(insnLink))
                insnLinks.push_back(insnLink);

            if (insn->isBranch()){

                // the instruction after a branch is a leader
                // ft is fallthrough
                uint64_t ft = insn->getMemoryAddress() + insn->getMemorySize();

                if (inRange(ft)){
                    // look up the index in leaders based on virtual address
                    leaders[insn_map[ft]] = true;
                } 

                // branch target is a leader
                uint64_t tgt = insn->getBranchTarget();
                if (inRange(tgt)){
                    // look up the index in leaders based on virtual address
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

    Function::Function(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a,
      uint32_t i, Symbol* y, HashBase& h, bool isv8)
        : DetachedText(b, o, s, a, i),
          SymbolBase(y),
          EPAXExport(EPAXExportClass_FUNC),
          controlflow(INVALID_PTR),
          hash(INVALID_PTR),
          isARMv8(isv8),
          relocatable(true)  // Set to true until proven otherwise
    {
        hash = new FunctionHash(h, i);
        if (IS_VALID_PTR(getSymbol())){
            EPAXAssert(getSymbol()->isFunction(), "Functions have to be tied to"
              " function symbols");
        }
    }

    Function::~Function(){
        if (IS_VALID_PTR(hash))
            delete hash;
        if (IS_VALID_PTR(controlflow))
            delete controlflow;
    }

    void Function::computeLiveness() {
        if (IS_VALID_PTR(controlflow))
            controlflow->computeLiveness();
    }

    void Function::disassemble(){
        std::vector<BasicBlock*> bbs;
        disasm(bbs);
        controlflow = new ControlFlow(this, bbs);
    }

    // Go through the function and check for conditions that make the 
    // function unrelocatable. Set the bool and return it.
    bool Function::checkIfRelocatable() {
        relocatable = true;
        // Go through instructions and check for unrelocatable ones
        for (uint32_t i = 0; i < countInstructions(); i++) {
            DetailedInstruction* insn = getInstruction(i);
            if (!(insn->isRelocatable())) {
                relocatable = false;
                return relocatable;
            }
        }

        return relocatable;
    }

    void Function::emit(){
        // Instructions/BBs do not have FileBase's associated with them
        // Instead of passing a file and OutputFile, just grab the bytes for 
        // each instruction and then emit them
        // TODO: Probably could be optimized a bit
        std::vector<uint8_t> bytesInFunction;
        for (uint32_t i = 0; i < countInstructions(); i++) {
            DetailedInstruction* insn = getInstruction(i);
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

    uint32_t Function::countBranches() {
        uint32_t numBranches = 0;
        for (int i = 0; i < countInstructions(); i++) {
            DetailedInstruction* insn = getInstruction(i);
            if (insn->isBranch())
                numBranches++;
        }
        return numBranches;
    }

    uint32_t Function::countInstructions(){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->countInstructions();
        }
        return 0;
    }

    DetailedInstruction* Function::findInstruction(uint64_t addr){
        if (IS_VALID_PTR(controlflow)){
            return controlflow->findInstruction(addr);
        }
        return INVALID_PTR;
    }

    DetailedInstruction* Function::getFunctionEntryInsn(){
        return findInstruction(getMemoryAddress());
    }

    std::vector<DetailedInstruction*> Function::getFunctionExitInsns(){
        std::vector<DetailedInstruction*> exitInsns;
        std::vector<BasicBlock*> exitBlocks = controlflow->getExitBlocks();
        for (std::vector<BasicBlock*>::const_iterator it = exitBlocks.begin();
          it != exitBlocks.end(); it++) {
            BasicBlock* block = (*it);
            exitInsns.push_back(block->tail());
        }
        return exitInsns;
    }

    uint64_t Function::getHash() {
        return hash->getHash();
    }

    DetailedInstruction* Function::getInstruction(uint32_t idx) {
        if (IS_VALID_PTR(controlflow)){
            return controlflow->getInstruction(idx);
        }
        return INVALID_PTR;
    }

    DetailedInstruction* Function::getLastInstruction() {
        uint32_t lastInsnIndex = countInstructions() - 1;
        return getInstruction(lastInsnIndex);
    }

    std::vector<DetailedInstruction*> Function::getNextInstructions(
      DetailedInstruction* insn) {
        return getControlFlow()->getNextInstructions(insn);
    }

    void Function::updateHash() {
        hash->update(getIndex());
    }

    // Wedge the function by the given amount
    void Function::wedge(int64_t wedgeSize) {
        // Update this function's address
        wedgeMemoryAddress(wedgeSize);

        // Update Basic Blocks -- This will update instructions
        for (auto i = 0; i < countBasicBlocks(); i++) {
            BasicBlock* bb = getBasicBlock(i);
            bb->wedge(wedgeSize);
        }
    }

    InstrumentedFunction::InstrumentedFunction(BaseBinary* b, uint64_t o, 
      uint64_t s, uint64_t a, uint32_t i, Symbol* y, HashBase& h, bool isv8,
      Function* orig)
        : Function(b, o, s, a, i, y, h, isv8),
        original(orig)
    {
        // Once we've set up the new InstrumentedFunction, 
        // we need to make a copy of the ControlFlow
        // object and so on. 
        // Pass an empty vector of bbs
        std::vector<BasicBlock*> bbs;
        EPAXAssert(IS_VALID_PTR(orig), "Funcion was not set. Can't "
          "create an instrumented version of it.");
        EPAXAssert(IS_VALID_PTR(orig->getControlFlow()), "Control Flow was not "
          "set. Can't create an instrumented version of it.");
        InstrumentedControlFlow* newFlow = new InstrumentedControlFlow(this,
          bbs, orig->getControlFlow());
        setControlFlow(newFlow);
        relocatable = orig->isRelocatable();
        // ORIG-TODO
    }

    void InstrumentedFunction::deleteOriginals() {
        ((InstrumentedControlFlow*)controlflow)->deleteOriginals();
        original = nullptr;
    }

    bool InstrumentedFunction::entryIsInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0) {
            return false;
        }
        DetailedInstruction* entryInsn = getFunctionEntryInsn();
        return insnIsInstrumentable(entryInsn, pos);
    }

    // See comment at instrumentReturnsWithSnippet: instrument returns as
    // well as unconditional branches that leave the function
    bool InstrumentedFunction::returnsAreInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0) {
            return false;
        }
        std::vector<DetailedInstruction*> exitInsns = getFunctionExitInsns();
        
        if (exitInsns.size() <= 0) {
            return false;
        }
            
        // If there were no returns we should return false
        bool foundAReturn = false;
        for (std::vector<DetailedInstruction*>::const_iterator 
          it = exitInsns.begin(); it != exitInsns.end(); it++) {
            
            DetailedInstruction* exitInsn = (*it);
            // Instrument exits that are returns or unconditional jumps
            if (exitInsn->isReturn() || exitInsn->isUnconditionalJump())
                foundAReturn = true;
            // Not instrumenting other exit types
            else
                continue;
            if(!insnIsInstrumentable(exitInsn, pos)) {
                return false;
            }
        }
   
        return foundAReturn;
    }

    bool InstrumentedFunction::insnIsInstrumentable(DetailedInstruction* insn,
      InsnPosition pos) {
        return getBinary()->insnIsInstrumentable(insn, pos);
    }

    void InstrumentedFunction::instrumentEntryWithSnippet(
      InstrumentationSnippet* snippet, bool makeDynamic, uint64_t dynamicKey) {
        if (countInstructions() <= 0) {
            return;
        }
        DetailedInstruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after, makeDynamic, dynamicKey);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for " << getName() 
              << ". Returning.");
            return;
        }

        snippet->insertInstructions(instPt);
    }

    void InstrumentedFunction::instrumentExitsWithSnippet(
      InstrumentationSnippet* snippet, bool makeDynamic, uint64_t dynamicKey) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<DetailedInstruction*> exitInsns = getFunctionExitInsns();
        for (std::vector<DetailedInstruction*>::const_iterator 
          it = exitInsns.begin(); it != exitInsns.end(); it++) {
            
            DetailedInstruction* exitInsn = (*it);
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
              InsnPosition_after, makeDynamic, dynamicKey);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut("Didn't find inst point for " << getName() 
                  << ". Returning.");
                return;
            }
            snippet->insertInstructions(instPt);
        }
    }

    // Issue #59 showed that there are a number of functions without returns.
    // They call other functions through unconditional branches which execute
    // the return. Updating this function to look for "permanent exits", i.e.
    // returns and unconditional branches outside the function
    void InstrumentedFunction::instrumentReturnsWithSnippet(
      InstrumentationSnippet* snippet, bool makeDynamic, uint64_t dynamicKey) {
        if (countInstructions() <= 0) {
            return;
        }
        std::vector<DetailedInstruction*> exitInsns = getFunctionExitInsns();
            
        for (std::vector<DetailedInstruction*>::const_iterator 
          it = exitInsns.begin(); it != exitInsns.end(); it++) {
            
            DetailedInstruction* exitInsn = (*it);
            // Instrument exits that are returns or unconditional jumps
            if (exitInsn->isReturn() || exitInsn->isUnconditionalJump()) {
                InstrumentationPoint* instPt = instrumentInstruction(exitInsn, 
                  InsnPosition_after, makeDynamic, dynamicKey);
                if (!IS_VALID_PTR(instPt)) {
                    EPAXOut("Didn't find inst point for " << getName() 
                      << ". Returning.");
                    return;
                }
                snippet->insertInstructions(instPt);
            // Not instrumenting other exit types
            } else
                continue;
        }
    }

    void InstrumentedFunction::instrumentEntryWithTauPrintEntry(
      Function* entryFunction, InstrumentationVariable* funcNameVar) {
        if (countInstructions() <= 0) {
            return;
        }
        EPAXAssert(IS_VALID_PTR(entryFunction), "Tau Entry function not defined.");

        DetailedInstruction* entryInsn = getFunctionEntryInsn();
        InstrumentationPoint* instPt = instrumentInstruction(entryInsn, 
          InsnPosition_after, false, 0);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for " << getName() 
              << ". Returning.");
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

        std::vector<DetailedInstruction*> exitInsns = getFunctionExitInsns();
        std::stringstream sstream;

        // First, create the string to branch to tau_print_entry_
        std::stringstream branchStream;
        branchStream << "bl " << exitFunction->getMemoryAddress();

        // Then, create the string with the string size to tau_print_entry_
        std::stringstream sizeStream;
        sizeStream << "mov x1, " << funcNameVar->getVariableSize();
            
        for (std::vector<DetailedInstruction*>::const_iterator 
          it = exitInsns.begin(); it != exitInsns.end(); it++) {
            
            DetailedInstruction* exitInsn = (*it);
            // Only instrument returns
            if (!(exitInsn->isReturn())) {
                continue;
            }
            InstrumentationPoint* instPt = instrumentInstruction(exitInsn,
              InsnPosition_after, false, 0);
            if (!IS_VALID_PTR(instPt)) {
                EPAXOut("Didn't find inst point for " << getName() 
                  << ". Returning.");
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

    InstrumentationPoint* InstrumentedFunction::instrumentInstruction(
      DetailedInstruction* insn, InsnPosition pos, bool makeDynamic, uint64_t
      dynamicKey) {
        return getBinary()->instrumentInstruction(insn, pos, makeDynamic,
          dynamicKey);
    }

} // namespace EPAX
