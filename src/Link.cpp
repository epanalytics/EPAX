/**
 * @file Link.cpp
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

namespace EPAX {

    Link::Link(uint32_t i)
      : IndexBase(i), childAddress(0), childInstruction(INVALID_PTR),
        parentAddress(0), parentInstruction(INVALID_PTR), 
        relocatedInstruction(INVALID_PTR) {
    }

    void Link::print(std::ostream& stream) {
        stream << "LINK " << std::dec << getIndex() << ":" << ENDL;
        stream << TAB << std::hex << parentAddress << " -> "
          << childAddress << ENDL;
        if (IS_VALID_PTR(parentInstruction))
            parentInstruction->print(stream);
        if (IS_VALID_PTR(childInstruction))
            childInstruction->print(stream);
    }

    // Refresh addresses from given instructions
    void Link::refresh() {
        childAddress = childInstruction->getMemoryAddress();
        parentAddress = parentInstruction->getMemoryAddress();
    }

    void Link::setChild(uint32_t cAddr, InstructionBase* cInsn) {
        setLinkAddress(cAddr);
        setChildInstruction(cInsn);
    }

    void Link::setChildInstruction(InstructionBase* cInsn) {
        // Currently no reason to allow null children
        EPAXAssert(IS_VALID_PTR(cInsn), "Can't set a link child insn to null");
        childInstruction = cInsn;
    }

    void Link::setParent(uint32_t pAddr, InstructionBase* pInsn) {
        parentAddress = pAddr;
        EPAXAssert(IS_VALID_PTR(pInsn), "Can't set a link parent insn to null");
        parentInstruction = pInsn;
    }

} // namespace EPAX
