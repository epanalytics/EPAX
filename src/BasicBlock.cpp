/**
 * @file BasicBlock.cpp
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
#include "Binary.hpp"
#include "Instruction.hpp"
#include "CapstoneInstruction.hpp"
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "InstrumentationCommand.hpp"
#include "InstrumentationPoint.hpp"

namespace EPAX {
 
    BasicBlock::BasicBlock(Function* f, uint64_t a, uint32_t i)
        : MemoryBase(a, 0),
          IndexBase(i),
          EPAXExport(EPAXExportClass_BBL),
          hash(INVALID_PTR),
          function(f),
          loop(INVALID_PTR),
          reachable(true)
    {
        EPAXAssert(IS_VALID_PTR(f), "No function for this block");
        hash = new BlockHash(*(f->getFunctionHash()), i);
    }

    BasicBlock::~BasicBlock(){
        for (auto it = instructions.begin(); it != instructions.end(); it++) {
            DetailedInstruction* insn = (*it);
            delete insn;
        }
        if (IS_VALID_PTR(hash))
            delete hash;
    }

    void BasicBlock::addSource(BasicBlock* bb){
        sources.push_back(bb);
    }

    void BasicBlock::addTarget(BasicBlock* bb){
        targets.push_back(bb);
    }

    /* This function counts only the loads and stores. It does not include
     * software prefetches. This does not call the internal function is memop,
     * it only calls isLoad and isStore.
     */
    uint32_t BasicBlock::countMemops(){
        uint32_t insnCount = this->countInstructions();
        uint32_t memOpCount = 0;
        for (uint32_t i=0;i<insnCount;i++) {
            DetailedInstruction* curInsn = getInstruction(i);
            // curInsn->isMemop() includes prefetches which we want to ignore
            // for now.
            if (curInsn->isLoad() || curInsn->isStore()) {
                memOpCount++;
            }
        }
        return memOpCount;
    }

    uint32_t BasicBlock::countPredicatedInsns(){
        uint32_t insnCount = this->countInstructions();
        uint32_t predCount = 0;
        for (uint32_t i=0;i<insnCount;i++) {
            DetailedInstruction* curInsn = getInstruction(i);
            if (curInsn->isPredicated()) {
                predCount++;
            }
        }
        return predCount;
    }

    uint64_t BasicBlock::getHash() {
        return hash->getHash();
    }

    BasicBlock* BasicBlock::getSource(uint32_t idx){
        if (idx < sources.size()){
            return sources[idx];
        }
        return INVALID_PTR;
    }

    BasicBlock* BasicBlock::getTarget(uint32_t idx){
        if (idx < targets.size()){
            return targets[idx];
        }
        return INVALID_PTR;
    }

    DetailedInstruction* BasicBlock::head() {
        if (instructions.size() == 0){
            return INVALID_PTR;
        }
        return instructions.front();
    }

    DetailedInstruction* BasicBlock::tail() {
        if (instructions.size() == 0){
            return INVALID_PTR;
        }
        return instructions.back();
    }

    DetailedInstruction* BasicBlock::findInstruction(uint64_t addr) {
        if (instructions.size() == 0 || !inRange(addr)) {
            return INVALID_PTR;
        }
        // TODO: binary search?
        for (auto it = instructions.begin(); it != instructions.end(); it++) {
            DetailedInstruction* insn = (*it);
            if (insn->inRange(addr)) {
                return insn;
            }
        }
        return INVALID_PTR;
    }
    
    void BasicBlock::print(std::ostream& stream) {
        uint64_t addr = 0;
        if (instructions.size() > 0){
            addr = instructions.front()->getMemoryAddress();
        }

        stream << "";
        if (!isReachable()){
            stream << "unreachable ";
        }
        stream << "BasicBlock " << DEC(getIndex()) << " at " << HEX(addr) << TAB;
        stream << "{ ";
        for (std::vector<BasicBlock*>::const_iterator it = sources.begin(); it != sources.end(); it++){
            BasicBlock* bb = (*it);
            if (it != sources.begin()){
                stream << ", ";
            }
            stream << DEC(bb->getIndex());
        }
        stream << " } -> SELF -> { ";
        for (std::vector<BasicBlock*>::const_iterator it = targets.begin(); it != targets.end(); it++){
            BasicBlock* bb = (*it);
           if (it != targets.begin()){
                stream << ", ";
            }
            stream << DEC(bb->getIndex());
        }
        stream << " }" << ENDL;
        /*
        for (std::vector<Instruction*>::const_iterator it = instructions.begin(); it != instructions.end(); it++){
            Instruction* insn = (*it);
            insn->print(stream);
        }
        */
    }

    void BasicBlock::updateHash() {
        hash->update(getIndex());
    }

    // Wedge the basic block by the given amount
    void BasicBlock::wedge(int64_t wedgeSize) {
        // Update this memory address
        wedgeMemoryAddress(wedgeSize);

        // Update each instruction
        // STATIC-TODO: The static refactor changes the instruction class a lot
        // To make merging easier, I'm putting the instruction wedge
        // functionality here. After merging, we can move it to the proper
        // place in the new Instruction classes
        for (auto it = instructions.begin(); it != instructions.end(); it++) {
            DetailedInstruction* insn = (*it);
            // Wedge the internal Instruction object
            insn->wedgeMemoryAddress(wedgeSize);
            uint64_t branchTarget = INVALID_ADDRESS;
            // If the instruction is a branch, update the address it branches to
            if (insn->isBranch())
                branchTarget = insn->getBranchTarget();
            if (branchTarget != INVALID_ADDRESS)
                insn->setBranchTarget(branchTarget + wedgeSize);
            // If the instruction is an ADRP instruction, update the address
            // it loads
            if (insn->isADRPInsn())
                insn->setADRPImmediate(insn->getADRPImmediate() + wedgeSize);
        }
    }

    uint32_t BasicBlock::countInstructions(){
        return instructions.size();
    }

    void BasicBlock::addInstruction(DetailedInstruction* i, bool incMem) {
        EPAXAssert(IS_VALID_PTR(i), "Adding instruction that is not a valid "
          "pointer.");
        instructions.push_back(i);
        if (incMem) {
            setMemorySize(getMemorySize() + i->getMemorySize());
        }
    }

    DetailedInstruction* BasicBlock::getInstruction(uint32_t idx){
        if (idx < instructions.size()){
            EPAXAssert(IS_VALID_PTR(instructions[idx]), "BasicBlock::getInstr"
              "uction(idx) passed valid index but still returning an invalid "
              "instruction");
            return instructions[idx];
        }
        return INVALID_PTR;
    }

    uint32_t BasicBlock::getInstructionIndex(DetailedInstruction* insn) {
        auto it = find(instructions.begin(), instructions.end(), insn);
        if (it != instructions.end()) {
            return it - instructions.begin();
        } else { //not in bbl error out
            EPAXErr << "instruction " << HEX(insn->getMemoryAddress())
              << " not in basic block, exiting" << std::endl;
            exit(1);
        }
    }

    ControlFlow* BasicBlock::getControlFlow(){
        if (IS_VALID_PTR(function)){
            return function->getControlFlow();
        }
        return INVALID_PTR;
    }

    bool BasicBlock::isFallThrough() {
        DetailedInstruction* t = tail();
        if (!t->hasFallthrough())
            return false;
        if (function->inRange(t->fallthroughTarget()))
            return true;
        return false;
    }

    InstrumentedBasicBlock::InstrumentedBasicBlock(Function* f, uint64_t a,
      uint32_t i, BasicBlock* orig)
        : BasicBlock(f, a, i),
          original(orig)
    {
        // Copy over necessary info from original block
        // Set MemoryBase (address set in construction)
        setMemorySize(original->getMemorySize());
        // Next IndexBase
        setIndex(original->getIndex());

        // Create Instructions
        // ORIG-TODO: Currently not a memory bottleneck but could become one
        // This is an opportunity to release the original's memory if it is
        // not a debug build
        for (uint32_t origInsnIndex = 0; origInsnIndex < 
          original->countInstructions(); origInsnIndex++) {
            DetailedInstruction* origInsn =
              (DetailedInstruction*)original->getInstruction(origInsnIndex);
            EPAXAssert(IS_VALID_PTR(origInsn), "Could not find insn at index "
              << origInsnIndex);
            DetailedInstruction* newInsn =
              origInsn->createInstrumentedInstruction(f);
            EPAXAssert(IS_VALID_PTR(newInsn), "Creating Instrumented "
              "instruction at index " << origInsnIndex << " failed.");
            // Set the Insn BB:
            newInsn->setBasicBlock(this);
            Link* insnLink = newInsn->generateLinkTo();
            if (IS_VALID_PTR(insnLink))
                f->addLink(insnLink);
            // Already set the memory size at the beginning of the function
            // No need to do it here
            addInstruction(newInsn, false);
        }
        // Set if unreachable
        if (!(original->isReachable())) {
            setUnreachable();
        }
        // Must set sources and targets after all blocks 
        // are created. Loop too?
    }

    InstrumentedBasicBlock::~InstrumentedBasicBlock(){
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        //if (IS_VALID_PTR(original)) {
        //    delete original;
        //}
    }

    void InstrumentedBasicBlock::deleteOriginals() {
        for (auto it = instructions.begin();it != instructions.end();it++) {
            InstrumentedCapstoneInstructionV8* instInsn = 
              (InstrumentedCapstoneInstructionV8*)(*it);
            instInsn->deleteOriginals();
        }
        original = nullptr;
    }

    bool InstrumentedBasicBlock::entryIsInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0)
            return false;

        DetailedInstruction* entryInsn = head();
        return insnIsInstrumentable(entryInsn, pos);
    }

    bool InstrumentedBasicBlock::exitIsInstrumentable(InsnPosition pos) {
        if (countInstructions() <= 0)
            return false;

        DetailedInstruction* exitInsn = tail();
        return insnIsInstrumentable(exitInsn, pos);
    }

    bool InstrumentedBasicBlock::insnIsInstrumentable(DetailedInstruction* insn,
      InsnPosition pos) {
        return getFunction()->getBinary()->insnIsInstrumentable(insn, pos);
    }

    void InstrumentedBasicBlock::instrumentEntryWithSnippet(
      InstrumentationSnippet* snippet, bool makeDynamic, uint64_t dynamicKey) {
        if (countInstructions() <= 0)
            return;

        DetailedInstruction* entryInsn = head();

        InstrumentationPoint* instPt = getFunction()->getBinary()->
          instrumentInstruction(entryInsn, InsnPosition_after, makeDynamic,
          dynamicKey);

        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for block " << HEX(
              getMemoryAddress()) << ". Returning.");
            return;
        }
        snippet->insertInstructions(instPt);
    }

    void InstrumentedBasicBlock::instrumentExitWithSnippet(
      InstrumentationSnippet* snippet, bool makeDynamic, uint64_t dynamicKey) {
        if (countInstructions() <= 0)
            return;

        DetailedInstruction* exitInsn = tail();

        InstrumentationPoint* instPt = getFunction()->getBinary()->
          instrumentInstruction(exitInsn, InsnPosition_before, makeDynamic,
          dynamicKey);

        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for block " << HEX(
              getMemoryAddress()) << ". Returning.");
            return;
        }
        snippet->insertInstructions(instPt);
    }

} // namespace EPAX
