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

#include "BaseClass.hpp"
#include "Instruction.hpp"

typedef struct cs_insn epax_cs_insn;

namespace EPAX {

    class CapstoneInstruction : public Instruction {
    protected:
        epax_cs_insn* info;
        size_t handle;

    public:
        CapstoneInstruction(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstruction();

        virtual PredCondition getCondition() = 0;

        virtual uint32_t getOpCount() = 0;
        uint32_t getId();

        // control-related
        virtual bool isConditionalBranch() = 0;
        virtual bool isUnconditionalBranch() = 0;
        bool hasFallthrough();
        virtual bool touchesPC() = 0;
        virtual bool isCall() = 0;
        virtual bool isReturn() = 0;
        uint64_t fallthroughTarget();
        virtual uint64_t getBranchTarget() = 0;
        uint32_t getControlTargets(std::vector<uint64_t>& tgts);

        virtual bool isFpop() = 0;
        virtual bool isLoad() = 0;
        virtual bool isStore() = 0;

        virtual uint32_t getSourceRegisterSizeInBits() = 0;
        virtual uint32_t getSourceDatatypeSizeInBits() = 0;

        std::string stringRep();
        virtual void print(std::ostream& stream = std::cout) = 0;

        uint32_t getGroupNames(std::vector<std::string>& cls);
    }; // class CapstoneInstruction

    class CapstoneInstructionV7 : public CapstoneInstruction {
    public:
        CapstoneInstructionV7(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstructionV7();

        PredCondition getCondition();

        uint32_t getOpCount();

        bool isConditionalBranch();
        bool isUnconditionalBranch();
        bool touchesPC();
        bool isCall();
        bool isReturn();
        uint64_t getBranchTarget();

        bool isFpop();
        bool isLoad();
        bool isStore();

        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();

        void print(std::ostream& stream = std::cout);
    }; // class CapstoneInstructionV7

    class CapstoneInstructionV8 : public CapstoneInstruction {
    public:
        CapstoneInstructionV8(epax_cs_insn* insn, const uint64_t a, const rawbyte_t* r, Function* func, size_t h);
        virtual ~CapstoneInstructionV8();

        PredCondition getCondition();

        uint32_t getOpCount();

        bool isConditionalBranch();
        bool isUnconditionalBranch();
        bool touchesPC();
        bool isCall();
        bool isReturn();
        uint64_t getBranchTarget();

        bool isFpop();
        bool isLoad();
        bool isStore();

        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();

        void print(std::ostream& stream = std::cout);
    }; // class CapstoneInstructionV8

} // namespace EPAX

#endif // HAVE_CAPSTONE

#endif // __EPAX_CapstoneInstruction_hpp__

