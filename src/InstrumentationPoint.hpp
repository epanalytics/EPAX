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

#include <queue>

namespace EPAX {

    class DynamicInstrumentationData;
    class Instruction;
    class InstrumentationCommand;

    // Memory Base is going to be the instrumented insn address
    class InstrumentationPoint : public FileBase, public MemoryBase, 
      public IndexBase, public EPAXExport {
    protected:
        Instruction* instrumentedInsn;    // The InstrumentedInsn that we will
                                          // replace with a trampoline
        Instruction* trampolineBack;      // The InstrumentedInsn that we will
                                          // be jumping back to
        std::vector<Instruction*>* instrumentationInsns;
                                          // InstrumentationInsns to emit
        std::vector<InstrumentationCommand*>* instCommands;

        InsnPosition insnPosition;
        bool trampolineCreated;
        std::vector<void*> handlers;
        uint64_t instrumentationAddr;
        bool inlineCommands;
        int inlineLength;
        // State to save?
        
    public:
        InstrumentationPoint(BaseBinary* b, Instruction* insn, 
          InsnPosition pos);

        virtual ~InstrumentationPoint();

        void addAddRegImmCommand(EPAXRegister dest, EPAXRegister source,
          EPAXRegister temp, int64_t imm);
        void addCallCommand(InstrumentationFunction* instFunc);
        void addCommandsToBack(std::vector<InstrumentationCommand*>* commands);
        std::vector<std::string> getAssemblyAt(uint32_t idx);

        void addInstrumentationInsn(Instruction* insn);
        void addLoadAddrCommand(EPAXRegister reg, InstrumentationVariable* var,
          int64_t offset = 0);
        void addLoadAddrCommand(std::string reg, InstrumentationVariable* var,
          int64_t offset = 0);
        void addSimpleCommand(std::string simpleAssembly);
        void addToHandlers(void* handler) { handlers.push_back(handler); }
        void clear();
        // returns next address
        uint64_t createInsnsFromCommands(uint64_t startAddr); 
        virtual void emit();
        bool executeInsnBefore() { return 
          (insnPosition == InsnPosition_before); }
        std::vector<InstrumentationCommand*>* getCommands() 
          { return instCommands; }
        void getDeadGPRs(std::queue<std::string>& regNames, uint32_t numRegs);
        int getInlineLength() { return inlineLength; }
        Instruction* getInstructionAtIndex(uint32_t idx);
        uint32_t getInstructionIndex(Instruction* insn);
        Instruction* getInstrumentedInsn();
        uint64_t getStartAddr() { return instrumentationAddr; }
        Instruction* getTrampolineBackInsn();
        bool isBranch(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        virtual bool isDynamic() { return false; }
        bool isFarLdSt(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        bool isInlined() { return inlineCommands; }
        void setInlineLength(int l) { inlineLength = l; }
        void setToInline() { inlineCommands = true; }
        void setStartAddr(uint64_t addr);
        void setTrampolineBackInsn(Instruction* insn);
        virtual void setDynamicSize(uint64_t size) { ShouldNotArrive; }
        void writeSPToFile(uint32_t numBytesToWrite, 
          InstrumentationVariable* fileDescVar);
        void instrumentMemOpMem(arm64_reg base, int32_t disp);
        void instrumentMemOpImm(int64_t dispSigned);

    }; // class InstrumentationPoint

    // Possibly unnecessary but may make some things easier to start
    class DynamicInstrumentationPoint : public InstrumentationPoint {
    protected:
        DynamicInstrumentationData* dynamicData;
        uint64_t dynamicKey;
        uint64_t dynamicSize;
    public:
        DynamicInstrumentationPoint(BaseBinary* b, Instruction* insn,
          InsnPosition pos, uint64_t key);

        virtual ~DynamicInstrumentationPoint() {}
        DynamicInstrumentationData* getDynamicData() { return dynamicData; }
        uint64_t getDynamicKey() { return dynamicKey; }
        uint32_t getDynamicSize() { return (uint32_t)dynamicSize; }
        virtual bool isDynamic() { return true; }
        void resetDynamicData();
        virtual void setDynamicSize(uint64_t size) { dynamicSize = size; }
    }; // class DynamicInstrumentationPoint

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
        virtual void emit();
        uint64_t getElementSize() { return elementSize; }
        uint64_t getNumBytes() { return initialBytes.size(); }
        uint64_t getStartAddr() { return startAddr; }
        uint64_t getVariableSize() { return elementSize * numElements; }
        void setInitialBytes(std::vector<uint8_t> newBytes);
        void setStartAddr(uint64_t addr);

    }; // class InstrumentationVariable

    // Dynamic Instrumentation Points require instrumentation data
    // This is much like an Instrumentation Variable -- it must be stored
    // in the data section, it contains initialized data, etc
    class DynamicInstrumentationData : public InstrumentationVariable {
    protected:
        DynamicInstrumentationPoint* correspondingInstPoint;
        bool enabled;
    public:
        DynamicInstrumentationData(BaseBinary* b, DynamicInstrumentationPoint*
          instPt);
        virtual ~DynamicInstrumentationData() {}
        void disable() { enabled = false; }
        virtual void emit();
        bool isEnabled() { return enabled; }
    }; // class DynamicInstrumentationVariable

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

    extern bool compareMemoryKey(DynamicInstrumentationPoint* p1,
      DynamicInstrumentationPoint* p2);

} // namespace EPAX

#endif // __EPAX_InstrumentationPoint_hpp__

