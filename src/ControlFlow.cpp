/**
 * @file ControlFlow.cpp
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
#include "ControlFlow.hpp"
#include "DataStruct.hpp"
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "Instruction.hpp"
#include "Loop.hpp"

namespace EPAX {
 
    ControlFlow::ControlFlow(Function* f, std::vector<BasicBlock*> bbs)
        : EPAXExport(EPAXExportClass_CFG),
          function(f)
    {
        initialize(bbs);
    }

    ControlFlow::~ControlFlow(){ 
        for (std::vector<BasicBlock*>::const_iterator it = basicblocks.begin(); 
          it != basicblocks.end(); it++) {
            BasicBlock* bb = (*it);
            if (IS_VALID_PTR(bb)) {
                delete bb;
            }
        }

        for (std::vector<Loop*>::const_iterator it = loops.begin();
          it != loops.end(); it++) {
            Loop* lp = (*it);
            if (IS_VALID_PTR(lp)) {
                delete lp;
            }
        }
    }

    void DFS(std::vector<BasicBlock*>& backedg, BasicBlock* start, dyn_bitset& v, dyn_bitset& c){

        v.set(start->getIndex());
        const uint32_t size = start->countTargets();
        for (uint32_t i = 0; i < size; i++){
            BasicBlock* tgt = start->getTarget(i);

            if (!v.has(tgt->getIndex())){
                DFS(backedg, tgt, v, c);
            } else if (!c.has(tgt->getIndex())){
                // each pair is tail -> head
                backedg.push_back(tgt);
                backedg.push_back(start);
            }
        }

        c.set(start->getIndex());
    }

    // uses the classic worklist algorithm
    void findDominators(std::vector<dyn_bitset*>& dominators, BasicBlock* start, std::vector<BasicBlock*>& bbs){
        uint32_t l = bbs.size();

        for (uint32_t i = 0; i < l; i++){
            dominators[i]->set();
        }

        std::set<BasicBlock*> worklist;
        worklist.insert(start);
        dyn_bitset touched(l);
        touched.clear();

        while (!worklist.empty()){
            BasicBlock* bb = *(worklist.begin());            
            worklist.erase(worklist.begin());

            touched.set(bb->getIndex());
            dyn_bitset n = dyn_bitset(l);
            n.clear();

            if (bb->countSources() > 0){
                n = *(dominators[bb->getSource(0)->getIndex()]);
                for (uint32_t i = 1; i < bb->countSources(); i++){
                    BasicBlock* source = bb->getSource(i);
                    n &= *(dominators[source->getIndex()]);
                }
            }
            n.set(bb->getIndex());

            if (n != *(dominators[bb->getIndex()])){
                *(dominators[bb->getIndex()]) = n;
                for (uint32_t i = 0; i < bb->countTargets(); i++){
                    worklist.insert(bb->getTarget(i));
                }
            }

            
        }

        for (uint32_t i = 0; i < l; i++){
            if (!touched.has(i)){
                dominators[i]->clear();
            }
        }

        /*
        for (uint32_t i = 0; i < l; i++){
            EPAXOut << "Dominator list for block " << DEC(i) << ":";
            dominators[i]->print();
        }
        */
    }

    void findBackEdges(std::vector<BasicBlock*>& backedg, BasicBlock* start, std::vector<BasicBlock*> bbs){
        // first depth first search to find back edges with Lengauer Tarjan algorithm
        dyn_bitset v = dyn_bitset(bbs.size());
        dyn_bitset c = dyn_bitset(bbs.size());
        v.clear();
        c.clear();

        DFS(backedg, start, v, c);
        EPAXAssert(backedg.size() % 2 == 0, "Expecting back edges to come in "
          "head/tail pairs");
    }
    
    void ControlFlow::initialize(std::vector<BasicBlock*> bbs){
        if (bbs.size() < 1){
            return;
        }

        uint32_t bcount = bbs.size();
        std::map<uint64_t, uint32_t> bb_map;
        uint32_t i = 0;
        for (uint32_t i = 0; i < bcount; i++) {
            BasicBlock* bb = bbs[i];
            bb_map[bb->head()->getMemoryAddress()] = i;
            basicblocks.push_back(bb);

            for (uint32_t j = 0; j < bb->countInstructions(); j++) {
                DetailedInstruction* insn = bb->getInstruction(j);
                insn->setIndex(j);
                instructions.push_back(insn);
            }
        }

        for (std::vector<BasicBlock*>::const_iterator it = bbs.begin();
          it != bbs.end(); it++) {
            BasicBlock* bb = (*it);
            std::vector<uint64_t> tgts;
            DetailedInstruction* bbTail = (DetailedInstruction*)bb->tail();
            bbTail->getControlTargets(tgts);

            for (std::vector<uint64_t>::const_iterator iit = tgts.begin();
              iit != tgts.end(); iit++) {
                uint64_t tgt = (*iit);
                if (function->inRange(tgt)) {
                    // could make this assertion if we also knew the tgt was 
                    // reachable EPAXAssert(bb_map.count(tgt) > 0, "Target 
                    // address " << HEX(tgt) << " from insn at " 
                    // << HEX(bb->tail()->getMemoryAddress()) << " should be 
                    // present in map");
                    if (bb_map.count(tgt) > 0) {
                        BasicBlock* targetBlock = basicblocks[bb_map[tgt]];
                        bb->addTarget(targetBlock);
                        targetBlock->addSource(bb);
                    }
                }
            }
        }

        // dominators[i][j] == true iff BB_i is dominated by BB_j
        std::vector<dyn_bitset*> dominators;
        for (int32_t i = 0; i < bbs.size(); i++) {
            dominators.push_back(new dyn_bitset(bbs.size()));
        }
        
        BasicBlock* start = bbs[0];
        findDominators(dominators, start, bbs);

        for (std::vector<BasicBlock*>::const_iterator it = bbs.begin(); it !=
          bbs.end(); it++) {
            BasicBlock* bb = (*it);
            if (!dominators[bb->getIndex()]->has(start->getIndex())) {
                bb->setUnreachable();
            }
        }

        std::vector<BasicBlock*> backedg;
        findBackEdges(backedg, bbs[0], bbs);

        uint32_t loopidx = 0;
        while (backedg.size()) {
            BasicBlock* tail = backedg.back(); 
            backedg.pop_back();
            BasicBlock* head = backedg.back(); 
            backedg.pop_back();

            if (dominators[tail->getIndex()]->has(head->getIndex())) {
                dyn_bitset* members = new dyn_bitset(bbs.size());
                members->clear();
                members->set(head->getIndex());
                members->set(tail->getIndex());

                std::stack<BasicBlock*> check;

                // starting at tail, follow all sources until a member block
                // is reached
                check.push(tail);
                while (!check.empty()) {
                    BasicBlock* cur = check.top();
                    check.pop();

                    if (cur->getIndex() == head->getIndex()) {
                        continue;
                    }

                    for (uint32_t i = 0; i < cur->countSources(); i++) {
                        BasicBlock* other = cur->getSource(i);
                        if (!members->has(other->getIndex())) {
                            check.push(other);
                            members->set(other->getIndex());
                        }
                    }
                }

                // TODO: get correct depth
                // TODO: add exit nodes
                loops.push_back(new Loop(this, head->getIndex(),
                  tail->getIndex(), 0, members, loopidx++));
            }
        }

        for (uint32_t i = 0; i < loops.size(); i++) {
            uint32_t d = 1;
            for (uint32_t j = 0; j < loops.size(); j++) {
                if (i == j) continue;
                if (loops[i]->isChildOf(loops[j])) {
                    d++;
                }
            }
            loops[i]->setDepth(d);
        }

        for (std::vector<dyn_bitset*>::const_iterator it = dominators.begin();
          it != dominators.end(); it++) {
            dyn_bitset* d = (*it);
            delete d;
        }
    }

    void ControlFlow::print(std::ostream& stream) {
        for (std::vector<BasicBlock*>::const_iterator it = basicblocks.begin();
          it != basicblocks.end(); it++) {
            BasicBlock* bb = (*it);
            bb->print(stream);
        }
    }

    // http://graphviz-dev.appspot.com/
    void ControlFlow::dot_print(std::ostream& stream) {
        stream << "digraph " << (IS_VALID_PTR(function) ? function->getName() :
          NAME_UNKNOWN) << " {" << ENDL;
        // TODO: add edge labels, block ranges
        for (std::vector<BasicBlock*>::const_iterator it = basicblocks.begin();
          it != basicblocks.end(); it++) {
            BasicBlock* bb = (*it);
            for (uint32_t i = 0; i < bb->countTargets(); i++) {
                stream << TAB << "\"" << DEC(bb->getIndex()) << "@"
                  << HEX(bb->getMemoryAddress()) << "\" -> \""
                  << DEC(bb->getTarget(i)->getIndex()) << "@"
                  << HEX(bb->getTarget(i)->getMemoryAddress()) << "\";" << ENDL;
            }

            if (bb->countSources() == 0 && bb->countTargets() == 0) {
                stream << TAB << "\"" << DEC(bb->getIndex()) << "@"
                  << HEX(bb->getMemoryAddress()) << "\";" << ENDL;
            }
        }
        stream << "}" << ENDL;
    }

    Loop* ControlFlow::getParentOf(Loop* loop) {
        for (uint32_t i = 0; i < loops.size(); i++) {
            if (loop->isChildOf(loops[i]) && loop->getDepth() ==
              loops[i]->getDepth() + 1) {
                return loops[i];
            }
        }
        return INVALID_PTR;
    }

    // Uses PEBIL's computeLiveness algorithm
    void ControlFlow::computeLiveness() {

        std::vector<std::set<uint64_t>*> succs;
        uint64_t icount = instructions.size();
        // Instruction indices are done by the index into the BB, not the index
        // of the instruction into the function. We will need the index into 
        // the function. Create a map to keep track of this index
        // insnAddress -> index
        std::map<uint64_t, uint64_t> instructionIndexMap;
        for (auto i = 0; i < icount; i++)
            instructionIndexMap[instructions[i]->getMemoryAddress()] = i;

        EPAXAssert(icount > 0, "Can't compute liveness for function " << 
          function->getName());
        typedef std::bitset<EPAXRegister_total> RegisterSet;

        // For Debugging -- set this variable to true
        bool doprint = false;
        if (doprint)
            fprintf(stderr, "Compute Liveness for %s\n",
              function->getName().c_str());

        RegisterSet* uses = new RegisterSet[icount];
        RegisterSet* defs = new RegisterSet[icount];
        RegisterSet* ins = new RegisterSet[icount];
        RegisterSet* outs = new RegisterSet[icount];
        RegisterSet* ins_prime = new RegisterSet[icount];
        RegisterSet* outs_prime = new RegisterSet[icount];

        // Initialize the data structures
        std::set<EPAXRegister> usedRegs;
        std::set<EPAXRegister> defdRegs;
        for (auto i = 0; i < icount; i++) {
            usedRegs.clear();
            defdRegs.clear();
            DetailedInstruction* insn = (DetailedInstruction*)instructions[i];

            new(&uses[i]) RegisterSet(0);
            new(&defs[i]) RegisterSet(0);
            new(&ins[i]) RegisterSet(0);
            new(&outs_prime[i]) RegisterSet(0);
            new(&ins_prime[i]) RegisterSet(0);
            new(&outs[i]) RegisterSet(0);

            insn->getUsedRegs(usedRegs);
            insn->getDefinedRegs(defdRegs);
            for (auto it = usedRegs.begin(); it != usedRegs.end(); it++)
                uses[i].set((uint64_t)*it);
            for (auto it = defdRegs.begin(); it != defdRegs.end(); it++)
                defs[i].set((uint64_t)*it);

            succs.push_back(new std::set<uint64_t>());
            BasicBlock* bb = insn->getBasicBlock();
            if (insn == bb->tail() && insn->isBranch()) {
                uint64_t target = insn->getBranchTarget();
                if (target != INVALID_ADDRESS) {
                    auto iitr = instructionIndexMap.find(target);
                    if (iitr != instructionIndexMap.end()) {
                        succs.back()->insert(iitr->second); }
                }
            }
            if ((i != (icount - 1)) && insn->hasFallthrough())
              succs.back()->insert(i+1);
        }

        if (doprint) {
            fprintf(stderr, "Before analysis\n");
            fprintf(stderr, "----------------------------------------------\n");
            for (auto i = 0; i < icount; i++) {
                fprintf(stderr, "Insn %d -  %#llx:\n", i,
                  instructions[i]->getMemoryAddress());
                fprintf(stderr, "\t Uses: ");
                for (auto b = 0; b < uses[i].size(); b++) {
                    if (uses[i].test(b))
                        fprintf(stderr, "%d ", b);
                }
                fprintf(stderr, "\n");
                fprintf(stderr, "\t Defs: ");
                for (auto b = 0; b < defs[i].size(); b++) {
                    if (defs[i].test(b))
                        fprintf(stderr, "%d ", b);
                }
                fprintf(stderr, "\n");
            }
            fprintf(stderr, "----------------------------------------------\n");
            fprintf(stderr, "\n\n");
        }

        // Perform liveness analysis
        bool setsSame = false;
        int iter = 0;
        while (!setsSame) {
            // Set all new ins and outs
            if (doprint) {
                fprintf(stderr, "\nITERATION %d\n", iter);
                fprintf(stderr, "------------------------------------------\n");
            }
            for (int32_t i = icount - 1; i >= 0; i--) {
                // ins'[n] = ins[n]
                // outs'[n] = outs[n]
                ins_prime[i] = ins[i];
                outs_prime[i] = outs[i];

                // out[n] = out[n]  U (U(in[s]))  for s in succs[i]
                for (auto it = succs[i]->begin(); it != succs[i]->end(); it++)
                    outs[i] |= ins[(*it)];

                // in[n] = use[n] U (out[n] - def[n])
                // Note: out[n] - def[n] == out[n] & ~(def[n])
                ins[i] = uses[i] | (outs[i] & ~(defs[i]));
                if (doprint) {
                    fprintf(stderr, "Insn %d -  %#llx:\n", i,
                      instructions[i]->getMemoryAddress());
                    fprintf(stderr, "\t Ins: ");
                    for (auto b = 0; b < ins[i].size(); b++) {
                        if (ins[i].test(b))
                            fprintf(stderr, "%d ", b);
                    }
                    fprintf(stderr, "\n");
                    fprintf(stderr, "\t Outs: ");
                    for (auto b = 0; b < outs[i].size(); b++) {
                        if (outs[i].test(b))
                            fprintf(stderr, "%d ", b);
                    }
                    fprintf(stderr, "\n");
                }
            }

            setsSame = true;
            // Check for changes
            for (auto i = 0; i < icount && setsSame; i++) {
                if (!(ins[i] == ins_prime[i])) {
                    setsSame = false;
                    break;
                }
                if (!(outs[i] == outs_prime[i])) {
                    setsSame = false;
                    break;
                }
            }

            iter++;
        }

        // Set live registers for each insn
        for (auto i = 0; i < icount; i++) {
            std::set<EPAXRegister> liveIns;
            std::set<EPAXRegister> liveOuts;

            // Convert back to EPAXRegister
            if (ins[i].any()) {
                for (auto b = 0; b < ins[i].size(); b++) {
                    if (ins[i].test(b))
                        liveIns.insert((EPAXRegister)b);
                }
            }
            if (outs[i].any()) {
                for (auto b = 0; b < outs[i].size(); b++) {
                    if (outs[i].test(b))
                        liveOuts.insert((EPAXRegister)b);
                }
            }

            DetailedInstruction* detInsnAt_i = 
              (DetailedInstruction*)instructions[i];
            // true means set DeadIn, false means set DeadOut
            detInsnAt_i->setDeadRegs(liveIns, true);
            detInsnAt_i->setDeadRegs(liveOuts, false);
            detInsnAt_i->cleanLiveness();
        }

        // Delete metadata
        for (auto i = 0; i < icount; i++)
            delete succs[i];
        delete[] uses;
        delete[] defs;
        delete[] ins;
        delete[] outs;
        delete[] ins_prime;
        delete[] outs_prime;
        return;
    }

    uint32_t ControlFlow::countBasicBlocks(){
        return basicblocks.size();
    }

    void ControlFlow::addBasicBlock(BasicBlock* newBlock) {
        basicblocks.push_back(newBlock);
    }

    BasicBlock* ControlFlow::findBasicBlock(uint64_t addr){
        // TODO: should binary search
        for (std::vector<BasicBlock*>::const_iterator it = basicblocks.begin(); it != basicblocks.end(); it++){
            BasicBlock* bb = (*it);
            if (bb->inRange(addr)){
                return bb;
            }
        }
        return INVALID_PTR;
    }

    BasicBlock* ControlFlow::getBasicBlock(uint32_t idx){
        if (idx < basicblocks.size()){
            return basicblocks[idx];
        }
        return INVALID_PTR;
    }

    // For now, return the exit block. To get the exitting insn, check the tail
    // TODO: This could probably be split into "calls" and "non-calls"
    //       It could probably also return instructions instead
    std::vector<BasicBlock*> ControlFlow::getExitBlocks(){
        std::vector<BasicBlock*> exitBlocks;
        EPAXAssert(function, "No assigned function");
        for (std::vector<BasicBlock*>::const_iterator it = basicblocks.begin();
          it != basicblocks.end(); it++) {
            // Check each block to see if there is a target that is not in range
            BasicBlock* block = (*it);
            bool blockPushed = false;
            std::vector<uint64_t> tailTargets;
            DetailedInstruction* bbTail = (DetailedInstruction*)block->tail();
            bbTail->getControlTargets(tailTargets);
            for (std::vector<uint64_t>::const_iterator iit = 
              tailTargets.begin(); iit != tailTargets.end(); iit++) {
                uint64_t targetAddr = (*iit);
                if(!function->inRange(targetAddr) && blockPushed == false) {
                    exitBlocks.push_back(block);
                    // If pushed, don't need to push it again
                    blockPushed = true;
                }
            }
 
        }
        return exitBlocks;
    }

    uint32_t ControlFlow::countInstructions(){
        return instructions.size();
    }

    void ControlFlow::addInstruction(DetailedInstruction* newInsn) {
        instructions.push_back(newInsn);
    }

    DetailedInstruction* ControlFlow::findInstruction(uint64_t addr){
        // TODO: should binary search
        for (std::vector<DetailedInstruction*>::const_iterator it = 
          instructions.begin(); 
          it != instructions.end(); it++){

            DetailedInstruction* insn = (DetailedInstruction*)(*it);
            if (insn->inRange(addr)){
                return insn;
            }
        }
        return INVALID_PTR;
    }

    DetailedInstruction* ControlFlow::getInstruction(uint32_t idx){
        if (idx < instructions.size()){
            return instructions[idx];
        }
        return INVALID_PTR;
    }

    // Find the next insn(s)
    std::vector<DetailedInstruction*> ControlFlow::getNextInstructions(
      DetailedInstruction* insn) {

        EPAXAssert(IS_VALID_PTR(insn), "getNextInstruction expects an "
          "Instruction");
        std::vector<DetailedInstruction*> nextInsns;
        // If the insn is not the last in a bb, then the next insn is
        // is just the one after it in the bb
        BasicBlock* insnsBlock = insn->getBasicBlock();
        EPAXAssert(IS_VALID_PTR(insnsBlock), "could not find the "
          "instruction's block");

        // If the instruction is a return, we currently can't calculate the 
        // next instruction (where it's returning to). This is TODO.
        // Until then, don't return any instructions
        if (insn->isReturn()) {
            return nextInsns;
        }

        if (insnsBlock->tail() != insn) {
            nextInsns.push_back(insnsBlock->getInstruction(insn->getIndex() 
              + 1));
            return nextInsns;
        }

        // If the insn is last in the bb, then we get the control targets
        std::vector<uint64_t> tgts;
        insn->getControlTargets(tgts);
        for (uint32_t i = 0; i < tgts.size(); i++) {
            BasicBlock* nextBlock = findBasicBlock(tgts[i]);
            if (IS_VALID_PTR(nextBlock)) {
                nextInsns.push_back(nextBlock->head());
            }
            else {
                Function* nextFunc =
                  getFunction()->getBinary()->findFunctionAt(tgts[i]);
                if (IS_VALID_PTR(nextFunc)) {
                    nextBlock = nextFunc->findBasicBlock(tgts[i]);
                    if (!IS_VALID_PTR(nextBlock)) {
                        EPAXOut("Couldn't find block for target " << tgts[i]
                          << " in function " << nextFunc->getName());
                        continue;
                    }
                    nextInsns.push_back(nextBlock->head());
                }
                else {
                    // Probably a return?
                    //ShouldNotArrive;
                    EPAXOut("Couldn't find BB or Function for target "
                      << tgts[i]);
                }
            }
        }
        return nextInsns;
    }

    uint32_t ControlFlow::countLoops(){
        return loops.size();
    }

    void ControlFlow::addLoop(Loop* newLoop) {
        loops.push_back(newLoop);
    }

    Loop* ControlFlow::findLoop(uint64_t addr){
        BasicBlock* bb = findBasicBlock(addr);
        if (!IS_VALID_PTR(bb)){
            return INVALID_PTR;
        }

        uint32_t bidx = bb->getIndex();
        uint32_t maxd = 0;
        Loop* lp = INVALID_PTR;
        for (uint32_t i = 0; i < loops.size(); i++){
            if (loops[i]->hasBasicBlock(bidx)){
                if (0 == maxd || loops[i]->getDepth() > maxd){
                    lp = loops[i];
                    maxd = lp->getDepth();
                }
            }
        }
        return lp;
    }

    Loop* ControlFlow::getLoop(uint32_t idx){
        if (idx < loops.size()){
            return loops[idx];
        }
        return INVALID_PTR;
    }

    InstrumentedControlFlow::InstrumentedControlFlow(Function* f, 
      std::vector<BasicBlock*> bbs, ControlFlow* orig)
        : ControlFlow(f, bbs),
          original(orig)
    {
        // ControlFlow::initialize() will be called, but will return
        // immediately assuming InstrumentedControlFlow is constructed with
        // an empty basicblock vector.
        EPAXAssert(bbs.size() == 0, "An InstrumentedControlFlow should be "
          "created with an empty vector of basic blocks.");

        // Call the InstrumentedControlFlow init function to copy over
        // data structures.
        initialize(orig);
    }

    InstrumentedControlFlow::~InstrumentedControlFlow(){ 
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        //if(IS_VALID_PTR(original)){
        //    delete original;
        //}
    }

    void InstrumentedControlFlow::initialize(ControlFlow* orig){
        // First create new BasicBlocks
        for (uint32_t origBlockIndex = 0; origBlockIndex <
          orig->countBasicBlocks(); origBlockIndex++) {
            BasicBlock* origBlock = orig->getBasicBlock(origBlockIndex);
            EPAXAssert(IS_VALID_PTR(origBlock), "Could not find BasicBlock "
              "at index " << origBlockIndex);

            InstrumentedBasicBlock* newBlock =
              new InstrumentedBasicBlock(getFunction(),
              origBlock->getMemoryAddress(), origBlock->getIndex(), origBlock);
            addBasicBlock(newBlock);
        }

        // There seems to be a lot, and I mean a lot of error checking here,
        // do we still want that? Not sure how much this is effecting runtime
        // Presumably, indices are set. Maybe double-check this while 
        // adding insns to the ControlFlow instructions vector
        // ORIG-TODO: Why don't we move the error checking to the debug build
        EPAXAssert(countBasicBlocks() == orig->countBasicBlocks(),
          "Instrumented Control Flow doesn't have same number of Basic Blocks "
          "as original control Flow");

        for (uint32_t blockIndex = 0; blockIndex < countBasicBlocks();
          blockIndex++) {
            InstrumentedBasicBlock* currBlock =
              (InstrumentedBasicBlock*)getBasicBlock(blockIndex);
            EPAXAssert(IS_VALID_PTR(currBlock), "Could not find Instrumented"
              "BasicBlock at index " << blockIndex);
            BasicBlock* origBlock = orig->getBasicBlock(blockIndex);
            EPAXAssert(IS_VALID_PTR(origBlock), "Could not find BasicBlock "
              "at index " << blockIndex);
            EPAXAssert(currBlock->getIndex() == origBlock->getIndex(),
              "instrumented and original block indices are inconsistent");
            EPAXAssert(currBlock->countInstructions() ==
              origBlock->countInstructions(), "InstrumentedControlFlow block "
              << blockIndex << " does not have same number of instructions as "
              "the original.");
            
            for (uint32_t insnIndex = 0;
              insnIndex < currBlock->countInstructions(); insnIndex++) {
                DetailedInstruction* currInsn =
                  (DetailedInstruction*)currBlock->getInstruction(insnIndex);
                EPAXAssert(IS_VALID_PTR(currInsn), "Could not find instruction "
                  << insnIndex << " in InstrumentedBasicBlock " << blockIndex);
                DetailedInstruction* origInsn =
                  (DetailedInstruction*)origBlock->getInstruction(insnIndex);
                EPAXAssert(IS_VALID_PTR(origInsn), "Could not find instruction "
                  << insnIndex << " in BasicBlock " << blockIndex);
                EPAXAssert(currInsn->getIndex() == origInsn->getIndex(),
                  "instrumented and original instructions are inconsistent");
                addInstruction(currInsn);
            }
        }

        // Next, set sources and targets for each BB
        for (uint32_t blockIndex = 0; blockIndex < countBasicBlocks();
          blockIndex++) {
            InstrumentedBasicBlock* currBlock =
              (InstrumentedBasicBlock*)getBasicBlock(blockIndex);
            EPAXAssert(IS_VALID_PTR(currBlock), "Could not find Instrumented"
              "BasicBlock at index " << blockIndex);
            BasicBlock* origBlock = orig->getBasicBlock(blockIndex);
            EPAXAssert(IS_VALID_PTR(origBlock), "Could not find BasicBlock "
              "at index " << blockIndex);
            
            // get each source for the orig block and corresponding block
            for (uint32_t srcIndex = 0; srcIndex < origBlock->countSources();
              srcIndex++) {
                BasicBlock* origSrc = origBlock->getSource(srcIndex);
                EPAXAssert(IS_VALID_PTR(origSrc), "Could not find source "
                  "at index " << srcIndex);
                InstrumentedBasicBlock* currSrc =
                  (InstrumentedBasicBlock*)getBasicBlock(origSrc->getIndex());
                EPAXAssert(IS_VALID_PTR(currSrc), "Could not find source "
                  "at index " << origSrc->getIndex());
                currBlock->addSource(currSrc);
            }
            
            // get each target for the orig block and corresponding block
            for (uint32_t tgtIndex = 0; tgtIndex < origBlock->countTargets();
              tgtIndex++) {
                BasicBlock* origTgt = origBlock->getTarget(tgtIndex);
                EPAXAssert(IS_VALID_PTR(origTgt), "Could not find target "
                  "at index " << tgtIndex);
                InstrumentedBasicBlock* currTgt =
                  (InstrumentedBasicBlock*)getBasicBlock(origTgt->getIndex());
                EPAXAssert(IS_VALID_PTR(currTgt), "Could not find target "
                  "at index " << origTgt->getIndex());
                currBlock->addTarget(currTgt);
            }
            
        }

        // BasicBlocks should only be missing loops at this point
        // So....we need to create the loops for this CFG
        for (uint32_t origLoopIndex = 0; origLoopIndex <
          orig->countLoops(); origLoopIndex++) {
            Loop* origLoop = orig->getLoop(origLoopIndex);
            EPAXAssert(IS_VALID_PTR(origLoop), "Could not find Loop "
              "at index " << origLoopIndex);

            // Get loop and tail indices
            BasicBlock* origLoopHead = origLoop->head();
            EPAXAssert(IS_VALID_PTR(origLoopHead), "Could not find head to "
              "Loop at index " << origLoopIndex);
            BasicBlock* origLoopTail = origLoop->tail();
            EPAXAssert(IS_VALID_PTR(origLoopTail), "Could not find tail to "
              "Loop at index " << origLoopIndex);

            uint32_t headIndex = origLoopHead->getIndex();
            uint32_t tailIndex = origLoopTail->getIndex();

            // Check that loop and tail blocks exist in our CFG
            EPAXAssert(getBasicBlock(headIndex), "Could not find the head "
              "block (index " << headIndex << ") for loop " << origLoopIndex);
            EPAXAssert(getBasicBlock(tailIndex), "Could not find the tail "
              "block (index " << tailIndex << ") for loop " << origLoopIndex);

            // Need to create members. This should have been created with
            // the number of bbs, so we should be able to just construct
            // a dyn_bitset of size "countBasicBlocks()". Must remember to
            // copy bits
            dyn_bitset* newMembers = origLoop->createCopyOfMembers();
            InstrumentedLoop* newLoop =
              new InstrumentedLoop(this, headIndex, tailIndex,
                origLoop->getDepth(), newMembers, origLoop->getIndex(),
                origLoop);
            addLoop(newLoop);
            // ORIG-TODO FIXME Still need to delete orig basic blocks
        }
    
        // Lastly, loops for BBs are set during Loop creation. We don't need
        // to set it here. Also. not all BBs will be a part of a loop.
    }

    void InstrumentedControlFlow::deleteOriginals() {
        for (auto it = basicblocks.begin();it != basicblocks.end();it++) {
            InstrumentedBasicBlock* instBB = (InstrumentedBasicBlock*)(*it);
            instBB->deleteOriginals();
        }
        original = nullptr;
    }
} // namespace EPAX
