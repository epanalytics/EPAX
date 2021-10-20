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

#include "BaseClass.hpp"
#include "Instruction.hpp"

namespace EPAX {

    class BaseBinary;
    class BasicBlock;
    class ControlFlow;
    class InstrumentationSnippet;
    class Symbol;

    class DetachedText : public FileBase, public MemoryBase, public IndexBase {
    protected:
        std::vector<void*> handlers;

    public:
        DetachedText(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t i);
        virtual ~DetachedText() {}

        virtual void print(std::ostream& stream = std::cout) {}
        void addToHandlers(void* handler) { handlers.push_back(handler); }

    }; // class DetachedText

    class Function : public DetachedText, public SymbolBase, public EPAXExport {
    private:
        bool isARMv8;
        ControlFlow* controlflow;
        void disasm(std::vector<BasicBlock*>& bbs);
        DisasmMode disassembleMode();

    public:
        Function(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a, uint32_t i, Symbol* y, bool isv8);
        virtual ~Function();

        bool checkARMv8() { return isARMv8; } 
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

        uint32_t countInstructions(); 
        Instruction* findInstruction(uint64_t addr);
        Instruction* getFunctionEntryInsn();
        std::vector<Instruction*> getFunctionExitInsns();
        Instruction* getInstruction(uint32_t idx); // index begins at 0
        std::vector<Instruction*> getNextInstructions(Instruction* insn);

        void disassemble();
    }; // class Function

    class InstrumentedFunction : public Function {
    protected:
        Function* original;
    public:
        InstrumentedFunction(BaseBinary* b, uint64_t o, uint64_t s, uint64_t a,
          uint32_t i, Symbol* y, bool isv8, Function* orig);
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        virtual ~InstrumentedFunction() {};

        void assignArgumentWithVariableAddress(uint64_t argNum, 
          InstrumentationVariable* var);
        void assignArgumentWithVariableAddressReturn(uint64_t argNum, 
          InstrumentationVariable* var);
        void assignArgumentWithVariableValue(uint64_t argNum, 
          InstrumentationVariable* var);
        void assignArgumentWithVariableValueReturn(uint64_t argNum, 
          InstrumentationVariable* var);
        void callLibraryFunction(InstrumentationFunction* instFunc);
        void callLibraryFunctionReturn(InstrumentationFunction* instFunc);
        void closeFile(InstrumentationVariable* fileDescVar);
        bool entryIsInstrumentable(InsnPosition pos);
        bool returnsAreInstrumentable(InsnPosition pos);
        void getRankNumber(Function* commRankFunc,
          InstrumentationVariable* worldVar, 
          InstrumentationVariable* rank,
          InstrumentationVariable* errVar);
        bool insnIsInstrumentable(Instruction* insn, InsnPosition pos);

        void initializeVariableAtOffsetWithAddress(InstrumentationVariable* var,
          InstrumentationVariable* ptr, int64_t offset);
        void initializeVariableAtOffsetWithInt(InstrumentationVariable* var, 
          int64_t initValue, int64_t offset);
        void initializeVariableWithInt(InstrumentationVariable* var, 
          int64_t initValue);
        void instrumentEntryWithSnippet(InstrumentationSnippet* snippet);
        void instrumentEntryWithCounterBB(BasicBlock* bbl, 
          InstrumentationVariable* counterVar, int64_t offset);
        void instrumentEntryWithHWCRead(InstrumentationVariable* hwcVar,
          InstrumentationVariable* fdVar);
        void instrumentReturnsWithHWCRead(InstrumentationVariable* hwcVar,
          InstrumentationVariable* fdVar);
        void instrumentEntryWithHWCDiff(InstrumentationVariable* startVar,
          InstrumentationVariable* endVar, InstrumentationVariable* diffVar);
        void instrumentReturnsWithHWCDiff(InstrumentationVariable* startVar,
          InstrumentationVariable* endVar, InstrumentationVariable* diffVar);
        void instrumentEntryWithNop();
        void instrumentExitsWithNop();
        void instrumentEntryWithStateSquash();
        void instrumentExitsWithStateSquash();
        void instrumentEntryWithTauPrintEntry(Function* entryFunc,
          InstrumentationVariable* funcNameVar);
        void instrumentReturnsWithTauPrintExit(Function* exitFunc,
          InstrumentationVariable* funcNameVar);
        void instrumentEntryWithTimer(InstrumentationVariable* timerVar);
        void instrumentReturnsWithTimer(InstrumentationVariable* timerVar);
        void instrumentEntryWithTimeDiff(InstrumentationVariable* startVar,
          InstrumentationVariable* endVar, InstrumentationVariable* diffVar,
          int64_t diffOffset);
        void instrumentReturnsWithTimeDiff(InstrumentationVariable* startVar,
          InstrumentationVariable* endVar, InstrumentationVariable* diffVar,
          int64_t diffOffset);
        InstrumentationPoint* instrumentInstruction(Instruction* insn, 
          InsnPosition pos);
        void openHWCFD(InstrumentationVariable* perfAttrVar, 
          InstrumentationVariable* hwcFd);
        void openTruncatedFile(InstrumentationVariable* fileNameVar, 
          InstrumentationVariable* fileDescVar);
        void openTruncatedFileForMPI(InstrumentationVariable* fileNameVar, 
          InstrumentationVariable* fileDescVar, 
          InstrumentationVariable* rankAddr, uint64_t byteToOverwrite);
        void printNonStringVariable(Function* printFunc,
          InstrumentationVariable* formatStr, 
          InstrumentationVariable* var);
        void printStringVariable(Function* printFunc,
          InstrumentationVariable* formatStr, 
          InstrumentationVariable* var);
        void setHWCConfig(InstrumentationVariable* perfAttrVar, 
          uint64_t newConfig);
        void setHWCType(InstrumentationVariable* perfAttrVar, uint32_t newType);
        void storeMPIWorldAddress(InstrumentationVariable* worldVar);
        void storeRankAddress(InstrumentationVariable* rankAddrVar);
        void writeVariableToFile(InstrumentationVariable* fileDescVar,
          InstrumentationVariable* var);
    }; // class InstrumentedFunction

} // namespace EPAX

#endif // __EPAX_Function_hpp__

