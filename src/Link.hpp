/**
 * @file Link.hpp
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


#ifndef __EPAX_Link_hpp__
#define __EPAX_Link_hpp__

#include "BaseClass.hpp"
#include "Instruction.hpp"

namespace EPAX {

    class BasicBlock;

    typedef enum {
        LinkType_Branch = 0,
        LinkType_PCRelative,
        LinkType_Invalid
    } LinkType;

    // When an instruction references another instruction, the two instructions 
    // are linked. The parent instruction references the child instruction.
    class Link : public IndexBase {
    protected:
        uint32_t childAddress;
        Instruction* childInstruction;
        uint32_t parentAddress;
        Instruction* parentInstruction;
        Instruction* relocatedInstruction;

    public:
        Link(uint32_t i);
        virtual ~Link() {}

        virtual uint32_t getLinkAddress() { return childAddress; }
        virtual Instruction* getLinkInstruction() { return childInstruction; }
        virtual uint32_t getParentAddress() { return parentAddress; }
        virtual Instruction* getParentInstruction() { return parentInstruction;}
        virtual Instruction* getRelocatedInstruction() { return 
          relocatedInstruction; }
        virtual LinkType getType() { return LinkType_Invalid; }
        virtual bool hasRelocatedInstruction() { return IS_VALID_PTR(
          relocatedInstruction); }
        virtual void print(std::ostream& stream = std::cout);
        virtual void setChild(uint32_t cAddr, Instruction* cInsn);
        virtual void setChildInstruction(Instruction* cInsn) {
          childInstruction = cInsn; }
        virtual void setLinkAddress(uint32_t cAddr) { childAddress = cAddr; }
        virtual void setParent(uint32_t pAddr, Instruction* pInsn);
        virtual void setRelocatedInstruction(Instruction* rInsn) {
          relocatedInstruction = rInsn; }

    }; // class Link

    class BranchLink : public Link {
    public:
        BranchLink(uint32_t i) : Link(i) {}
        virtual ~BranchLink() {}
        virtual LinkType getType() { return LinkType_Branch; }
    }; // class BranchLink

    class PCRelativeLink : public Link {
    public:
        PCRelativeLink(uint32_t i) : Link(i) {}
        virtual ~PCRelativeLink() {}
        virtual LinkType getType() { return LinkType_PCRelative; }
    }; // class PCRelativeLink

} // namespace EPAX

#endif // __EPAX_Link_hpp__

