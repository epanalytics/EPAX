/**
 * @file BasicBlock.hpp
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


#ifndef __EPAX_BasicBlock_hpp__
#define __EPAX_BasicBlock_hpp__

namespace EPAX {

    class ControlFlow;
    class Function;
//    class InstructionBase;
    class DetailedInstruction;
    class InstrumentationSnippet;
    class Loop;

    class BasicBlock : public MemoryBase, public IndexBase, public EPAXExport {
    private:
        // INSN-TODO: This will contain the original instructions so these 
        // should be detailed. For relocation purposes, we will probably always
        // always need these instructions to be detailed, but we may be able
        // to get away with just the branch first and last being detailed?
        std::vector<DetailedInstruction*> instructions;

        std::vector<BasicBlock*> sources;
        std::vector<BasicBlock*> targets;

        Function* function;
        Loop* loop;

        bool reachable;

    public:
        BasicBlock(Function* f, uint64_t a, uint32_t i);
        virtual ~BasicBlock();

        uint32_t countInstructions();
        // If you don't need to increase the block size, set the incMem bool
        // to false
        void addInstruction(DetailedInstruction* insn, bool incMem = true);
        DetailedInstruction* getInstruction(uint32_t idx);
        // TODO make signed and return -1 on not included?
        uint32_t getInstructionIndex(DetailedInstruction* insn);

        DetailedInstruction* head();
        DetailedInstruction* tail();
        DetailedInstruction* findInstruction(uint64_t addr);

        void addSource(BasicBlock* bb);
        void addTarget(BasicBlock* bb);
        uint32_t countSources() { return sources.size(); }
        uint32_t countTargets() { return targets.size(); }
        uint32_t countMemops();
        BasicBlock* getSource(uint32_t idx);
        BasicBlock* getTarget(uint32_t idx);

        bool isReachable() { return reachable; }
        void setUnreachable() { reachable = false; }

        Function* getFunction() { return function; }

        Loop* getLoop() { return loop; }
        void setLoop(Loop* l) { loop = l; }

        ControlFlow* getControlFlow();

        bool isFallThrough();

        void print(std::ostream& stream = std::cout);

    }; // class BasicBlock

    class InstrumentedBasicBlock : public BasicBlock {
    protected:
        BasicBlock* original;
    public:
        InstrumentedBasicBlock(Function* f, uint64_t a, uint32_t i, BasicBlock*
          orig);
        virtual ~InstrumentedBasicBlock();

        bool entryIsInstrumentable(InsnPosition pos);
        bool exitIsInstrumentable(InsnPosition pos);
        bool insnIsInstrumentable(DetailedInstruction* insn, InsnPosition pos);
        void instrumentEntryWithSnippet(InstrumentationSnippet* snippet, bool
          makeDynamic = false, uint64_t dynamicKey = 0);
        void instrumentExitWithSnippet(InstrumentationSnippet* snippet, bool
          makeDynamic = false, uint64_t dynamicKey = 0);

    }; // class InstrumentedBasicBlock

} // namespace EPAX

#endif // __EPAX_BasicBlock_hpp__

