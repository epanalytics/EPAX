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

namespace EPAX {

    class BasicBlock;
    class IndexBase;
    //class InstructionBase;
    //class DetailedInstruction;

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
        // INSN-TODO: ACC: Can this be a base? Feels wrong.
        InstructionBase* childInstruction;
        uint32_t parentAddress;
        InstructionBase* parentInstruction;
        // INSN-TODO: ACC: Is this okay?? Should it be a base? Not sure yet
        InstrumentationInstruction* relocatedInstruction;
    public:
        Link(uint32_t i);
        virtual ~Link() {}

        virtual uint32_t getLinkAddress() { return childAddress; }
        virtual InstructionBase* getLinkInstruction() 
          { return childInstruction; }
        virtual uint32_t getParentAddress() { return parentAddress; }
        virtual InstructionBase* getParentInstruction() 
          { return parentInstruction;}
        virtual InstrumentationInstruction* getRelocatedInstruction()
          { return relocatedInstruction; }
        virtual LinkType getType() { return LinkType_Invalid; }
        virtual bool hasRelocatedInstruction() { return IS_VALID_PTR(
          relocatedInstruction); }
        virtual void print(std::ostream& stream = std::cout);
        virtual void setChild(uint32_t cAddr, InstructionBase* cInsn);
        virtual void setChildInstruction(InstructionBase* cInsn);
        virtual void setLinkAddress(uint32_t cAddr) { childAddress = cAddr; }
        virtual void setParent(uint32_t pAddr, InstructionBase* pInsn);
        virtual void setRelocatedInstruction(InstrumentationInstruction* rInsn)
          { relocatedInstruction = rInsn; }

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

