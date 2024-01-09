/**
 * @file ControlFlow.hpp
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

#ifndef __EPAX_ControlFlow_hpp__
#define __EPAX_ControlFlow_hpp__

namespace EPAX {

    class BasicBlock;
    class Function;
    class DetailedInstruction;
    class Loop;

    class ControlFlow : public EPAXExport {
    private:
        Function* function;
        std::vector<Loop*> loops;

        // all instructions in the cfg. their IndexBase index is kept per-block
        std::vector<DetailedInstruction*> instructions;

        void initialize(std::vector<BasicBlock*> bbs);

    protected:
        std::vector<BasicBlock*> basicblocks;
    public:
        ControlFlow(Function* f, std::vector<BasicBlock*> bbs);
        virtual ~ControlFlow();

        Function* getFunction() { return function; }

        void print(std::ostream& stream = std::cout);
        void dot_print(std::ostream& stream = std::cout);

        uint32_t countBasicBlocks();
        void addBasicBlock(BasicBlock* newBlock);
        BasicBlock* findBasicBlock(uint64_t addr);
        BasicBlock* getBasicBlock(uint32_t idx);
        std::vector<BasicBlock*> getExitBlocks();

        uint32_t countInstructions();
        void addInstruction(DetailedInstruction* newInsn);
        DetailedInstruction* findInstruction(uint64_t addr);
        DetailedInstruction* getInstruction(uint32_t idx);
        std::vector<DetailedInstruction*> getNextInstructions(
          DetailedInstruction* insn);

        uint32_t countLoops();
        void addLoop(Loop* newLoop);
        Loop* findLoop(uint64_t addr);
        Loop* getLoop(uint32_t idx);
        Loop* getParentOf(Loop* loop);

        void computeLiveness();

    }; // class ControlFlow

    class InstrumentedControlFlow : public ControlFlow {
    protected:
        ControlFlow* original;
        // ORIG-TODO: Potential for weirdness since original was removed. 
        // Consider putting back in for a debug build.
        void initialize(ControlFlow* orig);
    public:
        InstrumentedControlFlow(Function* f, std::vector<BasicBlock*> bbs,
          ControlFlow* orig);
        virtual ~InstrumentedControlFlow();

        void deleteOriginals();
    };
} // namespace EPAX

#endif // __EPAX_ControlFlow_hpp__

