/**
 * @file Symbol.cpp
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

#include "Section.hpp"
#include "Symbol.hpp"

namespace EPAX {

    Symbol::Symbol(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
        : MemoryBase(),
          FileBase(b, o, s),
          IndexBase(i),
          NameBase(),
          EPAXExport(EPAXExportClass_SYM)
    {
    }

    std::string SymbolBase::getName(){
        if (IS_VALID_PTR(sym)){
            return sym->getName();
        }
        return NAME_UNKNOWN;
    }

    bool SymbolBase::isName(std::string n) {
        if (n.compare(getName()) == 0) {
            return true;
        }
        return false;
    }


    SymbolTable::SymbolTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
        : Section(b, o, fs, ma, ms, i, n),
          symbols(INVALID_PTR)
    {
    }

    SymbolTable::~SymbolTable(){
        if (IS_VALID_PTR(symbols)){
            while (symbols->size()){
                delete symbols->back();
                symbols->pop_back();
            }
            delete symbols;
        }
    }

    Symbol* SymbolTable::getSymbol(uint32_t i){
        EPAXAssert(i < countSymbols(), "Symbol table index out of range");
        return symbols->at(i);
    }

    StringTable::StringTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
        : Section(b, o, fs, ma, ms, i, n)
    {
    }

    Relocation::Relocation(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
        : MemoryBase(),
          FileBase(b, o, s),
          IndexBase(i),
          EPAXExport(EPAXExportClass_REL)
    {
    }

    RelocationTable::RelocationTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
        : Section(b, o, fs, ma, ms, i, n),
          relocations(INVALID_PTR)
    {
    }

    Relocation* RelocationTable::getRelocation(uint32_t i){
        EPAXAssert(i < countRelocations(), "Relocation table index out of "
          "range");
        return relocations->at(i);
    }

} // namespace EPAX
