/**
 * @file BaseClass.cpp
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
#include "InputFile.hpp"
#include "OutputFile.hpp"
#include "Function.hpp"
#include "Symbol.hpp"
#include "Section.hpp"

namespace EPAX {

    bool compareMemory(MemoryBase* m1, MemoryBase* m2){
        return (m1->getMemoryAddress() < m2->getMemoryAddress());
    }

    #include <sys/time.h>
    #include <sys/types.h>
    #include <sys/unistd.h>
    double timer() {
        struct timeval timestr;
        struct timezone* tzp = 0;
        gettimeofday(&timestr, tzp);
        return ((double)timestr.tv_sec + (1.0E-06*(double)timestr.tv_usec));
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

    InputFile* FileBase::getInputFile(){
        return binary->getInputFile();
    }

    OutputFile* FileBase::getOutputFile(){
        OutputFile* test = binary->getOutputFile();
        return binary->getOutputFile();
    }
#if HAVE_CAPSTONE
    csh FileBase::getCapstoneHandle() { 
        return binary->getCapstoneHandle();
    }
#endif

    bool FileBase::is32Bit(){
        return binary->is32Bit();
    }

    bool MemoryBase::inRange(uint64_t a){
        return (a >= addr && a < addr + size);
    }

    bool NameBase::isName(std::string n) {
        if (n.compare(name) == 0) {
            return true;
        }
        return false;
    }

    BaseBinary::BaseBinary(std::string n)
        : NameBase(n),
          inputfile(INVALID_PTR),
          outputfile(INVALID_PTR),
#if HAVE_CAPSTONE
          capstoneHandle(0),
#endif
          foundfunctions(false), functions(INVALID_PTR),
          foundsymbols(false), reltabs(INVALID_PTR), 
          symtabs(INVALID_PTR), strtabs(INVALID_PTR),
          sveRegLength(512)
    {
        inputfile = new InputFile(getName());
    }

    BaseBinary::~BaseBinary(){
        if (IS_VALID_PTR(inputfile)){
            delete inputfile;
        }

        if (IS_VALID_PTR(outputfile)){
            delete outputfile;
        }

        if (IS_VALID_PTR(functions)){
            while (functions->size()){
                delete functions->back();
                functions->pop_back();
            }
            delete functions;
        }

        if (IS_VALID_PTR(reltabs)){
            while (reltabs->size()){
                delete reltabs->back();
                reltabs->pop_back();
            }
            delete reltabs;
        }

        if (IS_VALID_PTR(symtabs)){
            while (symtabs->size()){
                delete symtabs->back();
                symtabs->pop_back();
            }
            delete symtabs;
        }

        if (IS_VALID_PTR(strtabs)){
            while (strtabs->size()){
                delete strtabs->back();
                strtabs->pop_back();
            }
            delete strtabs;
        }

        closeCapstoneHandle();
    }

#if HAVE_CAPSTONE
    void BaseBinary::openCapstoneHandle() {
        EPAXAssert(this->is64Bit(), "Have not implemented Capstone for 32-bit");
        cs_mode csmode = CS_MODE_ARM;
        cs_arch csarch = CS_ARCH_ARM64;
        if (cs_open(csarch, csmode, &capstoneHandle) != CS_ERR_OK) {
            EPAXDie("Cannot open capstone handle");
        }
        cs_option(capstoneHandle, CS_OPT_DETAIL, CS_OPT_ON);
    }

    void BaseBinary::closeCapstoneHandle() {
        if (capstoneHandle != 0) {
            cs_close(&capstoneHandle);
        }
    }
#endif

    void BaseBinary::setSVELength(int sveLength){
        sveRegLength = sveLength;
    }

    uint32_t BaseBinary::getSVELength(){
        return (uint32_t)sveRegLength;
    }

    const char* BaseBinary::getFormatName(BinaryFormat f){
        EPAXAssert(f >= BinaryFormat_undefined && f < BinaryFormat_total, 
          "Invalid BinaryFormat (" << DEC(f) << ").");
        return BinaryFormatName[f];
    }

    void BaseBinary::lazyFunctions(){
        if (!foundfunctions){
            findFunctions();
        }
    }

    void BaseBinary::lazySymbols(){
        if (!foundsymbols){
            findSymbols();
        }
    }

    Function* BaseBinary::getFirstFunction(){
        lazyFunctions();

        if (functions->size() == 0){
            return INVALID_PTR;
        }

        return functions->front();
    }

    uint32_t BaseBinary::countFunctions(){
        lazyFunctions();
        return functions->size();
    }

    Function* BaseBinary::getNextFunction(Function* f){
        EPAXAssert(foundfunctions, "Call getFirstFunction() before calling "
          "this");
        EPAXAssert(f->getBinary()->getID() == getID(), "The Function passed in"
          " is not from this binary");
        if (isLastFunction(f)) {
            return INVALID_PTR;
        }
        return functions->at(f->getIndex() + 1);
    }


    bool BaseBinary::isLastFunction(Function* f){
        EPAXAssert(foundfunctions, "Call firstfunction() before calling this");
        EPAXAssert(IS_VALID_PTR(f), "Null pointer found");
        EPAXAssert(f->getBinary()->getID() == getID(), "The Function passed in"
          " is not from this binary");

        if (functions->size() == f->getIndex() + 1){
            return true;
        }
        return false;
    }

    void BaseBinary::setOutputFile(std::string n) {
        outputfile = new OutputFile(n);
    }

    uint64_t BaseBinary::getFileSize(){
        return inputfile->getFileSize();
    }

    RelocationTable* BaseBinary::getRelocationTable(uint32_t i) {
        EPAXAssert(i < reltabs->size(), "Index (" << i << ") for rela table "
          "is out of range (" << reltabs->size() << ")");
        return reltabs->at(i);
    }

    SymbolTable* BaseBinary::getSymbolTable(uint32_t i) {
        EPAXAssert(i < symtabs->size(), "Index (" << i << ") for symbol table "
          "is out of range (" << symtabs->size() << ")");
        return symtabs->at(i);
    }

    // Returns a symbol table INDEX (in symtabs) if the table
    // has a pointer to the given symbol at the index of the 
    // given symbol
    uint32_t BaseBinary::getSymTabIndexWithSymbol(Symbol* sym){
        EPAXAssert(foundsymbols, "Call findSymbols() before calling this");
        uint32_t currentTableIndex = 0;
        for (std::vector<SymbolTable*>::const_iterator it = symtabs->begin();
          it != symtabs->end(); it++) {
            SymbolTable* symTable = (SymbolTable*)(*it);
            if (sym->getIndex() < symTable->countSymbols())
            {
                Symbol* symAtIndex = symTable->getSymbol(sym->getIndex());
                if(symAtIndex == sym) {
                    return currentTableIndex;
                }
            }
            currentTableIndex++;
        }
        EPAXDie("The given symbol was not found in getSymTabIndex");
        return 0;
    }

    Instruction* BaseBinary::findInstruction(uint64_t addr) {
        for (auto fit = functions->begin(); fit != functions->end(); fit++) {
            Function* f = (*fit);
            Instruction* i = f->findInstruction(addr);
            if (IS_VALID_PTR(i))
                return i;
        }

        return INVALID_PTR;
    }

    Function* BaseBinary::findFunctionAt(uint64_t addr){
        lazyFunctions();

        // TODO: binary search... they are sorted
        for (std::vector<Function*>::const_iterator it = functions->begin(); it != functions->end(); it++){
            Function* func = (*it);
            if (IS_VALID_PTR(func) && (func->getMemoryAddress() == addr || func->inRange(addr))){
                return func;
            }
        }
        return INVALID_PTR;
    }

} // namespace EPAX
