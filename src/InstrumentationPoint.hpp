/**
 * @file InstrumentationPoint.hpp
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


#ifndef __EPAX_InstrumentationPoint_hpp__
#define __EPAX_InstrumentationPoint_hpp__

#include "EPAXCommonInternal.hpp"
#include "BaseClass.hpp"
#include "Instruction.hpp"
#include "Function.hpp"
//#include "InstrumentationCommand.hpp"

namespace EPAX {

    class InstrumentationCommand;

    // Memory Base is going to be the instrumented insn address
    class InstrumentationPoint : public FileBase, public MemoryBase, 
      public IndexBase, public EPAXExport {
    protected:
        Instruction* instrumentedInsn;    // The InstrumentedInsn that we will
                                          // replace with a trampoline

        // other insns overwritten by setTrampolineLongJump
        std::vector<Instruction*>* extraInsns;
        Instruction* trampolineTo;        // Unused
        Instruction* trampolineBack;      // The InstrumentedInsn that we will
                                          // be jumping back to
        std::vector<Instruction*>* instrumentationInsns;
                                          // IstrumentationInsns to emit
        std::vector<std::vector<std::string>>* assemblyStrings; // The assembly
                                          // the user wants to execute at the
                                          // inst point. Currently have a 
                                          // vector of strings to handle data
                                          // TODO: Optimize this
        std::vector<InstrumentationCommand*>* instCommands;

        InsnPosition insnPosition;
        bool trampolineCreated;
        uint64_t instrumentationAddr;
        // State to save?
        
    public:
        InstrumentationPoint(BaseBinary* b, Instruction* insn, 
          InsnPosition pos);

        virtual ~InstrumentationPoint();

        void addAssembly(std::vector<std::string> str);
        void addCallCommand(InstrumentationFunction* instFunc);
        void addCommandsToBack(std::vector<InstrumentationCommand*>* commands);
        std::vector<std::string> getAssemblyAt(uint32_t idx);
        uint32_t getNumAssembly() { return assemblyStrings->size(); }

        void addInstrumentationInsn(Instruction* insn);
        void addLoadAddrCommand(EPAXRegister reg, InstrumentationVariable* var);
        void addSimpleCommand(std::string simpleAssembly);
        // returns next address
        uint64_t createInsnsFromCommands(uint64_t startAddr); 
        void emit();
        bool executeInsnBefore() { return 
          (insnPosition == InsnPosition_before); }
        std::vector<InstrumentationCommand*>* getCommands() 
          { return instCommands; }
        Instruction* getInstrumentedInsn();
        uint64_t getStartAddr() { return instrumentationAddr; }
        Instruction* getTrampolineBackInsn();
        bool isBranch(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        bool isFarLdSt(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        void setStartAddr(uint64_t addr);
        void setTrampolineBackInsn(Instruction* insn);
        void writeSPToFile(uint32_t numBytesToWrite, 
          InstrumentationVariable* fileDescVar);
        void instrumentMemOpMem(arm64_reg base, int32_t disp);
        void instrumentMemOpImm(int64_t dispSigned);

        // quick methods for accessing extraInsns
        void pushBack(Instruction* toPush) { extraInsns->push_back(toPush); }
        std::vector<Instruction*>::iterator begin() { return extraInsns->begin(); }
        std::vector<Instruction*>::iterator end() { return extraInsns->end(); }
        Instruction* front() { return extraInsns->front(); }
        Instruction* back() { return extraInsns->back(); }
        uint64_t size() { return extraInsns->size(); }
        std::vector<Instruction*>* getExtraInsns() { return extraInsns; }

    }; // class InstrumentationPoint

    // InstrumentationVariables are used by instrumentation points to store
    // instrumentation data (like a counter). 
    class InstrumentationVariable : public FileBase, public IndexBase, 
      public NameBase, public EPAXExport {
    protected:
        // Variable name a part of NameBase
        uint64_t elementSize;
        uint64_t numElements;
        uint64_t startAddr; //Address where the variable begins
        std::vector<uint8_t> initialBytes; // Set initialized bytes.
                                           // NOT recommeneded for use with
                                           // ints/floats > 8 bits 
        
    public:
        InstrumentationVariable(BaseBinary* b, std::string varName,
          uint64_t elementSize, uint64_t numElements);

        virtual ~InstrumentationVariable();
        void emit();
        uint64_t getNumBytes() { return initialBytes.size(); }
        uint64_t getStartAddr() { return startAddr; }
        uint64_t getVariableSize() { return elementSize * numElements; }
        void setInitialBytes(std::vector<uint8_t> newBytes);
        void setStartAddr(uint64_t addr);

    }; // class InstrumentationVariable

    // TODO: Move to a better location
    class InstrumentationFunction : public FileBase, public IndexBase, 
      public NameBase, public EPAXExport {

    protected:
        // Function name a part of NameBase
        InstrumentationPoint* instrumentation;
        uint64_t relocationAddress; // Place to store dynamic location
        uint64_t relocationValue;   // Initial value at relocationAddress
        uint64_t stubAddress; // Where the function call to dynamic lib is

    public:
        InstrumentationFunction(BaseBinary* b, std::string funcName);
        virtual ~InstrumentationFunction();

        void emit();

        InstrumentationPoint* getInstrumentation() { return instrumentation; }
        uint64_t getRelocationAddress() { return relocationAddress; }
        uint64_t getRelocationValue() { return relocationValue; }
        uint64_t getStubAddress() { return stubAddress; }
        void setRelocationAddress(uint64_t addr) { relocationAddress = addr; }
        void setRelocationValue(uint64_t val) { relocationValue = val; }
        void setStubAddress(uint64_t addr) { stubAddress = addr; }

    }; // class InstrumentationFunction

} // namespace EPAX

#endif // __EPAX_InstrumentationPoint_hpp__

