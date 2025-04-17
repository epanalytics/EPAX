/**
 * @file InstrumentationPoint.cpp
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

#include "Binary.hpp"
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "Instruction.hpp"
#include "InstrumentationPoint.hpp"
#include "InstrumentationCommand.hpp"
#include "OutputFile.hpp"

#include "Metasim.hpp"

namespace EPAX {
    const char* InsnPositionNames[InsnPosition_total] = {
        "Before",
        "After",
        "INVALID"
    };

    bool compareMemoryKey(DynamicInstrumentationPoint* p1,
      DynamicInstrumentationPoint* p2) {
        if (p1->getMemoryAddress() == p2->getMemoryAddress())
            return (p1->getDynamicKey() < p2->getDynamicKey());
        return compareMemory(p1, p2);
    }

    bool compareMemoryType(InstrumentationPoint* p1, InstrumentationPoint* p2) {
        // If the addresses are the same, then separate by type/key
        if (p1->getMemoryAddress() == p2->getMemoryAddress()) {
            // If points are both dynamic, then compare the keys
            if (p1->getPointType() == InstrumentationPointType_dynamicUserCode
              &&
              p2->getPointType() == InstrumentationPointType_dynamicUserCode) {
                return (((DynamicInstrumentationPoint*)p1)->getDynamicKey() <
                  ((DynamicInstrumentationPoint*)p2)->getDynamicKey());
            // If the points are different types, then compare the types
            } else {
                return (p1->getPointType() < p2->getPointType());
            }
        }
        return compareMemory(p1, p2);
    }

    InstrumentationPoint::InstrumentationPoint(BaseBinary* b, 
      DetailedInstruction* insn, InsnPosition pos)
        : FileBase(b, 0, 0),
          MemoryBase(),
          IndexBase(0),
          EPAXExport(EPAXExportClass_INSTPT),
          instrumentedInsn(insn),
          trampolineBack(INVALID_PTR),
          instrumentationInsns(INVALID_PTR),
          instCommands(INVALID_PTR),
          insnPosition(pos),
          trampolineCreated(false),
          instrumentationAddr(0),
          inlineLength(0),
          pointType(InstrumentationPointType_otherUserCode)
    {
        if (insn != INVALID_PTR)
            setMemoryAddress(insn->getMemoryAddress());
        instrumentationInsns = new std::vector<InstructionBase*>();
        instCommands = new std::vector<InstrumentationCommand*>();
    }

    InstrumentationPoint::~InstrumentationPoint() {
        if (IS_VALID_PTR(instrumentationInsns)) {
            while (instrumentationInsns->size()) {
                delete instrumentationInsns->back();
                instrumentationInsns->pop_back();
            }
            delete instrumentationInsns;
        }
        if (IS_VALID_PTR(instCommands)) {
            while (instCommands->size()) {
                delete instCommands->back();
                instCommands->pop_back();
            }
            delete instCommands;
        }
    }

    void InstrumentationPoint::addAddRegImmCommand(EPAXRegister dest,
      EPAXRegister source, EPAXRegister temp, int64_t imm) {
        AddRegImmCommand* c = new AddRegImmCommand(this, dest, source, temp,
          imm);
        instCommands->push_back(c);
    }

    void InstrumentationPoint::addCallCommand(InstrumentationFunction* 
      instFunc) {
        CallCommand* c = new CallCommand(this, instFunc);
        instCommands->push_back(c);
    }
        
    void InstrumentationPoint::addCommandsToBack(
      std::vector<InstrumentationCommand*>* commands) {
        for (std::vector<InstrumentationCommand*>::const_iterator it = 
          commands->begin(); it != commands->end(); it++) {
              InstrumentationCommand* newCommand = (*it);
              // Need to reset command's inst point
              newCommand->setInstrumentationPoint(this);
              instCommands->push_back(newCommand);
        }
    }

    void InstrumentationPoint::addCommandsToFront(
      std::vector<InstrumentationCommand*>* commands) {
        for (std::vector<InstrumentationCommand*>::const_iterator it =
          commands->begin(); it != commands->end(); it++) {
              InstrumentationCommand* newCommand = (*it);
              // Need to reset command's inst point
              newCommand->setInstrumentationPoint(this);
        }
        instCommands->insert(instCommands->begin(), commands->begin(),
          commands->end());
    }

    void InstrumentationPoint::addBranchCommand(PredCondition compType, 
      int32_t insnsToJump) {
        BranchCommand* c = new BranchCommand(this, compType, insnsToJump);
        instCommands->push_back(c);
    }

    void InstrumentationPoint::addInstrumentationInsn(InstructionBase* insn) {
        instrumentationInsns->push_back(insn);
    }

    // This function creates a LoadAddressIntoRegCommand and then adds it
    // to the InstrumentationPoint's commands.
    void InstrumentationPoint::addLoadAddrCommand(EPAXRegister reg,
      InstrumentationVariable* var, int64_t offset) {
        LoadAddressIntoRegCommand* c = new LoadAddressIntoRegCommand(this,
          reg, var, offset);
        instCommands->push_back(c);
    }

    // This function creates a MoveValueIntoRegCommand and then adds it to 
    // the InstrumentationPoint's commands
    void InstrumentationPoint::addMoveValueIntoRegCommand(EPAXRegister reg, 
      uint64_t val) {
        MoveValueIntoRegCommand* c = new MoveValueIntoRegCommand(this, 
          reg, val);
        instCommands->push_back(c);
    }

    // This function creates a MoveValueIntoRegCommand with a specified 
    // value size and then adds it to the InstrumentationPoint's commands
    void InstrumentationPoint::addMoveValueIntoRegCommand(EPAXRegister reg, 
      uint64_t val, uint64_t valueSize) {
        MoveValueIntoRegCommand* c = new MoveValueIntoRegCommand(this, 
          reg, val, valueSize);
        instCommands->push_back(c);
    }

    // This function creates a PtrueCommand with the specified element size
    // (in bytes) and number of elements to set to true
    void InstrumentationPoint::addPtrueCommand(uint64_t elemSize, uint64_t
      predRegNum) {
        PtrueCommand* c = new PtrueCommand(this, elemSize, predRegNum);
        instCommands->push_back(c);
    }

    // This function creates a RestorePredicateFromStackCommand and adds it to
    // the InstrumentationPoint's commands
    void InstrumentationPoint::addRestorePredicateFromStackCommand(
      uint64_t predRegNum, EPAXRegister tempReg) {
        RestorePredicateFromStackCommand* c = new
          RestorePredicateFromStackCommand(this, predRegNum, tempReg);
        instCommands->push_back(c);
    }

    // This function creates a RestoreZRegFromStackCommand and adds it to
    // the InstrumentationPoint's commands
    void InstrumentationPoint::addRestoreZRegFromStackCommand(uint64_t zRegNum,
      EPAXRegister tempReg) {
        RestoreZRegFromStackCommand* c = new RestoreZRegFromStackCommand(this,
          zRegNum, tempReg);
        instCommands->push_back(c);
    }

    // This function creates a SimpleInstrumentationCommand and then adds it
    // to the InstrumentationPoint's commands.
    void InstrumentationPoint::addSimpleCommand(std::string simpleAssembly) {
        SimpleInstrumentationCommand* c = new SimpleInstrumentationCommand(this,
          simpleAssembly);
        instCommands->push_back(c);
    }

    // This Function creates a StoreRegAtRegCommand and then adds it
    // to the instrumentationPoint's commands. Stores x or x registers
    void InstrumentationPoint::addStoreRegAtRegCommand(EPAXRegister srcReg,
      EPAXRegister destReg) {
        StoreRegAtRegCommand* c = new StoreRegAtRegCommand(this,
          srcReg, destReg);
        instCommands->push_back(c);
    }

    // This Function creates a StoreRegAtRegCommand and then adds it
    // to the instrumentationPoint's commands. Can store 8-bit, 16-bit,
    // 32-bit, and 64-bit register values
    void InstrumentationPoint::addStoreRegAtRegCommand(EPAXRegister srcReg,
      EPAXRegister destReg, uint64_t storeSize) {
        StoreRegAtRegCommand* c = new StoreRegAtRegCommand(this,
          srcReg, destReg, storeSize);
        instCommands->push_back(c);
    }

    // This Function creates a StorePredicateRegAtRegCommand and then adds it
    // to the instrumentationPoint's commands. Stores p registers to [xN]
    void InstrumentationPoint::addStorePredicateRegAtRegCommand(EPAXRegister
      srcReg, EPAXRegister destReg) {
        StorePredicateRegAtRegCommand* c = new StorePredicateRegAtRegCommand(
          this, srcReg, destReg);
        instCommands->push_back(c);
    }

    // This Function creates a StoreZRegAtRegCommand and then adds it
    // to the instrumentationPoint's commands. Stores z registers to [xN]
    void InstrumentationPoint::addStoreZRegAtRegCommand(EPAXRegister srcReg,
      EPAXRegister destReg) {
        StoreZRegAtRegCommand* c = new StoreZRegAtRegCommand(this, srcReg,
          destReg);
        instCommands->push_back(c);
    }

    // This Function creates a LoadRegFromRegCommand and then adds it
    // to the instrumentationPoint's commands.
    void InstrumentationPoint::addLoadRegFromRegCommand(EPAXRegister srcReg,
      EPAXRegister destReg) {
        LoadRegFromRegCommand* c = new LoadRegFromRegCommand(this,
          srcReg, destReg);
        instCommands->push_back(c);
    }

    // This loads a saved x register from the stack into the specified register
    void InstrumentationPoint::restoreFromStack(EPAXRegister dest, 
      EPAXRegister origReg) {

        RestoreFromStackCommand* c = new RestoreFromStackCommand(this, 
          dest, origReg);
        instCommands->push_back(c);
    }

    void InstrumentationPoint::clear() {
        instrumentedInsn = INVALID_PTR;
        trampolineBack = INVALID_PTR;
        instrumentationInsns->clear();
        instCommands->clear();
    }

    // Returns next address
    uint64_t InstrumentationPoint::createInsnsFromCommands(uint64_t startAddr) {
        for (std::vector<InstrumentationCommand*>::const_iterator it = 
          instCommands->begin(); it != instCommands->end(); it++) {
            InstrumentationCommand* c = (*it);
            startAddr = c->generateCommandInstructions(startAddr);
        }
        return startAddr;
    }

    void InstrumentationPoint::emit() {
        // similar to function emit
        std::vector<uint8_t> bytesInInstPt;
        for (uint32_t i = 0; i < instrumentationInsns->size(); i++) {
            InstructionBase* insn = instrumentationInsns->at(i);
            insn->getBytes(bytesInInstPt);
        }

        if (bytesInInstPt.size() > 0) {
            uint64_t currentOffset = getFileOffset();
            uint64_t byteSize = sizeof(uint8_t);
            for (std::vector<uint8_t>::const_iterator it =
              bytesInInstPt.begin(); it != bytesInInstPt.end(); it++) {
                rawbyte_t byte = (rawbyte_t)(*it);
                getOutputFile()->putBytes(currentOffset, byteSize, &byte);
                currentOffset += byteSize;
            }
        }
    }

    void InstrumentationPoint::getCopyOfCommands(
      std::vector<InstrumentationCommand*>& copy) {
        for (auto cItr = instCommands->begin(); cItr != instCommands->end();
          cItr++) {
            InstrumentationCommand* oldCommand = *cItr;
            InstrumentationCommand* newCommand = oldCommand->makeCopy();
            copy.push_back(newCommand);
        }
    }

    void InstrumentationPoint::getDeadGPRs(std::queue<EPAXRegister>& regNames,
      uint32_t numRegs) {
        getInstrumentedInsn()->getDeadGPRs(regNames, !executeInsnBefore(),
          numRegs);
    }

    InstructionBase* InstrumentationPoint::getInstructionAtIndex(uint32_t idx) {
        if (idx >= instrumentationInsns->size())
            return INVALID_PTR;
        return instrumentationInsns->at(idx);
    }

    uint32_t InstrumentationPoint::getInstructionIndex(InstructionBase*
      insn) {
        EPAXAssert(IS_VALID_PTR(insn), "Can't get an index for an invalid "
          "instruction.");
        for (uint32_t i = 0; i < instrumentationInsns->size(); i++) {
            InstructionBase* check = instrumentationInsns->at(i);
            if (check->getMemoryAddress() == insn->getMemoryAddress())
                return i;
        }
        return (uint32_t)(-1);
    }

    DetailedInstruction* InstrumentationPoint::getInstrumentedInsn() {
        EPAXAssert(IS_VALID_PTR(instrumentedInsn), "Could not find insn to "
          "trampoline back to.");
        return instrumentedInsn;
    }
        
    DetailedInstruction* InstrumentationPoint::getTrampolineBackInsn() {
        return trampolineBack;
    }

    bool InstrumentationPoint::isBranch(uint64_t currAddr, uint32_t 
      numOfInsnsNeeded) {
        // Max jump for unconditional branch is 128 MB
        int64_t maxJumpUnConditional = 128 * 1024 * 1024;
        // Max jump for conditional branch is 1 MB
        int64_t maxJumpConditional = 1024 * 1024;
        DetailedInstruction* toCheck = getInstrumentedInsn();
        uint32_t firstInsnIdx = toCheck->getIndex();
        Function* function = toCheck->getFunction();
        for (int i = 0; i < numOfInsnsNeeded; i++) {
            if (i > 0) {
                DetailedInstruction* nextInsn = function->findInstruction(toCheck->
                  getMemoryAddress() + toCheck->getMemorySize());
                toCheck = nextInsn;
            }
            // if not a branch, just go to next insn
            if (!toCheck->isBranch()) {
                continue;
            }

            // Does this even have a label? -- Assume that register 
            // branches will be computed correctly
            if (toCheck->getBranchTarget() == INVALID_ADDRESS) {
                continue;
            }

            int64_t maxBranch = 0;
            uint64_t target = toCheck->getBranchTarget();
            int64_t diff = 0;
            if (toCheck->isConditionalJump())
                maxBranch = maxJumpConditional;
            else 
                maxBranch = maxJumpUnConditional;
            if (currAddr > target)
                diff = currAddr - target;
            else
                diff = target - currAddr;

            if (diff > maxBranch)
                return true;
        }
        return false;
    }

    bool InstrumentationPoint::isFarLdSt(uint64_t currAddr, uint32_t 
      numOfInsnsNeeded) {
        DetailedInstruction* toCheck = this->getInstrumentedInsn();
        for (int i = 0; i < numOfInsnsNeeded; i++) {
            if ( toCheck->isLoad() || toCheck->isStore() ) {
                if ( toCheck->hasMemImmediate()) {
                    int32_t opImm = toCheck->getMemOperandImmediate();
                    if (currAddr - opImm >= 0x100000) {
                        return true;
                    }
                }
            }
            uint64_t newAddr = toCheck->getMemoryAddress()+4;
            toCheck = toCheck->getFunction()->findInstruction(newAddr);
        }
        return false;
    }

    bool InstrumentationPoint::isSameType(InstrumentationPoint& otherPt) {
        return (pointType == otherPt.pointType);
    }

    void InstrumentationPoint::setToInline() {
        EPAXAssert(pointType == InstrumentationPointType_otherUserCode,
          "Currently you cannot inline a dynamic instrumentation point. "
          "You also cannot inline initialization code since it will make "
          "a function call. Or maybe you are setting this to be inlined "
          "and it already is? Seems inefficient.");

          pointType = InstrumentationPointType_inlinedUserCode;
    }

    void InstrumentationPoint::setStartAddr(uint64_t addr) {
        instrumentationAddr = addr;
    }
        
    void InstrumentationPoint::setTrampolineBackInsn(DetailedInstruction* insn) {
        trampolineBack = insn;
    }

    void InstrumentationPoint::writeSPToFile(uint32_t numBytesToWrite,
      InstrumentationVariable* fileDescVar) {
        /* Writing a variable to a file with "write()":
         *    x1 <-- address of file descriptor variable
         *    x0 <-- value of x1 (fileDescVar)
         *    x1 <-- address of variable to write
         *    x2 <-- number of bytes to write
         *    x8 <-- write (64)
         *    svc (trigger trap)
         */
        this->addLoadAddrCommand(EPAXRegister_x1, fileDescVar);
        this->addSimpleCommand("ldr x0, [x1]");
        this->addSimpleCommand("mov x1, sp");
        // move numBytesToWrite into x2
        std::string movOp = "mov x2, #" + std::to_string(numBytesToWrite);
        this->addSimpleCommand(movOp);
        this->addSimpleCommand("mov x8, #64");
        this->addSimpleCommand("svc #0");
    }

    DynamicInstrumentationPoint::DynamicInstrumentationPoint(BaseBinary* b,
      DetailedInstruction* insn, InsnPosition pos, uint64_t key)
        : InstrumentationPoint(b, insn, pos),
          dynamicKey(key),
          dynamicSize(0) {

          EPAXAssert(dynamicKey > 0, "Trying to create a dynamic "
          "instrumentation point, but no key was given.");
          if (GET_TYPE(dynamicKey) == PointType_inits)
              pointType = InstrumentationPointType_initCode;
          else
              pointType = InstrumentationPointType_dynamicUserCode;

          dynamicData = new DynamicInstrumentationData(b, this);
    }

    DynamicInstrumentationPoint::~DynamicInstrumentationPoint() {
        if (IS_VALID_PTR(dynamicData))
            delete dynamicData;
    }

    InstrumentationVariable::InstrumentationVariable(BaseBinary* b,
      std::string varName, uint64_t elementSize, uint64_t numElements)
        : FileBase(b, 0, 0),
          IndexBase(0),
          NameBase(varName),
          EPAXExport(EPAXExportClass_VAR),
          elementSize(elementSize),
          numElements(numElements),
          startAddr(0),
          value(INVALID_PTR)
    {}

    InstrumentationVariable::~InstrumentationVariable() {
        if (IS_VALID_PTR(value))
            free(value);
    }

    void InstrumentationVariable::emit() {
        // First, finish initialization of value. If there are any pointers, we
        // should have allocated their address by now.
        for (auto it = addressesToEmit.begin(); it != addressesToEmit.end();
          it++) {
            uint64_t offset = it->first;
            InstrumentationVariable* ptrVar = it->second;
            initialize(offset, ptrVar->getStartAddr(), sizeof(uint64_t*));
        }

        uint64_t currentOffset = getFileOffset();
        // If value was never initialized, fill the space with 0s
        if (!IS_VALID_PTR(value))
            getOutputFile()->putZeros(currentOffset, getVariableSize());
        // If value was initialized then emit it
        else
            getOutputFile()->putBytes(currentOffset, getVariableSize(), value);
    }

    void InstrumentationVariable::getPointerLocations(std::set<uint64_t>&
      ptrOffsets) {
        for (auto itr = addressesToEmit.begin(); itr != addressesToEmit.end();
          itr++)
            ptrOffsets.insert(itr->first);
    }

    void InstrumentationVariable::initialize(uint64_t offset, int64_t newValue,
      int64_t valueSize) {
        if (!IS_VALID_PTR(value)) {
            value = (rawbyte_t*)malloc(getVariableSize() * sizeof(rawbyte_t));
            memset(value, 0, getVariableSize() * sizeof(rawbyte_t));
        }
        if (offset + valueSize > getVariableSize())
            fprintf(stderr, "ACC: Bad variable %s. Given size %d, but trying to initialize offset %d with value size %d\n", getName().c_str(), getVariableSize(), offset, valueSize);
        EPAXAssert(offset + valueSize <= getVariableSize(),
          "Initializing variable that is not big enough");
        memcpy(value + offset, &newValue, valueSize);
    }

    void InstrumentationVariable::initialize(uint64_t offset, int64_t newValue){
        initialize(offset, newValue, getElementSize());
    }

    void InstrumentationVariable::initializeWithPointer(uint64_t offset,
      InstrumentationVariable* ptr) {
        // For now, add to a data structure since we don't have the address yet
        // will initialize fully during emit
        // Note: No error checking at this point in time
        addressesToEmit[offset] = ptr;
    }

    void InstrumentationVariable::setStartAddr(uint64_t addr) {
        startAddr = addr;
    }

    InstrumentationStringVariable::InstrumentationStringVariable(BaseBinary* b,
      std::string varName, uint64_t numElements)
        : InstrumentationVariable(b, varName, sizeof(char), numElements)
    {
        // By default, all bits are to be initialized to zero
        for (uint32_t i = 0; i < (getVariableSize()/sizeof(uint8_t)); i++) {
            initialBytes.push_back(0);
        }
    }

    void InstrumentationStringVariable::emit() {
        if (getVariableSize() > 0) {
            EPAXAssert(initialBytes.size() > 0, "Variable uninitialized but "
              "it should have been initialized to zero");
            uint64_t currentOffset = getFileOffset();
            uint64_t byteSize = sizeof(uint8_t);
            for (std::vector<rawbyte_t>::const_iterator it =
              initialBytes.begin(); it != initialBytes.end(); it++) {
                rawbyte_t byte = (*it);
                getOutputFile()->putBytes(currentOffset, byteSize, &byte);
                currentOffset += byteSize;
            }
        }
    }

    void InstrumentationStringVariable::setInitialBytes(
      std::vector<char> newBytes) {
        // Recall that bytes were already initialized to 0 at creation.
        // Clear that and reset
        initialBytes.clear();
        for (std::vector<char>::const_iterator it = newBytes.begin(); it != 
          newBytes.end(); it++) {
            rawbyte_t c = (rawbyte_t)(*it);
            initialBytes.push_back(c);
        }
    }

    DynamicInstrumentationData::DynamicInstrumentationData(BaseBinary* b,
      DynamicInstrumentationPoint* instPt)
        : InstrumentationVariable(b, "", sizeof(DynamicInst), 1),
          correspondingInstPoint(instPt) {}

    void DynamicInstrumentationData::emit() {
        // The DynamicInst struct:
        //    uint64_t VirtualAddress;
        //    uint64_t ProgramAddress;
        //    uint64_t Key;
        //    uint64_t Flags;
        //    uint32_t Size;
        //    uint8_t  OppContent[DYNAMIC_POINT_SIZE_LIMIT];
        //    bool IsEnabled;

        // Virtual address is where the inst pt is
        // Note: This is a pointer and may need to be initialized at runtime
        // for PIE binaries. This is handled in setUpInstrumentationVariables
        uint64_t currentOffset = getFileOffset();
        EPAXAssert(correspondingInstPoint != NULL, "Attempting to emit dynamic "
          "data but there is not corresponding instrumentation point");
        uint64_t virtualAddress = correspondingInstPoint->
          getDynamicVirtualAddress();
        getOutputFile()->putInt64(currentOffset, virtualAddress);
        currentOffset += sizeof(uint64_t);

        // Program address is unused
        uint64_t programAddress = 0;
        getOutputFile()->putInt64(currentOffset, programAddress);
        currentOffset += sizeof(uint64_t);

        uint64_t key = correspondingInstPoint->getDynamicKey();
        getOutputFile()->putInt64(currentOffset, key);
        currentOffset += sizeof(uint64_t);

        // Flags are unused
        uint64_t flags = 0;
        getOutputFile()->putInt64(currentOffset, flags);
        currentOffset += sizeof(uint64_t);

        uint32_t size = correspondingInstPoint->getDynamicSize();
        getOutputFile()->putInt32(currentOffset, size);
        currentOffset += sizeof(uint32_t);

        // Fill OppContent with nops: 0xd503201f
        uint64_t oppLength = DYNAMIC_POINT_SIZE_LIMIT * sizeof(uint8_t);
        EPAXAssert(oppLength % sizeof(uint32_t) == 0, "The "
          "DYNAMIC_POINT_SIZE_LIMIT is not divisible by the length of a nop");
        uint32_t nopInsn = 0xd503201f;
        for (auto offset = 0; offset < oppLength; offset += sizeof(uint32_t))
            getOutputFile()->putInt32(currentOffset + offset, nopInsn);
        currentOffset += oppLength;

        bool enable = true;
        getOutputFile()->putBool(currentOffset, enable);
    }

    InstrumentationFunction::InstrumentationFunction(BaseBinary* b,
      std::string funcName)
        : FileBase(b, 0, 0),
          IndexBase(0),
          NameBase(funcName),
          EPAXExport(EPAXExportClass_INSTFUNC),
          instrumentation(INVALID_PTR),
          relocationAddress(0)
    {
        instrumentation = new InstrumentationPoint(b, INVALID_PTR, 
          InsnPosition_INVLD);
    }

    InstrumentationFunction::~InstrumentationFunction() {
        delete instrumentation;
    }

    void InstrumentationFunction::emit() {
        instrumentation->emit();
    }


}; // namespace EPAX
