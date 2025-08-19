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
#include "Instruction.hpp"  // For PredCondition enum

namespace EPAX {

    class DynamicInstrumentationData;
    class DetailedInstruction;
    class InstructionBase;
    class InstrumentationCommand;

    // Note: These point types are in order of priority given to output.
    //       Initialization code will always come first; structures must
    //       be initialized before we use them.
    //       User code *should* be emitted in the order that it appears, but
    //       that is impractical. Thus, we impose the following order:
    //       Inlined code must come after non-dynamic code. This is because
    //       of how the MPI_init wrappers are called by the epax-tools repo.
    //       This can be modified if we improve upon user code priorities.
    //       There is no good reason for dynamic code to come before
    //       non-dynamic code. It's just a design decision
    typedef enum {
        InstrumentationPointType_initCode = 0, // should be dynamic
        InstrumentationPointType_dynamicUserCode,
        InstrumentationPointType_otherUserCode,
        InstrumentationPointType_inlinedUserCode
    } InstrumentationPointType;

    // Memory Base is going to be the instrumented insn address
    // Most of the detailed instructions here will probably be turned into
    // InstructionBase
    class InstrumentationPoint : public FileBase, public MemoryBase, 
      public IndexBase, public EPAXExport {
    protected:
        // The InstrumentedInsn that we will replace with a trampoline
        DetailedInstruction* instrumentedInsn;
        // The InstrumentedInsn that we will be jumping back to
        DetailedInstruction* trampolineBack;
        std::vector<InstructionBase*>* instrumentationInsns;
                                          // InstrumentationInsns to emit
        std::vector<InstrumentationCommand*>* instCommands;

        InsnPosition insnPosition;
        bool trampolineCreated;
        uint64_t instrumentationAddr;
        int inlineLength;
        InstrumentationPointType pointType;
        // State to save?
        
    public:
        InstrumentationPoint(BaseBinary* b, DetailedInstruction* insn, 
          InsnPosition pos);

        virtual ~InstrumentationPoint();

        void addAddRegImmCommand(EPAXRegister dest, EPAXRegister source,
          EPAXRegister temp, int64_t imm);
        void addCallCommand(InstrumentationFunction* instFunc);
        void addCommandsToBack(std::vector<InstrumentationCommand*>* commands);
        void addCommandsToFront(std::vector<InstrumentationCommand*>* commands);
        std::vector<std::string> getAssemblyAt(uint32_t idx);

        void addBranchCommand(PredCondition compType, int32_t insnsToJump);
        void addInstrumentationInsn(InstructionBase* insn);
        void addLoadAddrCommand(EPAXRegister reg, InstrumentationVariable* var,
          int64_t offset = 0);
        void addMoveValueIntoRegCommand(EPAXRegister reg, uint64_t val);
        void addMoveValueIntoRegCommand(EPAXRegister reg, uint64_t val,
          uint64_t valueSize);
        void addPtrueCommand(uint64_t elemSize, uint64_t predRegNum);
        void addRestorePredicateFromStackCommand(uint64_t predRegNum,
          EPAXRegister tempReg);
        void addRestoreZRegFromStackCommand(uint64_t zRegNum, EPAXRegister
          tempReg);
        void addSimpleCommand(std::string simpleAssembly);
        void addStoreRegAtRegCommand(EPAXRegister srcReg, EPAXRegister destReg);
        void addStoreRegAtRegCommand(EPAXRegister srcReg, EPAXRegister destReg,
          uint64_t storeSize);
        void addStorePredicateRegAtRegCommand(EPAXRegister srcReg, EPAXRegister
          destReg);
        void addStoreZRegAtRegCommand(EPAXRegister srcReg, EPAXRegister
          destReg);
        void addLoadRegFromRegCommand(EPAXRegister srcReg, EPAXRegister destReg);
        void restoreFromStack(EPAXRegister dest, EPAXRegister origReg);
        void clear();
        // returns next address
        uint64_t createInsnsFromCommands(uint64_t startAddr); 
        virtual void emit();
        bool executeInsnBefore() { return 
          (insnPosition == InsnPosition_before); }
        std::vector<InstrumentationCommand*>* getCommands() 
          { return instCommands; }
        void getCopyOfCommands(std::vector<InstrumentationCommand*>& copy);
        void getDeadGPRs(std::queue<EPAXRegister>& regNames, uint32_t numRegs);
        int getInlineLength() { return inlineLength; }
        InstructionBase* getInstructionAtIndex(uint32_t idx);
        uint32_t getInstructionIndex(InstructionBase* insn);
        DetailedInstruction* getInstrumentedInsn();
        InstrumentationPointType getPointType() { return pointType; }
        uint64_t getStartAddr() { return instrumentationAddr; }
        DetailedInstruction* getTrampolineBackInsn();
        bool isBranch(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        virtual bool isDynamic() { return false; }
        bool isFarLdSt(uint64_t currAddr, uint32_t numOfInsnsNeeded);
        bool isInlined() { return (pointType ==
          InstrumentationPointType_inlinedUserCode); }
        bool isInitType() { return (pointType ==
          InstrumentationPointType_initCode); }
        bool isSameType(InstrumentationPoint& otherPt);
        void setInlineLength(int l) { inlineLength = l; }
        void setToInline();
        void setStartAddr(uint64_t addr);
        void setTrampolineBackInsn(DetailedInstruction* insn);
        virtual void setDynamicSize(uint64_t size) { ShouldNotArrive; }
        virtual void setDynamicVirtualAddress(uint64_t addr) {ShouldNotArrive;}
        void writeSPToFile(uint32_t numBytesToWrite, 
          InstrumentationVariable* fileDescVar);

    }; // class InstrumentationPoint

    // Possibly unnecessary but may make some things easier to start
    class DynamicInstrumentationPoint : public InstrumentationPoint {
    protected:
        DynamicInstrumentationData* dynamicData;
        uint64_t dynamicKey;
        uint64_t dynamicSize;
        uint64_t dynamicVirtualAddress;
    public:
        DynamicInstrumentationPoint(BaseBinary* b, DetailedInstruction* insn,
          InsnPosition pos, uint64_t key);

        virtual ~DynamicInstrumentationPoint();
        DynamicInstrumentationData* getDynamicData() { return dynamicData; }
        uint64_t getDynamicKey() { return dynamicKey; }
        uint32_t getDynamicSize() { return (uint32_t)dynamicSize; }
        uint64_t getDynamicVirtualAddress() { return dynamicVirtualAddress; }
        virtual bool isDynamic() { return true; }
        virtual void setDynamicSize(uint64_t size) { dynamicSize = size; }
        virtual void setDynamicVirtualAddress(uint64_t addr) {
          dynamicVirtualAddress = addr; }
    }; // class DynamicInstrumentationPoint

    // InstrumentationVariables are used by instrumentation points to store
    // instrumentation data (like a counter). 
    class InstrumentationVariable : public FileBase, public IndexBase, 
      public NameBase, public EPAXExport {
    protected:
        // Variable name a part of NameBase
        uint64_t elementSize; //in BYTES
        uint64_t numElements;
        uint64_t startAddr; //Address where the variable begins
        rawbyte_t* value;   // Can be initialized -- Starts as INVALID_PTR!
        // Pointers to other instrumentation variables
        // map is offset in value -> &InstrumentationVariable
        std::map<uint64_t, InstrumentationVariable*> addressesToEmit;
        
    public:
        InstrumentationVariable(BaseBinary* b, std::string varName,
          uint64_t elementSize, uint64_t numElements);

        virtual ~InstrumentationVariable();
        virtual void emit();
        uint64_t getElementSize() { return elementSize; }
        virtual uint64_t getNumBytes() { return
          getVariableSize()/sizeof(uint8_t); }
        void getPointerLocations(std::set<uint64_t>& ptrOffsets);
        uint64_t getStartAddr() { return startAddr; }
        uint64_t getVariableSize() { return elementSize * numElements; }
        void initialize(uint64_t offset, int64_t newValue, int64_t valueSize);
        void initialize(uint64_t offset, int64_t newValue);
        void initializeWithPointer(uint64_t offset, InstrumentationVariable*
          ptr);
        virtual bool isDynamicData() { return false; }
        virtual void setInitialBytes(std::vector<char> newBytes) {
          ShouldNotArrive; }
        void setStartAddr(uint64_t addr);

    }; // class InstrumentationVariable

    // String variables which get initialized a little differently than
    // other variables
    class InstrumentationStringVariable : public InstrumentationVariable {
    protected:
        std::vector<rawbyte_t> initialBytes; // Set initialized bytes.
    public:
        InstrumentationStringVariable(BaseBinary* b, std::string varName,
          uint64_t numElements);
        virtual ~InstrumentationStringVariable() {}
        virtual void emit();
        void setInitialBytes(std::vector<char> newBytes);
    }; // class InstrumentationStringVariable

    // Dynamic Instrumentation Points require instrumentation data
    // This is much like an Instrumentation Variable -- it must be stored
    // in the data section, it contains initialized data, etc
    class DynamicInstrumentationData : public InstrumentationVariable {
    protected:
        DynamicInstrumentationPoint* correspondingInstPoint;
    public:
        DynamicInstrumentationData(BaseBinary* b, DynamicInstrumentationPoint*
          instPt);
        virtual ~DynamicInstrumentationData() {}
        virtual void emit();
        virtual bool isDynamicData() { return true; }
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

    extern bool compareMemoryType(InstrumentationPoint* p1,
      InstrumentationPoint* p2);

} // namespace EPAX

#endif // __EPAX_InstrumentationPoint_hpp__

