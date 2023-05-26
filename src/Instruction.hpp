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
      EPAXAddressingMode_Base,            // has base but no index
      EPAXAddressingMode_Base_Plus_Index, // has base and an index
      EPAXAddressingMode_SVE_Scalar_Plus_Imm,
      EPAXAddressingMode_SVE_Scalar_Plus_Scalar,
      EPAXAddressingMode_SVE_Scalar_Plus_Vector,
      EPAXAddressingMode_SVE_Vector_Plus_Imm,
      EPAXAddressingMode_INVALID
    } EPAXAddressingMode;

    typedef enum {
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

    class Instruction : public MemoryBase, public IndexBase, public EPAXExport {
    protected:
        bool disasm_res;

        Function* function;
        BasicBlock* basicblock;
        Link* linkTo;                 // Link where this is a parent insn
        std::vector<Link*> linkedBy;  // Links where this is a child insn

    public:
        Instruction(const uint64_t a, const rawbyte_t* r, Function* func);
        virtual ~Instruction();

        void replaceInstruction(std::vector<uint8_t>& bytes);
        virtual void replaceInstruction(rawbyte_t* insnBuf, const uint32_t size) = 0;
        
        // NOTE: Unconditional jumps need to be an offset, not an address in 
        //       the instruction string
        static uint32_t assembleFromString(std::vector<uint8_t>& bytes, 
          std::string insnString, uint64_t startAddr);
        //static uint32_t assembleWithOffset(std::vector<uint8_t>& bytes, 
        //  std::string insnString, uint64_t startAddr);

        static void disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t size, 
          std::vector<Instruction*>& insns, fastmap<uint64_t, uint32_t>::map& insn_map, 
          DisasmMode mode, Function* func, std::vector<void*>& handlers, bool isARMv8);
        static void freedisasm(std::vector<void*> handlers);

        void setBasicBlock(BasicBlock* bb){ basicblock = bb; }
        BasicBlock* getBasicBlock() { return basicblock; }
        Function* getFunction() { return function; }
        uint64_t getAddr() { return addr; }

        // FIXME This really shouldn't be here.
        // Fill a buffer entry. MemopIndex is the index of the memop into the
        // block (buffer will be incremented at the beginning of the block
        // so fill entry BUFFER_CURRENT - memopIndex, where the last memop
        // in the block would pass 0?? Or 1??
        virtual void instrumentMemOp(InstrumentationVariable* threadDataVar, 
          int64_t memopIndex) = 0;
        virtual void instrumentSveMemOp(InstrumentationVariable* threadDataVar,
          int64_t memopIndex) = 0;
        void setFunction(Function* f) { function = f; }

        virtual const char* const getConditionName();
        virtual PredCondition getCondition() = 0;

        virtual void printOperandTypes() = 0;
        virtual void getDefinedRegs(std::set<arm64_reg>& regs) = 0;
        virtual void getUsedRegs(std::set<arm64_reg>& regs) = 0;
        // Get dead GPR for insn (for in, in = true, for out, in = false)
        virtual std::string getDeadGPR(bool in) = 0;
        virtual void getDeadGPRs(std::queue<std::string>& regNames, bool in,
          uint32_t numRegs) = 0;
        virtual void setLiveInRegs(std::set<arm64_reg>& regs) = 0;
        virtual void setLiveOutRegs(std::set<arm64_reg>& regs) = 0;

        // control-related
        virtual bool generatesPCRelativeOffset() = 0;
        virtual bool generatesPCRelativeOffsetEscape() = 0;
        virtual bool isOffsetFromPage() = 0;
        virtual bool hasFallthrough() = 0;
        virtual bool touchesPC() = 0;
        virtual bool isReturn() = 0;
        virtual bool isCall() = 0;
        virtual uint64_t fallthroughTarget() = 0;
        virtual uint64_t getBranchTarget() = 0;
        virtual uint32_t getControlTargets(std::vector<uint64_t>& tgts) = 0;
        virtual void setBranchTarget(uint64_t t) = 0;

        // Instruction Operations
        virtual bool isAlias() = 0;

        // ALU bools
        virtual bool isALUOp();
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

        // Branch bools
        virtual bool isBranch();
        virtual bool isConditionalBranch() = 0;
        virtual bool isUnconditionalBranch() = 0;
        virtual bool isFunctionCall() = 0;

        // Helper bools
        virtual bool isHelperOp();
        virtual bool isAddrGenHelperOp() = 0;
        virtual bool isBitLogicHelperOp() = 0;
        virtual bool isConversionHelperOp() = 0;
        virtual bool isMoveHelperOp() = 0;
        virtual bool isOtherHelperOp() = 0;

        // Memop bools
        virtual bool isMemop();
        virtual bool isAtomicMemop() = 0;
        virtual bool isHintingMemop() = 0;
        virtual bool isLoad() = 0;
        virtual bool isStore() = 0;
        virtual bool isPrefetch() = 0;
        virtual bool isSingleMemop() = 0;
        virtual bool isPairMemop() = 0;
        virtual bool isMultipleMemop() = 0;

        virtual bool isSVEMemop() = 0;

        virtual uint8_t getMemOperandAddressingMode() = 0;
        virtual EPAXRegister getMemBaseRegister() = 0;
        //virtual bool isMemOperandImmOnly() = 0;
        //virtual bool memOperandHasIndexReg() = 0;
        virtual uint64_t getMemOperandImmediate() = 0;
        // check for getBaseRegister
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

        virtual int32_t getADRPImmediate() = 0;
        virtual int32_t getLdStImmediate() = 0;
        virtual int32_t getLdStMemOffset() = 0;

        // More specific insns
        virtual bool isADRPInsn() = 0;
        virtual bool isLdStImmediate() = 0;
        virtual bool isSveOp() = 0;

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() = 0;

        // Links
        virtual Link* generateLinkTo();
        virtual Link* getLinkTo() { return linkTo; }
        virtual void resetLinkTo() { linkTo = INVALID_PTR; }
        virtual void setLinkTo(Link* l) { linkTo = l; }

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        virtual std::string stringForAssembly(uint64_t addr) = 0;
        virtual std::string stringRep() = 0;
        virtual void print(std::ostream& stream = std::cout) = 0;

        // Returns # of bytes
        virtual uint32_t getBytes(std::vector<uint8_t>& bytes) = 0;
        virtual uint64_t getNumBytes() = 0;
        virtual uint32_t getGroupNames(std::vector<std::string>& cls);

        // Instrumentation functions
        virtual Instruction* createInstrumentedInstruction(Function* newFunction) = 0;
        static Instruction* createInstrumentationInstruction(Instruction* insn,
          uint64_t insnAddr, InstrumentationPoint* instPt);
        static Instruction* createInstrumentationInstruction(Instruction* insn,
          std::string insnString, uint64_t insnAddr, 
          InstrumentationPoint* instPt, BaseBinary* binary);
        virtual void instrumentWithSnippet(InstrumentationSnippet* snippet,
          bool makeDynamic = false, uint64_t dynamicKey = 0);
        //void createInstrumentationInstructions(Function* func);
        virtual InstrumentationPoint* getInstrumentationPoint() { 
          return INVALID_PTR; }
        virtual bool isRelocatable() { ShouldNotArrive; };
    }; // class Instruction

} // namespace EPAX

#endif // __EPAX_Instruction_hpp__

