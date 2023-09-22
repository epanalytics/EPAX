/**
 * @file DarmInstruction.hpp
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


#ifndef __EPAX_DarmInstruction_hpp__
#define __EPAX_DarmInstruction_hpp__

#ifdef HAVE_DARM

typedef struct _darm_t epax_darm_t;

namespace EPAX {

    class Instruction;

    class DarmInstruction : public Instruction {
    private:
        epax_darm_t* info;
        bool disasm_res;

    public:
        DarmInstruction(const uint64_t a, const rawbyte_t* r, Function* func, const DisasmMode mode);
        virtual ~DarmInstruction();
        
        void replaceInstruction(rawbyte_t* insnBuf, const uint32_t size);

        PredCondition getCondition();

        void instrumentMemOp(InstrumentationVariable* var, int64_t offset) 
          { ShouldNotArrive }

        void printOperandTypes() { ShouldNotArrive; }
        void cleanLiveness() { ShouldNotArrive; }
        void getDefinedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        void getUsedRegs(std::set<arm64_reg>& regs) { ShouldNotArrive; }
        std::string getDeadGPR(bool in) { ShouldNotArrive; }
        void setDeadInRegs(std::set<arm64_reg>& liveRegs) { ShouldNotArrive; }
        void setDeadOutRegs(std::set<arm64_reg>& liveRegs) { ShouldNotArrive; }

        // control-related
        bool generatesPCRelativeOffset();
        bool isOffsetFromPage() { ShouldNotArrive; }
        bool hasFallthrough();
        bool touchesPC();
        bool isCall();
        uint64_t fallthroughTarget();
        uint64_t getBranchTarget();
        uint32_t getControlTargets(std::vector<uint64_t>& tgts);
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

        bool isNop();

        uint32_t getDestinationRegisterSizeInBits() { ShouldNotArrive; }
        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();

        // More specific insns
        bool isADRPInsn();

        // Workaround for insns that are not in the assembler yet
        virtual bool isAssemblable() = { ShouldNotArrive; }

        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        std::string stringForAssembly(uint64_t addr) { ShouldNotArrive; };
        std::string stringRep();
        void print(std::ostream& stream = std::cout);
        uint32_t getBytes(std::vector<uint8_t>& bytes);
        uint64_t getNumBytes();

        Instruction* createInstrumentedInstruction(Function* newFunction);
    }; // class Instruction

} // namespace EPAX

#endif // HAVE_DARM

#endif // __EPAX_Instruction_hpp__

