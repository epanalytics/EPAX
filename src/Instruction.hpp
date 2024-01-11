/**
 * @file Instruction.hpp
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


#ifndef __EPAX_Instruction_hpp__
#define __EPAX_Instruction_hpp__

#include <queue>

typedef struct cs_insn epax_cs_insn;
typedef struct InstructionClassification_s InstructionClassification;

namespace EPAX {

    class BaseBinary;
    class BasicBlock;
    class Function;
    class InstrumentationSnippet;
    class IndexBase;
    class Link;
    class MemoryBase;


    typedef enum {
      EPAXAddressingMode_Imm = 0,         // just immediate
      // ldr x0, [x1, #16]
      EPAXAddressingMode_Base,            // has base but no index
      // ldr x0, [x1, x2]
      EPAXAddressingMode_Base_Plus_Index, // has base and an index
      // ld1d z0.d, p0/z, [x0, #1, MUL VL]
      EPAXAddressingMode_SVE_Scalar_Plus_Imm,
      // ld1d z1.d, p0/z, [x0, x1, LSL #3]
      EPAXAddressingMode_SVE_Scalar_Plus_Scalar,
      // ld1d z0.d. p0/z, [x0 z1.d, sxtw #3]
      EPAXAddressingMode_SVE_Scalar_Plus_Vector,
      // ld1d z0.d, p0/z, [z1.d, #8]
      EPAXAddressingMode_SVE_Vector_Plus_Imm,
      EPAXAddressingMode_INVALID
    } EPAXAddressingMode;

    typedef enum PredCondition_e : int {
        PredCondition_EQ = 0,
        PredCondition_NE,
        PredCondition_HS,
        PredCondition_LO,
        PredCondition_MI,
        PredCondition_PL,
        PredCondition_VS,
        PredCondition_VC, 
        PredCondition_HI,
        PredCondition_LS,
        PredCondition_GE,
        PredCondition_LT,
        PredCondition_GT,
        PredCondition_LE,
        PredCondition_AL,
        PredCondition_INVALID,
        PredCondition_total
    } PredCondition;

    typedef enum DisasmMode_e : int {
        DisasmMode_ARM,
        DisasmMode_THUMB,
        DisasmMode_THUMB2_16,
        DisasmMode_THUMB2,
        DisasmMode_ARM_VFP,
        DisasmMode_THUMB2_VFP,
        DisasmMode_ARM_NEON,
        DisasmMode_THUMB2_NEON,

        DisasmMode_INVLD = -1,
    } DisasmMode;

    // Basic Instruction
    // Has a location, the bytes required to emit it, and any links (to/from)
    // The links are not required. This should be used for instructions added 
    // by tools (e.g., "add x1, x1, x1") or instructions where the details from 
    // static analysis are not necessary (e.g., instructions from a function 
    // that will not be instrumented and relocated)
    class InstructionBase : public MemoryBase, public IndexBase, public 
      EPAXExport {
    protected:
        rawbyte_t instructionBytes[4];
        Link* linkTo;                 // Link where this is a parent insn
        std::vector<Link*> linkedBy;  // Links where this is a child insn
    public:
        InstructionBase(const uint64_t a, const rawbyte_t* r);
        InstructionBase(const uint64_t a, std::vector<uint8_t>& insnBytes);
        virtual ~InstructionBase();

        // NOTE: Unconditional jumps need to be an offset, not an address in 
        //       the instruction string
        static uint32_t assembleFromString(std::vector<uint8_t>& bytes,
          std::string insnString, uint64_t startAddr);

        virtual uint32_t getBytes(std::vector<uint8_t>& bytes);
        // Returns # of bytes
        virtual uint64_t getNumBytes();

        void replaceBytes(std::vector<uint8_t>& bytes);
        void replaceInstruction(std::vector<uint8_t>& bytes);
        virtual void replaceInstruction(rawbyte_t* insnBuf, const uint32_t
          size);

        virtual void print(std::ostream& stream = std::cout) { ShouldNotArrive;}

        // Links
        virtual Link* getLinkTo() { return linkTo; }
        virtual void resetLinkTo() { linkTo = INVALID_PTR; }
        virtual void setLinkTo(Link* l) { linkTo = l; }

        virtual bool isDetailed() { return false; }
        virtual InstrumentationPoint* getInstrumentationPoint() { 
          return INVALID_PTR; }

        virtual DetailedInstruction* getDetailedInstruction()
          { ShouldNotArrive; }
        virtual uint64_t getBranchTarget() { ShouldNotArrive; }
        virtual void setBranchTarget(uint64_t t) { ShouldNotArrive; }
    };

    // Detailed Instruction
    // For instructions where the user needs to know any sort of information
    // about it (e.g., is this a load/store). Should mostly be used for 
    // instructions that will eventually be relocated
    class DetailedInstruction : public InstructionBase {
    protected:
        InstructionClassification* classification;
        BasicBlock* basicblock;
        Function* function;


        bool useDefRegsSet;
        std::set<EPAXRegister> defdRegs;
        std::set<EPAXRegister> usedRegs;
        std::set<EPAXRegister> deadInRegs;
        std::set<EPAXRegister> deadOutRegs;
    public:
        DetailedInstruction(const uint64_t a, const rawbyte_t* r, Function*
          func);
        virtual ~DetailedInstruction() {}

        virtual bool isDetailed() { return true; }

        // Getters and Setters for Class Members
        InstructionClassification* getClassification()
          { return classification; }
        BasicBlock* getBasicBlock() { return basicblock; }
        Function* getFunction() { return function; }
        void setBasicBlock(BasicBlock* bb) { basicblock = bb; }
        void setFunction(Function* f) { function = f; }
        virtual DetailedInstruction* getDetailedInstruction() { return this; }

        // Common Functions
        //
        // Control-Related
        virtual uint64_t fallthroughTarget();
        virtual const char* const getConditionName();
        virtual uint32_t getControlTargets(std::vector<uint64_t>& tgts);
        virtual bool hasFallthrough();
        virtual bool isOffsetFromPage();

        // Instruction Classification
        virtual bool isALUOp();
        virtual bool isBranch();
        virtual bool isCall();
        virtual bool isHelperOp();
        virtual bool isMemop();

        // The rest of these functions must be overwritten by a class that
        // extends this one. That class will disassemble the instruction,
        // (presumably) populate an object with the details, and implement the
        // methods to get those details.

        // Disassembly
        static void disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t
          size, std::vector<DetailedInstruction*>& insns, fastmap<uint64_t,
          uint32_t>::map& insn_map, DisasmMode mode, Function* func,
          bool isARMv8);
        static void freedisasm(std::vector<void*>* handlers);

        uint8_t getWriteSize() { ShouldNotArrive; }
        virtual void cleanLiveness();
        virtual void setUseDefRegs(csh csHandle, epax_cs_insn* info)
          { ShouldNotArrive; }
        virtual void getDefinedRegs(std::set<EPAXRegister>& regs);
        virtual void getUsedRegs(std::set<EPAXRegister>& regs);
        // Get dead GPR for insn (for in, in = true, for out, in = false)
        virtual std::string getDeadGPR(bool in);
        virtual void getDeadGPRs(std::set<EPAXRegister>& regs, bool in);
        virtual void getDeadGPRs(std::queue<EPAXRegister>& regs, bool in,
          uint32_t numRegs);
        virtual void copyDeadRegs(std::set<EPAXRegister>& deadRegs, bool in);
        virtual void setDeadRegs(std::set<EPAXRegister>& liveRegs, bool in);
        
        virtual bool isMemOperandScalarImm();
        virtual bool isMemOperandScalarScalar();
        virtual bool isMemOperandScalarVector();
        virtual bool isMemOperandVectorImm();

        // Links
        virtual Link* generateLinkTo();

        // Instrumentation functions
        virtual DetailedInstruction* createInstrumentedInstruction(Function* 
          newFunction) { ShouldNotArrive; }

        // Control-related
        virtual PredCondition getCondition() { ShouldNotArrive; }
        virtual bool generatesPCRelativeOffset() { ShouldNotArrive; }
        virtual bool generatesPCRelativeOffsetEscape() { ShouldNotArrive; }
        virtual uint64_t getBranchTarget() { ShouldNotArrive; }
        virtual void setBranchTarget(uint64_t t) { ShouldNotArrive; }
        virtual bool touchesPC() { ShouldNotArrive; }

        // Instruction Classification
        virtual bool isAlias() { ShouldNotArrive; }

        // ALU bools
        virtual bool isFpOp() { ShouldNotArrive; }
        virtual bool isPolyOp() { ShouldNotArrive; }
        virtual bool isAddSubOp() { ShouldNotArrive; }
        virtual bool isComparisonOp() { ShouldNotArrive; }
        virtual bool isDivideOp() { ShouldNotArrive; }
        virtual bool isLogicOp() { ShouldNotArrive; }
        virtual bool isMinMaxOp() { ShouldNotArrive; }
        virtual bool isMultiplyOp() { ShouldNotArrive; }
        virtual bool isOtherALUOp() { ShouldNotArrive; }
        virtual bool isPermutationOp() { ShouldNotArrive; }
        virtual bool isReductionOp() { ShouldNotArrive; }
        virtual bool isSqrtOp() { ShouldNotArrive; }

        // Branch bools
        virtual bool isConditionalBranch() { ShouldNotArrive; }
        virtual bool isFunctionCall() { ShouldNotArrive; }
        virtual bool isReturn() { ShouldNotArrive; }
        virtual bool isUnconditionalBranch() { ShouldNotArrive; }

        // Helper bools
        virtual bool isAddrGenHelperOp() { ShouldNotArrive; }
        virtual bool isBitLogicHelperOp() { ShouldNotArrive; };
        virtual bool isConversionHelperOp() { ShouldNotArrive; };
        virtual bool isMoveHelperOp() { ShouldNotArrive; }
        virtual bool isOtherHelperOp() { ShouldNotArrive; }

        // Memop bools
//<<<<<<< HEAD
//        virtual bool isMemop();
//        virtual bool isAtomicMemop() = 0;
//        virtual bool isHintingMemop() = 0;
//        virtual bool isLoad() = 0;
//        virtual bool isStore() = 0;
//        virtual bool isPrefetch() = 0;
//        virtual bool isSingleMemop() = 0;
//        virtual bool isPairMemop() = 0;
//        virtual bool isMultipleMemop() = 0;
//
//        virtual bool isPredicated() = 0;
//
//        virtual bool hasMemBaseRegister() = 0;
//        virtual bool hasMemIndexRegister() = 0;
//        virtual bool hasMemImmediate() = 0;
//        virtual EPAXRegister getMemBaseRegister() = 0;
//        virtual int64_t getMemOperandDisplacement() = 0;
//        virtual int64_t getMemOperandImmediate() = 0;
//        virtual EPAXRegister getMemIndexRegister() = 0;
//        virtual bool doesMemOperandExtend() = 0;
//        virtual std::string getMemOperandExtendString() = 0;
//        virtual bool isMemOperandSignedExtend() = 0;
//        virtual bool doesMemOperandShift() = 0;
//        virtual uint64_t getMemOperandShiftAmnt() = 0;
//        virtual uint64_t getElementSize() = 0;
//        virtual uint64_t getMemoryElementSize() = 0;
//
//        virtual bool isMemOperandScalarImm() = 0;
//        virtual bool isMemOperandScalarScalar() = 0;
//        virtual bool isMemOperandScalarVector() = 0;
//        virtual bool isMemOperandVectorImm() = 0;
//        virtual EPAXRegister getPredicateRegister() = 0;
//
//        virtual bool isNop() = 0;
//
//        virtual EPAXAddressingMode getAddressingMode() = 0;
//        virtual uint32_t getDestinationRegisterSizeInBits() = 0;
//        virtual uint32_t getDestinationDatatypeSizeInBits() = 0;
//        virtual uint32_t getSourceRegisterSizeInBits() = 0;
//        virtual uint32_t getSourceDatatypeSizeInBits() = 0;
////        virtual uint32_t getSourceNumberOfElements() = 0;
//
//        virtual int32_t getADRPImmediate() = 0;
//=======
        virtual bool isAtomicMemop() { ShouldNotArrive; }
        virtual bool isHintingMemop() { ShouldNotArrive; }
        virtual bool isLoad() { ShouldNotArrive; }
        virtual bool isStore() { ShouldNotArrive; }
        virtual bool isPrefetch() { ShouldNotArrive; }
        virtual bool isSingleMemop() { ShouldNotArrive; }
        virtual bool isPairMemop() { ShouldNotArrive; }
        virtual bool isMultipleMemop() { ShouldNotArrive; }

        virtual bool isPredicated() { ShouldNotArrive; }

        virtual bool hasMemBaseRegister() { ShouldNotArrive; }
        virtual bool hasMemIndexRegister() { ShouldNotArrive; }
        virtual bool hasMemImmediate() { ShouldNotArrive; }
        virtual EPAXRegister getMemBaseRegister() { ShouldNotArrive; }
        virtual int64_t getMemOperandDisplacement() { ShouldNotArrive; }
        virtual int64_t getMemOperandImmediate() { ShouldNotArrive; }
        virtual EPAXRegister getMemIndexRegister() { ShouldNotArrive; }
        virtual bool doesMemOperandExtend() { ShouldNotArrive; }
        virtual std::string getMemOperandExtendString() { ShouldNotArrive; }
        virtual bool isMemOperandSignedExtend() { ShouldNotArrive; }
        virtual bool doesMemOperandShift() { ShouldNotArrive; }
        virtual uint64_t getMemOperandShiftAmnt() { ShouldNotArrive; }
        virtual uint64_t getElementSize() { ShouldNotArrive; }
        virtual uint64_t getMemoryElementSize() { ShouldNotArrive; }

        virtual bool isNop() { ShouldNotArrive; }

        virtual EPAXAddressingMode getAddressingMode() { ShouldNotArrive; }
        virtual uint32_t getDestinationRegisterSizeInBits() { ShouldNotArrive; }
        virtual uint32_t getDestinationDatatypeSizeInBits() { ShouldNotArrive; }
        virtual uint32_t getSourceRegisterSizeInBits() { ShouldNotArrive; }
        virtual uint32_t getSourceDatatypeSizeInBits() { ShouldNotArrive; }
        virtual uint32_t getSourceNumberOfElements() { ShouldNotArrive; }
        virtual EPAXRegister getPredicateRegister() { ShouldNotArrive; }

        virtual int32_t getADRPImmediate() { ShouldNotArrive; }
//>>>>>>> feature/newStaticReport

        // More specific insns
        virtual bool isADRPInsn() { ShouldNotArrive; }
        virtual bool isSveOp() { ShouldNotArrive; }

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() { ShouldNotArrive; }

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        virtual std::string stringForAssembly(uint64_t addr) { ShouldNotArrive;}
        virtual std::string stringRep() { ShouldNotArrive; }
        virtual void print(std::ostream& stream = std::cout) { ShouldNotArrive;}

        virtual uint32_t getGroupNames(std::vector<std::string>& cls)
          { ShouldNotArrive; }

        virtual void instrumentWithSnippet(InstrumentationSnippet* snippet,
          bool makeDynamic = false, uint64_t dynamicKey = 0);
        virtual bool isRelocatable() { ShouldNotArrive; };
    }; // class DetailedInstruction

    // Instrumentation Instructions are those that are added by 
    // instrumentation. 
    class InstrumentationInstruction : public InstructionBase {
    protected:
        InstrumentationPoint* instrumentationPoint;
        // If the instrumentation instruction was created from a detailed
        // instruction, then keep that here so that we can access its details
        // This was (probably?) a relocated instruction
        DetailedInstruction* relocatedInstruction;

    public:
        InstrumentationInstruction(const uint64_t a, const rawbyte_t* r,
          InstrumentationPoint* instPt);
        InstrumentationInstruction(const uint64_t a, std::vector<uint8_t>&
          insnBytes, InstrumentationPoint* instPt);
        virtual ~InstrumentationInstruction() {};
        virtual InstrumentationPoint* getInstrumentationPoint() {
          return instrumentationPoint; }
        
        static InstrumentationInstruction* createInstrumentationInstruction(
          std::string insnString, uint64_t insnAddr, InstrumentationPoint*
          instPt);
        static InstrumentationInstruction* createInstrumentationInstruction(
          DetailedInstruction* insn, uint64_t insnAddr, InstrumentationPoint*
          instPt);

        virtual bool isDetailed() { return isRelocatedInstruction(); }
        bool isRelocatedInstruction() { return IS_VALID_PTR(
          relocatedInstruction); }
        void setRelocatedInstruction(DetailedInstruction* r) {
          relocatedInstruction = r; }

        virtual uint64_t getBranchTarget() { return relocatedInstruction->
          getBranchTarget(); }
        virtual DetailedInstruction* getDetailedInstruction();
        virtual void setBranchTarget(uint64_t t) { relocatedInstruction->
          setBranchTarget(t); }
    }; // class InstrumentationInstruction


} // namespace EPAX

#endif // __EPAX_Instruction_hpp__

