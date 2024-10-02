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

#include "Binary.hpp"
#include "CheckSum.hpp"
#include "Hash.hpp"
#include "InputFile.hpp"
#include "OutputFile.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

namespace EPAX {

    bool compareMemory(MemoryBase* m1, MemoryBase* m2){
        return (m1->getMemoryAddress() < m2->getMemoryAddress());
    }

    #include <sys/time.h>
    #include <sys/types.h>
    #include <sys/unistd.h>
    double getTimeStamp() {
        struct timeval timestr;
        struct timezone* tzp = 0;
        gettimeofday(&timestr, tzp);
        return ((double)timestr.tv_sec + (1.0E-06*(double)timestr.tv_usec));
    }

    // getHexValue, sha1sum taken from PEBIL:scr/Base.cpp
    char getHexValue(char c1) {
        if (c1 >= '0' && c1 <= '9')
            return c1 - '0';
        else if (c1 >= 'A' && c1 <= 'F')
            return c1 - 'A' + 0xa;
        else if (c1 >= 'a' && c1 <= 'f')
            return c1 - 'a' + 0xa;
        ShouldNotArrive;
    }

    #define SHA1SUM_BYTES 20
    char* sha1sum(char* buffer, uint32_t size, uint64_t* first64) {
        unsigned char* allBytes = new unsigned char[size];
        int end = size;
        char* hexString = new char[2 * SHA1SUM_BYTES + 1];
        unsigned char hash[SHA1SUM_BYTES];

        memset(hexString, 0, 2 * SHA1SUM_BYTES + 1);
        memset(hash, 0, SHA1SUM_BYTES);
        memcpy(allBytes, buffer, size);

        calc(allBytes, end, hash);
        toHexString(hash, hexString);
        delete[] allBytes;

        // Pick out first 64 bits for use as a unique ID
        if (IS_VALID_PTR(first64)) {
            uint64_t tmp = 0;
            uint32_t s = sizeof(uint64_t) * 2;
            for (uint32_t i = 0; i < s; i += 2) {
                EPAXAssert(i < SHA1SUM_BYTES, "Problem in sha1sum");
                char v1 = getHexValue(hexString[i + 1]);
                char v2 = getHexValue(hexString[i]);
                char v = v1 | (v2 << 4);
                memcpy(&((char*)(&tmp))[(s-i-2)/2], &v, 1);
            }
            *first64 = tmp;
        }
        return hexString;
    }

#if HAVE_CAPSTONE
    csh FileBase::getCapstoneHandle() {
        return binary->getCapstoneHandle();
    }
#endif

    InputFile* FileBase::getInputFile(){
        return binary->getInputFile();
    }

    OutputFile* FileBase::getOutputFile(){
        return binary->getOutputFile();
    }

    bool FileBase::is32Bit(){
        return binary->is32Bit();
    }

    bool MemoryBase::inRange(uint64_t a){
        return (a >= addr && a < addr + size);
    }

    // Wedge an address: If the address exists, increase it by the given size
    void MemoryBase::wedgeMemoryAddress(int64_t wedgeSize) {
        if (!addr)
            return;
        addr += wedgeSize;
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
          sveRegLength(512), sveLenSet(false)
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

    // a nonDefault value of true means we are using a custom value passed by
    // an environment variable that is valid
    void BaseBinary::setUsesSVELen(bool nonDefault) {
        sveLenSet = nonDefault;
    }

    uint32_t BaseBinary::getSVELength(){
        return (uint32_t)sveRegLength;
    }

    bool BaseBinary::hasSetSVELen() {
        return sveLenSet;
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

    DetailedInstruction* BaseBinary::findInstruction(uint64_t addr) {
        Function* f = findFunctionAt(addr);
        if (IS_VALID_PTR(f)) {
            DetailedInstruction* i = f->findInstruction(addr);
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
