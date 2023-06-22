/**
 * @file Instruction.cpp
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
#include "BaseClass.hpp"
#include "Binary.hpp"
#include "Instruction.hpp"
#include "Link.hpp"

#include <keystone/keystone.h>

namespace EPAX {
    const char* PredConditionNames[PredCondition_total] = {
        "EQ",
        "NE",
        "HS",
        "LO",
        "MI",
        "PL",
        "VS",
        "VC",
        "HI",
        "LS",
        "GE",
        "LT",
        "GT",
        "LE",
        "AL",
        "INVALID"
    };

    Instruction::Instruction(const uint64_t a, const rawbyte_t* r, Function*
      func)
         : MemoryBase(a, 0),
           IndexBase(0),
           EPAXExport(EPAXExportClass_INSN),
           function(func),
           basicblock(INVALID_PTR),
           linkTo(INVALID_PTR)
     {}


    Instruction::~Instruction() {
        if (IS_VALID_PTR(linkTo))
            delete linkTo;
    }

    // Take the given insn(s) and turn them into a series of bytes. Returns
    // the number of bytes. Needs a starting address
    // NOTE: Please see docs/keystoneAssemblerNotes for a guide on creating
    //       assembly strings
    // NOTE: Unconditional jumps need to be an offset, not an address in 
    //       the instruction string
    uint32_t Instruction::assembleFromString(std::vector<uint8_t>& bytes, 
      std::string insnString, uint64_t startAddr){

        // Using keystone
        ks_engine *ks;
        ks_err err;
        size_t count;
        unsigned char* encoding;
        size_t size;
        ks_arch arch = KS_ARCH_ARM64;
        int mode = KS_MODE_LITTLE_ENDIAN;

        err = ks_open(arch, mode, &ks);
        EPAXAssert(err == KS_ERR_OK, "Failed to open Keystone.");
        bool passed = !(ks_asm(ks, insnString.c_str(), startAddr, &encoding, 
          &size, &count)); 
        EPAXAssert(passed, "Failed to assemble " << insnString << " at "
          << std::hex << startAddr);
        for (uint32_t i = 0; i < size; i++) {
            bytes.push_back(encoding[i]);
        }
        ks_free(encoding);
        ks_close(ks);
        
        return bytes.size();
    }

    // Some instructions must be created with an offset instead of the end 
    // address. Will implement this when we need it
    //uint32_t Instruction::assembleWithOffset(std::vector<uint8_t>& bytes, std::string insnString, uint64_t startAddr){
    //    ShouldNotArrive;
    //}

    const char* const Instruction::getConditionName(){
        return PredConditionNames[getCondition()];
    }

    bool Instruction::isALUOp(){
        return (isAddSubOp() || isComparisonOp() || isDivideOp() || isLogicOp()
          || isMinMaxOp() || isMultiplyOp() || isOtherALUOp() || 
          isPermutationOp() || isReductionOp() || isSqrtOp()); 
    }

    bool Instruction::isBranch(){
        return (isConditionalBranch() || isUnconditionalBranch()); 
    }

    bool Instruction::isHelperOp(){
        return (isAddrGenHelperOp() || isBitLogicHelperOp() ||
          isConversionHelperOp() || isMoveHelperOp() || isOtherHelperOp()); 
    }

    bool Instruction::isMemop(){
        return (isLoad() || isStore() || isPrefetch());
    }

    Link* Instruction::generateLinkTo() {
        EPAXAssert(!(IS_VALID_PTR(linkTo)), "Already generated a link for this "
          "instruction");
        if (isBranch()) {
            uint64_t addr = getBranchTarget();
            if (addr != 0) {
                linkTo = new BranchLink(0);
                linkTo->setParent(getMemoryAddress(), this);
                linkTo->setLinkAddress(addr);
            }
        }

        return linkTo;
    }

    uint32_t Instruction::getGroupNames(std::vector<std::string>& cls){
        return 0;
    }

    void Instruction::replaceInstruction(std::vector<uint8_t>& bytes) {
        EPAXAssert(bytes.size() == 4, "Attempting to replace an instruction "
          "that is not made up of 4 bytes.");
        rawbyte_t buf[4];
        for (uint32_t idx = 0; idx < 4; idx++)
            buf[idx] = bytes[idx];

        replaceInstruction(buf, 4);
    } 

}; // namespace EPAX
