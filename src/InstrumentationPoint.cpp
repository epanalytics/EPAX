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

#include "InstrumentationPoint.hpp"
#include "InstrumentationCommand.hpp"
#include "OutputFile.hpp"

namespace EPAX {
    const char* InsnPositionNames[InsnPosition_total] = {
        "Before",
        "After",
        "INVALID"
    };

    InstrumentationPoint::InstrumentationPoint(BaseBinary* b, 
      Instruction* insn, InsnPosition pos)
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
          instrumentationAddr(0)
    {
        if (insn != INVALID_PTR)
            setMemoryAddress(insn->getMemoryAddress());
        instrumentationInsns = new std::vector<Instruction*>();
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

    void InstrumentationPoint::addInstrumentationInsn(Instruction* insn) {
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

    // This function creates a SimpleInstrumentationCommand and then adds it
    // to the InstrumentationPoint's commands.
    void InstrumentationPoint::addSimpleCommand(std::string simpleAssembly) {
        SimpleInstrumentationCommand* c = new SimpleInstrumentationCommand(this,
          simpleAssembly);
        instCommands->push_back(c);
    }

    // This loads a save register from the stack into the specified register              
    void InstrumentationPoint::restoreFromStack(EPAXRegister dest, EPAXRegister           
      origReg) {                                                                          
        RestoreFromStackCommand* c = new RestoreFromStackCommand(this, dest,              
          origReg);                                                                       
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
            startAddr = c->submitInstructions(startAddr);
        }
        return startAddr;
    }

    void InstrumentationPoint::emit() {
        // similar to function emit
        std::vector<uint8_t> bytesInInstPt;
        for (uint32_t i = 0; i < instrumentationInsns->size(); i++) {
            Instruction* insn = instrumentationInsns->at(i);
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

    Instruction* InstrumentationPoint::getInstrumentedInsn() {
        EPAXAssert(IS_VALID_PTR(instrumentedInsn), "Could not find insn to "
          "trampoline back to.");
        return instrumentedInsn;
    }
        
    Instruction* InstrumentationPoint::getTrampolineBackInsn() {
        return trampolineBack;
    }

    bool InstrumentationPoint::isBranch(uint64_t currAddr, uint32_t 
      numOfInsnsNeeded) {
        // Max jump for unconditional branch is 128 MB
        int64_t maxJumpUnConditional = 128 * 1024 * 1024;
        // Max jump for conditional branch is 1 MB
        int64_t maxJumpConditional = 1024 * 1024;
        Instruction* toCheck = getInstrumentedInsn();
        uint32_t firstInsnIdx = toCheck->getIndex();
        Function* function = toCheck->getFunction();
        for (int i = 0; i < numOfInsnsNeeded; i++) {
            if (i > 0) {
                Instruction* nextInsn = function->findInstruction(toCheck->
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
            if (toCheck->isConditionalBranch())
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
        Instruction* toCheck = this->getInstrumentedInsn();
        for (int i = 0; i < numOfInsnsNeeded; i++) {
            if ( toCheck->isLoad() || toCheck->isStore() ) {
                if ( toCheck->isLdStImmediate()) {
                    int32_t opImm = toCheck->getLdStImmediate();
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

    void InstrumentationPoint::setStartAddr(uint64_t addr) {
        instrumentationAddr = addr;
    }
        
    void InstrumentationPoint::setTrampolineBackInsn(Instruction* insn) {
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

    /*void InstrumentationPoint::instrumentMemOpMem(arm64_reg base, int32_t disp){
        uint32_t baseInt = (int)base;
        std::string addOp = "";
        // incase we are using x0 lets restore x0 from the stack without
        // modifying the stack 
        int oldx0offset = 0;
        // Stack modification values are being calculated from 
        // InstrumentedElfBinary::generateRegisterSave, currently starting at
        // line 1558
        // starting at line 1562, we save x0 at that current SP so this is were
        // we will start calculating from. The loop runs a total of 15 times
        // and then one more after the loop, that is 16*16 (16 bytes subbed from
        // sp 16 times) (we actually write to the modified SP value, but because
        // there was the SP modification to save nzcv, it cancels out)
#ifdef ASSUME_NOT_SVE
        // if we fall into ASSUME_NOT_SVE, we get 6 more modifications of -16
        // to SP. 6+16 = 22 modifications total of 16 bytes, 22*16
        oldx0offset = 22*16;
#else
        // if we ARE doing sve, we still do that original 16*16 which is 256 or
        // 0x100, the sp modifications we make are also all 256 or 0x100 and 
        // there are 7 of them, so 0x100 + 6(0x100) = 0x700
        oldx0offset = 0x700;
#endif
        addOp = "ldr x0, [sp, #"+std::to_string(oldx0offset)+"]";
        this->addSimpleCommand(addOp);
        // Stack has changed. Get original stack value
        if (baseInt == ARM64_REG_SP) {
            addOp = "mov x4, sp";
            this->addSimpleCommand(addOp);
            addOp = "add x4, x4, #" + std::to_string(disp);
            this->addSimpleCommand(addOp);
            // No matter if we are assuming sve or not, we always modify the
            // stack by 0x190 bytes. This is 16*16 as like before but with the
            // extra 128 bytes we used to preserve the working SP. 16*16 = 256
            // + 128 = 384 + 16 for when we modified SP while saving nczv bits
            // (which happens after the the #ifdef) giving us 400 or 0x190
            int oldSpOffset = 0x190;
#ifdef ASSUME_NOT_SVE
            // Again if not SVE, 6 modifications of 16 bytes each will be added
            // to the total
            oldSpOffset += 6*16;
#else
            // else we modify sp 6 times by the amount of 256 bytes and add it
            // to the total
            oldSpOffset += 6*256;
#endif
            // and then we add it because we originally were subtracting from 
            // SP
            addOp = "add x4, x4, #" + std::to_string(oldSpOffset);
            this->addSimpleCommand(addOp);
            return;
        }
        uint32_t scaledDown = baseInt;
        if (baseInt >= ARM64_REG_X0 && baseInt <= ARM64_REG_X28) { 
            scaledDown = baseInt - ARM64_REG_X0;
        }
        if (baseInt == ARM64_REG_FP) {
            scaledDown = 29;
        }
        if (baseInt == ARM64_REG_LR) {
            scaledDown = 30;
        }
        addOp = "mov x4, x" + std::to_string(scaledDown);
        this->addSimpleCommand(addOp);
        addOp = "mov x5, #" + std::to_string(disp);
        this->addSimpleCommand(addOp);
        addOp = "add x4, x4, x5";
        this->addSimpleCommand(addOp);
    }*/

    void InstrumentationPoint::instrumentMemOpMem(arm64_reg base, int32_t disp){          
        //convert from arm64_reg to EPAXRegister                                          
        uint64_t insnAddrr = this->getInstrumentedInsn()->getAddr();                      
        if ( (base > ARM64_REG_X30 || base < ARM64_REG_X0) &&                             
          !((base != ARM64_REG_SP) || (base != ARM64_REG_FP) ||                           
          (base != ARM64_REG_LR)) ) {                                                     
            // error condition                                                            
            EPAXAssert(false, "memop is not instrumenting an x register or sp.");         
        }                                                                                 
        EPAXRegister epaxBase;                                                            
        if (base == ARM64_REG_SP) {                                                       
            epaxBase = EPAXRegister_sp;                                                   
        } else if (base == ARM64_REG_FP) {                                                
            epaxBase = EPAXRegister_x29;                                                  
        } else if (base == ARM64_REG_LR) {                                                
            epaxBase = EPAXRegister_x30;                                                  
        } else {                                                                          
            uint64_t scaledDown = base - ARM64_REG_X0;                                    
            epaxBase = (EPAXRegister) scaledDown;                                         
        }                                                                                 
        this->restoreFromStack(EPAXRegister_x4, epaxBase);                                
        this->addSimpleCommand("mov x5, #" + std::to_string(disp));                       
        this->addSimpleCommand("add x4, x4, x5");                                         
    }

    void InstrumentationPoint::instrumentMemOpImm(int64_t dispSigned) {
        uint64_t disp = static_cast<uint64_t>(dispSigned);
        // zero x4
        // disp >> 48 into x5
        // and x5 x5 0xffff
        // orr x4 x4 x5
        // lsl x4 16
        // disp >> 32 into x5
        // and x5 x5 0xffff
        // orr x4 x4 x5
        // lsl x4 16
        // disp >> 16 into x5
        // and x5 x5 0xffff
        // orr x4 x4 x5
        // lsl x4 16
        // disp into x5
        // and x5 x5 0xffff
        // orr x4 x4 x5

        // zero x4
        std::string op = "mov x4, xzr";
        this->addSimpleCommand(op);
        // disp >> 48 into x5
        // and x5 x5 0xffff
        uint64_t top16 = disp >> 48;
        top16 = top16 & 0xffff;
        op = "movz x5, #" + std::to_string(top16);
        this->addSimpleCommand(op);
        // orr x4 x4 x5
        // lsl x4 16
        op = "orr x4, x4, x5, lsl #16";
        this->addSimpleCommand(op);
        // disp >> 32 into x5
        // and x5 x5 0xffff
        uint64_t second16 = disp >> 32;
        second16 = second16 & 0xffff;
        op = "movz x5, #" + std::to_string(second16);
        this->addSimpleCommand(op);
        // orr x4 x4 x5
        // lsl x4 16
        op = "orr x4, x4, x5, lsl #16";
        this->addSimpleCommand(op);
        // disp >> 16 into x5
        // and x5 x5 0xffff
        uint64_t third16 = disp >> 16;
        third16 = third16 & 0xffff;
        op = "movz x5, #" + std::to_string(third16);
        this->addSimpleCommand(op);
        // orr x4 x4 x5
        // lsl x4 16
        op = "orr x4, x4, x5, lsl #16";
        this->addSimpleCommand(op);
        // disp into x5
        // and x5 x5 0xffff
        uint64_t bottom16 = disp & 0xffff;
        op = "movz x5, #" + std::to_string(bottom16);
        this->addSimpleCommand(op);
        // orr x4 x4 x5
        op = "orr x4, x4, x5";
        this->addSimpleCommand(op);
    }

    InstrumentationVariable::InstrumentationVariable(BaseBinary* b,
      std::string varName, uint64_t elementSize, uint64_t numElements)
        : FileBase(b, 0, 0),
          IndexBase(0),
          NameBase(varName),
          EPAXExport(EPAXExportClass_VAR),
          elementSize(elementSize),
          numElements(numElements),
          startAddr(0)
    {
        // By default, all bits are to be initialized to zero
        for (uint32_t i = 0; i < (getVariableSize()/sizeof(uint8_t)); i++) {
            initialBytes.push_back(0);
        }
    }

    InstrumentationVariable::~InstrumentationVariable() {
    }

    void InstrumentationVariable::emit() {
        // Regular variables will just emit 0s
      /*  if (isName("EPAX_printStr")) {
            initialBytes.push_back('h');
            initialBytes.push_back('e');
            initialBytes.push_back(' ');
            initialBytes.push_back('%');
            initialBytes.push_back('d');
            initialBytes.push_back('\n');
            initialBytes.push_back('\0');

        } */

        if (getVariableSize() > 0) {
            EPAXAssert(initialBytes.size() > 0, "Variable uninitialized but "
              "it should have been initialized to zero");
            uint64_t currentOffset = getFileOffset();
            uint64_t byteSize = sizeof(uint8_t);
            for (std::vector<uint8_t>::const_iterator it =
              initialBytes.begin(); it != initialBytes.end(); it++) {
                rawbyte_t byte = (rawbyte_t)(*it);
                getOutputFile()->putBytes(currentOffset, byteSize, &byte);
                currentOffset += byteSize;
            }
        }

    }

    void InstrumentationVariable::setInitialBytes(
      std::vector<uint8_t> newBytes) {
        // Recall that bytes were already initialized to 0 at creation.
        // Clear that and reset
        initialBytes.clear();
        for (std::vector<uint8_t>::const_iterator it = newBytes.begin(); it != 
          newBytes.end(); it++) {
            char c = (*it);
            initialBytes.push_back(c);
        }

    }

    void InstrumentationVariable::setStartAddr(uint64_t addr) {
        startAddr = addr;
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
