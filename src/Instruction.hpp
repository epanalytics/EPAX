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

    typedef enum EPAXOperands_e : int {
      EPAXOperands_Source = 0,    // Source operands
      EPAXOperands_SourceNoPredicate, // Ignore the predication operand
      EPAXOperands_Destination,   // Destination operands
      EPAXOperands_DestinationNoPredicate,   // Ignore Predication operand
      EPAXOperands_Predicate,     // Just the predicate operand
      EPAXOperands_All,           // All operands
      EPAXOperands_INVALID
    } EPAXOperands;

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

        // Getters and Setters for Class Members
        // -- instructionBytes
        virtual uint32_t getBytes(std::vector<uint8_t>& bytes);
        void replaceBytes(std::vector<uint8_t>& bytes);
        void replaceInstruction(std::vector<uint8_t>& bytes);
        virtual void replaceInstruction(rawbyte_t* insnBuf, const uint32_t
          size);
        // -- Links
        virtual Link* getLinkTo() { return linkTo; }
        virtual void resetLinkTo() { linkTo = INVALID_PTR; }
        virtual void setLinkTo(Link* l) { linkTo = l; }


        // Common Functions
        //
        // NOTE: Unconditional jumps need to be an offset, not an address in
        //       the instruction string
        static uint32_t assembleFromString(std::vector<uint8_t>& bytes,
          std::string insnString, uint64_t startAddr);
        virtual InstrumentationPoint* getInstrumentationPoint() { 
          return INVALID_PTR; }
        virtual bool isDetailed() { return false; }

        // The rest of these functions must be overwritten by a class that
        // extends this one
        //
        virtual void print(std::ostream& stream = std::cout) { ShouldNotArrive;}
        // -- For pointers to a detailed instruction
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

        // Set some metadata so that we don't have to rerun functions
        bool checkedForPredication;               // set hasPredication
        bool hasPredication;
        bool checkedDestinationForVRegisters;  // set hasVRegistersInDest
        bool hasVRegistersInDestination;
        bool checkedSourceForVRegisters;      // set hasVRegistersInSrc
        bool hasVRegistersInSource;
        bool checkedDestinationForZRegisters;  // set hasZRegistersInDest
        bool hasZRegistersInDestination;
        bool checkedSourceForZRegisters;      // set hasZRegistersInSrc
        bool hasZRegistersInSource;

        // Getters and Setters for metadata
        bool getHasPredication();
        bool getHasVRegistersInDestination();
        bool getHasVRegistersInSource();
        bool getHasZRegistersInDestination();
        bool getHasZRegistersInSource();
    public:
        DetailedInstruction(const uint64_t a, const rawbyte_t* r, Function*
          func);
        virtual ~DetailedInstruction() {}


        // Getters and Setters for Class Members
        InstructionClassification* getClassification()
          { return classification; }
        BasicBlock* getBasicBlock() { return basicblock; }
        Function* getFunction() { return function; }
        void setBasicBlock(BasicBlock* bb) { basicblock = bb; }
        void setFunction(Function* f) { function = f; }

        // Common Functions
        //
        // Liveness/Dead reg functionality
        virtual void cleanLiveness();
        virtual void copyDeadRegs(std::set<EPAXRegister>& deadRegs, bool in);
        // Get dead GPR for insn (for in, in = true, for out, in = false)
        virtual std::string getDeadGPR(bool in);
        virtual void getDeadGPRs(std::set<EPAXRegister>& regs, bool in);
        virtual void getDeadGPRs(std::queue<EPAXRegister>& regs, bool in,
          uint32_t numRegs);
        virtual void getDefinedRegs(std::set<EPAXRegister>& regs);
        virtual void getUsedRegs(std::set<EPAXRegister>& regs);
        virtual void setDeadRegs(std::set<EPAXRegister>& liveRegs, bool in);

        // Control-Related
        virtual uint64_t fallthroughTarget();
        virtual const char* const getConditionName();
        virtual uint32_t getControlTargets(std::vector<uint64_t>& tgts);
        virtual bool hasFallthrough();

        // Links
        virtual Link* generateLinkTo();

        // Instruction Classification
        // -- Instruction Categories
        virtual bool isValid(); // STATIC-TODO delete this
        virtual bool isALUOp();
        virtual bool isBranch();  // Jumps + calls
        virtual bool isCall();
        virtual bool isCompare();
        virtual bool isConditionalJump();
        virtual bool isJump();
        virtual bool isLoad();
        virtual bool isMemop();
        virtual bool isReturn();
        virtual bool isStore();
        virtual bool isUnconditionalBranch();
        virtual bool isUnconditionalJump();

        virtual bool isADRP();
        virtual bool isNop();
        virtual bool isOffsetFromPage();
        virtual bool isPredicated();
        virtual bool isSVE();

        // -- Data type
        virtual bool isConversion();
        virtual bool isInputFP();
        virtual bool isInputInt();
        virtual bool isInputPolynomial();
        virtual bool isInputPredicate();
        virtual bool isInputVector();
        virtual bool isResultFP();
        virtual bool isResultInt();
        virtual bool isResultPolynomial();
        virtual bool isResultPredicate();
        virtual bool isResultVector();

        // -- Data size
        virtual int64_t getInputElementSize();
        virtual int64_t getResultElementSize();
        virtual int64_t getMemoryElementSize(); // For memory operations only

        // -- Number of Elements in the source/destination register
        //    (not total elements operated on in a particular instruction)
        virtual uint64_t getInputNumberOfElements();
        virtual uint64_t getResultNumberOfElements(); // if changes
        //virtual uint64_t getNumberOfElements();
        virtual bool isInputNumberOfElementsScalable();
        virtual bool isResultNumberOfElementsScalable();
 
        // -- Addressing Modes
        virtual bool isMemOperandScalarImm();
        virtual bool isMemOperandScalarScalar();
        virtual bool isMemOperandScalarVector();
        virtual bool isMemOperandVectorImm();
        virtual bool isScalableMemop(); // ld/st to Z reg

        // The rest of these functions must be overwritten by a class that
        // extends this one. That class will disassemble the instruction,
        // (presumably) populate an object with the details, and implement the
        // methods to get those details.

        // Disassembly
        static void disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t
          size, std::vector<DetailedInstruction*>& insns, fastmap<uint64_t,
          uint32_t>::map& insn_map, DisasmMode mode, Function* func,
          bool isARMv8);

        // Instrumentation Functions
        virtual DetailedInstruction* createInstrumentedInstruction(Function* 
          newFunction) { ShouldNotArrive; }
        virtual bool generatesPCRelativeOffset() { ShouldNotArrive; }
        virtual bool generatesPCRelativeOffsetEscape() { ShouldNotArrive; }

        // STATIC-TODOL Where should this go
        virtual uint16_t getControlPredicate() { ShouldNotArrive; }

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() { ShouldNotArrive; }
        virtual bool isRelocatable() { ShouldNotArrive; };
        virtual void instrumentWithSnippet(InstrumentationSnippet* snippet,
          bool makeDynamic = false, uint64_t dynamicKey = 0);

        // Instruction Details
        virtual bool doCheckForPredicateRegister(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual bool doCheckForVRegister(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual bool doCheckForZRegister(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual int32_t getADRPImmediate() { ShouldNotArrive; }
        virtual PredCondition getCondition() { ShouldNotArrive; }
        virtual uint32_t getGroupNames(std::vector<std::string>& cls)
          { ShouldNotArrive; }
        virtual EPAXRegister getPredicateRegister() { ShouldNotArrive; }
        virtual void setUseDefRegs(csh csHandle, epax_cs_insn* info)
          { ShouldNotArrive; } // Should be called during construction
        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        virtual std::string stringForAssembly(uint64_t addr) { ShouldNotArrive;}
        virtual std::string stringRep() { ShouldNotArrive; }

        // Operand Details
        virtual uint32_t getNumberOfSIMDElements(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual int32_t getRegisterLengthInBits(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual int32_t getSIMDElementSizeInBits(EPAXOperands operandType)
          { ShouldNotArrive; }
        virtual int32_t getSVEElementSizeInBits(EPAXOperands operandType)
          { ShouldNotArrive; }

        // Memory Instruction Details
        virtual bool doesMemOperandExtend() { ShouldNotArrive; }
        virtual bool doesMemOperandShift() { ShouldNotArrive; }
        virtual EPAXAddressingMode getAddressingMode() { ShouldNotArrive; }
        virtual EPAXRegister getMemBaseRegister() { ShouldNotArrive; }
        virtual EPAXRegister getMemIndexRegister() { ShouldNotArrive; }
        virtual int64_t getMemOperandDisplacement() { ShouldNotArrive; }
        virtual std::string getMemOperandExtendString() { ShouldNotArrive; }
        virtual int64_t getMemOperandImmediate() { ShouldNotArrive; }
        virtual uint64_t getMemOperandShiftAmnt() { ShouldNotArrive; }
        virtual bool hasMemBaseRegister() { ShouldNotArrive; }
        virtual bool hasMemImmediate() { ShouldNotArrive; }
        virtual bool hasMemIndexRegister() { ShouldNotArrive; }
        virtual bool isMemOperandSignedExtend() { ShouldNotArrive; }


        // InstructionBase functionality
        //
        virtual bool isDetailed() { return true; }
        virtual void print(std::ostream& stream = std::cout) { ShouldNotArrive;}
        // -- For pointers to a detailed instruction
        virtual DetailedInstruction* getDetailedInstruction() { return this; }
        virtual uint64_t getBranchTarget() { ShouldNotArrive; }
        virtual void setBranchTarget(uint64_t t) { ShouldNotArrive; }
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

        // Getters and Setters for Class Members
        // -- note: getInstrumentationPoint is a part of InstructionBase
        bool isRelocatedInstruction() { return IS_VALID_PTR(
          relocatedInstruction); }
        void setRelocatedInstruction(DetailedInstruction* r) {
          relocatedInstruction = r; }
        
        // static contruction functions
        static InstrumentationInstruction* createInstrumentationInstruction(
          std::string insnString, uint64_t insnAddr, InstrumentationPoint*
          instPt);
        static InstrumentationInstruction* createInstrumentationInstruction(
          DetailedInstruction* insn, uint64_t insnAddr, InstrumentationPoint*
          instPt);


        // InstructionBase functionality
        //
        virtual InstrumentationPoint* getInstrumentationPoint() {
          return instrumentationPoint; }
        virtual bool isDetailed() { return isRelocatedInstruction(); }
        virtual void print(std::ostream& stream = std::cout) { ShouldNotArrive;}
        // -- For pointers to a detailed instruction
        virtual DetailedInstruction* getDetailedInstruction();
        virtual uint64_t getBranchTarget() { return relocatedInstruction->
          getBranchTarget(); }
        virtual void setBranchTarget(uint64_t t) { relocatedInstruction->
          setBranchTarget(t); }
    }; // class InstrumentationInstruction


} // namespace EPAX

#endif // __EPAX_Instruction_hpp__

