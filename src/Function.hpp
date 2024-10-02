/**
 * @file Function.hpp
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


#ifndef __EPAX_Function_hpp__
#define __EPAX_Function_hpp__

namespace EPAX {

    enum DisasmMode_e : int;
    typedef DisasmMode_e DisasmMode;

    class BaseBinary;
    class BasicBlock;
    class ControlFlow;
    class DetailedInstruction;
    class FunctionHash;
    class HashBase;
    class InstrumentationSnippet;
    class Link;
    class Symbol;
    class SymbolBase;

    class DetachedText : public FileBase, public MemoryBase, public IndexBase {
    public:
        DetachedText(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t
          i);
        virtual ~DetachedText() {}

        virtual void print(std::ostream& stream = std::cout) {}

    }; // class DetachedText

    class Function : public DetachedText, public SymbolBase, public EPAXExport {
    private:
        FunctionHash* hash;
        std::vector<Link*> insnLinks;  // Links that have a parent in this 
        bool isARMv8;

        void disasm(std::vector<BasicBlock*>& bbs);
        DisasmMode disassembleMode();

    protected:
        ControlFlow* controlflow;
        bool relocatable;

    public:
        Function(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t i,
          Symbol* y, HashBase& h, bool isv8);
        virtual ~Function();

        void freedisasm();

        bool checkARMv8() { return isARMv8; } 
        bool checkIfRelocatable();
        virtual bool isRelocatable() { return relocatable; }
        void emit();
        void print(std::ostream& stream = std::cout);
        static void printHeader(std::ostream& stream = std::cout);
        void printFunctionEntry(std::ostream& stream = std::cout);
        void printFunctionExits(std::ostream& stream = std::cout);

        ControlFlow* getControlFlow() { return controlflow; }
        void setControlFlow(ControlFlow* newCFG) { controlflow = newCFG; }

        uint32_t countBasicBlocks();
        BasicBlock* findBasicBlock(uint64_t addr);
        BasicBlock* getBasicBlock(uint32_t idx);

        uint32_t countBranches();

        uint32_t countInstructions(); 
        DetailedInstruction* findInstruction(uint64_t addr);
        DetailedInstruction* getFunctionEntryInsn();
        std::vector<DetailedInstruction*> getFunctionExitInsns();
        FunctionHash* getFunctionHash() { return hash; }
        uint64_t getHash(); // hash value
        DetailedInstruction* getInstruction(uint32_t idx); // index begins at 0
        DetailedInstruction* getLastInstruction();
        std::vector<DetailedInstruction*> getNextInstructions(
          DetailedInstruction* insn);

        void addLink(Link* l) { insnLinks.push_back(l); }
        void clearLinks() { insnLinks.clear(); }
        uint32_t countLinks() { return insnLinks.size(); }
        Link* getLink(uint32_t idx) { return insnLinks[idx]; }

        void computeLiveness();
        void disassemble();

        void updateHash();
        void wedge(int64_t wedgeSize);
    }; // class Function

    class InstrumentedFunction : public Function {
    private:
        Function* original;
    public:
        InstrumentedFunction(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a,
          uint32_t i, Symbol* y, HashBase& h, bool isv8, Function* orig);
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        virtual ~InstrumentedFunction() {};

        void deleteOriginals();

        bool entryIsInstrumentable(InsnPosition pos);
        bool returnsAreInstrumentable(InsnPosition pos);
        bool insnIsInstrumentable(DetailedInstruction* insn, InsnPosition pos);

        void instrumentEntryWithSnippet(InstrumentationSnippet* snippet, bool
          makeDynamic = false, uint64_t dynamicKey = 0);
        void instrumentExitsWithSnippet(InstrumentationSnippet* snippet, bool
          makeDynamic = false, uint64_t dynamicKey = 0);
        void instrumentReturnsWithSnippet(InstrumentationSnippet* snippet, bool
          makeDynamic = false, uint64_t dynamicKey = 0);

        void instrumentEntryWithTauPrintEntry(Function* entryFunc,
          InstrumentationVariable* funcNameVar);
        void instrumentReturnsWithTauPrintExit(Function* exitFunc,
          InstrumentationVariable* funcNameVar);

        InstrumentationPoint* instrumentInstruction(DetailedInstruction* insn, 
          InsnPosition pos, bool makeDynamic, uint64_t dynamicKey);
    }; // class InstrumentedFunction

} // namespace EPAX

#endif // __EPAX_Function_hpp__

