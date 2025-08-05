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
enum EPAXInstruction_e : int;
typedef EPAXInstruction_e EPAXInstruction;
enum EPAXOperands_e : int;
typedef EPAXOperands_e EPAXOperands;

namespace EPAX {

    class DetailedInstruction;

    typedef struct diet_cs_aarch64 {
        AArch64CC_CondCode cc;
        bool update_flags;
        bool post_index;
        bool is_doing_sme;
        uint8_t op_count;
        cs_aarch64_op* operands;
    } diet_cs_aarch64;

    typedef struct diet_cs_detail {
        uint16_t* regs_read;
        uint8_t regs_read_count;
        uint16_t* regs_write;
        uint16_t regs_write_count;
        uint8_t* groups;
        uint8_t groups_count;

        union {
            diet_cs_aarch64 aarch64;
        };
    } diet_cs_detail;

    typedef struct diet_cs_insn {
        unsigned int id;
        uint64_t alias_id;
        uint64_t address;
        uint16_t size;
        uint8_t bytes[24];
        char mnemonic[CS_MNEMONIC_SIZE];
        char op_str[160];
        bool is_alias;
        bool usesAliasDetails;
        diet_cs_detail* detail;
    } diet_cs_insn;

    class CapstoneInstruction : public DetailedInstruction {
    protected:
        diet_cs_insn* info;
        size_t handle;

        cs_aarch64_op* getOperand(uint32_t num);

    public:
        CapstoneInstruction(epax_cs_insn* insn, const uint64_t a, 
          const rawbyte_t* r, Function* func, size_t h);
        CapstoneInstruction(const uint64_t a, const rawbyte_t* r, 
          Function* func, size_t h);
        virtual ~CapstoneInstruction();

        /* Capstone Object Functionality */

        // Functionality for cs_insn
        diet_cs_insn* createInfo(epax_cs_insn* insn);
        void deleteInfo();
        diet_cs_insn* getInfo() { return info; }
        void invalidateInfo() { info = INVALID_PTR; }

        // cs_insn getters
        uint32_t getId();

        /* Need to be implemented by Capstone Arch Type (e.g. v8) */

        virtual EPAXInstruction getEPAXInstruction() = 0;
        virtual uint32_t getOperandCount() = 0;
        virtual bool isArmV8() = 0;
        virtual void printOperandTypes() = 0;

        /* InstructionBase Implementations */

        void replaceInstruction(rawbyte_t* insnBuf, const uint32_t size);

        /* DetailedInstruction Implementations */

        uint32_t getGroupNames(std::vector<std::string>& cls);
        std::string stringRep();

    }; // class CapstoneInstruction

    class CapstoneInstructionV8 : public CapstoneInstruction {
    protected:
        bool operandIndicesSet;
        std::vector<int> dstOperandIndices;
        std::vector<int> srcOperandIndices;
        cs_aarch64_op getMemoryOperand();

    public:
        CapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a, 
          const rawbyte_t* r, Function* func, size_t h);
        CapstoneInstructionV8(const uint64_t a, const rawbyte_t* r, 
          Function* func, size_t h);
        virtual ~CapstoneInstructionV8() {};

        /* CapstoneInstructionV8 Functionality */
        PredCondition CapstoneToPredCondition(AArch64CC_CondCode ec);
        int32_t decodeVASNumber(cs_aarch64_op* op);
        int32_t decodeVASSize(cs_aarch64_op* op);
        EPAXRegister getEPAXRegister(aarch64_reg csRegister);
        uint32_t getLengthOfRegister(cs_aarch64_op* op);
        void getDestinationOperandIndices(std::vector<int>& destIndices);
        int32_t getImmediate();
        void getSourceOperandIndices(std::vector<int>& srcIndices);
        void getOperands(EPAXOperands operandType, std::vector<cs_aarch64_op*>&
          operands);
        bool hasImmediate();
        bool isFirstOperandFPRegister();
        bool isFirstOperandIntRegister();
        bool isFirstOperandPredicateRegister();
        bool isFirstOperandVRegister();
        bool isFirstOperandZRegister();
        bool isFourthOperandVRegister();
        bool isFPRegister(cs_aarch64_op* operand);
        bool isIndexedRegister(cs_aarch64_op* op);
        bool isIntRegister(cs_aarch64_op* operand);
        bool isPostIndexed();
        bool isSecondOperandFPRegister();
        bool isSecondOperandIntRegister();
        bool isSecondOperandVRegister();
        bool isThirdOperandPredicateRegister();
        bool isThirdOperandVRegister();
        bool isUndefined();
        bool isVRegister(cs_aarch64_op* operand);
        void replaceImmediateInOpStr(cs_aarch64_op* opToReplace, uint64_t
          replacement);
        void setImmediate(int32_t imm);
        void setOperandIndices();
        // setUseDefRegs is very heavily dependant on capstone, however it only
        // needs to be called once and then the rest of the dead reg stuff is
        // good to go.
        void setUseDefRegs(csh csHandle, epax_cs_insn* info);

        /* CapstoneInstruction Implementations */

        EPAXInstruction getEPAXInstruction();
        uint32_t getOperandCount();
        bool isArmV8() { return true; };
        void printOperandTypes();

        /* InstructionBase Implementations */

        void print(std::ostream& stream = std::cout);
        uint64_t getBranchTarget();
        virtual void setBranchTarget(uint64_t t);

        /* DetailedInstruction Implementations */
        
        // Instrumentation Functions
        DetailedInstruction* createInstrumentedInstruction(
          Function* newFunction);
        void wedge(int64_t wedgeSize);

        // Instruction Details
        bool doCheckForAnyRegister(EPAXOperands operandType);
        bool doCheckForImmediate(EPAXOperands operandType);
        bool doCheckForPredicateRegister(EPAXOperands operandType);
        bool doCheckForVRegister(EPAXOperands operandType);
        bool doCheckForZRegister(EPAXOperands operandType);
        PredCondition getCondition();
        EPAXRegister getPredicateRegister();
        // Assembly may require an offset instead of an address
        // Use stringRep for a disassembled string, and use
        // stringForAssembly to generate assembly
        // The passed address is the one you want to offset from
        std::string stringForAssembly(uint64_t addr);

        // Operand Details
        EPAXNumElements getNumberOfSIMDElements(EPAXOperands operandType);
        int32_t getRegisterLengthInBits(EPAXOperands operandType);
        int32_t getSIMDElementSizeInBits(EPAXOperands operandType);
        int32_t getSVEElementSizeInBits(EPAXOperands operandType);
        // V or Z register is indexed (and not a vector)
        bool registersAreIndexed(EPAXOperands operandType);

        // Memory Instruction Details
        bool doesMemOperandExtend();
        bool doesMemOperandShift();
        EPAXAddressingMode getAddressingMode();
        EPAXRegister getMemBaseRegister();
        EPAXRegister getMemIndexRegister();
        int64_t getMemOperandDisplacement();
        std::string getMemOperandExtendString();
        int64_t getMemOperandImmediate();
        uint64_t getMemOperandShiftAmnt();
        bool hasMemBaseRegister();
        bool hasMemImmediate();
        bool hasMemIndexRegister();
        bool isMemOperandSignedExtend();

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

        void deleteOriginals();

    }; // class InstrumentedCapstoneInstructionV8

} // namespace EPAX

#endif // HAVE_CAPSTONE

#endif // __EPAX_CapstoneInstruction_hpp__

