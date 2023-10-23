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

    typedef struct diet_cs_arm {
        bool usermode;
        int vector_size;
        arm_vectordata_type vector_data;
        arm_cpsmode_type cps_mode;
        arm_cpsflag_type cps_flag;
        arm_cc cc;
        bool update_flags;
        bool writeback;
        arm_mem_barrier mem_barrier;
        uint8_t op_count;
        cs_arm_op* operands;
    } diet_cs_arm;

    typedef struct diet_cs_arm64 {
        arm64_cc cc;
        bool update_flags;
        bool writeback;
        arm64_insn_group group;
        uint8_t op_count;
        cs_arm64_op* operands;
    } diet_cs_arm64;

    typedef struct diet_cs_detail {
        uint16_t* regs_read;
        uint8_t regs_read_count;
        uint16_t* regs_write;
        uint16_t regs_write_count;
        uint8_t* groups;
        uint8_t groups_count;

        union {
            diet_cs_arm64 arm64;
            diet_cs_arm arm;
        };
        bool is64;
    } diet_cs_detail;

    typedef struct diet_cs_insn {
        unsigned int id;
        uint64_t address;
        uint16_t size;
        uint8_t bytes[24];
        char mnemonic[CS_MNEMONIC_SIZE];
        char op_str[160];
        diet_cs_detail* detail;
    } diet_cs_insn;

    class CapstoneInstruction : public Instruction {
    protected:
        diet_cs_insn* info;
        size_t handle;

        bool useDefRegsSet;
        std::set<arm64_reg> defdRegs;
        std::set<arm64_reg> usedRegs;
        std::set<arm64_reg> deadInRegs;
        std::set<arm64_reg> deadOutRegs;

        cs_arm64_op* getOperandV8(uint32_t num);

    public:
        CapstoneInstruction(epax_cs_insn* insn, const uint64_t a, 
          const rawbyte_t* r, Function* func, size_t h);
        CapstoneInstruction(const uint64_t a, const rawbyte_t* r, 
          Function* func, size_t h);
        virtual ~CapstoneInstruction();
        void deleteInfo();
        diet_cs_insn* getInfo() { return info; }
        void invalidateInfo() { info = INVALID_PTR; }

        diet_cs_insn* createInfo(epax_cs_insn* insn);
        void replaceInstruction(rawbyte_t* insnBuf, const uint32_t size);
        virtual bool isArmV8() = 0;

        virtual PredCondition getCondition() = 0;

        virtual uint32_t getOpCount() = 0;
        virtual void printOperandTypes() = 0;
        void cleanLiveness() = 0;
        uint32_t getId();
        void getDefinedRegs(std::set<arm64_reg>& regs) = 0;
        void getUsedRegs(std::set<arm64_reg>& regs) = 0;
        std::string getDeadGPR(bool in) = 0;
        void getDeadGPRs(std::queue<EPAXRegister>& regs, bool in,
          uint32_t numRegs) = 0;
        virtual uint8_t getWriteSize() = 0;
        virtual void copyDeadInRegs(std::set<arm64_reg>& deadRegs) = 0;
        virtual void copyDeadOutRegs(std::set<arm64_reg>& deadRegs) = 0;
        void setDeadInRegs(std::set<arm64_reg>& liveRegs) = 0;
        void setDeadOutRegs(std::set<arm64_reg>& liveRegs) = 0;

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

        virtual bool isPredicated() = 0;

        virtual bool hasMemBaseRegister() = 0;
        virtual bool hasMemIndexRegister() = 0;
        virtual bool hasMemImmediate() = 0;
        virtual EPAXRegister getMemBaseRegister() = 0;
        virtual int64_t getMemOperandDisplacement() = 0;
        virtual int64_t getMemOperandImmediate() = 0;
        virtual EPAXRegister getMemIndexRegister() = 0;
        virtual bool doesMemOperandExtend() = 0;
        virtual bool isMemOperandSignedExtend() = 0;
        virtual std::string getMemOperandExtendString() = 0;
        virtual bool doesMemOperandShift() = 0;
        virtual uint64_t getMemOperandShiftAmnt() = 0;
        virtual uint64_t getElementSize() = 0;
        virtual uint64_t getMemoryElementSize() = 0;

        virtual bool isMemOperandScalarImm() = 0;
        virtual bool isMemOperandScalarScalar() = 0;
        virtual bool isMemOperandScalarVector() = 0;
        virtual bool isMemOperandVectorImm() = 0;
        virtual EPAXRegister getPredicateRegister() = 0;

        virtual bool isNop() = 0;

        virtual EPAXAddressingMode getAddressingMode() = 0;
        virtual uint32_t getDestinationRegisterSizeInBits() = 0;
        virtual uint32_t getDestinationDatatypeSizeInBits() = 0;
        virtual uint32_t getSourceRegisterSizeInBits() = 0;
        virtual uint32_t getSourceDatatypeSizeInBits() = 0;
        virtual uint32_t getSourceNumberOfElements() = 0;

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
        CapstoneInstructionV7(epax_cs_insn* insn, const uint64_t a, 
          const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstructionV7();

        bool isArmV8() { return false; };

        PredCondition getCondition();

        uint32_t getOpCount();
        void printOperandTypes() { ShouldNotArrive; };
        void cleanLiveness() { ShouldNotArrive; }
        void getDefinedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        void getUsedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        uint8_t getWriteSize();
        std::string getDeadGPR(bool in) { ShouldNotArrive; }
        void getDeadGPRs(std::queue<EPAXRegister>& regs, bool in,
          uint32_t numRegs) { ShouldNotArrive; }
        void copyDeadInRegs(std::set<arm64_reg>& deadRegs) { ShouldNotArrive; }
        void copyDeadOutRegs(std::set<arm64_reg>& deadRegs) { ShouldNotArrive; }
        void setDeadInRegs(std::set<arm64_reg>& liveRegs) { ShouldNotArrive; }
        void setDeadOutRegs(std::set<arm64_reg>& liveRegs) { ShouldNotArrive; }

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

        bool isPredicated() { ShouldNotArrive; }

        bool hasMemBaseRegister() { ShouldNotArrive; }
        bool hasMemIndexRegister() { ShouldNotArrive; }
        bool hasMemImmediate() { ShouldNotArrive; }
        EPAXRegister getMemBaseRegister() { ShouldNotArrive; }
        int64_t getMemOperandDisplacement() { ShouldNotArrive; }
        int64_t getMemOperandImmediate() { ShouldNotArrive; }
        EPAXRegister getMemIndexRegister() { ShouldNotArrive; }
        bool doesMemOperandExtend() { ShouldNotArrive; }
        std::string getMemOperandExtendString() { ShouldNotArrive; }
        bool isMemOperandSignedExtend() { ShouldNotArrive; }
        bool doesMemOperandShift() { ShouldNotArrive; }
        uint64_t getMemOperandShiftAmnt() { ShouldNotArrive; }
        uint64_t getElementSize() { ShouldNotArrive; }
        uint64_t getMemoryElementSize() { ShouldNotArrive; }

        bool isMemOperandScalarImm() { ShouldNotArrive; }
        bool isMemOperandScalarScalar() { ShouldNotArrive; }
        bool isMemOperandScalarVector() { ShouldNotArrive; }
        bool isMemOperandVectorImm() { ShouldNotArrive; }
        EPAXRegister getPredicateRegister() { ShouldNotArrive; }

        bool isNop();

        virtual EPAXAddressingMode getAddressingMode() { ShouldNotArrive; }
        uint32_t getDestinationRegisterSizeInBits() { ShouldNotArrive; }
        uint32_t getDestinationDatatypeSizeInBits() { ShouldNotArrive; }
        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();
        uint32_t getSourceNumberOfElements();

        int32_t getADRPImmediate() { ShouldNotArrive; }

        // More specific insns
        bool isADRPInsn();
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
    protected:
        cs_arm64_op getMemoryOperand();

    public:
        CapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a, 
          const rawbyte_t* r, Function* func, size_t h);
        CapstoneInstructionV8(const uint64_t a, const rawbyte_t* r, 
          Function* func, size_t h);
        virtual ~CapstoneInstructionV8();

        bool isArmV8() { return true; };

        PredCondition getCondition();

        uint32_t getOpCount();
        void printOperandTypes();
        // TODO should this get moved to Instruction?
        uint8_t getWriteSize();

        void cleanLiveness();
        void getDefinedRegs(std::set<arm64_reg>& regs);
        void getUsedRegs(std::set<arm64_reg>& regs);
        std::string getDeadGPR(bool in);
        void getDeadGPRs(std::queue<EPAXRegister>& regs, bool in,
          uint32_t numRegs);
        void getDeadGPRs(std::set<arm64_reg>& regs, bool in);
        EPAXRegister getEPAXRegister(arm64_reg csRegister);
        void setUseDefRegs();
        void setDeadInRegs(std::set<arm64_reg>& liveRegs);
        void setDeadOutRegs(std::set<arm64_reg>& liveRegs);

        void setUseDefRegs(csh csHandle, epax_cs_insn* info);
        void copyDeadInRegs(std::set<arm64_reg>& deadRegs);
        void copyDeadOutRegs(std::set<arm64_reg>& deadRegs);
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

        bool isPredicated();

        bool hasMemBaseRegister();
        bool hasMemIndexRegister();
        bool hasMemImmediate();
        EPAXRegister getMemBaseRegister();
        int64_t getMemOperandDisplacement();
        int64_t getMemOperandImmediate();
        EPAXRegister getMemIndexRegister();
        bool doesMemOperandExtend();
        std::string getMemOperandExtendString();
        bool isMemOperandSignedExtend();
        bool doesMemOperandShift();
        uint64_t getMemOperandShiftAmnt();
        uint64_t getElementSize();
        uint64_t getMemoryElementSize();

        bool isMemOperandScalarImm();
        bool isMemOperandScalarScalar();
        bool isMemOperandScalarVector();
        bool isMemOperandVectorImm();
        EPAXRegister getPredicateRegister();

        bool isNop();

        EPAXAddressingMode getAddressingMode();
        uint32_t getDestinationRegisterSizeInBits();
        uint32_t getDestinationDatatypeSizeInBits();
        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();
        uint32_t getSourceNumberOfElements();

        int32_t getADRPImmediate();

        // More specific insns
        bool isADRPInsn();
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
        InstrumentedCapstoneInstructionV8(const uint64_t a, const rawbyte_t* r, 
          Function* func, size_t h, CapstoneInstructionV8* orig);
        // We assume that original pointers will be deleted when the original
        // binary is deleted...maybe this is a poor assumption.
        virtual ~InstrumentedCapstoneInstructionV8();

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

