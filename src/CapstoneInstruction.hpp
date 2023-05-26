/**
 * @file CapstoneInstruction.hpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2015, EP Analytics, Inc.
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


#ifndef __EPAX_CapstoneInstruction_hpp__
#define __EPAX_CapstoneInstruction_hpp__

#ifdef HAVE_CAPSTONE

typedef struct cs_insn epax_cs_insn;

namespace EPAX {

    class Instruction;

    class CapstoneInstruction : public Instruction {
    protected:
        epax_cs_insn* info;
        size_t handle;

        bool useDefRegsSet;
        std::set<arm64_reg> defdRegs;
        std::set<arm64_reg> usedRegs;
        std::set<arm64_reg> liveInRegs;
        std::set<arm64_reg> liveOutRegs;

    public:
        CapstoneInstruction(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstruction();

        void replaceInstruction(rawbyte_t* insnBuf, const uint32_t size);
        virtual bool isArmV8() = 0;

        virtual PredCondition getCondition() = 0;

        virtual void instrumentMemOp(InstrumentationVariable* threadDataVar, 
          int64_t memopIndex) = 0;
        virtual void instrumentSveMemOp(InstrumentationVariable* threadDataVar,
          int64_t memopIndex) = 0;

        virtual uint32_t getOpCount() = 0;
        virtual void printOperandTypes() = 0;
        uint32_t getId();
        void getDefinedRegs(std::set<arm64_reg>& regs) = 0;
        void getUsedRegs(std::set<arm64_reg>& regs) = 0;
        std::string getDeadGPR(bool in) = 0;
        void getDeadGPRs(std::queue<std::string>& regNames, bool in,
          uint32_t numRegs) = 0;
        virtual uint8_t getWriteSize() = 0;
        void setLiveInRegs(std::set<arm64_reg>& regs) = 0;
        void setLiveOutRegs(std::set<arm64_reg>& regs) = 0;

        // control-related
        virtual bool generatesPCRelativeOffset() = 0;
        virtual bool generatesPCRelativeOffsetEscape() = 0;
        virtual bool isOffsetFromPage() = 0;
        bool hasFallthrough();
        virtual bool touchesPC() = 0;
        virtual bool isCall() = 0;
        virtual bool isReturn() = 0;
        uint64_t fallthroughTarget();
        virtual uint64_t getBranchTarget() = 0;
        uint32_t getControlTargets(std::vector<uint64_t>& tgts);
        virtual void setBranchTarget(uint64_t t) = 0;

        // ***Instruction Operations
        virtual bool isAlias() = 0;

        //    ALU bools
        virtual bool isFpOp() = 0;
        virtual bool isPolyOp() = 0;
        virtual bool isAddSubOp() = 0;
        virtual bool isComparisonOp() = 0;
        virtual bool isDivideOp() = 0;
        virtual bool isLogicOp() = 0;
        virtual bool isMinMaxOp() = 0;
        virtual bool isMultiplyOp() = 0;
        virtual bool isOtherALUOp() = 0;
        virtual bool isPermutationOp() = 0;
        virtual bool isReductionOp() = 0;
        virtual bool isSqrtOp() = 0;

        //    Branch bools
        virtual bool isConditionalBranch() = 0;
        virtual bool isUnconditionalBranch() = 0;
        virtual bool isFunctionCall() = 0;

        //   Helper bools
        virtual bool isAddrGenHelperOp() = 0;
        virtual bool isBitLogicHelperOp() = 0;
        virtual bool isConversionHelperOp() = 0;
        virtual bool isMoveHelperOp() = 0;
        virtual bool isOtherHelperOp() = 0;

        //   Memop bools
        virtual bool isAtomicMemop() = 0;
        virtual bool isHintingMemop() = 0;
        virtual bool isLoad() = 0;
        virtual bool isStore() = 0;
        virtual bool isPrefetch() = 0;
        virtual bool isSingleMemop() = 0;
        virtual bool isPairMemop() = 0;
        virtual bool isMultipleMemop() = 0;

        virtual bool isSVEMemop() = 0;

        virtual EPAXRegister getMemBaseRegister() = 0;
        virtual bool isMemOperandImmOnly() = 0;
        virtual uint64_t getMemOperandImmediate() = 0;
        virtual bool memOperandHasIndexReg() = 0;
        virtual EPAXRegister getMemIndexRegister() = 0;
        virtual bool doesMemOperandExtend() = 0;
        virtual bool isMemOperandSignedExtend() = 0;
        virtual bool doesMemOperandShift() = 0;
        virtual uint64_t getMemOperandShiftAmnt() = 0;
        // getElementSize()
        // getMemoryElementSize()

        virtual bool isMemOperandScalarImm() = 0;
        virtual bool isMemOperandScalar2() = 0;
        virtual bool isMemOperandScalarVector() = 0;
        virtual bool isMemOperandVectorImm() = 0;
        virtual bool hasPredicateRegister() = 0;
        virtual EPAXRegister getPredicateRegister() = 0;

        virtual bool isNop() = 0;

        virtual EPAXAddressingMode getAddressingMode() = 0;
        virtual uint32_t getDestinationRegisterSizeInBits() = 0;
        virtual uint32_t getDestinationDatatypeSizeInBits() = 0;
        virtual uint32_t getSourceRegisterSizeInBits() = 0;
        virtual uint32_t getSourceDatatypeSizeInBits() = 0;
        virtual uint32_t getSourceNumberOfElements() = 0;

        // FIXME are these doing what we need for get immediate?
        virtual int32_t getLdStImmediate() = 0;
        virtual bool isLdStImmediate() = 0;

        // More specific insns
        virtual bool isADRPInsn() = 0;
        virtual bool isSVELoopInsn() = 0;
        virtual bool isSveOp() = 0;

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() = 0;

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        virtual std::string stringForAssembly(uint64_t addr) = 0;
        std::string stringRep();
        virtual void print(std::ostream& stream = std::cout) = 0;

        uint32_t getBytes(std::vector<uint8_t>& bytes);
        uint64_t getNumBytes();
        uint32_t getGroupNames(std::vector<std::string>& cls);

        // Instrumentation
        virtual Instruction* createInstrumentedInstruction(Function* newFunction) = 0;
    }; // class CapstoneInstruction

    class CapstoneInstructionV7 : public CapstoneInstruction {
    public:
        CapstoneInstructionV7(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstructionV7();

        bool isArmV8() { return false; };

        void instrumentMemOp(InstrumentationVariable* bufferEntryPtr, 
          int64_t memOffset, InstrumentationVariable* zRegArr,
          InstrumentationVariable* index, InstrumentationVariable* sveSize,
          int64_t shiftOffset, int64_t zFlagOffset) { ShouldNotArrive; };
        virtual void instrumentSveMemOp(InstrumentationVariable* dest, int64_t
          destOffset) { ShouldNotArrive; };

        PredCondition getCondition();

        uint32_t getOpCount();
        void printOperandTypes() { ShouldNotArrive; };
        void getDefinedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        void getUsedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        uint8_t getWriteSize();
        std::string getDeadGPR(bool in) { ShouldNotArrive; }
        void getDeadGPRs(std::queue<std::string>& regNames, bool in,
          uint32_t numRegs) { ShouldNotArrive; }
        void setLiveInRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        void setLiveOutRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }

        bool generatesPCRelativeOffset();
        bool generatesPCRelativeOffsetEscape() { ShouldNotArrive; }
        bool isOffsetFromPage() { ShouldNotArrive; };
        bool touchesPC();
        bool isCall();
        bool isReturn();
        uint64_t getBranchTarget();
        virtual void setBranchTarget(uint64_t t) { ShouldNotArrive; }

        // ***Instruction Operations
        bool isAlias() { ShouldNotArrive; }

        //    ALU bools
        bool isFpOp();
        bool isPolyOp() { ShouldNotArrive; }
        bool isAddSubOp() { ShouldNotArrive; }
        bool isComparisonOp() { ShouldNotArrive; }
        bool isDivideOp() { ShouldNotArrive; }
        bool isLogicOp() { ShouldNotArrive; }
        bool isMinMaxOp() { ShouldNotArrive; }
        bool isMultiplyOp() { ShouldNotArrive; }
        bool isOtherALUOp() { ShouldNotArrive; }
        bool isPermutationOp() { ShouldNotArrive; }
        bool isReductionOp() { ShouldNotArrive; }
        bool isSqrtOp() { ShouldNotArrive; }

        //    Branch bools
        bool isConditionalBranch();
        bool isUnconditionalBranch();   
        bool isFunctionCall() { ShouldNotArrive; }

        //   Helper bools
        bool isAddrGenHelperOp() { ShouldNotArrive; }
        bool isBitLogicHelperOp() { ShouldNotArrive; }
        bool isConversionHelperOp() { ShouldNotArrive; }
        bool isMoveHelperOp() { ShouldNotArrive; }
        bool isOtherHelperOp() { ShouldNotArrive; }

        //   Memop bools
        bool isAtomicMemop() { ShouldNotArrive; }
        bool isHintingMemop() { ShouldNotArrive; }
        bool isLoad();
        bool isStore();
        bool isPrefetch() { ShouldNotArrive; }
        bool isSingleMemop() { ShouldNotArrive; }
        bool isPairMemop() { ShouldNotArrive; }
        bool isMultipleMemop() { ShouldNotArrive; }

        // FIXME
        bool isSVEMemop() { ShouldNotArrive; }

        // FIXME
        EPAXRegister getMemBaseRegister() { ShouldNotArrive; }
        bool isMemOperandImmOnly() { ShouldNotArrive; }
        uint64_t getMemOperandImmediate() { ShouldNotArrive; }
        bool memOperandHasIndexReg() { ShouldNotArrive; }
        EPAXRegister getMemIndexRegister() { ShouldNotArrive; }
        bool doesMemOperandExtend() { ShouldNotArrive; }
        bool isMemOperandSignedExtend() { ShouldNotArrive; }
        bool doesMemOperandShift() { ShouldNotArrive; }
        uint64_t getMemOperandShiftAmnt() { ShouldNotArrive; }
        // getElementSize()
        // getMemoryElementSize()

        // FIXME
        bool isMemOperandScalarImm() { ShouldNotArrive; }
        bool isMemOperandScalar2() { ShouldNotArrive; }
        bool isMemOperandScalarVector() { ShouldNotArrive; }
        bool isMemOperandVectorImm() { ShouldNotArrive; }
        bool hasPredicateRegister() { ShouldNotArrive; }
        EPAXRegister getPredicateRegister() { ShouldNotArrive; }

        bool isNop();

        virtual EPAXAddressingMode getAddressingMode() { ShouldNotArrive; }
        uint32_t getDestinationRegisterSizeInBits() { ShouldNotArrive; }
        uint32_t getDestinationDatatypeSizeInBits() { ShouldNotArrive; }
        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();
        uint32_t getSourceNumberOfElements();

        int32_t getADRPImmediate() { ShouldNotArrive; }
        int32_t getLdStImmediate() { ShouldNotArrive; }
        int32_t getLdStMemOffset() { ShouldNotArrive; }


        // More specific insns
        bool isADRPInsn();
        bool isLdStImmediate() { ShouldNotArrive; }
        bool isSVELoopInsn() { ShouldNotArrive; }
        bool isSveOp() { ShouldNotArrive; }

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() { ShouldNotArrive; }

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        std::string stringForAssembly(uint64_t addr) { ShouldNotArrive; };
        void print(std::ostream& stream = std::cout);

        // Instrumentation
        Instruction* createInstrumentedInstruction(Function* newFunction);

    }; // class CapstoneInstructionV7

    class CapstoneInstructionV8 : public CapstoneInstruction {
    public:
        CapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstructionV8();

        bool isArmV8() { return true; };

        void instrumentMemOp(InstrumentationVariable* bufferEntryPtr, 
          int64_t memOffset, InstrumentationVariable* zRegArr,
          InstrumentationVariable* index, InstrumentationVariable* sveSize,
          int64_t shiftOffset, int64_t zFlagOffset);
        virtual void instrumentSveMemOp(InstrumentationVariable* dest, int64_t
          destOffset);

        PredCondition getCondition();

        uint32_t getOpCount();
        void printOperandTypes();
        // TODO should this get moved to Instruction?
        uint8_t getWriteSize();
        uint64_t getOperand();

        void getDefinedRegs(std::set<arm64_reg>& regs);
        void getUsedRegs(std::set<arm64_reg>& regs);
        std::string getDeadGPR(bool in);
        void getDeadGPRs(std::queue<std::string>& regNames, bool in,
          uint32_t numRegs);
        void getDeadGPRs(std::set<arm64_reg>& regs, bool in);
        void setUseDefRegs();
        void setLiveInRegs(std::set<arm64_reg>& regs);
        void setLiveOutRegs(std::set<arm64_reg>& regs);

        bool generatesPCRelativeOffset();
        bool generatesPCRelativeOffsetEscape();
        bool isOffsetFromPage();
        bool touchesPC();
        bool isCall();
        bool isReturn();
        uint64_t getBranchTarget();
        virtual void setBranchTarget(uint64_t t);

        // ***Instruction Operations
        bool isAlias();

        //    ALU bools
        bool isFpOp();
        bool isPolyOp();
        bool isAddSubOp();
        bool isComparisonOp();
        bool isDivideOp();
        bool isLogicOp();
        bool isMinMaxOp();
        bool isMultiplyOp();
        bool isOtherALUOp();
        bool isPermutationOp();
        bool isReductionOp();
        bool isSqrtOp();

        //    Branch bools
        bool isConditionalBranch();
        bool isUnconditionalBranch();   
        bool isFunctionCall();

        //   Helper bools
        bool isAddrGenHelperOp();
        bool isBitLogicHelperOp();
        bool isConversionHelperOp();
        bool isMoveHelperOp();
        bool isOtherHelperOp();

        //   Memop bools
        bool isAtomicMemop();
        bool isHintingMemop();
        bool isLoad();
        bool isStore();
        bool isPrefetch();
        bool isSingleMemop();
        bool isPairMemop();
        bool isMultipleMemop();

        // FIXME
        bool isSVEMemop();

        // FIXME
        EPAXRegister getMemBaseRegister();
        bool isMemOperandImmOnly();
        uint64_t getMemOperandImmediate();
        bool memOperandHasIndexReg();
        EPAXRegister getMemIndexRegister();
        bool doesMemOperandExtend();
        bool isMemOperandSignedExtend();
        bool doesMemOperandShift();
        uint64_t getMemOperandShiftAmnt();
        // getElementSize()
        // getMemoryElementSize()

        // FIXME
        bool isMemOperandScalarImm();
        bool isMemOperandScalar2();
        bool isMemOperandScalarVector();
        bool isMemOperandVectorImm();
        bool hasPredicateRegister();
        EPAXRegister getPredicateRegister();

        bool isNop();

        EPAXAddressingMode getAddressingMode();
        uint32_t getDestinationRegisterSizeInBits();
        uint32_t getDestinationDatatypeSizeInBits();
        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();
        uint32_t getSourceNumberOfElements();

        int32_t getADRPImmediate();
        int32_t getLdStImmediate();
        int32_t getLdStMemOffset();

        // More specific insns
        bool isADRPInsn();
        bool isLdStImmediate();
        bool isSVELoopInsn();
        bool isSveOp();

        // Workaround for insns that are not in the assembler yet
        bool isAssemblable();

        // Classification helper functions
        bool isFPTypeHelper();
        bool isPolyTypeHelper();

        bool isConditionalBranchHelper();
        bool isUnconditionalBranchHelper();
        bool isFunctionCallHelper();

        bool isLoadHelper();
        bool isStoreHelper();
        bool isPrefetchHelper();
        bool isSingleMemopHelper();
        bool isPairMemopHelper();
        bool isMultipleMemopHelper();
        bool isHintMemopHelper();
        bool isAtomicMemopHelper();

        bool isAddSubHelper();
        bool isMultiplyHelper();
        bool isDivideHelper();
        bool isCompareHelper();
        bool isLogicHelper();
        bool isMinMaxHelper();
        bool isSqrtHelper();
        bool isPermuteHelper();
        bool isReductionHelper();
        bool isOtherALUOpHelper();
        
        bool isMoveHelperOpHelper();
        bool isBitLogicHelperOpHelper();
        bool isConversionHelperOpHelper();
        bool isAddrGenHelperOpHelper();
        bool isOtherHelperOpHelper();

        bool isAliasHelper();

        bool hasImmediate();
        void replaceImmediateInOpStr(cs_arm64_op* opToReplace, uint64_t 
          replacement);

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        std::string stringForAssembly(uint64_t addr);
        void print(std::ostream& stream = std::cout);

        // Instrumentation
        Instruction* createInstrumentedInstruction(Function* newFunction);
        virtual bool isRelocatable();

    }; // class CapstoneInstructionV8

    // Instrumented Instructions are instructions that can be instrumented.
    // Thus, there should be an original instruction (one from the original
    // inputted binary)
    class InstrumentedCapstoneInstructionV8 : public CapstoneInstructionV8 {
    protected:
        CapstoneInstructionV8* original;

    public:
        InstrumentedCapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a,
          const rawbyte_t* r, Function* func, size_t h,
          CapstoneInstructionV8* orig);
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        virtual ~InstrumentedCapstoneInstructionV8() {};

    }; // class InstrumentedCapstoneInstructionV8

    // Instrumentation Instructions are those that are added by 
    // instrumentation. 
    class InstrumentationCapstoneInsnV8 : public CapstoneInstructionV8 {
    protected:
        InstrumentationPoint* instrumentationPoint;

    public:
        InstrumentationCapstoneInsnV8(epax_cs_insn* insn, const uint64_t a,
          const rawbyte_t* r, size_t h, InstrumentationPoint* instPt);
        virtual ~InstrumentationCapstoneInsnV8() {};
        virtual InstrumentationPoint* getInstrumentationPoint() {
          return instrumentationPoint; }

    }; // class InstrumentationCapstoneInsnV8



} // namespace EPAX

#endif // HAVE_CAPSTONE

#endif // __EPAX_CapstoneInstruction_hpp__

