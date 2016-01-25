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

#include "BaseClass.hpp"
#include "Instruction.hpp"

typedef struct _darm_t epax_darm_t;

namespace EPAX {

    class DarmInstruction : public Instruction {
    private:
        epax_darm_t* info;

    public:
        DarmInstruction(const uint64_t a, const rawbyte_t* r, Function* func, const DisasmMode mode);
        virtual ~DarmInstruction();

        PredCondition getCondition();

        // control-related
        bool isConditionalBranch();
        bool isUnconditionalBranch();
        bool hasFallthrough();
        bool touchesPC();
        bool isCall();
        uint64_t fallthroughTarget();
        uint64_t getBranchTarget();
        uint32_t getControlTargets(std::vector<uint64_t>& tgts);

        bool isFpop();
        bool isLoad();
        bool isStore();

        uint32_t getSourceRegisterSizeInBits();
        uint32_t getSourceDatatypeSizeInBits();

        std::string stringRep();
        void print(std::ostream& stream = std::cout);
    }; // class Instruction

} // namespace EPAX

#endif // HAVE_DARM

#endif // __EPAX_Instruction_hpp__

