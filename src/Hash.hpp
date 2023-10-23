/**
 * @file Hash.hpp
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


#ifndef __EPAX_Hash_hpp__
#define __EPAX_Hash_hpp__

namespace EPAX {
    // This is a hash to represent code structures
    // It is extremely similar (if no the same) to the one in PEBIL
    class HashBase {
    private:
        typedef union {
            struct {
                uint32_t instruction  : 16;
                uint32_t block        : 16;
                uint32_t function     : 16;
                uint32_t section      : 8 ;
                uint32_t other        : 8 ;
            } fields;
            uint64_t bits;
        } HashCodeEntry;

        const static uint64_t invalid = 0;
        HashCodeEntry hash;

    public:
        HashBase() { hash.bits = invalid; }
        HashBase(HashBase& h) { hash.bits = h.hash.bits; }
        virtual ~HashBase() {}

        uint64_t getHash() { return hash.bits; }

        virtual void update(uint32_t i) = 0;

        void setBlock(uint32_t b) { hash.fields.block = b + 1; }
        void setFunction(uint32_t f) { hash.fields.function = f + 1; }
        void setInstruction(uint32_t i) { hash.fields.instruction = i + 1; }
        void setSection(uint32_t s) { hash.fields.section = s + 1; }
        
    }; // class HashBase

    class SectionHash : public HashBase {
    public:
        SectionHash() : HashBase() {}
        SectionHash(uint32_t i) : HashBase() { update(i); }
        virtual ~SectionHash() {}

        virtual void update(uint32_t i) { setSection(i); }
    }; // class SectionHash

    class FunctionHash : public HashBase {
    public:
        FunctionHash() : HashBase() {}
        FunctionHash(HashBase& h, uint32_t i) : HashBase(h) {
          update(i); }
        virtual ~FunctionHash() {}

        virtual void update(uint32_t i) { setFunction(i); }
    }; // class FunctionHash

    class BlockHash : public HashBase {
    public:
        BlockHash() : HashBase() {}
        BlockHash(HashBase& h, uint32_t i) : HashBase(h) { update(i); }
        virtual ~BlockHash() {}

        virtual void update(uint32_t i) { setBlock(i); }
    }; // class BlockHash

    class InstructionHash : public HashBase {
    public:
        InstructionHash() : HashBase() {}
        InstructionHash(HashBase& h, uint32_t i) : HashBase(h) {
          update(i); }
        virtual ~InstructionHash() {}

        virtual void update(uint32_t i) { setInstruction(i); }
    }; // class InstructionHash

} // namespace EPAX
#endif // __EPAX_Hash_hpp__

