/**
 * @file ElfBinary.cpp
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
#include "Hash.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

#include "Elf/elf.h"

#include "BasicBlock.hpp"
#include "InputFile.hpp"
#include "Instruction.hpp"
#include "InstrumentationPoint.hpp"
#include "Link.hpp"
#include "OutputFile.hpp"
#include "Binary.hpp"
#include "ElfBinary.hpp"
#include "InstrumentationCommand.hpp"

#include "Metasim.hpp"

#include <algorithm>
#include <queue>

namespace EPAX {

    namespace Elf {

#define EHDR32_ENTRY ((Elf32_Ehdr*)entry)
#define EHDR64_ENTRY ((Elf64_Ehdr*)entry)
#define DYN32_ENTRY  ((Elf32_Dyn*)entry)
#define DYN64_ENTRY  ((Elf64_Dyn*)entry)
#define SYM32_ENTRY  ((Elf32_Sym*)entry)
#define SYM64_ENTRY  ((Elf64_Sym*)entry)
#define SHDR32_ENTRY ((Elf32_Shdr*)entry)
#define SHDR64_ENTRY ((Elf64_Shdr*)entry)
#define PHDR32_ENTRY ((Elf32_Phdr*)entry)
#define PHDR64_ENTRY ((Elf64_Phdr*)entry)
#define RELA32_ENTRY  ((Elf32_Rela*)entry)
#define RELA64_ENTRY  ((Elf64_Rela*)entry)

#define MAX_JUMP 3
//#define NO_RELOCATION

        static uint32_t elf_sysv_hash(const char* name) {
            uint32_t h = 0, g;
            while (*name) {
                h = (h << 4) + *name++;
                if (g = h & 0xf0000000) {
                    h ^= g >> 24;
                }
                h &= ~g;
            }
            return h;
        }

        static uint32_t elf_gnu_hash(const char* name) {
            uint32_t h = 5381;
            for (unsigned char c = *name; c != '\0'; c = *++name)
                h = h * 33 + c;
            return h & 0xffffffff;
        }

        ElfBinary::ElfBinary(std::string n)
            : BaseBinary(n),
              fileheader(INVALID_PTR),
              foundsections(false), sections(INVALID_PTR),
              foundsegments(false), segments(INVALID_PTR),
              dynamicStringTable(INVALID_PTR), dynamicSymbolTable(INVALID_PTR),
              dynamicTable(INVALID_PTR),
              fileID(0), fileSha1sum(INVALID_PTR), gotPLT(INVALID_PTR),
              pltTable(INVALID_PTR), symbolVersionTable(INVALID_PTR),
              pltStubFunction(INVALID_PTR)
        {
            char* allBytes = new char[getFileSize()];
            inputfile->getBytes(0, getFileSize(), allBytes);
            fileSha1sum = sha1sum(allBytes, getFileSize(), &fileID);
            EPAXAssert(strcmp("da39a3ee5e6b4b0d3255bfef95601890afd80709",
              fileSha1sum), "Found an empty file");
            delete[] allBytes;
        }

        ElfBinary::~ElfBinary(){
            if (IS_VALID_PTR(fileheader)){
                delete fileheader;
            }

            if (IS_VALID_PTR(sections)){
                while (sections->size()){
                    delete sections->back();
                    sections->pop_back();
                }
                delete sections;
            }

              if (IS_VALID_PTR(segments)){
                while (segments->size()){
                    delete segments->back();
                    segments->pop_back();
                }
                delete segments;
              }

            if (IS_VALID_PTR(dynamicTable)) {
                delete dynamicTable;
            }

            if (IS_VALID_PTR(fileSha1sum))
                delete[] fileSha1sum;

            if (IS_VALID_PTR(gotPLT)) {
                delete gotPLT;
            }

            for (auto it = hashTables.begin(); it != hashTables.end(); it++)
                delete (*it);
            hashTables.clear();

            if (IS_VALID_PTR(symbolVersionTable))
                delete symbolVersionTable;

            if (IS_VALID_PTR(pltStubFunction))
                delete pltStubFunction;
        }

        bool ElfBinary::insideTextRange(uint64_t a){
            for (std::vector<SectionHeader*>::const_iterator it = sections->begin(); it != sections->end(); it++){
                SectionHeader* shdr = (*it);
                if (shdr->isText() && shdr->inRange(a)){
                    return true;
                }
            }
            return false;
        }

        SectionHeader* ElfBinary::getDataSection() {
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->isData()) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        SectionHeader* ElfBinary::getDynamicSection() {
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->isDynamic()) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        ProgramHeader* ElfBinary::getDynamicSegment() {
            for (auto it = segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                // If this segment is a dynamic segment, then return it
                if (phdr->getSegmentType() == PT_DYNAMIC)
                    return phdr;
            }
            return INVALID_PTR;
        }

        ProgramHeader* ElfBinary::getFirstTextSegment() {
            for (std::vector<ProgramHeader*>::const_iterator it = 
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                // If this segment is a loadable program segment then it 
                // contains text or data
                if (phdr->getSegmentType() == PT_LOAD) {
                    if(phdr->isExec() && phdr->isRead()) {
                        return phdr;
                    } else {
                        EPAXOut("isExec() = " << phdr->isExec());
                        EPAXOut("isRead() = " << phdr->isRead());
                        EPAXOut("isWrite() = " << phdr->isWrite());
                        EPAXDie("Found segment with loadable with loadable "
                          "attributes, but does not have properties of a text "
                          "or data segment.");
                        return INVALID_PTR;
                    }
                }
            }
            return INVALID_PTR;
        }

        SectionHeader* ElfBinary::getFirstTextSection() {
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->isText()) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        SectionHeader* ElfBinary::getGOTPLTSection() {
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->isGOT()) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        SectionHeader* ElfBinary::getPLTSection() {
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->isPLT()) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        ElfRelocation* ElfBinary::getRelocationWithAddr(uint64_t addr) {
            for (std::vector<RelocationTable*>::const_iterator it =
              reltabs->begin(); it != reltabs->end(); it++) {
                ElfRelocationTable* rt = (ElfRelocationTable*)(*it);
                EPAXAssert(IS_VALID_PTR(rt), "Relocation table does not "
                  "exist");
                ElfRelocation* rela = INVALID_PTR;
                rela = rt->getRelocationWithAddr(addr);
                if (IS_VALID_PTR(rela)) {
                    return rela;
                }
            }
            return INVALID_PTR;
        }

        ElfRelocation* ElfBinary::getRelocationWithSymbol(uint64_t symIndex) {
            for (std::vector<RelocationTable*>::const_iterator it =
              reltabs->begin(); it != reltabs->end(); it++) {
                ElfRelocationTable* rt = (ElfRelocationTable*)(*it);
                EPAXAssert(IS_VALID_PTR(rt), "Relocation table does not "
                  "exist");
                ElfRelocation* rela = INVALID_PTR;
                rela = rt->getRelocationWithSymbol(symIndex);
                if (IS_VALID_PTR(rela)) {
                    return rela;
                }
            }
            return INVALID_PTR;
        }

        SectionHeader* ElfBinary::getSectionWithAddr(uint64_t addr) {
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                if (shdr->inRange(addr)) {
                    return shdr;
                }
            }
            return INVALID_PTR;
        }

        uint64_t ElfBinary::functionEndAddress(Function* f, Function* nextf){
            uint64_t addr = INVALID_ADDRESS;

            ElfSymbol* sym = (ElfSymbol*)f->getSymbol();
            if (IS_VALID_PTR(sym)) {
                if (sym->getSection() < sections->size()) {
                    SectionHeader* sh = sym->inSection();
                    EPAXAssert(IS_VALID_PTR(sh), "Couldn't find the section?");
                    addr = sh->getFOffset() + sh->getSize();
                }
            }
            
            
            if (IS_VALID_PTR(nextf)) {
                if (nextf->getFileOffset() < addr) {
                    addr = nextf->getFileOffset();
                }
            }

            // Reset end address to the size given by the symbol (if it has a
            // size)
            if (IS_VALID_PTR(sym) && sym->getSize() > 0) {
                if (f->getFileOffset() + sym->getSize() < addr) {
                    addr = f->getFileOffset() + sym->getSize();
                }
            }

            return addr;
        }

        uint64_t ElfBinary::getStartAddr(){
            return fileheader->getStartAddr();
        }

  
        bool ElfBinary::verify(){
            // check that file header exists and is in the correct format
            EPAXAssert(IS_VALID_PTR(fileheader), "File header should exist");
            EPAXAssert(fileheader->verifyFormat(), "File header does not have "
              "correct format");

            // verify that the # of segments is consistent w/ file header
            EPAXAssert(segments->size() == fileheader->getSegmentCount(),
              "Number of segments (internal) does not match file header segment"
              " count");
            // verify that the # of sections is consistent w/ file header
            EPAXAssert(sections->size() == fileheader->getSectionCount(),
              "Number of segments (internal) does not match file header segment"
              " count");

            // verify that there is only 1 text and 1 data segment
            bool foundTextSegment = false;
            bool foundDataSegment = false;
            for (std::vector<ProgramHeader*>::const_iterator it = 
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                // If this segment is a loadable program segment then it 
                // contains text or data
                if (phdr->getSegmentType() == PT_LOAD) {
                    if(phdr->isExec() && phdr->isRead()) {
                        EPAXAssert(!foundTextSegment, "Cannot have more than "
                          "one text segment");
                        foundTextSegment = true;
                    } else if (phdr->isRead() && phdr->isWrite()) {
                        EPAXAssert(!foundDataSegment, "Cannot have more than "
                          "one data segment");
                        foundDataSegment = true;
                    } else {
                        EPAXOut("isExec() = " << phdr->isExec());
                        EPAXOut("isRead() = " << phdr->isRead());
                        EPAXOut("isWrite() = " << phdr->isWrite());
                        EPAXDie("Found segment with loadable with loadable "
                          "attributes, but does not have properties of a text "
                          "or data segment.");
                        return false;
                    }
                }
            }

            // verify that there is only one program interpreter segment
            bool foundInterpSegment = false;
            ProgramHeader* interpSegment;
            for (std::vector<ProgramHeader*>::const_iterator it =
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                if (phdr->getSegmentType() == PT_INTERP) {
                    EPAXAssert(!foundInterpSegment, "Cannot have more than one "
                      "program interpreter segment.");
                    foundInterpSegment = true;
                    interpSegment = phdr;
                }
            }

            // TODO: Do we care to distinguish between static v dynamic linked?             // TODO: PEBIL enforced a constraint that a PT_INTERP segment had 
            // to preceed any loadable segment, but this doesn't appear to be 
            // true for segments. It DOES appear to be true for sections.
            /* // verify that the interpreter segment comes before any loadable
            // segment
            if (foundInterpSegment) {
                for (std::vector<ProgramHeader*>::const_iterator it = 
                  segments->begin(); it != segments->end(); it++) {
                    ProgramHeader* phdr = (ProgramHeader*)(*it);
                    EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                    if (phdr->getSegmentType() == PT_LOAD) {
                        EPAXOut << "INTERP = " << HEX(interpSegment->getVaddr()) << ENDL;
                        EPAXOut << "LOAD = " << HEX(phdr->getVaddr()) << ENDL;
                        EPAXAssert(interpSegment->getVaddr() < phdr->getVaddr(),
                          "Program interpreter segment must preceed any \
                          loadable segment.");
                    }
                }
            }
            */

            // Verfiy that address ranges for each section do not overlap
            // Format:
            //    1. ELF header
            //    2. Program header table
            //    3. Section 1
            //    .....
            //    n. Section header table
            // For now, only enforce that ranges do not overlap (not order)
            // First, add all ranges. Then, go through (ordered) map and test
            // that range does not overlap with preceeding element

            // Create map that is ordered by first address, and value is the 
            // section size
            std::map<uint64_t, uint64_t, addrRangeCompare> addrRanges;
            // Add Elf File Header
            addrRanges[0] = fileheader->getSize();
            // Add Program header table
            addrRanges[fileheader->getSegTableOffset()] = 
              fileheader->getPhdrSize() * fileheader->getSegmentCount();
            // Add Section header table
            addrRanges[fileheader->getSecTableOffset()] = 
              fileheader->getShdrSize() * fileheader->getSectionCount();
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                // First section is NULL section with size 0
                if (it == sections->begin()) {
                    EPAXAssert(shdr->getSize() == 0, "First section should be "
                      "NULL section with size 0");
                    continue;
                }
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                EPAXAssert(shdr->getSize() > 0, "Section size must be greater "
                  "than 1");
                EPAXAssert(shdr->getFileOffset() > 0, "Section should not have "
                  "offset of 0");
                // Access by file offset, not virtual address. Sections that 
                // will not appear in the memory image of a process will have an
                // address of 0. Also, if the section type is SHT_NOBITS then it
                // occupies no space in the file. So do not add to the map.
                if (shdr->getType() != SHT_NOBITS) {
                  addrRanges[shdr->getFOffset()] = shdr->getSize();
                }
            }

            uint64_t prevAddr = 0; 
            uint64_t prevSize = 0;
            for (std::map<uint64_t, uint64_t>::const_iterator it =
              addrRanges.begin(); it != addrRanges.end(); it++) {
                if (it == addrRanges.begin()) {
                    prevAddr = it->first;
                    prevSize = it->second; 
                    continue;
                }
                uint64_t currAddr = it->first;
                uint64_t currSize = it->second;
                if (currAddr < prevAddr + prevSize) {
                    EPAXErr << "Address range [" << HEX(currAddr) << ", " <<
                      HEX(currAddr+currSize) << ") intersects address range [" 
                      << HEX(prevAddr) << ", " << HEX(prevAddr+prevSize) << ")"
                      << ENDL;
                    EPAXDie("Section address ranges should not intersect");
                }
                prevAddr = currAddr;
                prevSize = currSize;
                
            }

            // Verify each segment
            for (std::vector<ProgramHeader*>::const_iterator it =
              segments->begin(); it != segments->end(); it++) {
                if (!((ProgramHeader*)(*it))->verify()) {
                    EPAXDie("Could not verify segment");
                }
            }

            // Verify each section
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                if (!((SectionHeader*)(*it))->verify()) {
                    EPAXDie("Could not verify section");
                }
            }
        
            // Done!
            return true;
        }

        // Function used for detecting format of a binary
        bool ElfBinary::verifyFormat(){
            return fileheader->verifyFormat();
        }

        bool ElfBinary::isARM(){
            return fileheader->isARM();
        }

        void ElfBinary::describe(){
            fileheader->describe();
        }

        bool ElfBinary::is32Bit(){
            return (getFormat() == BinaryFormat_Elf32);
        }

        bool ElfBinary::is64Bit(){
            return (getFormat() == BinaryFormat_Elf64);
        }

        uint64_t ElfBinary::vaddrToFile(uint64_t v){
            for (std::vector<ProgramHeader*>::const_iterator it = segments->begin(); it != segments->end(); it++){
                ProgramHeader* h = (ProgramHeader*)(*it);
                if (h->isValidVaddr(v)){
                    return h->vaddrToFileaddr(v);
                }
            }
            return 0;
        }

        void ElfBinary::findFunctions(){
            EPAXAssert(!foundfunctions, "this function should only be called "
              "once per binary");
            if (foundfunctions){
                return;
            }
            double ts, te;
            ts = EPAX::getTimeStamp();

            this->openCapstoneHandle();
            findSymbols();

            functions = new std::vector<Function*>();
            foundfunctions = true;
            SectionHash sectionHash;

            // The .plt section holds helper functions for libary 
            // routines. A user may want to be able to instrument the helper
            // function to count the number of times entered for example.
            // To test this, we can see if any of our functoins has 
            // an address of 0
            bool findPLTFuncs = false;

            uint32_t cur = 0;
            for (std::vector<SymbolTable*>::const_iterator it = 
              symtabs->begin(); it != symtabs->end(); it++){
                ElfSymbolTable* symt = (ElfSymbolTable*)(*it);
                for (uint32_t i = 0; i < symt->countSymbols(); i++) {
                    ElfSymbol* s = (ElfSymbol*)symt->getSymbol(i);
                    sectionHash.update(s->getSection());
                    if (s->isFunction()) {
                        functions->push_back(new Function(this, vaddrToFile(
                          s->getFunctionAddress()), s->getSize(), 
                          s->getFunctionAddress(), cur, s, sectionHash,
                          fileheader->getBits() == 64));
                        if (s->getFunctionAddress() == 0) {
                            findPLTFuncs = true;
                        }//if s->getFunctions
                        cur++;
                    } //if s->isFunction()
                } //for i<symt->countSymbols
            }//std::vector<SymbolTable*>::const_iterator

            // If the functions in the .plt section were not found, we
            // need to disassemble the functions ourselves.
            if (findPLTFuncs) {
                findPLTFunctions();
            }

            // Sometimes there are duplicate symbols which have the same 
            // information. If this happens to an instrumented function,
            // the instrumentation could be doubled or have other 
            // unintended consequences. The user PROBABLY only wants to see
            // the function once. For now, we will warn the user if there
            // are duplicate functions, but only keep the first one
            std::sort(functions->begin(), functions->end(), compareMemory);
            // First! Get rid of functions that have an address of 0 
            uint64_t lastIdx = 0;
            for (uint64_t idx = 0; idx < functions->size(); idx++) {
                if (idx >= functions->size()) {
                    break;
                }
                Function* func = functions->at(idx);
                EPAXAssert(IS_VALID_PTR(func), "Iterating through "
                  "new functions and found one that doesn't exist!");
                uint64_t currentAddress = func->getMemoryAddress();
                if (currentAddress > 0) {
                    // The functions are sorted by address. If we encounter 
                    // something higher than 0, we're done.
                    lastIdx = idx;
                    break;
                }
                delete func;
            }
            functions->erase(functions->begin(), functions->begin() + lastIdx);

            std::vector<Function*> functionsToKeep;

            for (uint64_t idx = 0; idx < functions->size(); ) {
                Function* funcToKeep = functions->at(idx);
                EPAXAssert(IS_VALID_PTR(funcToKeep), "Iterating through "
                  "new functions and found one that doesn't exist!");
                uint64_t currentAddress = funcToKeep->getMemoryAddress();
                EPAXAssert(currentAddress != 0, "Functions with address 0 "
                  "should have been removed by this point. ABORT!");
                auto nIdx = idx + 1;

                // Protect from going out of bounds
                while (nIdx < functions->size()) {
                    if (nIdx >= functions->size()) {
                        break;
                    } 
                    Function* nextFunc = functions->at(nIdx);
                    EPAXAssert(IS_VALID_PTR(nextFunc), "Iterating through "
                      "new functions and found one that doesn't exist!");

                    // Functions sorted. If address doesn't match, done
                    if (nextFunc->getMemoryAddress() != currentAddress) {
                        break;
                    }
                    
                    // If still here, address matches. Warn then erase it.
                    EPAXWarn("Found duplicate functions symbols for "
                      "address (" << HEX(currentAddress) << "). Keeping "
                      << funcToKeep->getName() << " and deleting " 
                      << nextFunc->getName());

                    // Keep the function that is associated with a relocation
                    ElfRelocation* relocToKeep = getRelocationWithSymbol(
                      funcToKeep->getSymbol()->getIndex());
                    if (!IS_VALID_PTR(relocToKeep)) {
                        ElfRelocation* nextReloc = getRelocationWithSymbol(
                          nextFunc->getSymbol()->getIndex());
                        if (IS_VALID_PTR(nextReloc)) {
                            Function* tempFunction = funcToKeep;
                            funcToKeep = nextFunc;
                            nextFunc = tempFunction;
                        }
                    }
                   
                    delete nextFunc;
                    nIdx++;
                }
                functionsToKeep.push_back(funcToKeep);
                idx = nIdx;
            }

            functions->clear();
            functions->insert(functions->begin(), functionsToKeep.begin(),
              functionsToKeep.end());

            cur = 0;
            std::vector<Function*>::const_iterator pIt = functions->begin();
            for (std::vector<Function*>::const_iterator it = functions->begin();
              it != functions->end(); it++){
                Function* f = (*it);
                f->setIndex(cur++);
                f->updateHash();
            }

            for (uint32_t i = 0; i < functions->size(); i++){
                Function* f = (*functions)[i];
                uint64_t end_addr = INVALID_ADDRESS;
                BaseBinary* b = f->getBinary();
                if (IS_VALID_PTR(b)){
                    end_addr = b->functionEndAddress(f, i+1 < functions->size()
                      ? (*functions)[i+1]:INVALID_PTR);
                }
                //EPAXAssert(end_addr != INVALID_ADDRESS, "No end address for function " 
                //  << f->getName() << " found");
                if (INVALID_ADDRESS != end_addr){
                    f->setMemorySize(end_addr - f->getFileOffset());
                }
            }

            // These functions are (currently) not parallelizable since they
            // have heavy dependences between iterations. Performance analysis
            // does not show huge overhead from these functions anyway.
            for (std::vector<Function*>::const_iterator it = functions->begin();
              it != functions->end(); it++){
                Function* f = (*it);
                f->disassemble();
                (void) f->checkIfRelocatable();
            }

            #pragma omp parallel for
            for (std::vector<Function*>::const_iterator it = functions->begin();
              it != functions->end(); it++){
                Function* f = (*it);
                f->computeLiveness();
            }

            Function* prev = INVALID_PTR;
            for (std::vector<Function*>::const_iterator it = functions->begin(); 
              it != functions->end(); it++){

                Function* f = *it;
                if (IS_VALID_PTR(prev)){
                    EPAXAssert(prev->getMemoryAddress() <
                      f->getMemoryAddress(), "Functions should be sorted");
                }
                prev = f;
            }

            // Update Links
            updateLinks();
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: find functions: " << DEC(te - ts));
        }
    

        // Sometimes the symbol table isn't populated with addresses of
        // functions that are located in the .plt section (these are
        // helper functions that eventually call library functions). This
        // routine will disassemble the .plt section, divide it into the
        // functions, and attempt to match each function to ones that we 
        // already found in the symbol table (in findFunctions()).
        void ElfBinary::findPLTFunctions() {
            // First get the PLT section
            SectionHeader* pltSection = getPLTSection();
            EPAXAssert(IS_VALID_PTR(pltSection), "This binary has no .plt "
              "section. Possibly a problem with the binary?");

            // Next, disassemble the .plt section
            // Unfortunately, the way that disassembly was designed, it 
            // needs to be associated with a Function. Create a Function to
            // represent the .plt section...
            // But, creating a function requires a symbol! Let's find a 
            // function with address 0, and use it's symbol as a temporary
            // object.
            ElfSymbol* tempSymbol = INVALID_PTR;
            for (std::vector<Function*>::const_iterator it = functions->begin();
              it != functions->end(); it++) {
                Function* f = *it;
                if (f->getMemoryAddress() == 0) {
                    tempSymbol = (ElfSymbol*)f->getSymbol();
                    break;
                }
            }
            EPAXAssert(IS_VALID_PTR(tempSymbol), "Couldn't find a function "
              "with an address of 0. Either there are no functions in the "
              ".plt section or we shouldn't be in the findPLTFunctions "
              "function.");

            SectionHash pltSectionHash(pltSection->getIndex());
            Function* pltFunction = new Function(this, 
              vaddrToFile(pltSection->getVirtAddr()), 
              pltSection->getSize(), pltSection->getVirtAddr(), 0, tempSymbol,
              pltSectionHash, fileheader->getBits() == 64);

            pltFunction->disassemble();
          
            // For the most part, each basic block will be a function. We need
            // to figure out:
            //    - What the function is
            //    - Where the function begins (skip any nops?)
            //    - Where the function ends
            // If a function spans multiple basic blocks then this algorithm
            // will probably need to be changed
            BasicBlock* bb = INVALID_PTR;
            for (uint32_t bbi = 0; bbi < pltFunction->countBasicBlocks(); 
              bbi++) {
                bb = INVALID_PTR;
                bb = pltFunction->getBasicBlock(bbi);
                EPAXAssert(IS_VALID_PTR(bb), "Disassembled plt section has a "
                  "basic block that is returning NULL. Can't match blocks to "
                  " library functions. Aborting.");

                uint32_t funcStartAddr = 0;
                uint32_t funcEndAddr = 0;
                uint32_t currInsnIndex = 0;
                std::string funcName = "";
                DetailedInstruction* currInsn = INVALID_PTR;

                // Get first "real" instruction (skip any nops).
                currInsn = bb->getInstruction(currInsnIndex);
                EPAXAssert(IS_VALID_PTR(currInsn), "Disassembled plt "
                  "section has a basic block with an instruction that is "
                  "returning NULL. Something is corrupted. Aborting.");
               
                while (currInsn->isNop()) {
                    currInsnIndex++;
                    EPAXAssert(currInsnIndex < bb->countInstructions(), 
                      "Disassembled plt section has a basic block that is "
                      "made up of only nops...This is probably not correct.");
                    currInsn = INVALID_PTR;
                    currInsn = bb->getInstruction(currInsnIndex);
                    EPAXAssert(IS_VALID_PTR(currInsn), "Disassembled plt "
                      "section has a basic block with an instruction that is "
                      "returning NULL. Something is corrupted. Aborting.");
                } 

                // currInsn should have the first "real" instruction.
                // This is where our function begins:
                funcStartAddr = currInsn->getMemoryAddress();
                funcEndAddr = bb->tail()->getMemoryAddress();
                if (funcStartAddr == pltSection->getVirtAddr()) {
                    ElfSymbol* pltSymbol = new ElfSymbol64(this, 0, 0);
                    pltStubFunction = new Function(this, 
                      vaddrToFile(funcStartAddr), funcEndAddr - funcStartAddr, 
                      funcStartAddr, 0, pltSymbol, pltSectionHash,
                      fileheader->getBits() == 64);

                    pltStubFunction->disassemble();
                    delete pltSymbol;
                }

                // plt functions are generally formatted as such:
                // foo@plt:
                //    adrp  x16, 49a000 <GOT + ...>
                //    ldr   x17, [x16, #40]
                //    add   x16, x16, #0x28 
                //    br x17

                // To find the location name, we're going to need 
                // 49a000 + HEX(40) == 49a000 + 0x28 == 49a028
                // This is the address of the relocation table entry
                // associated with the function.

                // So, need to get the first adrp insn (sometimes the first
                // insn of a function is a stp):
                while (!currInsn->isADRPInsn()) {
                    currInsnIndex++;
                    EPAXAssert(currInsnIndex < bb->countInstructions(), 
                      "Disassembled plt section has a basic block that had "
                      "no adrp insn...This is probably not correct.");
                    currInsn = INVALID_PTR;
                    currInsn = bb->getInstruction(currInsnIndex);
                    EPAXAssert(IS_VALID_PTR(currInsn), "Disassembled plt "
                      "section has a basic block with an instruction that is "
                      "returning NULL. Something is corrupted. Aborting.");
                } 
                
                EPAXAssert(currInsn->isADRPInsn(), "Couldn't find an adrp "
                  "insn for the bb while parsing the plt section.");
                uint32_t reloAddr = 0;
                reloAddr = currInsn->getADRPImmediate();
                EPAXAssert(reloAddr > 0, "Failed to get an address for a bb "
                  "while parsing the plt section.");
                currInsnIndex++;
                EPAXAssert(currInsnIndex < bb->countInstructions(), 
                  "Disassembled plt section has a basic block that had "
                  "no adrp insn...This is probably not correct.");
                currInsn = INVALID_PTR;
                currInsn = bb->getInstruction(currInsnIndex);
                EPAXAssert(IS_VALID_PTR(currInsn), "Disassembled plt "
                  "section has a basic block with an instruction that is "
                  "returning NULL. Something is corrupted. Aborting.");
                EPAXAssert(currInsn->isLoad(), "Disassembling the plt section: "
                  "found an adrp insn but it was not followed by a ldr. This "
                  "does not follow the appropriate format. Aborting.");
                reloAddr += currInsn->getMemOperandDisplacement();
                
                ElfRelocation* reloEntry = INVALID_PTR;
                reloEntry = getRelocationWithAddr(reloAddr);
                if(!(IS_VALID_PTR(reloEntry))) {
                    EPAXWarn("Disassembled basic block " << bbi << " in plt "
                      "section and searched for a relocation entry with the "
                      "address " << reloAddr << " but was unsuccessful. "
                      "Skipping.");
                      continue;
                }
 
                // Okay, so now we have a relocation entry. Each relocation 
                // entry has a symbol index, which is an index into the 
                // .dynsym table. This symbol's name is our function name!
                ElfSymbolTable* dynSymTab = INVALID_PTR;
                for (std::vector<SymbolTable*>::const_iterator it = 
                  symtabs->begin(); it != symtabs->end(); it++) {
                    ElfSymbolTable* st = (ElfSymbolTable*)(*it);
                    if (st->isName(".dynsym")) {
                        dynSymTab = st;
                        break;
                    }
                }

                EPAXAssert(IS_VALID_PTR(dynSymTab), "Couldn't find the .dynsym"
                  " table. Can't relate functions to .plt section. Aborting.");
                EPAXAssert(reloEntry->getSymbolIndex() < 
                  dynSymTab->countSymbols(), 
                  "Relocation entry has a symbol index that's outside the "
                  "range of the .dynsym table.");
                ElfSymbol* sym = INVALID_PTR;
                sym = (ElfSymbol*)dynSymTab->getSymbol(
                  reloEntry->getSymbolIndex());
                EPAXAssert(IS_VALID_PTR(sym), "Couldn't find symbol associated "
                  " with relocation entry.");

                // TODO why would a plt entry not have a symbol labeled as a 
                // function? example: amg2013 on jetson.
                if (!sym->isFunction()) {
                    EPAXWarn("plt entry #" << bbi << " corresponded with "
                      "the symbol " << sym->getName() << " but it does not "
                      "appear to be a function. Unsure how to tolerate this. "
                      "Skipping for now.");
                    continue;
                }

                funcName = sym->getName(); 
                Function* currFunction = INVALID_PTR;
                for (std::vector<Function*>::const_iterator it = 
                  functions->begin(); it != functions->end(); it++) {
                    Function* func = (*it);
                    if (func->getSymbol() == sym) {
                        currFunction = func;
                    }
                }
                EPAXAssert(IS_VALID_PTR(currFunction), "Could not find the "
                  "function corresponding to the plt symbol. It should have "
                  "been added already, so something must have gone wrong.");

                // Found the function. Now replace the current data with the
                // correct data: function memory address, function size, 
                // function's section (?), function file offset
                currFunction->setFileOffset(vaddrToFile(funcStartAddr));
                // TODO: Generalize size...have to add one more insn
                currFunction->setFileSize(funcEndAddr - funcStartAddr + 4);
                currFunction->setMemoryAddress(funcStartAddr);
                currFunction->setMemorySize(funcEndAddr - funcStartAddr + 4);
                // Also update the symbol's "value"
                sym->setValue(funcStartAddr);

            } // for basic block

            delete pltFunction; 
        }

        void ElfBinary::printFunctions(std::ostream& stream){
            stream << ENDL;
            stream << "Printing all functions in " << getName() << ENDL;
            Function::printHeader();
            for (std::vector<Function*>::const_iterator it = functions->begin(); it != functions->end(); it++){
                Function* f = (*it);
                f->print(stream);
            }
        }

        ElfStringTable* ElfBinary::findStringTable(uint32_t i){
            for (std::vector<StringTable*>::const_iterator it = strtabs->begin(); it != strtabs->end(); it++){
                ElfStringTable* s = (ElfStringTable*)(*it);
                if (s->getIndex() == i){
                    return s;
                }
            }            
            return INVALID_PTR;
        }

        // Finding relocations very similar to finding symbols. Find them here.
        void ElfBinary::findSymbols(){
            EPAXAssert(!foundsymbols, "this function should only be called once"
              " per binary");
            if (foundsymbols){
                return;
            }

            symtabs = new std::vector<SymbolTable*>();
            strtabs = new std::vector<StringTable*>();
            reltabs = new std::vector<RelocationTable*>();
            foundsymbols = true;

            findSections();
            findSegments();

            // find string tables and dynamic section
            // Fnd relocations tables and hash tables here too
            uint32_t cur = 0;
            for (auto it = sections->begin(); it != sections->end(); it++){
                SectionHeader* h = (SectionHeader*)(*it);
                if (h->isString()){
                    ElfStringTable* st = new ElfStringTable(this, 
                      h->getFOffset(), h->getSize(), h->getVirtAddr(), 
                      h->getSize(), cur, h->getName());
                    strtabs->push_back(st);
                }
                if (h->isDynamic()){
                    EPAXAssert(!IS_VALID_PTR(dynamicTable), "Dynamic Table is "
                      "already set. Perhaps there are two, or another section "
                      "is mislabeled.");
                    dynamicTable = new ElfDynamicTable(this, h->getFOffset(),
                      h->getSize(), h->getVirtAddr(), h->getSize(), cur,
                      h->getName());
                }
                if (h->isRelocation()){
                    ElfRelocationTable* rt = new ElfRelocationTable(this, 
                      h->getFOffset(), h->getSize(), h->getVirtAddr(), 
                      h->getSize(), cur, h->getName());
                    reltabs->push_back(rt);
                }
                if (h->isSysvHash()) {
                    ElfHashTable* t = new ElfSysvHashTable(this, 
                      h->getFOffset(), h->getSize(), h->getVirtAddr(), 
                      h->getSize(), cur, h->getName());
                    hashTables.push_back(t);
                }
                // Want to build gnu table first since it will reorder symbol
                // table
                if (h->isGnuHash()) {
                    ElfHashTable* t = new ElfGnuHashTable(this, 
                      h->getFOffset(), h->getSize(), h->getVirtAddr(), 
                      h->getSize(), cur, h->getName());
                    hashTables.insert(hashTables.begin(), t);
                }
                if (h->isVersym()) {
                    EPAXAssert(!IS_VALID_PTR(symbolVersionTable), "Symbol "
                      "versioning table is already set. Perhaps there are two, "
                      "or another section is mislabeled.");
                    symbolVersionTable = new ElfSymbolVersionTable(this,  
                      h->getFOffset(), h->getSize(), h->getVirtAddr(), 
                      h->getSize(), cur, h->getName());
                }
                cur++;
            }

            // Set section names
            ElfStringTable* shdrtab = findStringTable(
              fileheader->getShdrStringIndex());
            if (IS_VALID_PTR(shdrtab)){
                for (auto it = sections->begin(); it != sections->end(); it++){
                    SectionHeader* h = (SectionHeader*)(*it);
                    h->setName(shdrtab->getStringAt(h->getNameIndex()));
                }
            }
            // String tables and relocation tables didn't get named so name 
            // them now
            for (auto tit = strtabs->begin(); tit != strtabs->end(); tit++) {
                ElfStringTable* strtab = (ElfStringTable*)(*tit);
                SectionHeader* h = sections->at(strtab->getIndex());
                strtab->setName(h->getName());
                if (!(h->getName().compare(".dynstr"))) {
                    EPAXAssert(!IS_VALID_PTR(dynamicStringTable), 
                      "Dynamic String Table is already set. Perhaps there "
                      "are two, or another section is mislabeled.");
                    dynamicStringTable = strtab;
                }
            }
            for (auto tit = reltabs->begin(); tit != reltabs->end(); tit++) {
                ElfRelocationTable* reltab = (ElfRelocationTable*)(*tit);
                SectionHeader* h = sections->at(reltab->getIndex());
                reltab->setName(h->getName());
                if (!(h->getName().compare(".rela.plt"))) {
                    EPAXAssert(!IS_VALID_PTR(pltTable), 
                      "PLT Relocation Table is already set. Perhaps there "
                      "are two, or another section is mislabeled.");
                    pltTable = reltab;
                }
            }

            // find symbol tables
            cur = 0;
            for (auto it = sections->begin(); it != sections->end(); it++){
                SectionHeader* h = (SectionHeader*)(*it);
                if (h->isSymbol()){
                    ElfStringTable* st = findStringTable(h->getSectionLink());

                    symtabs->push_back(new ElfSymbolTable(this, h->getFOffset(),
                      h->getSize(), h->getVirtAddr(), h->getSize(), cur, 
                      h->getName(), st));
                    if (!(symtabs->back()->getName().compare(".dynsym"))) {
                        EPAXAssert(!IS_VALID_PTR(dynamicSymbolTable), 
                          "Dynamic Symbol Table is already set. Perhaps there "
                          "are two, or another section is mislabeled.");
                        dynamicSymbolTable = (ElfSymbolTable*)symtabs->back();
                    }
                }
                cur++;
            }

            for (auto it = sections->begin(); it != sections->end(); it++){
                SectionHeader* h = (SectionHeader*)(*it);
                if (h->isGOT()) {
                    EPAXAssert(!IS_VALID_PTR(gotPLT), "GOT.PLT Table is "
                      "already set. Perhaps there are two, or another section "
                      "is mislabeled.");
                    gotPLT = new ElfGlobalOffsetTable(this, h->getFOffset(),
                      h->getSize(), h->getVirtAddr(), h->getSize(),
                      h->getIndex(), h->getName());
                }
            }

            EPAXAssert(IS_VALID_PTR(pltTable), "Need a plt table");
            EPAXAssert(IS_VALID_PTR(gotPLT), "Need a got.plt table");

            pltTable->setGOTEntries(gotPLT);
        }

        void ElfBinary::findSections(){
            EPAXAssert(!foundsections, "this function should only be called "
              "once per binary");
            if (foundsections){
                return;
            }

            sections = new std::vector<SectionHeader*>();
            foundsections = true;

            uint64_t off = fileheader->getSecTableOffset();
            uint32_t cnt = fileheader->getSectionCount();
            uint64_t sz = fileheader->getShdrSize();
            for (uint32_t i = 0; i < cnt; i++){
                if (is32Bit()){
                    sections->push_back(new SectionHeader32(this, off + (i * sz), sz, i));
                } else {
                    sections->push_back(new SectionHeader64(this, off + (i * sz), sz, i));
                }
            }
        }

        void ElfBinary::findSegments(){
            EPAXAssert(!foundsegments, "this function should only be called "
              "once per binary");

            if (foundsegments){
                return;
            }

            segments = new std::vector<ProgramHeader*>();
            foundsegments = true;

            uint64_t off = fileheader->getSegTableOffset();
            uint32_t cnt = fileheader->getSegmentCount();
            uint64_t sz = fileheader->getPhdrSize();
            for (uint32_t i = 0; i < cnt; i++){
                if (is32Bit()){
                    segments->push_back(new ProgramHeader32(this, off + (i * sz), sz, i));
                } else {
                    segments->push_back(new ProgramHeader64(this, off + (i * sz), sz, i));
                }
            }
        }

        SectionHeader* ElfBinary::getSection(uint64_t index) {
            // If the given index is larger than the number of sections,
            // then there is no section to return (index starts at 0)
            if (index >= sections->size()) {
                return INVALID_PTR;
            }

            SectionHeader* shdr = INVALID_PTR;
            shdr = sections->at(index);
            EPAXAssert(IS_VALID_PTR(shdr), "Could not find a SectionHeader "
              "at the given index");

            // Check that this is actually the right section header
            EPAXAssert(shdr->getIndex() == index, "Indices didn't match "
              "here. Find the correct SectionHeader by iterating through "
              "the sections.");

            // shdr passes the checks. Return it.
            return shdr;
        }

        InstrumentedElfBinary::InstrumentedElfBinary(std::string n)
            : ElfBinary(n),
              instrumentationFunctions(INVALID_PTR),
              instrumentationLibraries(INVALID_PTR),
              instrumentationVars(INVALID_PTR),
              dynamicData(INVALID_PTR),
              instrumentationPoints(INVALID_PTR),
              instrumentationInsns(INVALID_PTR),
              relocatedFunctions(INVALID_PTR),
              instDataStartAddr(0),
              instDataStartOffset(0),
              instDataSize(0),
              instDataOffsetSize(0),
              instTextStartAddr(0),
              instTextStartOffset(0),
              useDynamicInst(false)
        {
            instrumentationFunctions = new 
              std::vector<InstrumentationFunction*>();
            instrumentationLibraries = new std::vector<NameBase*>();
            instrumentationVars = new std::vector<InstrumentationVariable*>();
            instrumentationPoints = new std::vector<InstrumentationPoint*>();
            relocatedFunctions = new std::vector<InstrumentationPoint*>();
        }

        // When static analysis is to be done, it starts with 
        // ElfBinary::findFunctions. For the instrumented 
        // version, we want to call it on the original. 
        // Then, we want to map the pieces of our 
        // instrumented binary to the original.
        void InstrumentedElfBinary::findFunctions(){
            EPAXAssert(!foundfunctions, "this function should only be called "
              "once per binary");
            if (foundfunctions){
                return;
            }
            double ts, te; // timers (start and end)
            ts = EPAX::getTimeStamp();
 
            // First, analyze the original binary
            original->findFunctions();

            // Open a capstone handle for this binary
            this->openCapstoneHandle();

            // From the original binary, create the 
            // InstrumentedX version of our objects

            findSymbols();

            functions = new std::vector<Function*>();
            foundfunctions = true;
            SectionHash sectionHash;

            // We can match indices from Symbols and 
            // SymbolTables in the original binary since
            // the original version should not have changed
            // since calling "findFunctions" at the 
            // beginning of this function!
            // Get each function in the original binary and
            // create and InstrumentedFunction from its 
            // information
            for (Function* f = original->getFirstFunction(); IS_VALID_PTR(f);
              f = original->getNextFunction(f)) {
                // Get original symbol and symbol table
                ElfSymbol* originalSymbol = (ElfSymbol*)f->getSymbol();
                uint32_t origSymTabIndex =
                  original->getSymTabIndexWithSymbol(originalSymbol);
                uint32_t origSymIndex = originalSymbol->getIndex();

                // Find the equivalent symbol for the instrumented binary
                ElfSymbolTable* instrumentedSymTab =
                  (ElfSymbolTable*)getSymbolTable(origSymTabIndex);
                ElfSymbol* instrumentedSymbol =
                  (ElfSymbol*)instrumentedSymTab->getSymbol(origSymIndex);
        
                // Add the new function
                sectionHash.update(instrumentedSymbol->getSection());
                InstrumentedFunction* newFunction =
                  new InstrumentedFunction(this,
                  f->getFileOffset(), f->getFileSize(), f->getMemoryAddress(),
                  f->getIndex(), instrumentedSymbol, sectionHash,
                  fileheader->getBits() == 64, f);
                newFunction->setIndex(f->getIndex());
                newFunction->setMemorySize(f->getMemorySize());
                functions->push_back(newFunction);
                // ORIG-TODO: A place to check if things go wonky (deleting
                // original)
            }

            Function* origPltFunction = original->getPLTStubFunction();
            
            ElfSymbol* pltSymbol = new ElfSymbol64(this, 0, 0);
            sectionHash.update(0);
            pltStubFunction = new InstrumentedFunction(this, origPltFunction->
              getFileOffset(), origPltFunction->getFileSize(), origPltFunction->
              getMemoryAddress(), origPltFunction->getIndex(), pltSymbol,
              sectionHash, fileheader->getBits() == 64, origPltFunction);
            delete pltSymbol;

            // Don't need to reset memory size, since we used the original's
            // Don't need to re-disassemble since we're going to just make
            // copies of the internal data structures
            // Check to make sure functions are sorted
            Function* prev = INVALID_PTR;
            for (std::vector<Function*>::const_iterator it =
              functions->begin(); it != functions->end(); it++) {
                Function* f = *it;
                if (IS_VALID_PTR(prev)) {
                    EPAXAssert(prev->getMemoryAddress() < f->getMemoryAddress(),
                      "Functions should be sorted");
                }
            }

            updateLinks();

#ifndef DEBUG
            deleteOriginals();
#endif

            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: inst find functions: " << DEC(te - ts));
        }

        // Instrumentation Functions for InstrumentedElfBinary
        InstrumentationFunction* InstrumentedElfBinary::
          addInstrumentationFunction(std::string funcName) {
            InstrumentationFunction* instFunc = new InstrumentationFunction(
              this, funcName);
            instFunc->setIndex(instrumentationFunctions->size());
            instrumentationFunctions->push_back(instFunc);
            return instFunc;
        }

        void InstrumentedElfBinary::addInstrumentationLibrary(std::string
          libName) {
            instrumentationLibraries->push_back(new NameBase(libName));
        }

        void InstrumentedElfBinary::addInstrumentationPoint(
          InstrumentationPoint* instPt) {
            instrumentationPoints->push_back(instPt);
        }

        InstrumentationVariable* InstrumentedElfBinary::
          addInstrumentationVariable(std::string varName, uint64_t eSize,
          uint64_t num) {
            InstrumentationVariable* instVar = new InstrumentationVariable(
              this, varName, eSize, num);
            addInstrumentationVariable(instVar);
            return instVar;
        }

        InstrumentationStringVariable* InstrumentedElfBinary::
          addInstrumentationStringVariable(std::string varName, uint64_t num) {
            InstrumentationStringVariable* instVar = new
              InstrumentationStringVariable(this, varName, num);
            addInstrumentationVariable(instVar);
            return instVar;
        }

        void InstrumentedElfBinary::addInstrumentationVariable(
          InstrumentationVariable* var) {
            instrumentationVars->push_back(var);
        }

        void InstrumentedElfBinary::addRelocatedFunction(
          InstrumentationPoint* instPt) {
            relocatedFunctions->push_back(instPt);
        }

        // Fixes the code in the PLT section to point to the new GOT addresses
        // Old functions (and the plt stub function) are rewritten
        // New functions (from runtime instrumentation libs) are written in 
        // the instrumentation section, starting at currentInstAddr
        // Returns # of bytes written
        uint64_t InstrumentedElfBinary::fixPLTStubs(uint64_t currentInstAddr, 
          uint64_t currentInstOffset) {

            // Keep track of # of bytes written
            uint64_t newBytesWritten = 0;

            for (auto relocIdx = 0; relocIdx < pltTable->countRelocations(); 
              relocIdx++) {
                ElfRelocation* relocation = (ElfRelocation*)pltTable->
                  getRelocation(relocIdx);
                // Fix PLT stub for library functions already in binary
                if (relocation->hasPLTFunction()) {
                    Function* pltFunction = relocation->getPLTFunction();
                    EPAXAssert(IS_VALID_PTR(pltFunction), "PLT relocation "
                      "had no function");
                    // Rewrite plt function
                    DetailedInstruction* currInsn = pltFunction->getInstruction(0);
                    EPAXAssert(IS_VALID_PTR(currInsn), "Could not find insns "
                      "in plt function."); 
                    EPAXAssert(currInsn->isADRPInsn(), "Couldn't find an adrp "
                      "insn for plt function.");

                    std::vector<std::string> pltInsns;
                    std::vector<uint8_t> insnBytes;
                    pltInsns.clear();
                    generatePLTStub(pltInsns, currInsn->getMemoryAddress(), 
                      relocation->getAddress());
                    EPAXAssert(pltInsns.size() == 4, "plt stubs should be "
                      "made up of 4 instructions");

                    // Only replace first 3 insns
                    for (int idx = 0; idx < 3; idx++) {
                        // get the instruction to replace
                        currInsn = INVALID_PTR;
                        currInsn = pltFunction->getInstruction(idx);
                        EPAXAssert(IS_VALID_PTR(currInsn), "PLT function has "
                          "an instruction that is returning NULL. Something is "
                          "corrupted. Aborting.");

                        // Create the new insn and replace
                        insnBytes.clear();
                        (void) InstructionBase::assembleFromString(insnBytes,
                          pltInsns[idx], currInsn->getMemoryAddress());
                        currInsn->replaceInstruction(insnBytes);
                    }
                // add plt stub for functions not already in binary
                } else if (relocation->hasInstrumentationFunction()) {
                    InstrumentationFunction* instFunction = relocation->
                      getInstrumentationFunction();
                    EPAXAssert(IS_VALID_PTR(instFunction), "Could not find "
                      "instrumentation function.");
                    InstrumentationPoint* instPt = instFunction->
                      getInstrumentation();

                    uint64_t instAddress = currentInstAddr + newBytesWritten;
                    uint64_t instOffset = currentInstOffset + newBytesWritten;

                    // Set the file offset and start address for this
                    // instrumentation section
                    instPt->setStartAddr(instAddress);
                    instPt->setFileOffset(instOffset);
                    instFunction->setStubAddress(instAddress);
  
                    std::vector<std::string> pltInsns;
                    pltInsns.clear();
                    generatePLTStub(pltInsns, instAddress,
                      relocation->getAddress());
                    EPAXAssert(pltInsns.size() == 4, "plt stubs should be "
                      "made up of 4 instructions");

                    InstrumentationInstruction* currInsn;
                    // Create insns
                    for (int idx = 0; idx < pltInsns.size(); idx++) {
                        currInsn = InstrumentationInstruction::
                          createInstrumentationInstruction(pltInsns[idx],
                          instAddress, instPt);
                        instPt->addInstrumentationInsn(currInsn);  
                        newBytesWritten += currInsn->getNumBytes();
                        instAddress += currInsn->getNumBytes();
                    }
                } // write plt stub for relocation
            }

            // fix PLT stub
            SectionHeader* pltSectionHdr = getPLTSection();
            SectionHeader* gotSectionHdr = getGOTPLTSection();
            EPAXAssert(IS_VALID_PTR(pltStubFunction), "Could not find PLT stub "
              "function");
            uint32_t currInsnIndex = 0;
            DetailedInstruction* currInsn = pltStubFunction->getInstruction(0);
            EPAXAssert(IS_VALID_PTR(currInsn), "Could not find insns "
              "in plt function."); 
            while (!currInsn->isADRPInsn()) {
                currInsnIndex++;
                EPAXAssert(currInsnIndex < pltStubFunction->
                  countInstructions(),
                  "Disassembled plt function that does not have an adrp "
                  "insn...This is probably not correct.");
                currInsn = INVALID_PTR;
                currInsn = pltStubFunction->getInstruction(currInsnIndex);
                EPAXAssert(IS_VALID_PTR(currInsn), "PLT function has "
                  "an instruction that is returning NULL. Something is "
                  "corrupted. Aborting.");
            } 
            
            EPAXAssert(currInsn->isADRPInsn(), "Couldn't find an adrp "
              "insn for plt function.");

            std::vector<std::string> pltInsns;
            std::vector<uint8_t> insnBytes;
            pltInsns.clear();
            generatePLTStub(pltInsns, currInsn->getMemoryAddress(), 
              gotSectionHdr->getVirtAddr() + 16);
            EPAXAssert(pltInsns.size() == 4, "plt stubs should be "
              "made up of 4 instructions");

            // Only replace first 3 insns
            for (int idx = 0; idx < 3; idx++) {
                // get the instruction to replace
                currInsn = INVALID_PTR;
                currInsn = pltStubFunction->getInstruction(currInsnIndex + 
                  idx);
                EPAXAssert(IS_VALID_PTR(currInsn), "PLT function has "
                  "an instruction that is returning NULL. Something is "
                  "corrupted. Aborting.");

                // Create the new insn and replace
                insnBytes.clear();
                (void) InstructionBase::assembleFromString(insnBytes,
                  pltInsns[idx], currInsn->getMemoryAddress());
                currInsn->replaceInstruction(insnBytes);
            }

            return newBytesWritten;
        }

        // Generate a branch based off of the given instruction. If there 
        // is no instruction, generate an unconditional branch
        bool InstrumentedElfBinary::generateJump(DetailedInstruction*
          jumpFromInsn, std::vector<std::string>& insnStrs, uint64_t
          jumpFromAddr, uint64_t jumpToAddr, std::string regName) {
            EPAXAssert(insnStrs.empty(), "Generating jump but there are "
              "already strings in the instruction vector.");

            bool functionCall = false;
            bool conditionalBranch = false;
            bool unconditionalBranch = false;

            if (IS_VALID_PTR(jumpFromInsn)) {
                if (jumpFromInsn->isConditionalBranch())
                    conditionalBranch = true;
                else if (jumpFromInsn->isFunctionCall())
                    functionCall = true;
                else if (jumpFromInsn->isUnconditionalBranch())
                    unconditionalBranch = true;
                else
                    EPAXAssert(false, "Unable to determine instruction jump "
                      "type for insn " << HEX(jumpFromInsn->
                      getMemoryAddress()));
            // If no given instruction, generate regular unconditional branch
            } else
                unconditionalBranch = true;


            int64_t jumpMax = 0;
            std::string branchMnemonic;
            if (conditionalBranch) {
                jumpMax = 0x100000;     // 1 MB
            } else if (functionCall) {
                jumpMax = 0x8000000;    // 128 MB
                branchMnemonic = "blr ";
            } else if (unconditionalBranch) {
                jumpMax = 0x8000000;    // 128 MB
                branchMnemonic = "br ";
            } else {
                EPAXAssert(false, "Never set the jump type.");
            }

            int64_t jumpDistance = jumpToAddr - jumpFromAddr;
            std::stringstream stream;
            bool longJump = false;

            // If within jump max, do simple jump
            if (jumpDistance < jumpMax && jumpDistance > (-1 * jumpMax)) {
                stream.str("");
                if (unconditionalBranch)
                    stream << "B " << HEX(jumpToAddr);
                else
                    stream << jumpFromInsn->stringForAssembly(jumpFromAddr);
                insnStrs.push_back(stream.str());
            // Otherwise, branch to a register
            } else {
                EPAXAssert(!conditionalBranch, "branch mnemonic is not set "
                  "for conditional branches");
                longJump = true;
                uint32_t jumpPage = jumpToAddr - (jumpToAddr % 4096);
                uint32_t jumpOffset = jumpToAddr - jumpPage;

                // adrp x8, <jumpToAddr page>
                // add x8, x8, <offset>
                // b[l]r x8

                EPAXAssert(regName != "", "generateJump requires a register "
                  "to jump to");

                // adrp is PC relative offset
                int64_t pcOffset = jumpFromAddr >> 12;
                pcOffset = pcOffset << 12;
                pcOffset = jumpPage - pcOffset;

                stream.str("");
                stream << "adrp " << regName << ", " << HEX(pcOffset);
                insnStrs.push_back(stream.str());

                stream.str("");
                stream << "add " << regName << ", " << regName << ", #" << 
                  DEC(jumpOffset);
                insnStrs.push_back(stream.str());

                stream.str("");
                stream << branchMnemonic << regName;
                insnStrs.push_back(stream.str());
            }

            EPAXAssert(insnStrs.size() == 1 || insnStrs.size() == 3,
              "Generating jump produced the wrong number of instructions.");
            return longJump;
        }

        bool InstrumentedElfBinary::generateUnconditionalJump(
          std::vector<std::string>& insnStrs, uint64_t jumpFromAddr, 
          uint64_t jumpToAddr, std::string deadReg) {
            return generateJump(INVALID_PTR, insnStrs, jumpFromAddr, jumpToAddr,
              deadReg);
        }

        void InstrumentedElfBinary::generatePLTStub(std::vector<std::string>& 
          insnStrs, uint64_t startInstAddr, uint64_t GOTAddr) {

            EPAXAssert(insnStrs.empty(), "Generating PLT stub but there are "
              "already strings in the instruction vector.");

            std::stringstream stream;
            uint32_t GOTPage = GOTAddr - (GOTAddr % 4096);
            uint32_t GOTOffset = GOTAddr - GOTPage;

            // adrp x16, <GOTPage>
            // ldr  x17, [x16, #<GOTOffset>]
            // add  x16, x16, #<GOTOffset>
            // br   x17

            // adrp is PC relative offset
            int64_t pcOffset = startInstAddr >> 12;
            pcOffset = pcOffset << 12;
            pcOffset = GOTPage - pcOffset;

            stream.str("");
            stream << "adrp x16, " << HEX(pcOffset);
            insnStrs.push_back(stream.str());

            stream.str("");
            stream << "ldr x17, [x16, #" << DEC(GOTOffset) << "]";
            insnStrs.push_back(stream.str());

            stream.str("");
            stream << "add x16, x16, #" << DEC(GOTOffset);
            insnStrs.push_back(stream.str());

            stream.str("");
            stream << "br x17";
            insnStrs.push_back(stream.str());
        }

        void InstrumentedElfBinary::generateRegisterRestore(
          std::vector<std::string>& insnStrs) {
            EPAXAssert(insnStrs.empty(), "Generating register restore but "
              "there are already strings in the instruction vector.");

            // Restore the flags
            insnStrs.push_back("ldr x18, [sp], #16");
            insnStrs.push_back("msr NZCV, x18");

            // Restore saved vector registers
            // debugging note ldr q10, [sp], #16 loads the value found at sp
            // into q10 and then increment sp by #16
#ifdef ASSUME_NOT_SVE
            insnStrs.push_back("ldr q10, [sp], #16");
            insnStrs.push_back("ldr q9, [sp], #16");
            insnStrs.push_back("ldr q4, [sp], #16");
            insnStrs.push_back("ldr q3, [sp], #16");
            insnStrs.push_back("ldr q2, [sp], #16");
            insnStrs.push_back("ldr q1, [sp], #16");
            insnStrs.push_back("ldr q0, [sp], #16");
#else
// FIXME
//            // ldr z31, [sp]
//            insnStrs.push_back("0xff438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z30, [sp]
//            insnStrs.push_back("0xfe438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z29, [sp]
//            insnStrs.push_back("0xfd438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z28, [sp]
//            insnStrs.push_back("0xfc438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z27, [sp]
//            insnStrs.push_back("0xfb438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z26, [sp]
//            insnStrs.push_back("0xfa438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z25, [sp]
//            insnStrs.push_back("0xf9438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z24, [sp]
//            insnStrs.push_back("0xf8438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z23, [sp]
//            insnStrs.push_back("0xf7438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z22, [sp]
//            insnStrs.push_back("0xf6438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z21, [sp]
//            insnStrs.push_back("0xf5438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z20, [sp]
//            insnStrs.push_back("0xf4438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z19, [sp]
//            insnStrs.push_back("0xf3438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z18, [sp]
//            insnStrs.push_back("0xf2438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z17, [sp]
//            insnStrs.push_back("0xf1438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z16, [sp]
//            insnStrs.push_back("0xf0438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z15, [sp]
//            insnStrs.push_back("0xef438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z14, [sp]
//            insnStrs.push_back("0xee438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z13, [sp]
//            insnStrs.push_back("0xed438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z12, [sp]
//            insnStrs.push_back("0xec438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z11, [sp]
//            insnStrs.push_back("0xeb438085");
//            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z10, [sp]
            insnStrs.push_back("0xea438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z9, [sp]
            insnStrs.push_back("0xe9438085");
            insnStrs.push_back("add sp, sp, #0x100");
// FIXME
//            // ldr z8, [sp]
//            insnStrs.push_back("0xe8438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z7, [sp]
//            insnStrs.push_back("0xe7438085");
//            insnStrs.push_back("add sp, sp, #0x100");
//            // ldr z6, [sp]
//            insnStrs.push_back("0xe6438085");
//            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z5, [sp]
            insnStrs.push_back("0xe5438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z4, [sp]
            insnStrs.push_back("0xe4438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z3, [sp]
            insnStrs.push_back("0xe3438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z2, [sp]
            insnStrs.push_back("0xe2438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z1, [sp]
            insnStrs.push_back("0xe1438085");
            insnStrs.push_back("add sp, sp, #0x100");
            // ldr z0, [sp]
            insnStrs.push_back("0xe0438085");
            insnStrs.push_back("add sp, sp, #0x100");
#endif

            // Restore the x registers
            std::stringstream stream;
            insnStrs.push_back("ldr x30, [sp], #16");
            for (int32_t regNum = 28; regNum >= 0; regNum = regNum - 2) {
                stream.str("");
                stream << "ldp x" << regNum << ", x" << (regNum + 1)
                  << ", [sp], #16" << ENDL;
                insnStrs.push_back(stream.str());
            } 

#ifndef ASSUME_NOT_SVE
            // restore these last so we don't have to update restore from stack
            // as much
            // ldr p7, [sp]
            insnStrs.push_back("0xe7038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p6, [sp]
            insnStrs.push_back("0xe6038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p5, [sp]
            insnStrs.push_back("0xe5038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p4, [sp]
            insnStrs.push_back("0xe4038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p3, [sp]
            insnStrs.push_back("0xe3038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p2, [sp]
            insnStrs.push_back("0xe2038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p1, [sp]
            insnStrs.push_back("0xe1038085");
            insnStrs.push_back("add sp, sp, #0x20");
            // ldr p0, [sp]
            insnStrs.push_back("0xe0038085");
            insnStrs.push_back("add sp, sp, #0x20");
#endif // ASSUME_NOT_SVE

            // Reset the stack
            insnStrs.push_back("add sp, sp, #0x80");
        }

        void InstrumentedElfBinary::generateRegisterSave(
          std::vector<std::string>& insnStrs) {
            EPAXAssert(insnStrs.empty(), "Generating register restore but "
              "there are already strings in the instruction vector.");
            // ****************************************************
            // DANGER: RestoreFromStackCommand relies on these stack
            // calculations and would need to be updated if these 
            // ever change
            // ****************************************************

            // Save x0-x31 (x31 is SP)
            // Then save first 30 registers (x registers)
            // But, in case the compiler is using the stack, skip 
            // 128 bytes first (0x80)
            // Keystone had an error assembling this string with decimal 
            // (not always...just as a weird fluke)
            insnStrs.push_back("sub sp, sp, #0x80");

#ifndef ASSUME_NOT_SVE
            // to not have to modify restore from stack, we will be saving the
            // predicate registers first 
            // maximum size of predicate register is 32 bytes
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p0, [sp]
            insnStrs.push_back("0xe00380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p1, [sp]
            insnStrs.push_back("0xe10380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p2, [sp]
            insnStrs.push_back("0xe20380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p3, [sp]
            insnStrs.push_back("0xe30380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p4, [sp]
            insnStrs.push_back("0xe40380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p5, [sp]
            insnStrs.push_back("0xe50380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p6, [sp]
            insnStrs.push_back("0xe60380e5");
            insnStrs.push_back("sub sp, sp, #0x20");
            // str p7, [sp]
            insnStrs.push_back("0xe70380e5");
#endif // ASSUME_NOT_SVE
 
            // Save the x registers
            std::stringstream stream;
            // str x0, x1, [sp, #-16]!
            insnStrs.push_back("0xe007bfa9");
            // str x2, x3, [sp, #-16]!
            insnStrs.push_back("0xe20fbfa9");
            for (uint32_t regNum = 4; regNum < 18; regNum = regNum + 2) {
                stream.str("");
                stream << "stp x" << regNum << ", x" << (regNum + 1)
                  << ", [sp, #-16]!";
                insnStrs.push_back(stream.str());
            }
            // str x18, x19, [sp, #-16]!
            insnStrs.push_back("0xf24fbfa9");
            // str x20, x21, [sp, #-16]!
            insnStrs.push_back("0xf457bfa9");
            // str x22, x23, [sp, #-16]!
            insnStrs.push_back("0xf65fbfa9");
            for (uint32_t regNum = 24; regNum < 30; regNum = regNum + 2) {
                stream.str("");
                stream << "stp x" << regNum << ", x" << (regNum + 1)
                  << ", [sp, #-16]!";
                insnStrs.push_back(stream.str());
            }
            insnStrs.push_back("str x30, [sp,#-16]!");

            // Save some neon registers
#ifdef ASSUME_NOT_SVE
            insnStrs.push_back("str q0, [sp, #-16]!");
            insnStrs.push_back("str q1, [sp, #-16]!");
            insnStrs.push_back("str q2, [sp, #-16]!");
            insnStrs.push_back("str q3, [sp, #-16]!");
            insnStrs.push_back("str q4, [sp, #-16]!");
            insnStrs.push_back("str q9, [sp, #-16]!");
            insnStrs.push_back("str q10, [sp, #-16]!");
#else
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z0, [sp]
            insnStrs.push_back("0xe04380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z1, [sp]
            insnStrs.push_back("0xe14380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z2, [sp]
            insnStrs.push_back("0xe24380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z3, [sp]
            insnStrs.push_back("0xe34380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z4, [sp]
            insnStrs.push_back("0xe44380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z5, [sp]
            insnStrs.push_back("0xe54380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
// FIXME
//            // str z6, [sp]
//            insnStrs.push_back("0xe64380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z7, [sp]
//            insnStrs.push_back("0xe74380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z8, [sp]
//            insnStrs.push_back("0xe84380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
            // str z9, [sp]
            insnStrs.push_back("0xe94380e5");
            insnStrs.push_back("sub sp, sp, #0x100");
            // str z10, [sp]
            insnStrs.push_back("0xea4380e5");
// FIXME
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z11, [sp]
//            insnStrs.push_back("0xeb4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z12, [sp]
//            insnStrs.push_back("0xec4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z13, [sp]
//            insnStrs.push_back("0xed4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z14, [sp]
//            insnStrs.push_back("0xee4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z15, [sp]
//            insnStrs.push_back("0xef4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z16, [sp]
//            insnStrs.push_back("0xf04380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z17, [sp]
//            insnStrs.push_back("0xf14380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z18, [sp]
//            insnStrs.push_back("0xf24380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z19, [sp]
//            insnStrs.push_back("0xf34380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z20, [sp]
//            insnStrs.push_back("0xf44380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z21, [sp]
//            insnStrs.push_back("0xf54380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z22, [sp]
//            insnStrs.push_back("0xf64380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z23, [sp]
//            insnStrs.push_back("0xf74380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z24, [sp]
//            insnStrs.push_back("0xf84380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z25, [sp]
//            insnStrs.push_back("0xf94380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z26, [sp]
//            insnStrs.push_back("0xfa4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z27, [sp]
//            insnStrs.push_back("0xfb4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z28, [sp]
//            insnStrs.push_back("0xfc4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z29, [sp]
//            insnStrs.push_back("0xfd4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z30, [sp]
//            insnStrs.push_back("0xfe4380e5");
//            insnStrs.push_back("sub sp, sp, #0x100");
//            // str z31, [sp]
//            insnStrs.push_back("0xff4380e5");
#endif

            // Save NZCV register (negative, zero, carry, overflow)
            // to a register and then push to stack
            insnStrs.push_back("mrs x18, NZCV");
            insnStrs.push_back("str x18, [sp, #-16]!");
        }

        InstrumentationVariable* InstrumentedElfBinary::getGlobalVariable(
          std::string varName) {
            for (uint64_t idx = 0; idx < instrumentationVars->size(); idx++) {
                InstrumentationVariable* var = instrumentationVars->at(idx);
                EPAXAssert(IS_VALID_PTR(var), "Could not find "
                  "instrumentation variable.");
                if (var->isName(varName)) {
                    return var;
                }
            }
            return INVALID_PTR;
        }

        void InstrumentedElfBinary::getInitializationPoints(
          std::vector<InstrumentationPoint*>& initInstPts) {
            for (auto itr = instrumentationPoints->begin(); itr !=
              instrumentationPoints->end(); itr++) {
                if ((*itr)->isInitType())
                    initInstPts.push_back(*itr);
            }
        }

        uint64_t InstrumentedElfBinary::getInstrumentedDataStartAddress() {
            return instDataStartAddr;
        }

        uint64_t InstrumentedElfBinary::getInstrumentedDataStartOffset() {
            return instDataStartOffset;
        }

        uint64_t InstrumentedElfBinary::getInstrumentedTextStartAddress() {
            return instTextStartAddr;
        }

        uint64_t InstrumentedElfBinary::getInstrumentedTextStartOffset() {
            return instTextStartOffset;
        }

        std::string InstrumentedElfBinary::getRestoreJumpRegString(
          std::string reg) {
            std::stringstream stream;
            stream.str("");
            stream << "ldr " << reg << ", [sp],#128"; 
            return stream.str();
        }

        std::string InstrumentedElfBinary::getSaveJumpRegString(
          std::string reg) { 
            std::stringstream stream;
            stream.str("");
            stream << "str " << reg << ", [sp,#-128]!"; 
            return stream.str();
        }

        bool InstrumentedElfBinary::insnIsInstrumentable(DetailedInstruction* insn,
          InsnPosition pos) {
            if (!IS_VALID_PTR(insn))
                return false;
            #ifdef NO_RELOCATION
            if (insn->isReturn() && pos != InsnPosition_after)
                return false;
            if (insn->isCall() && pos != InsnPosition_after)
                return false;

            std::vector<DetailedInstruction*> nextInsns;
            // Branches can only be 1 MB apart...//TODO is there a better way to
            // handle this?
            if (insn->isCall()) {
                // Calls with links (those that will have an associated return
                // statement) are going to return back to the instrumentation. 
                // Therefore, the instrumentation will need to branch back to
                // the fallthrough instrumction
                // Conditional branches will either leave or go to the 
                // fallthrough instruction
                if (insn->hasFallthrough()) {
                    DetailedInstruction* FTInsn = insn->getFunction()->findInstruction(
                      insn->fallthroughTarget());
                    if (!IS_VALID_PTR(FTInsn)) {
                          return false;
                    }
                    nextInsns.push_back(FTInsn);
                }
            } else {
                nextInsns = insn->getFunction()->getNextInstructions(insn);
            }
            if (nextInsns.size() > 1)
                return false;
            if (nextInsns.size() == 0 && !insn->isReturn()) {
                return false;
            }
            #endif

            return true;
        }

        // Include bool for relocated functions since these get added to a
        // different data structure. Since this should *really* only be used
        // by ElfBinary, this is set as false by default.
        InstrumentationPoint* InstrumentedElfBinary::instrumentInstruction(
          DetailedInstruction* insn, InsnPosition pos, bool makeDynamic,
          uint64_t dynamicKey, bool isRelocatedFunction) {

            EPAXAssert(IS_VALID_PTR(insn), "Can't instrument a NULL "
              "instruction.");

            #ifdef NO_RELOCATION
            bool usingRelocation = false;
            #else
            bool usingRelocation = true;
            #endif
            // This should look exactly like insnIsInstrumentable but with
            // warnings
            if (!usingRelocation) {
                if (insn->isReturn() && pos != InsnPosition_after) {
                    EPAXWarn("    Instrumenting instruction @ "
                      << insn->getMemoryAddress() << " which is a return. "
                      "Instrumentation instructions must be executed before "
                      "the return...skipping it.");
                    return INVALID_PTR;
                }
                if (insn->isCall() && pos != InsnPosition_after) {
                    EPAXWarn("    Instrumenting instruction @ "
                      << insn->getMemoryAddress() << " which is a function "
                      "call. Instrumentation instructions must be executed "
                      "before the function call...skipping it.");
                    return INVALID_PTR;
                }
            }
            std::vector<DetailedInstruction*> nextInsns;
            if (!usingRelocation) {
            // Branches can only be 1 MB apart...//TODO is there a better way to
            // handle this?
                if (insn->isCall()) {
                    // Conditional branches will either leave or go to the
                    // fallthrough instruction
                    if (insn->hasFallthrough()) {
                        DetailedInstruction* FTInsn = insn->getFunction()->
                          findInstruction(insn->fallthroughTarget());
                        if (!IS_VALID_PTR(FTInsn)) {
                          EPAXOut("  Could not find fallthrough instruction for "
                            "the instrumented function call @ " <<
                            insn->getMemoryAddress() << "... skipping...");
                          return INVALID_PTR;
                        }
                        nextInsns.push_back(FTInsn);
                    }
                } else {
                    nextInsns = insn->getFunction()->getNextInstructions(insn);
                }
                if (nextInsns.size() > 1) {
                    return INVALID_PTR;
                }
                if (nextInsns.size() == 0 && !insn->isReturn()) {
                    EPAXOut("  Insn has 0 next insn and is not a return..."
                      "skipping...");
                    return INVALID_PTR;
                }
            }
 
            InstrumentationPoint* instPt;
            if (makeDynamic)
                instPt = new DynamicInstrumentationPoint(this, insn, pos,
                  dynamicKey);
            else
                instPt = new InstrumentationPoint(this, insn, pos);

            // Next set the instruction that the instrumentation point will
            // be going back to
            if (!usingRelocation) {
                if (nextInsns.size() == 0) {
                    // TODO: handle case where functions end...weirdly
                    EPAXAssert(insn->isReturn(), "Currently can't handle 0 "
                      "next instructions if original instruction isn't a "
                      "return.");
                    instPt->setTrampolineBackInsn(INVALID_PTR);
                } else {
                    instPt->setTrampolineBackInsn(nextInsns.front());
                }
            }

            if (isRelocatedFunction)
                addRelocatedFunction(instPt);
            else
                addInstrumentationPoint(instPt);

            return instPt;
        }

        bool InstrumentedElfBinary::isGlobalVariable(std::string varName) {
            for (uint64_t idx = 0; idx < instrumentationVars->size(); idx++) {
                InstrumentationVariable* var = instrumentationVars->at(idx);
                EPAXAssert(IS_VALID_PTR(var), "Could not find "
                  "instrumentation variable.");
                if (var->isName(varName)) {
                    return true; // Found this variable
                }
            }
            return false;
        }

        void InstrumentedElfBinary::setInstrumentedDataStartAddress(
          uint64_t addr) {
            instDataStartAddr = addr;
        }

        void InstrumentedElfBinary::setInstrumentedDataStartOffset(
          uint64_t o) {
            instDataStartOffset = o;
        }

        void InstrumentedElfBinary::setInstrumentedTextStartAddress(
          uint64_t addr) {
            instTextStartAddr = addr;
        }

        void InstrumentedElfBinary::setInstrumentedTextStartOffset(
          uint64_t o) {
            instTextStartOffset = o;
        }

        void InstrumentedElfBinary::emit(){
            // Emit ELF File Header starting at offset 0
            fileheader->emit();

            // Emit program header table
            // Instead of assert, should we verify ELF info before starting
            // emit?
            EPAXAssert(segments->size() == fileheader->getSegmentCount(), 
              "Number of program headers in EPAX is not consistent with header "
              "file information. Cannot emit file.");
            for (std::vector<ProgramHeader*>::const_iterator it = 
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                phdr->emit();
            }

            // Emit section header table
            EPAXAssert(sections->size() == fileheader->getSectionCount(), 
              "Number of section headers in EPAX is not consistent with header "
              "file information. Cannot emit file.");
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                shdr->emit();
            }

            // Emit original sections
            // (But only for sections that actually used to exist!)
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                // Find corresponding (original) section header
                SectionHeader* origHeader = INVALID_PTR;
                origHeader = original->getSection(shdr->getIndex());
                if (IS_VALID_PTR(origHeader)) {
                  shdr->emitOriginalSection(origHeader);
                } else {
                 // EPAXWarn << "Did not find a section at index " <<
                 //   shdr->getIndex() << ENDL;
                }
            }

            // Emit string tables
            for (std::vector<StringTable*>::const_iterator it = 
              strtabs->begin(); it != strtabs->end(); it++){
                StringTable* strTable = (StringTable*)(*it);
                strTable->emit();
            }

            // Emit relocation tables
            for (auto it = reltabs->begin(); it != reltabs->end(); it++){
                auto relTable = (*it);
                relTable->emit();
            }

            // Emit dynamics in dynamic table
            if (IS_VALID_PTR(dynamicTable)) {
                dynamicTable->emit();
            }

            // Emit symbols in symbol tables
            for (std::vector<SymbolTable*>::const_iterator it = 
              symtabs->begin(); it != symtabs->end(); it++){
                ElfSymbolTable* symTable = (ElfSymbolTable*)(*it);
                symTable->emit();
            }

            gotPLT->emit();

            // Emit hash tables
            for (auto it = hashTables.begin(); it != hashTables.end(); it++) {
                (*it)->emit();
            }

            // Emit symbol version table
            symbolVersionTable->emit();

            // Emit current functions.
            for (std::vector<Function*>::const_iterator it = 
              functions->begin(); it != functions->end(); it++){
                Function* f = (*it);
                f->emit();
            } 

            // Emit Instrumentation Variables
            for (std::vector<InstrumentationVariable*>::const_iterator it =
              instrumentationVars->begin();
              it != instrumentationVars->end(); it++) {
                InstrumentationVariable* instVar = (*it);
                instVar->emit();
            }

            // Emit Dynamic Data variables
            if (useDynamicInst) {
                for (std::vector<DynamicInstrumentationData*>::const_iterator
                  it = dynamicData->begin(); it != dynamicData->end(); it++) {
                    DynamicInstrumentationData* instVar = (*it);
                    instVar->emit();
                }
            }

            // Emit the PLT stubs
            for (std::vector<InstrumentationFunction*>::const_iterator it =
              instrumentationFunctions->begin();
              it != instrumentationFunctions->end(); it++) {
                InstrumentationFunction* instFunc = (*it);
                instFunc->emit();
            }
 
            pltStubFunction->emit();

            // Emit Relocated Functions
            // NOTE: Relocated functions MUST be emitted before instrumentation
            // points since inlined instrumentation points will overwrite nops
            // in the relocated functions. (Emitting instrumentation points 
            // first would overwrite the inlined instrumentation points with 
            // nops)
            for (std::vector<InstrumentationPoint*>::const_iterator it =
              relocatedFunctions->begin();
              it != relocatedFunctions->end(); it++) {
                InstrumentationPoint* instPt = (*it);
                instPt->emit();
            }

            // Emit Instrumentation Instructions
            for (std::vector<InstrumentationPoint*>::const_iterator it =
              instrumentationPoints->begin();
              it != instrumentationPoints->end(); it++) {
                InstrumentationPoint* instPt = (*it);
                instPt->emit();
            }
            
        }

        // Find the next address after the given address that fits the given
        // alignment. This function is equivalent to the PEBIL version.
        uint64_t InstrumentedElfBinary::getNextAlignedAddress(uint64_t address,
          uint64_t alignment) {
            if (alignment == 0 || alignment == 1) {
                return address;
            }
            else if (address == 0) {
                return address;
            }
            else if (alignment > address) {
                return alignment;
            }
            int32_t pow = -1;
            uint32_t tempAlign = alignment;
            uint32_t align_mask_or[32] = {
              0x00000001, 0x00000002, 0x00000004, 0x00000008,
              0x00000010, 0x00000020, 0x00000040, 0x00000080,
              0x00000100, 0x00000200, 0x00000400, 0x00000800,
              0x00001000, 0x00002000, 0x00004000, 0x00008000,
              0x00010000, 0x00020000, 0x00040000, 0x00080000,
              0x00100000, 0x00200000, 0x00400000, 0x00800000,
              0x01000000, 0x02000000, 0x04000000, 0x08000000,
              0x10000000, 0x20000000, 0x40000000, 0x80000000,
            };
            uint32_t align_mask_and[32] = {
              0xffffffff, 0xfffffffe, 0xfffffffc, 0xfffffff8,
              0xfffffff0, 0xffffffe0, 0xffffffc0, 0xffffff80,
              0xffffff00, 0xfffffe00, 0xfffffc00, 0xfffff800,
              0xfffff000, 0xffffe000, 0xffffc000, 0xffff8000,
              0xffff0000, 0xfffe0000, 0xfffc0000, 0xfff80000,
              0xfff00000, 0xffe00000, 0xffc00000, 0xff800000,
              0xff000000, 0xfe000000, 0xfc000000, 0xf8000000,
              0xf0000000, 0xe0000000, 0xc0000000, 0x80000000,
            };
            while (tempAlign > 0) {
                pow++;
                tempAlign = tempAlign >> 1;
            }
            uint64_t alignedAddr = address & align_mask_and[pow];
            if (alignedAddr < address) {
                alignedAddr = alignedAddr + align_mask_or[pow];
            } 
            return alignedAddr;
        }

        // ELF control structures, like program header tables and section
        // tables are written at the beginning of the (first) text segment
        // immediately before sections are written out. From experience,
        // the text segment does not begin at the very first byte, so we can
        // extend it towards the first byte without messing with the sections.
        // This function is similar to extendTextSection in PEBIL
        void InstrumentedElfBinary::extendTextSegment() {
            EPAXOut("Extending Text Segment");

            // Is there enough room for our changes?
            ProgramHeader* textSegment = getFirstTextSegment();
            EPAXAssert(IS_VALID_PTR(textSegment), "Could not find text segment."
              " Unable to extend text segment");
            EPAXAssert(textSegment->verify(), "Text segment could not be "
              "verified. Can't extend it.");

            #define AMOUNT_TO_EXTEND 0x100000
            // Given how much we want to extend the text segment by, check to
            // see if we have room to do so. If we don't, insert a wedge.
            // Pass the address that the next segment must start at to have
            // enough room to extend
            if (textSegment->getVaddr() <= AMOUNT_TO_EXTEND)
                wedge(AMOUNT_TO_EXTEND + 1);

            // Figure out the new address for our text segment
            uint64_t beginAddress = textSegment->getVaddr() - AMOUNT_TO_EXTEND;
            uint64_t newTextSegmentAddress = beginAddress;  
            newTextSegmentAddress = this->getNextAlignedAddress(beginAddress, 
              textSegment->getAlignment());
            // Save the old data to calculate offsets
            // extra header space will keep track of space we will reserve
            // for extra things, like segment headers. This will be necessary
            // to calculate the correct offsets and addresses before the first
            // text section
            uint64_t oldTextSegmentAddress = textSegment->getVaddr();
            EPAXAssert(oldTextSegmentAddress > newTextSegmentAddress, "Did not "
              "find an address to extend text segment to");
            uint64_t addressDifference = oldTextSegmentAddress - 
              newTextSegmentAddress;
            uint64_t oldTextSegmentSize = textSegment->getFSize();
            uint64_t oldTextSegmentOffset = textSegment->getFOffset();
            uint64_t offsetIncrement = oldTextSegmentAddress - 
              newTextSegmentAddress;
            uint64_t extraHeaderSpace = 0; 
            EPAXAssert(addressDifference > 0, "Something went wrong calculating"
              " the new address for the text segment");
            EPAXAssert(offsetIncrement > 0, "Something went wrong calculating "
              "the new offset for the text segment");

            // Start with the program header table. For now, we will assume
            // that it's at the top of the text segment (TODO check that 
            // this assumption is correct).
            // Since we emit the program headers by offset, we don't need to
            // change anything to move the table. It also looks like the
            // MemoryBase part of the ProgramHeader is never initialized?
            // TODO if it ever is, we may need to fix the addresses.
            
            // Recall that we are going to add another program header entry.
            // Let's make room for it now. To do this, we need to increase the
            // size of the PHDR segment by the size of a Program Header
            // The PHDR segment should be the first one, unless this is a
            // shared library. Then it may not have a PHDR segment.
            ProgramHeader* phdrSegment = segments->front();
            if (phdrSegment->isPHDRSegment()) {
                phdrSegment->setFSize(phdrSegment->getFSize() +
                  fileheader->getPhdrSize());
                phdrSegment->setMSize(phdrSegment->getMSize() +
                  fileheader->getPhdrSize());
            } else {
                EPAXAssert(isSharedObject(), "We should have found a PHDR "
                  "segment if this is not a shared object");
            }
            extraHeaderSpace += fileheader->getPhdrSize();

            // Next, we need to fix the segments. We are not moving sections
            // so the only segment that changes its address is the text
            // segment. Let's give it a new address:
            EPAXAssert(textSegment->getVaddr() == textSegment->getPaddr(),
              "Current code assumes that virtual addresses and physical "
              "addresses are the same.");
            textSegment->setVaddr(newTextSegmentAddress); 
            textSegment->setPaddr(newTextSegmentAddress); 

            // We also need to reset the text segment's size
            textSegment->setFSize(textSegment->getFSize() + offsetIncrement);
            textSegment->setMSize(textSegment->getMSize() + offsetIncrement);

            // It's unsure if the segment offsets will ever be used, but
            // let's keep the metadata consistent anyway.
            // For segments that occur withing the text segment (e.g. the
            // INTERP segment), we are going to move these with the text
            // segment. This is because certain sections (e.g interp and 
            // note.ABI-tag) must be in the first page of the text segment
            // and it will just be easier to move all control sections
            // together. Specifically, we will move all sections that occur
            // before the first text section
            SectionHeader* textSection = getFirstTextSection(); 
            EPAXAssert(IS_VALID_PTR(textSection), "Could not find the first "
              "text section");
            EPAXAssert(textSection->verify(), "Text section could not be "
              "verified.");
            // Save the old data ??
            uint64_t oldTextSectionOffset = textSection->getFOffset();

            for (std::vector<ProgramHeader*>::const_iterator it = 
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                // If the vaddr occurs before our new address, then we don't
                // need to modify this segment (this includes our text 
                // segment so it should not be modified)
                if (phdr->getVaddr() <= newTextSegmentAddress) {
                    continue;
                }
                EPAXAssert(phdr != textSegment, "The text segment should have "
                  "been set to the newTextSegmentAddress");
                EPAXAssert(phdr->getVaddr() > oldTextSegmentAddress, 
                  "We assume that "
                  "there aren't any segments that occur before the text "
                  "segment and after the new address. If there are, we will "
                  "need to move these segments. Index = " << phdr->getIndex()); 

                // If the phdr offset occurs before the text section's offset,
                // then that segment is "moving."
                // If it's the PHDR segment, then the offset will stay the same
                // but the address will change.
                // If it isn't the PHDR segment but a segment that still comes 
                // before the first text section, then we need to update the 
                // offset to account for the extra header space, and update the
                // address as well.
                // If the address comes after the first section, then the 
                // segment does not move, so we only update the offset
                if (phdr->getFOffset() < oldTextSectionOffset) {
                    if (phdr->isPHDRSegment()) {
                        phdr->setVaddr(phdr->getVaddr() - addressDifference);
                        phdr->setPaddr(phdr->getPaddr() - addressDifference);
                    } else {
                        phdr->setVaddr(phdr->getVaddr() - addressDifference 
                          + extraHeaderSpace);
                        phdr->setPaddr(phdr->getPaddr() - addressDifference
                          + extraHeaderSpace);
                        phdr->setFOffset(phdr->getFOffset() + extraHeaderSpace);
                    }
                } else {
                    phdr->setFOffset(phdr->getFOffset() + offsetIncrement);
                }
            }

            // Move the Section Header table:
            // We are going to move it to the space between the last
            // section to move up and the first text section
            SectionHeader* lastMovedSection = 
              sections->at(textSection->getIndex() - 1);
            uint64_t sectionTableStart = lastMovedSection->getFOffset() + 
              lastMovedSection->getSize() + extraHeaderSpace;
            sectionTableStart = this->getNextAlignedAddress(sectionTableStart, 
              lastMovedSection->getAlignment());
            fileheader->setSecTableOffset(sectionTableStart);


            // Next we update the section offsets, both in the section 
            // header table and its FileBase offset (so EPAX can write emit
            // the section appropriately). Remember that we are moving up 
            // control structures because some sections are required to be in
            // the first page of the text segment (see above). 
            // We are going to assume that no section comes before the 
            // program header table. // TODO check this assumtion
            // Thus, any section that occurs before the first text section
            // will need to have the offsets changed to account for extra
            // header space, and the address changed to acocunt for the new
            // offset.
            // If it occurs after the first text section, then the address
            // will stay the same, but we need to change the offset to reflect
            // the address.
            for (std::vector<SectionHeader*>::const_iterator it = 
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);

                // We moved the section header table so we need to reset the 
                // offsets. The first will start at sectionTableStart
                shdr->setFileOffset(sectionTableStart);
                sectionTableStart += fileheader->getShdrSize();

                // If the section offset is zero, then we won't change it
                if (shdr->getFOffset() == 0) {
                    continue;
                }
                // If the section offset comes before the text segment's 
                // offset, then we don't need to move it (but it probably
                // shouldn't come before it)
                if (shdr->getFOffset() <= oldTextSegmentOffset) {
                    continue;
                }
                // If the section offset comes before the first text section's
                // offset, then we don't change the offset, we change the
                // address
                if (shdr->getFOffset() < oldTextSectionOffset) {
                    shdr->setFOffset(shdr->getFOffset() + extraHeaderSpace);
                    shdr->setVirtAddr(shdr->getVirtAddr() - addressDifference
                      + extraHeaderSpace);
                } else {
                    shdr->setFOffset(shdr->getFOffset() + offsetIncrement);
                }
            }

            // Modify the offsets for any changed string tables
            for (auto it = strtabs->begin(); it != strtabs->end(); it++) {
                StringTable* strTable = (StringTable*)(*it);
                SectionHeader* shdr = sections->at(strTable->getIndex());
                strTable->setFileOffset(shdr->getFOffset());
            }

            // Modify the offsets for any changed hash table
            for (auto it = hashTables.begin(); it != hashTables.end(); it++) {
                ElfHashTable* hashTable = (*it);
                SectionHeader* hashHdr = sections->at(hashTable->getIndex());
                hashTable->setFileOffset(hashHdr->getFOffset());
            }

            // Modify the offsets for any changed symbol version table
            SectionHeader* verSymHdr = sections->at(symbolVersionTable->
              getIndex());
            symbolVersionTable->setFileOffset(verSymHdr->getFOffset());

            // Update moved relocations
            for (auto it = reltabs->begin(); it != reltabs->end(); it++) {
                ElfRelocationTable* relTable = (ElfRelocationTable*) (*it);
                SectionHeader* shdr = sections->at(relTable->getIndex());
                relTable->moveRelocationsToFileOffset(shdr->getFOffset());
            }

            // For consistency (and debugging purposes) we will update the
            // symbols for the sections that moved, since they currently
            // refer to the old address
            // NOTE: If the symbol table is NOT a moved section, then its 
            // symbols offsets need to be updated so that they write to the 
            // correct offset when emitted
            for (std::vector<SymbolTable*>::const_iterator it =
              symtabs->begin(); it != symtabs->end(); it++) {
                ElfSymbolTable* symTab = (ElfSymbolTable*)(*it);
                EPAXAssert(IS_VALID_PTR(symTab), "Could not find SymbolTable.");
                // update the offsets if the section was not moved
                // if it was moved, then we need to account for extra header
                // space
                bool updateOffsets = (symTab->getIndex() >=
                  textSection->getIndex());
                for (uint32_t symIdx = 0; symIdx < symTab->countSymbols();
                  symIdx++) {
                    ElfSymbol* sym = (ElfSymbol*)symTab->getSymbol(symIdx);
                    EPAXAssert(IS_VALID_PTR(sym), "Could not find symbol.");
                    if (sym->isSection() && (sym->getValue())) {
                        if (sym->getValue() < textSection->getVirtAddr()) {
                            sym->setValue(sym->getValue() - addressDifference
                              + extraHeaderSpace);                         
                        }
                    }
                    if (updateOffsets) {
                        sym->setFileOffset(sym->getFileOffset() + 
                          offsetIncrement);
                    } else {
                        sym->setFileOffset(sym->getFileOffset() + 
                          extraHeaderSpace);
                    }
                }
            }

            EPAXAssert(IS_VALID_PTR(dynamicTable), "Current text segment "
              "extension assumes that there is a dynamic table, which means "
              "the dynamic table must be updated. If there is no dynamic "                    "section, then implementation could change.");

            // Sections (like the symbol table) probably moved. The dynamic
            // table has links to some sections, and needs to be updated
            // NOTE: Since the dynamic table IS NOT one of the sections that
            // gets moved up, the dynamic table entries file offsets must be
            // updated so that the entries can write to the correct place when
            // we emit the binary
            for (uint32_t dynIdx = 0; dynIdx < dynamicTable->countDynamics();
              dynIdx++) {
                ElfDynamic* dyn = (ElfDynamic*)dynamicTable->getDynamic(dynIdx);
                EPAXAssert(IS_VALID_PTR(dyn), "Could not find dynamic table "
                  "entry.");
                if (dyn->isGNUHash() ||
                    dyn->isHash() ||
                    dyn->isJmpRel() ||
                    dyn->isRel() ||
                    dyn->isRela() ||
                    dyn->isStrTab() ||
                    dyn->isSymTab() ||
                    dyn->isVerNeed() ||
                    dyn->isVerSym()) {
                    EPAXAssert(dyn->getAddrValue() < textSection->getVirtAddr(),
                      "Current text segment extension assumes that the above "
                      "entries in the dynamic section table will always be "
                      "before the first text section. If they aren't, a "
                      "change in implementation will be required.");

                    dyn->setAddrValue(dyn->getAddrValue() - addressDifference
                      + extraHeaderSpace);
                }
                dyn->setFileOffset(dyn->getFileOffset() + offsetIncrement);
            }

            // Lastly (?), functions are emitted by file offset. These will be
            // in text sections, which do not move. Thus, their offsets need to
            // be reset. We don't need to account for the extra space since 
            // they are located after the first text section
            for (std::vector<Function*>::const_iterator it = 
              functions->begin(); it != functions->end(); it++){
                Function* f = (*it);
                f->setFileOffset(f->getFileOffset() + offsetIncrement);
            }
            pltStubFunction->setFileOffset(pltStubFunction->getFileOffset() +
              offsetIncrement);

        }

        // In order to add instrumentation code, we need a place to put it.
        // This function creates a new segment and adds a text section to it.
        // Additionally, we move the dynamic section and global offset table 
        // to the bottom of the file so that they can be extended.
        // The code here is similar to that found in PEBIL's 
        // ElfFileInst::buildInstrumentationSections()
        void InstrumentedElfBinary::makeRoomForInstrumentation() {
            EPAXOut("Making room for instrumentation");

            // In order to add a new segment, we need to have room for the
            // new Program and Section headers. When looking at an ELF file,
            // it seems like the first segment is always the text segment.
            extendTextSegment();

            // First add a text/data segment
            // I think it can be added after the last SECTION
            // Segments are not actually printed to binary, sections are.
            // Thus, before creating a new segment/section, we must know
            // where the last section is.
            SectionHeader* lastSection = sections->back(); 
            // Find a text segment to copy info from
            ProgramHeader* firstTextSegment = getFirstTextSegment();
            EPAXAssert(IS_VALID_PTR(firstTextSegment), "Could not find a"
              " text segment.");
  
            // Figure out address to start new segment. To do this, we need 
            // to know where the last address that a section will end at. 
            // This is not necessesarily the last Section's addr + its size.
            uint64_t lastAddress = 0;
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                // Find where current section ends
                uint64_t lastShdrAddr = shdr->getVirtAddr() + shdr->getSize();
                if (lastAddress < lastShdrAddr) {
                    lastAddress = lastShdrAddr;
                }
            }
            EPAXAssert(lastAddress > 0, "Could not find end of binary.");
  
            uint64_t newSegmentOffset = lastSection->getFOffset() + 
              lastSection->getSize();
            uint64_t newSegmentAddress = lastAddress;
            newSegmentOffset = this->getNextAlignedAddress(newSegmentOffset, 
              firstTextSegment->getAlignment());
            newSegmentAddress = this->getNextAlignedAddress(newSegmentAddress, 
              firstTextSegment->getAlignment());
  
            EPAXAssert(newSegmentAddress % firstTextSegment->getAlignment() ==
              newSegmentOffset % firstTextSegment->getAlignment(), "computed "
              "address (" << newSegmentAddress << ") and offset (" <<
              newSegmentOffset << ") for new instrumentation segment are not "
              "congruent with alignment.");

            // To create the new segment, we need a new ProgramHeader with all
            // the information for this segment. Creating a new ProgramHeader
            // will automatically fill out the program header entry. Since 
            // this has nothing to read from, we instead make a copy from the
            // firstTextSegment, which has already been found.
            ProgramHeader* lastSegment = segments->back();
            uint32_t newIndex = lastSegment->getIndex() + 1;
            // Create empty program header
            ProgramHeader* newSegment = segments->back();
            if (is32Bit()){
                newSegment = new ProgramHeader32(this, 
                  firstTextSegment->getFileOffset(), 
                  firstTextSegment->getFileSize(), newIndex);
            } else {
                newSegment = new ProgramHeader64(this, 
                  firstTextSegment->getFileOffset(), 
                  firstTextSegment->getFileSize(), newIndex);
            }
            setInstrumentationSegment(newSegment);
    
            // Reset values to represent new segment
            uint64_t newOffset = lastSegment->getFileOffset() + 
              lastSegment->getFileSize();
            newSegment->setFileOffset(newOffset);
            newSegment->setFOffset(newSegmentOffset);
            newSegment->setVaddr(newSegmentAddress);
            newSegment->setPaddr(newSegmentAddress);
            // We will store data here, so make it writable too
            newSegment->setWrite();

            // Put this new segment before the dynamic segment
            ProgramHeader* dynamicSegment = getDynamicSegment();
            auto segmentItr = segments->begin() + dynamicSegment->getIndex();
            segmentItr = segments->insert(segmentItr, newSegment);
            newSegment->setIndex(dynamicSegment->getIndex());
            newSegment->setFileOffset(dynamicSegment->getFileOffset());
            ProgramHeader* previousSegment = newSegment;
            for (auto itr = segmentItr + 1; itr != segments->end(); itr++) {
                (*itr)->setIndex(previousSegment->getIndex() + 1);
                (*itr)->setFileOffset(previousSegment->getFileOffset() + 
                  previousSegment->getFileSize());
                previousSegment = (*itr);
            }

            // We have added a program header so now other structures must be 
            // updated to accomodate this. First, we must increase the number
            // of segments the file header thinks there are
            fileheader->incrementSegmentCount();

            // The first section in our new segment is the dynamic section
            // We will move it down, and to make our lives a little easier, 
            // we will replace it with a placeholder section. The easiest 
            // way to do that is to make a copy of a data section
            SectionHeader* origDataSection = original->getDataSection();
            SectionHeader* dynamicSection = getDynamicSection();
            auto oldDynamicAddress = dynamicSection->getVirtAddr();
            auto oldDynamicOffset = dynamicSection->getFOffset();
            auto oldDynamicSize = dynamicSection->getSize();
            auto oldDynamicAlignment = dynamicSection->getAlignment();
            // Increase size of dynamic section as needed
            uint64_t extraSectionSize = instrumentationLibraries->size() * 
              dynamicTable->getSizeOfDynamic();

            lastSection = sections->back();
            newIndex = lastSection->getIndex() + 1;
            SectionHeader* newSection = INVALID_PTR;
            // Create empty section header for placeholder section
            if (is32Bit()){
                newSection = new SectionHeader32(this, origDataSection->
                  getFileOffset(), fileheader->getShdrSize(), newIndex);
            } else {
                newSection = new SectionHeader64(this, origDataSection->
                  getFileOffset(), fileheader->getShdrSize(), newIndex);
            }
            sections->push_back(newSection);

            // Set metadata for the placeholder section
            // Hack for now - just set alignment to old dynamic alignment
            newSection->setAlignment(oldDynamicAlignment);
            newSection->setVirtAddr(oldDynamicAddress);
            newSection->setFOffset(oldDynamicOffset);
            // If the placeholder section is bigger than the dynamic section
            // reset the size so that it doesn't overwrite anything below it
            if (newSection->getSize() > oldDynamicSize)
                newSection->setSize(oldDynamicSize);

            // Switch the dynamic section and our placeholder section
            SectionHeader* newDataSection = sections->back();
            auto dynamicIndex = dynamicSection->getIndex();
            auto dataIndex = newDataSection->getIndex();
            auto sectionsItr = sections->begin() + dynamicIndex;
            sections->erase(sectionsItr);
            (void)sections->insert(sectionsItr, newDataSection);
            newDataSection->setIndex(dynamicIndex);

            sectionsItr = sections->begin() + dataIndex;
            sections->erase(sectionsItr);
            (void)sections->insert(sectionsItr, dynamicSection);
            dynamicSection->setIndex(dataIndex);

            newOffset = lastSection->getFileOffset() + 
              lastSection->getFileSize();
            dynamicSection->setFileOffset(newOffset);
            dynamicSection->setFOffset(newSegmentOffset);
            dynamicSection->setVirtAddr(newSegmentAddress);
            dynamicSection->setSize(dynamicSection->getSize() + 
              extraSectionSize);
            fileheader->incrementSectionCount();

            for (auto it = symtabs->begin(); it != symtabs->end(); it++) {
                SymbolTable* symTable = (*it);
                for (auto symIdx = 0; symIdx < symTable->countSymbols();
                  symIdx++) {
                    ElfSymbol* symbol = (ElfSymbol*)symTable->getSymbol(symIdx);
                    if (symbol->getValue() == oldDynamicAddress)
                        symbol->setValue(dynamicSection->getVirtAddr());
                }
            }

            // Move dynamic segment and reset metadata
            dynamicSegment = getDynamicSegment();
            EPAXAssert(IS_VALID_PTR(dynamicSegment), "Could not find the "
              "dynamic segment.");
            dynamicSegment->setVaddr(dynamicSection->getVirtAddr());
            dynamicSegment->setPaddr(dynamicSection->getVirtAddr());
            dynamicSegment->setFOffset(dynamicSection->getFOffset());
            dynamicSegment->setFSize(dynamicSection->getSize());
            dynamicSegment->setMSize(dynamicSection->getSize());

            // Move dynamicTable
            dynamicTable->setFileOffset(dynamicSection->getFOffset());
            dynamicTable->setMemoryAddress(dynamicSection->getVirtAddr());
            dynamicTable->moveDynamicsToFileOffset(dynamicSection->
              getFOffset());


            // Now move the global offset table (the .got.plt section)
            // Like with the dynamic section, we will replace it with a 
            // placeholder section (another data section)
            origDataSection = original->getDataSection();
            SectionHeader* gotSection = getGOTPLTSection();
            auto oldGOTAddress = gotSection->getVirtAddr();
            auto oldGOTOffset = gotSection->getFOffset();
            auto oldGOTSize = gotSection->getSize();
            auto oldGOTAlignment = gotSection->getAlignment();
            extraSectionSize = instrumentationLibraries->size() * gotPLT->
              getSizeOfEntry();

            lastSection = sections->back();
            newIndex = lastSection->getIndex() + 1;
            newSection = INVALID_PTR;
            // Create empty section header for placeholder section
            if (is32Bit()){
                newSection = new SectionHeader32(this, origDataSection->
                  getFileOffset(), fileheader->getShdrSize(), newIndex);
            } else {
                newSection = new SectionHeader64(this, origDataSection->
                  getFileOffset(), fileheader->getShdrSize(), newIndex);
            }
            sections->push_back(newSection);

            // Set metadata for the placeholder section
            newSection->setAlignment(oldGOTAlignment);
            newSection->setVirtAddr(oldGOTAddress);
            newSection->setFOffset(oldGOTOffset);
            if (newSection->getSize() > oldGOTSize)
                newSection->setSize(oldGOTSize);

            // Switch the sections
            newDataSection = sections->back();
            auto gotIndex = gotSection->getIndex();
            dataIndex = newDataSection->getIndex();
            sectionsItr = sections->begin() + gotIndex;
            sections->erase(sectionsItr);
            (void)sections->insert(sectionsItr, newDataSection);
            newDataSection->setIndex(gotIndex);

            sectionsItr = sections->begin() + dataIndex;
            sections->erase(sectionsItr);
            (void)sections->insert(sectionsItr, gotSection);
            gotSection->setIndex(dataIndex);

            uint64_t newSectionOffset = lastSection->getFOffset() + 
              lastSection->getSize();
            uint64_t newSectionAddress = lastSection->getVirtAddr() + 
              lastSection->getSize();
            newSectionOffset = this->getNextAlignedAddress(newSectionOffset, 
              firstTextSegment->getAlignment());
            newSectionAddress = this->getNextAlignedAddress(newSectionAddress, 
              firstTextSegment->getAlignment());

            newOffset = lastSection->getFileOffset() + 
              lastSection->getFileSize();
            gotSection->setFileOffset(newOffset);
            gotSection->setFOffset(newSectionOffset);
            gotSection->setVirtAddr(newSectionAddress);
            gotSection->setSize(gotSection->getSize() + 
              extraSectionSize);
            fileheader->incrementSectionCount();

            for (auto it = symtabs->begin(); it != symtabs->end(); it++) {
                SymbolTable* symTable = (*it);
                for (auto symIdx = 0; symIdx < symTable->countSymbols();
                  symIdx++) {
                    ElfSymbol* symbol = (ElfSymbol*)symTable->getSymbol(symIdx);
                    if (symbol->getValue() == oldGOTAddress)
                        symbol->setValue(gotSection->getVirtAddr());
                }
            }

            // Move got
            gotPLT->setFileOffset(gotSection->getFOffset());
            gotPLT->setMemoryAddress(gotSection->getVirtAddr());
            gotPLT->moveEntriesToFileOffset(gotSection->getFOffset());
            gotPLT->moveEntriesToAddress(gotSection->getVirtAddr());

            // Move GOT in dynamic table
            dynamicTable->moveGOTToAddress(gotSection->getVirtAddr());

            // The second stage is to add a text section. This will be added
            // where the new text/data segment went.
            // To create the new section, we need a new SectionHeader with all
            // the information for this section. Creating a new SectionHeader
            // will automatically fill out the section header entry. Since 
            // this has nothing to read from, we instead make a copy from the
            // first text section. But, the sections have moved (from the 
            // extendTextSegment function), so we need to use the original's
            // first text section
            SectionHeader* firstTextSection = original->getFirstTextSection();
            lastSection = sections->back();
            newIndex = lastSection->getIndex() + 1;
            // Create empty section header
            if (is32Bit()){
                sections->push_back(new SectionHeader32(this, 
                  firstTextSection->getFileOffset(), 
                  fileheader->getShdrSize(), newIndex));
            } else {
                sections->push_back(new SectionHeader64(this, 
                  firstTextSection->getFileOffset(), 
                  fileheader->getShdrSize(), newIndex));
            }
    
            // Reset values to represent new section
            newSectionOffset = lastSection->getFOffset() + 
              lastSection->getSize();
            newSectionAddress = lastSection->getVirtAddr() + 
              lastSection->getSize();
            newSectionOffset = this->getNextAlignedAddress(newSectionOffset, 
              firstTextSegment->getAlignment());
            newSectionAddress = this->getNextAlignedAddress(newSectionAddress, 
              firstTextSegment->getAlignment());
            newSection = sections->back();
            newOffset = lastSection->getFileOffset() + 
              lastSection->getFileSize();
            newSection->setFileOffset(newOffset);
            newSection->setFOffset(newSectionOffset);
            newSection->setVirtAddr(newSectionAddress);
            // TODO: May want to make section writable

            // We have added a section header so now other structures must be 
            // updated to accomodate this. First, we must increase the number
            // of segments the file header thinks there are
            fileheader->incrementSectionCount();
            
        }

        // It might be easier to create multiple instrumentation points for
        // the same location. Since we cannot actually instrument the same 
        // point twice, we will merge the information for the duplicate
        // points. We will keep the order defined by the user. So if a nop
        // point is declared, and then it's followed by a counter, it would
        // look like:
        //        save registers
        //        nop
        //        increment counter
        //        restore registers
        //  With code relocation and inlined snippets, we will keep snippets
        //  as separate instrumentation points.
        //  With dynamic instrumentation points, these need to be kept separate
        //  from regular non-dynamic instrumentation points. Dynamic points
        //  with the same dynamic key can be merged.
        void InstrumentedElfBinary::mergeSameInstrumentationPoints() {

            // Use stable_sort to preserve order defined by user
            std::stable_sort(instrumentationPoints->begin(), 
              instrumentationPoints->end(), compareMemoryType);

            std::vector<InstrumentationPoint*> pointsToKeep;
            std::vector<InstrumentationPoint*> pointsToDelete;

            // Note: We are going to inititialize the dynamicData vector
            //       here. For every dynamic instrumentation point that we keep,
            //       we add its associated dynamic data to the dynamicData
            //       vector. We do this here rather than when the data was
            //       initialized so that we don't have to "merge" the data too
            //
            // This should be sorted by address, then by type, then by key
            for (uint64_t idx = 0; idx < instrumentationPoints->size(); ) {
                InstrumentationPoint* pointToKeep = instrumentationPoints->
                  at(idx);
                DynamicInstrumentationPoint* keepDynamicPt = INVALID_PTR;
                pointsToKeep.push_back(pointToKeep);
                uint64_t currentAddress = pointToKeep->getMemoryAddress();
                uint64_t currentKey = 0;
                bool isDynamic = pointToKeep->isDynamic();
                if (isDynamic) {
                    keepDynamicPt = (DynamicInstrumentationPoint*)pointToKeep;
                    dynamicData->push_back(keepDynamicPt->getDynamicData());
                    currentKey = keepDynamicPt->getDynamicKey();
                }
                // Cannot merge inlined instrumentation points safely
                if (pointToKeep->isInlined()) {
                    idx++;
                    continue;
                }
                auto nIdx = idx + 1;
                // Merge all instrumentation points of the same address, type,
                // and key (if applicable)
                while (nIdx < instrumentationPoints->size()) {
                    if (nIdx >= instrumentationPoints->size())
                        break;

                    InstrumentationPoint* nextPoint = instrumentationPoints->
                      at(nIdx);
                    EPAXAssert(IS_VALID_PTR(nextPoint), "Trying to merge "
                      "instrumentation points, but ran into one that doesn't "
                      "seem to exist");

                    // If the next point isn't the same address, we are
                    // done merging for the current point
                    if (nextPoint->getMemoryAddress() != currentAddress) {
                        break;
                    }

                    // Next type, then done merging
                    if (!pointToKeep->isSameType(*nextPoint))
                        break;

                    // If the next point isn't the same key, we are done
                    // merging for the current point
                    if (isDynamic) {
                        if (((DynamicInstrumentationPoint*)nextPoint)->
                          getDynamicKey() != currentKey)
                        break;
                    }

                    // Mergable
                    // If we are still in the loop, then we need to merge
                    // the next point into the point we are keeping.
                    pointToKeep->addCommandsToBack(nextPoint->
                      getCommands());
                    // TODO If nextPoint gets deleted then so will its commands?
                    pointsToDelete.push_back(nextPoint);
                    DetailedInstruction* currTramp = pointToKeep->
                      getTrampolineBackInsn();
                    DetailedInstruction* nextTramp = nextPoint->
                      getTrampolineBackInsn();
                    EPAXAssert(currTramp == nextTramp, "Merged "
                      "instrumentation points that had two different "
                      "trampoline back insns. ABORT.");

                    nIdx++;
                } // while there are still instrumentation points
                idx = nIdx;
            } // for each instrumentation point

            // Re initialize the instrumentation points with the merged
            // instrumentation points
            instrumentationPoints->clear();
            instrumentationPoints->insert(instrumentationPoints->begin(), 
              pointsToKeep.begin(), pointsToKeep.end());

            // Resort since the instrumentation points are not necessarily
            // sorted anymore
            std::stable_sort(instrumentationPoints->begin(), 
              instrumentationPoints->end(), compareMemoryType);

            // Delete the points we don't need anymore
            for (auto itr = pointsToDelete.begin(); itr !=
              pointsToDelete.end(); itr++) {
                (*itr)->clear();
                delete (*itr);
            }
        }

        void InstrumentedElfBinary::regenerateLinkedInstructions() {
            // Go through each link and reset/regenerate instructions
            for (auto fit = functions->begin(); fit != functions->end(); 
              fit++) {
                Function* f = (*fit);
                for (uint64_t lidx = 0; lidx < f->countLinks(); lidx++) {
                    Link* l = f->getLink(lidx);

                    // If the child moved, then use that as the target 
                    // instruction. Otherwise, use the original child
                    InstructionBase* targetInsn = l->getLinkInstruction();
                    if (l->hasRelocatedInstruction())
                        targetInsn = l->getRelocatedInstruction();
                    EPAXAssert(IS_VALID_PTR(targetInsn), "Could not find "
                      "a target instruction for link.");

                    // The parent is supposed to be set by this point,
                    // whether the parent insn was relocated or not
                    InstructionBase* linkingInsn = l->getParentInstruction();
                    EPAXAssert(IS_VALID_PTR(linkingInsn), "Could not find "
                      "parent insn.");

                    // Save the old target in case we run into a problem and 
                    // have to reset it
                    EPAXAssert(linkingInsn->isDetailed(), "Need a detailed "
                      "insn here. Maybe we should set branch information in "
                      "base.");
                    int64_t oldTarget = linkingInsn->getBranchTarget();

                    // Set the new target and relocate the jump
                    linkingInsn->setBranchTarget(
                      targetInsn->getMemoryAddress());
                    std::vector<std::string> jumpInsns;
                    jumpInsns.clear();
                    relocateJump(linkingInsn->getDetailedInstruction(),
                      jumpInsns, linkingInsn->getMemoryAddress(),
                      targetInsn->getMemoryAddress());

                    // If the parent instruction was not relocated, there 
                    // may not be enough room to insert the jump. For now,
                    // assume that we are only replacing single-insn jumps
                    // TODO: recognize multi-insn jumps
                    std::vector<uint8_t> insnBytes;
                    InstrumentationPoint* entryInstPt = linkingInsn->
                      getInstrumentationPoint();
                    // If there is no instrumentation point, then the parent 
                    // was not relocated. If we have to replace it with multiple
                    // insns, then reset the instruction, print a warning, and 
                    // skip.
                    if (!IS_VALID_PTR(entryInstPt) && jumpInsns.size() > 1) {
                        linkingInsn->setBranchTarget(oldTarget);
                        EPAXWarn("Could not regenerate instruction " << 
                          HEX(linkingInsn->getMemoryAddress()) << 
                          " because there is not enough room for the target " 
                          << HEX(targetInsn->getMemoryAddress()));
                        continue;
                    // If there is enough room, then replace the instruction
                    } else if (!IS_VALID_PTR(entryInstPt)) {
                        insnBytes.clear();
                        (void) InstructionBase::assembleFromString(insnBytes,
                          jumpInsns[0], linkingInsn->getMemoryAddress());
                        linkingInsn->replaceInstruction(insnBytes);
                    // If this was a relocated instruction, then there should 
                    // be enough room for all instructions 
                    } else {
                        EPAXAssert(IS_VALID_PTR(entryInstPt), "If we are "
                          "replacing more than one instruction, we need the "
                          "instrumentation point to get the next instruction.");

                        // Get first instruction to replace
                        uint32_t insnIdx = entryInstPt->getInstructionIndex(
                          linkingInsn);
                        for (uint32_t jidx = 0; jidx < jumpInsns.size(); jidx++)
                        {
                            InstructionBase* currInsn = entryInstPt->
                              getInstructionAtIndex(insnIdx + jidx);
                            EPAXAssert(IS_VALID_PTR(currInsn), "Could not find "
                              "instruction to create jump"); 
                            insnBytes.clear();
                            (void) InstructionBase::assembleFromString(insnBytes,
                              jumpInsns[jidx], currInsn->getMemoryAddress());
                            currInsn->replaceInstruction(insnBytes);
                        }
                    }

                    // For good measure, set the child instruction to our 
                    // target instruction
                    l->setChild(targetInsn->getMemoryAddress(), targetInsn);
                } // for each link in function
            } // for each function
        }

        // Relocate a jump instruction
        void InstrumentedElfBinary::relocateJump(DetailedInstruction*
          jumpFromInsn, std::vector<std::string>& insnStrs, uint64_t
          jumpFromAddr, uint64_t jumpToAddr) {
            EPAXAssert(IS_VALID_PTR(jumpFromInsn), "Relocating a jump "
              "requires having a jump insn.");
            // TODO Get a dead reg for potential multi-insn jumps
            // Use x8 as a placeholder
            (void) generateJump(jumpFromInsn, insnStrs, jumpFromAddr, 
              jumpToAddr, "x8");
        }

        // Set up the binary to record dynamic instrumentation points
        void InstrumentedElfBinary::setUpForDynamicInstrumentation() {
            dynamicData = new std::vector<DynamicInstrumentationData*>();
            useDynamicInst = true;
        }

        // Add the declared instrumentation functions to the binary
        void InstrumentedElfBinary::setUpInstrumentationFunctions() {
            // Find address where we can start adding instrumentation data
            // TODO there is probably a better way to find it but for now
            // we'll just pick that last section
            SectionHeader* instSection = sections->back();
            EPAXAssert(IS_VALID_PTR(instSection), "Could not find "
              "instrumentation section.");
            EPAXAssert(instSection->isText(), "Instrumentation section should "
              "be a text section.");
            // TODO make instrumentation section a data section too
            //EPAXAssert(instSection->isData(), "Instrumentation section should "
            //  "be a data section.");
            uint64_t currInstAddr = instSection->getVirtAddr();
            uint64_t currInstOffset = instSection->getFOffset();

            // Set the start of the data section:
            setInstrumentedDataStartAddress(currInstAddr);
            setInstrumentedDataStartOffset(currInstOffset);

            // Create a new entry for the GOT
            SectionHeader* pltSectionHdr = getPLTSection();
            SectionHeader* gotHeader = sections->at(gotPLT->getIndex());

            ElfGlobalOffsetTable* origGOT = original->getGOTPLT();
            ElfGlobalOffsetEntry* lastGOTEntry = origGOT->getEntry(origGOT->
              countEntries() - 1);

            // We use the last entry to create the entry object
            uint64_t lastEntryOffset = lastGOTEntry->getFileOffset();
            uint64_t lastEntryAddress = lastGOTEntry->getMemoryAddress();

            std::vector<ElfGlobalOffsetEntry*> newEntries;
            for (auto it = instrumentationFunctions->begin(); it !=
                instrumentationFunctions->end(); it++) {

                ElfGlobalOffsetEntry* newEntry;
                if (is32Bit()){
                    newEntry = new ElfGlobalOffsetEntry32(this, 
                      lastEntryOffset, lastEntryAddress, 0);
                } else {
                    newEntry = new ElfGlobalOffsetEntry64(this, 
                      lastEntryOffset, lastEntryAddress, 0);
                }
                newEntries.push_back(newEntry);
                newEntry->setInstrumentationFunction(*it);
                newEntry->setValue(pltSectionHdr->getVirtAddr());
                (*it)->setRelocationValue(pltSectionHdr->getVirtAddr());
            }
            EPAXAssert(instrumentationFunctions->size() == newEntries.size(), 
              "Adding entries to GOT that doesn't match the number "
              "of instrumentation functions");
            gotPLT->addEntriesToTable(newEntries);

            // Make room for the new symbols
            SectionHeader* symbolTableHeader = sections->at(
              dynamicSymbolTable->getIndex());
            uint64_t newSize = dynamicSymbolTable->getFileSize() + 
              (instrumentationFunctions->size() * dynamicSymbolTable->
              getSizeOfSymbol());

            symbolTableHeader->setSize(newSize);
            dynamicSymbolTable->setFileSize(symbolTableHeader->getSize());
            updateSectionOffsets(symbolTableHeader);

            // Make room for the new version symbols
            SectionHeader* verSymTableHeader = sections->at(
              symbolVersionTable->getIndex());
            newSize = symbolVersionTable->getFileSize() + 
              (instrumentationFunctions->size() * symbolVersionTable->
              getSizeOfSymbol());

            verSymTableHeader->setSize(newSize);
            symbolVersionTable->setFileSize(verSymTableHeader->getSize());
            updateSectionOffsets(verSymTableHeader);

            // Make room for the new relocation entries
            SectionHeader* pltTableHeader = sections->at(pltTable->getIndex());
            newSize = pltTable->getFileSize() + (instrumentationFunctions->
              size() * pltTable->getSizeOfRelocation());

            pltTableHeader->setSize(newSize);
            pltTable->setFileSize(pltTableHeader->getSize());
            updateSectionOffsets(pltTableHeader);

            // Create the symbols for the instrumentation functions
            // The symbol will point to an index in the dynamic string 
            // table, so first add the function name to the dynamic string 
            // table
            // We use the first symbol to create the symbol object
            uint64_t firstSymbolOffset = original->getDynamicSymbolTable()->
              getSymbol(0)->getFileOffset();

            std::vector<ElfSymbol*> newSymbols;
            for (auto it = instrumentationFunctions->begin(); it !=
                instrumentationFunctions->end(); it++) {
                std::string newFuncName = (*it)->getName();
                uint64_t newOffset = dynamicStringTable->addStringToTable(
                  newFuncName);

                if (is32Bit()){
                    ElfSymbol32* newSymbol = new ElfSymbol32(this, 
                      firstSymbolOffset, 0);
                    newSymbol->setNameIndex(newOffset);
                    newSymbol->setValue(0);
                    newSymbol->setSection(STN_UNDEF);
                    newSymbol->setSize(0);
                    newSymbol->setType(STT_FUNC);
                    newSymbol->setBinding(STB_GLOBAL);
                    newSymbol->setVisibility(STV_DEFAULT);
                    newSymbol->setName(newFuncName);
                    newSymbols.push_back(newSymbol);
                } else {
                    ElfSymbol64* newSymbol = new ElfSymbol64(this, 
                      firstSymbolOffset, 0);
                    newSymbol->setNameIndex(newOffset);
                    newSymbol->setValue(0);
                    newSymbol->setSection(STN_UNDEF);
                    newSymbol->setSize(0);
                    newSymbol->setType(STT_FUNC);
                    newSymbol->setBinding(STB_GLOBAL);
                    newSymbol->setVisibility(STV_DEFAULT);
                    newSymbol->setName(newFuncName);
                    newSymbols.push_back(newSymbol);
                }

                // Add a new symbol version
                symbolVersionTable->addSymbol(VER_NDX_GLOBAL);
            }
            EPAXAssert(instrumentationFunctions->size() == newSymbols.size(), 
              "Adding symbols to symbol table that doesn't match the number "
              "of instrumentation functions");
            dynamicSymbolTable->addSymbolsToTable(newSymbols);
            dynamicSymbolTable->setFileSize(symbolTableHeader->getSize());

            // Rebuild the hash tables and update their size
            for (auto hitr = hashTables.begin(); hitr != hashTables.end(); 
              hitr++) {
                ElfHashTable* hashTable = (*hitr);
                uint64_t newHashTableSize = hashTable->buildTable(
                  dynamicSymbolTable, newSymbols.size());
                SectionHeader* hashTableHeader = sections->at(hashTable->
                  getIndex());

                hashTableHeader->setSize(newHashTableSize);
                hashTable->setFileSize(hashTableHeader->getSize());
                updateSectionOffsets(hashTableHeader);
            }


            // Create the relocation entries for each function. Use the 
            // first relocation entry to generate them
            uint64_t firstRelocationOffset = original->getPLTTable()->
              getRelocation(0)->getFileOffset();

            std::vector<ElfRelocation*> newRelocations;
            for (auto idx = 0; idx < newSymbols.size(); idx++) {
                ElfSymbol* newSymbol = newSymbols[idx];
                ElfGlobalOffsetEntry* newEntry = newEntries[idx];
                InstrumentationFunction* instFunc = instrumentationFunctions->
                  at(idx);

                if (is32Bit()) {
                    ElfRelocation32* newRelocation = new ElfRelocation32(this,
                      firstRelocationOffset, 0);
                    newRelocation->setAddress(instFunc->getRelocationAddress());
                    newRelocation->setSymbolIndex(newSymbol->getIndex());
                    newRelocation->setRelType(R_ARM_JUMP_SLOT);
                    newRelocation->setEntry(newEntry);
                    newRelocation->setInstrumentationFunction(instFunc);
                    newRelocations.push_back(newRelocation);
                } else {
                    ElfRelocation64* newRelocation = new ElfRelocation64(this,
                      firstRelocationOffset, 0);
                    newRelocation->setAddress(instFunc->getRelocationAddress());
                    newRelocation->setSymbolIndex(newSymbol->getIndex());
                    newRelocation->setRelType(R_AARCH64_JUMP_SLOT);
                    newRelocation->setEntry(newEntry);
                    newRelocation->setInstrumentationFunction(instFunc);
                    newRelocations.push_back(newRelocation);
                }
            }
            pltTable->addRelocationsToTable(newRelocations);
            pltTable->setFileSize(pltTableHeader->getSize());
            for (uint32_t dynIdx = 0; dynIdx < dynamicTable->countDynamics();
              dynIdx++) {
                ElfDynamic* dyn = (ElfDynamic*)dynamicTable->getDynamic(dynIdx);
                EPAXAssert(IS_VALID_PTR(dyn), "Could not find dynamic table "
                  "entry.");
                if (dyn->isPLTRelSz()) {
                    dyn->setAddrValue(pltTableHeader->getSize());
                }
            }


            // Set symbols for each relocation
            pltTable->setSymbols(dynamicSymbolTable);
            pltTable->setPLTFunctions(*functions);
            pltTable->refreshAddresses();

            // We added strings to the string table, so update sizes and 
            // the section headers
            SectionHeader* stringTableHeader = sections->at(
              dynamicStringTable->getIndex());
            stringTableHeader->setSize(dynamicStringTable->getFileSize());
            updateSectionOffsets(stringTableHeader);
        }

        // Add the declared instrumentation libraries to the binary
        void InstrumentedElfBinary::setUpInstrumentationLibraries() {

            // For each library, create a dynamic and put it at the 
            // top of the list. We will create the dynamic from the 
            // first dynamic. The name of the library needs to be 
            // added to the dynamic string table, and then that 
            // index gets added as the dynamic's value.
            uint64_t firstDynamicOffset = original->getDynamicTable()->
              getDynamic(0)->getFileOffset();
            SectionHeader* stringTableHeader = sections->at(
              dynamicStringTable->getIndex());

            std::vector<ElfDynamic*> newDynamics;
            for (auto it = instrumentationLibraries->begin(); it !=
                instrumentationLibraries->end(); it++) {
                std::string newLibName = (*it)->getName();
                uint64_t newOffset = dynamicStringTable->addStringToTable(
                  newLibName);

                if (is32Bit()){
                    ElfDynamic32* newDynamic = new ElfDynamic32(this, 
                      firstDynamicOffset, 0);
                    newDynamic->setTag(DT_NEEDED);
                    newDynamic->setIntValue(newOffset);
                    newDynamics.push_back(newDynamic);
                } else {
                    ElfDynamic64* newDynamic = new ElfDynamic64(this, 
                      firstDynamicOffset, 0);
                    newDynamic->setTag(DT_NEEDED);
                    newDynamic->setIntValue(newOffset);
                    newDynamics.push_back(newDynamic);
                }
            }

            dynamicTable->addDynamicsToFront(newDynamics);

            // Update the section headers
            stringTableHeader->setSize(dynamicStringTable->getFileSize());
            updateSectionOffsets(stringTableHeader);
        }

        void InstrumentedElfBinary::setUpInstrumentationPoints(){
            #ifdef NO_RELOCATION
            setUpInstrumentationPointsWithTrampolines();
            #else
            setUpInstrumentationPointsWithRelocation();
            #endif
        }

// Merge instrumentation points
// Sort instrumentation points by the function they are in
// Sort links by the child/target address
// 
// For each function:
//     create new inst pt (fip) -- This will be the relocated 
//         function
//     generate trampoline from f -> fip (fjfip)
//     if stored regs for fjfip:
//         restore regs
//     maxJump := # insns for longest jump + reg restore
//     EOF := currInstAddr + (maxJump * # inst pts)
//             + (maxJump * # branches) + # insn in f + 
//             maxJump [return]
//     nextInstPt := first inst pt
//     nextInsn := first insn (?)
//     while have inst pts OR have insns:
//         Cases to print insn:
//             - No more inst pts
//             - nextInstPt->insn->addr > nextInsn->addr
//         Cases to NOT print insn:
//             - no more insns
//             - nextInstPt->insn == nextInsn & doInsnAfter
//         if printInsn:
//             original := nextInsn
//             copy := a copy of insn to go in fip
//             for each link where original is a child:
//                 set relocation insn to copy
//                 set the link child to copy
//             copy->link := original->link
//             set copy->link parent to copy
//             print copy
//             if copy is branch:
//                 print maxJump - 1 nops
//             if still have jump insns to replace:
//                 replace original with jump
//             nextInsn := next insn
//         else (printInstPt):
//             generate jump to EOF
//             insert jump to EOF at currInstAddr
//             insert restore from trampoline at EOF
//             insert save stuff at EOF
//             insert instrumentation at EOF
//             insert restore stuff at EOF
//             insert jump back to fip at EOF
//             insert restore to fip at currInstAddr
//             nextInstPt := next inst pt
//     generate jump back annd print at fip
//   for each link l:
//       c := l's original child insn
//       r := l's relocated insn, or c if there is no relocated insn
//       p := l's parent insn
//       set p's target to r's address
//       ljip := generate jump insns from p -> r
//       replace insn(s) at p  with ljip
//       set the l child to r
        void InstrumentedElfBinary::setUpInstrumentationPointsWithRelocation() {
            // Moved mergeSameInstrumentationPoints() to
            // setUpInstrumentationVariables() since the variables depend on
            // how many dynamic instrumentation points there are in the end.
            double ts, te; // timers (start and end)
            ts = EPAX::getTimeStamp();

            // Reset the instrumentation point indices
            uint64_t cur = 0;
            for (std::vector<InstrumentationPoint*>::const_iterator it =
              instrumentationPoints->begin(); it != 
              instrumentationPoints->end(); it++) {
                InstrumentationPoint* instPt = (InstrumentationPoint*)(*it);
                EPAXAssert(IS_VALID_PTR(instPt), "Could not find "
                  "instrumentation point.");
                instPt->setIndex(cur++);
            }

            // Find address where we can start adding instrumentation insns
            // TODO there is probably a better way to find it but for now
            // we'll just pick that last section
            SectionHeader* instSection = sections->back();
            EPAXAssert(IS_VALID_PTR(instSection), "Could not find "
              "instrumentation section.");
            EPAXAssert(instSection->isText(), "Instrumentation section should "
              "be a text section.");
            // Instrumentation section will look like: 
            // relocated function 1
            // Inst pts for relocated function 1
            // relocated function 2
            // Inst pts for relocated function 2
            // ...
            // currRelocationAddr -- keeps track of address in relocated func
            // currInstPtAddr -- keeps track of address in inst pts
            uint64_t currRelocationAddr = getInstrumentedTextStartAddress();
            uint64_t currInstPtAddr = 0;
            uint64_t currInstOffset = getInstrumentedTextStartOffset();

            // The global offset table moved so the functions in the plt 
            // section need to be rewritten. New functions for runtime 
            // instrumentation functions need to be written as well. 
            // They will be the first code in our instrumentation section
            uint64_t newBytes = fixPLTStubs(currRelocationAddr, currInstOffset);
            currRelocationAddr += newBytes;
            currInstOffset += newBytes;
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: fix plt stubs: " << DEC(te - ts));
            ts = te;

            // Instrumentation Points should be sorted by this point
            // --> The merge should sort before merging

            // We will add insns and inst pts to the instrumentation by 
            // function. To make this easier to manage, group the inst 
            // pts by function
            // While we are going through the instrumentation points, we
            // will check for the maximum "inlineLength" which will be
            // used by the relocation algorithm to estimate how much room
            // to allocate for an inlined instrumentation point
            int maxInlineLength = MAX_JUMP;
            std::map< Function*, std::queue<InstrumentationPoint*> > 
              pointsPerFunc;
            for (uint64_t idx = 0; idx < instrumentationPoints->size(); idx++) {
                InstrumentationPoint* instPt = instrumentationPoints->at(idx);
                EPAXAssert(IS_VALID_PTR(instPt), "Could not find "
                  "instrumentation point.");
                if (instPt->getInlineLength() > maxInlineLength)
                    maxInlineLength = instPt->getInlineLength();
                Function* func = instPt->getInstrumentedInsn()->getBasicBlock()
                  ->getFunction();
                // Add the inst pt to the queue for its function. If a queue
                // already exists, use that one.
                std::queue<InstrumentationPoint*> instPts;
                if (pointsPerFunc.count(func) > 0)
                    instPts =  pointsPerFunc[func];
                instPts.push(instPt);
                pointsPerFunc[func] = instPts;
            }

            // For insns that move, we will need to update insns that branch to
            // those insns (links). To make this easier, group the links by 
            // the linked address (the address that will need to be updated)
            std::map< uint64_t, std::vector<Link*> > linksPerAddress;
            for (auto fit = functions->begin(); fit != functions->end(); 
              fit++) {
                Function* f = (*fit);
                for (uint64_t lidx = 0; lidx < f->countLinks(); lidx++) {
                    Link* l = f->getLink(lidx);
                    linksPerAddress[l->getLinkAddress()].push_back(l);
                }
            }
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: gather info by function " << DEC(te - ts));
            ts = te;

            // Go through each function -- relocate and instrument
            for (auto fitr = pointsPerFunc.begin(); fitr != pointsPerFunc.end();
              fitr++) {
                Function* instrumentedFunc = fitr->first;

                // Skip unrelocatable function
                if (!instrumentedFunc->isRelocatable()) {
                    EPAXWarn("Function " << instrumentedFunc->getName() << 
                      " is not relocatable. Skipping instrumentation of it.");
                    continue;
                }

                // Create an "instrumentation point" to serve as the relocated 
                // function. This will hold all the relocated instructions, the 
                // trampolines to this function's instrumentation points, and 
                // any inlined assembly. It will be located at 
                // currRelocationAddr
                DetailedInstruction* firstInstruction = instrumentedFunc->
                  getFunctionEntryInsn();
                InstrumentationPoint* entryInstPt = NULL;
                entryInstPt = instrumentInstruction(firstInstruction,
                  InsnPosition_after, false, 0, true);
                EPAXAssert(IS_VALID_PTR(entryInstPt), "Could not find an "
                  "instrumentation point for the entry to function");

                // Generate trampoline from instrumented function to the 
                // entry instrumentation point
                // First determine if we need to save a register
                bool saveReg = true;
                // Dead reg analysis - I don't think these are necessary anymore
                // since we should be able to get a dead reg...but keeping 
                // these for now. In fase we find that we sill need them
                //if (instrumentedFunc->isName("_fini") || 
                //    instrumentedFunc->isName("_start")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Finalize") || 
                //  instrumentedFunc->isName("mpi_finalize_")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Comm_rank") || 
                //  instrumentedFunc->isName("mpi_comm_rank_")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Comm_size") || 
                //  instrumentedFunc->isName("mpi_comm_size_")) {
                //    saveReg = false;
                //}

                // Get a dead register for jumping to the relocated function
                bool saveRegToRelocated = true;
                std::string deadRegToRelocatedName = "";
                deadRegToRelocatedName = firstInstruction->getDeadGPR(true);

                std::string regToJumpToRelocated = "";
                if (deadRegToRelocatedName != "") {
                    saveReg = false;
                    saveRegToRelocated = false;
                    regToJumpToRelocated = deadRegToRelocatedName;
                } else
                    regToJumpToRelocated = "x8";
                EPAXAssert(regToJumpToRelocated != "", "Need a register to "
                  "jump to relocated function.");

                // Going from instrumented insn (the first insn) to relocated 
                // function. Create the instructions for now, but do not 
                // replace any instructions yet, since we need the function's 
                // original instructions to know how to relocated them. 
                // Instead, we will replace the function's instructions with 
                // the trampoline after we have relocated it.
                std::vector<std::string> jumpInsns;
                jumpInsns.clear();
                bool longJumpToRelocated = generateUnconditionalJump(
                  jumpInsns, firstInstruction->getMemoryAddress(), 
                  currRelocationAddr, regToJumpToRelocated);

                if (longJumpToRelocated) {
                    EPAXAssert(jumpInsns.size() == 3, "Long jump created with "
                      "!= 3 insns");
                } else
                    saveRegToRelocated = false;

                // If we are saving a register to jump to the relocated 
                // function, then add the reg save to the jump insns
                if (saveRegToRelocated)
                    jumpInsns.insert(jumpInsns.begin(), getSaveJumpRegString(
                      regToJumpToRelocated));

                // Check that we have enough room to set up the trampoline
                // If the trampoline is going to overwrite branches or 
                // accesses to memory too far away, skip for now
                BasicBlock* instrumentedBlock = firstInstruction->
                  getBasicBlock();
                uint32_t numInsnsNeeded = jumpInsns.size();
                uint32_t indexInBBL = instrumentedBlock->getInstructionIndex(
                  firstInstruction);
                uint32_t numInsnsLeft = instrumentedFunc->countInstructions() 
                  - indexInBBL;

                if (numInsnsLeft < numInsnsNeeded) {
                    EPAXWarn("Instruction at " << HEX(entryInstPt->
                      getMemoryAddress())
                      << " does not have enough space to instrument ("
                      << (numInsnsNeeded) << " or more"
                      << " insns needed), bbl only has " 
                      << DEC(numInsnsLeft) << ", continuing"); 
                    continue;
                }

                // Set the file offset and start address for this
                // instrumentation point/relocated function
                entryInstPt->setStartAddr(currRelocationAddr);
                currInstOffset = getInstrumentedTextStartOffset() + 
                  (currRelocationAddr - getInstrumentedTextStartAddress());
                entryInstPt->setFileOffset(currInstOffset);

                std::string currInsnString;
                InstrumentationInstruction* currInsn;
                std::stringstream stream;


                // Start creating the relocated function.

                // First, restore any saved registers
                if (saveRegToRelocated) { 
                    InstrumentationInstruction* restoreRegInsn = 
                      InstrumentationInstruction::
                      createInstrumentationInstruction(getRestoreJumpRegString(
                      regToJumpToRelocated), currRelocationAddr, entryInstPt);
                    entryInstPt->addInstrumentationInsn(restoreRegInsn);
                    currRelocationAddr += restoreRegInsn->getNumBytes();
                }

                // Set trampoline back to the last instrucion in function
                // Should hopefully be unnecessary
                DetailedInstruction* lastInsn = instrumentedFunc->
                  getLastInstruction();
                EPAXAssert(IS_VALID_PTR(lastInsn), "Could not find last insn "
                  "of function");
                uint64_t lastInsnAddress = lastInsn->getMemoryAddress();
                entryInstPt->setTrampolineBackInsn(lastInsn);

                // Next, create the relocated instructions and the inst pts for 
                // this function. Rather than "merge" the insns and inst pts 
                // in some way, we will keep them in queues, where the top of 
                // each queue will be the first object to create (i.e. they 
                // are sorted by address, and the top has the lowest addr)
                // We will pop insns and inst pts, and create whichever is 
                // supposed to come first.
                //
                // See the comment at the beginning of the function for the
                // algorithm.
                //
                // We created the inst pts queue earlier (see the pointsPerFunc)
                // structure.
                std::queue<InstrumentationPoint*> instPts = fitr->second;
                // Create the insns queue
                std::queue<DetailedInstruction*> insns;
                for(auto iidx = 0; iidx < instrumentedFunc->countInstructions();
                  iidx++)
                    insns.push(instrumentedFunc->getInstruction(iidx));

                // Calculate where to place the first of this function's 
                // instrumentation points (EOF in algorithm at top of function)
                // We will call it currInstPtAddr
                //     EOF := currRelocationAddr + (maxJump * # inst pts)
                //             + (maxJump * # branches) + # insn in f + 
                //             maxJump [return]
                uint64_t maxJump = MAX_JUMP * 4; // Size of insn is 4 bytes
                currInstPtAddr = currRelocationAddr + (4 * insns.size());
                currInstPtAddr += (4 * maxInlineLength * instPts.size());
                currInstPtAddr += (maxJump * instrumentedFunc->countBranches());
                currInstPtAddr += maxJump;
                uint64_t beginInstPtsAddr = currInstPtAddr;

                // Declare some variables we will use in the while loop
                std::vector<uint8_t> insnBytes;
                InstrumentationPoint* prevInstPt = INVALID_PTR;
                InstrumentationInstruction* startOfPrevInstPt = INVALID_PTR;
                bool resetStartOfPrevInstPt = false;
                uint32_t jumpIndex = 0;
                DetailedInstruction* prevInsn = INVALID_PTR;

                // Get the first inst pt and first insn
                InstrumentationPoint* nextInstPt = instPts.front();
                instPts.pop();
                DetailedInstruction* nextInsn = insns.front();
                insns.pop();

                // While we still have to create an insn or inst pt
                while (IS_VALID_PTR(nextInsn) || IS_VALID_PTR(nextInstPt)) {
                    // Figure out if we are creating and insn or instPt
                    // We create an insn IF:
                    //    - there are still insns left to relocate
                    //    - the address of the insn comes before the next inst
                    //      pts address
                    //    - this insn is the next instrumented insn but the 
                    //      inst pt is set to have the insn before the 
                    //      instrumentation
                    bool createInsn = true;
                    if (!IS_VALID_PTR(nextInsn))
                        createInsn = false;
                    if (IS_VALID_PTR(nextInsn) && IS_VALID_PTR(nextInstPt) &&
                      (nextInstPt->getInstrumentedInsn() == nextInsn) &&
                      (!nextInstPt->executeInsnBefore())) 
                        createInsn = false;
                    if (IS_VALID_PTR(prevInsn) && IS_VALID_PTR(nextInstPt) &&
                      (nextInstPt->getInstrumentedInsn() == prevInsn) &&
                      (nextInstPt->executeInsnBefore()))
                        createInsn = false;

                    // If we are relocating an instruction
                    if (createInsn) {
                        EPAXAssert(IS_VALID_PTR(nextInsn), "Supposed to add "
                          "an insn to the relocated function but there are "
                          "no more left.");

                        // Reset prevInsn
                        prevInsn = nextInsn;

                        // Make a copy of the original instruction, setting the 
                        // address to the next relocation address
                        DetailedInstruction* original = nextInsn;
                        InstrumentationInstruction* copy =
                          InstrumentationInstruction::
                          createInstrumentationInstruction(original,
                          currRelocationAddr, entryInstPt);
                        currRelocationAddr += copy->getNumBytes();

                        // If the original insn was *linked to*, then set the 
                        // link's relocated instruction to our copy.
                        // Note: if this instruction was instrumented and the 
                        // instrumentation was printed first, the relocated 
                        // instruction should actually be the start of the 
                        // instrumentation point
                        auto linksToOriginal = linksPerAddress[original->
                          getMemoryAddress()];
                        for (auto litr = linksToOriginal.begin(); litr != 
                          linksToOriginal.end(); litr++) {
                            Link* linkToOriginal = (*litr);
                            // If the latest instrumentation pt instrumented  
                            // this insn, then link to the inst pt
                            if (IS_VALID_PTR(prevInstPt) &&
                              prevInstPt->getInstrumentedInsn() == original)
                                linkToOriginal->setRelocatedInstruction(
                                  startOfPrevInstPt);
                            // Otherwise, link to the insn
                            else
                                linkToOriginal->setRelocatedInstruction(copy);
                        }

                        // If the original insn has a link, replace it with the 
                        // copy
                        Link* originalsLink = original->getLinkTo();
                        if (IS_VALID_PTR(originalsLink)) {
                            original->resetLinkTo();
                            originalsLink->setParent(copy->getMemoryAddress(), 
                              copy);
                            copy->setLinkTo(originalsLink);
                        }

                        // Add the copy to the instrumentation point
                        entryInstPt->addInstrumentationInsn(copy);

                        // We will go through and regenerate branches (links). 
                        // If the branch becomes a long jump, we need to make 
                        // sure there is room to put there.
                        // Add some nops to prep for potential long jump
                        if (original->isBranch()) {
                            for (auto nopIdx = 0; nopIdx < MAX_JUMP - 1;
                              nopIdx++) {
                                currInsn = InstrumentationInstruction::
                                  createInstrumentationInstruction("nop",
                                  currRelocationAddr, entryInstPt);
                                entryInstPt->addInstrumentationInsn(currInsn);
                                currRelocationAddr += currInsn->getNumBytes();
                            }
                        }

                        // Once we have relocated the instruction, we can 
                        // replace the original instruction with a trampoline 
                        // instruction. If we have already placed all the 
                        // trampoline instructions, then just continue
                        if (jumpIndex < jumpInsns.size()) {
                            insnBytes.clear();
                            (void) InstructionBase::assembleFromString(
                              insnBytes,
                              jumpInsns[jumpIndex], 
                              original->getMemoryAddress());
                            original->replaceBytes(insnBytes);
                            jumpIndex++;
                        } // if still have jump insns

                        // The instructions has been relocated! Get the next 
                        // instruction to relocated
                        if (insns.empty())
                            nextInsn = INVALID_PTR;
                        else {
                            nextInsn = insns.front();
                            insns.pop();
                        }
                    // if not relocating an insn but adding an inlined inst pt
                    } else if (nextInstPt->isInlined()) {
                        EPAXAssert(IS_VALID_PTR(nextInstPt), "Supposed to add "
                          "an inst pt to the relocated function but there are "
                          "no more left.");
                        EPAXAssert(!nextInstPt->isDynamic(), "Can't inline a "
                          "dynamic instrumentation point yet.");
                        // If we already instrumented this insn, then do not 
                        // change the start of the previous inst point. This 
                        // will be used for links to these inst pts.
                        if (IS_VALID_PTR(prevInstPt) && 
                          prevInstPt->getInstrumentedInsn() == 
                          nextInstPt->getInstrumentedInsn())
                            resetStartOfPrevInstPt = false;
                        else
                            resetStartOfPrevInstPt = true;

                        prevInstPt = nextInstPt;

                        nextInstPt->setStartAddr(currRelocationAddr);
                        uint64_t currInstPtOffset =
                          getInstrumentedTextStartOffset() +
                          (currRelocationAddr -
                          getInstrumentedTextStartAddress());
                        nextInstPt->setFileOffset(currInstPtOffset);
                        // Add the user's commands to the inst pt.
                        uint64_t newRelocAddr = nextInstPt->
                          createInsnsFromCommands(currRelocationAddr);

                        // Fill the space that the commands will eventually
                        // take in the relocated function with nops
                        // The inst pt will overwrite that space with its
                        // commands
                        bool firstNop = true;
                        while (currRelocationAddr < newRelocAddr) {
                            currInsn = InstrumentationInstruction::
                              createInstrumentationInstruction("nop",
                              currRelocationAddr, entryInstPt);
                            entryInstPt->addInstrumentationInsn(currInsn);
                            currRelocationAddr += currInsn->getNumBytes();
                            if (firstNop && resetStartOfPrevInstPt)
                                startOfPrevInstPt = currInsn;
                            firstNop = false;
                        }
                        EPAXAssert(currRelocationAddr == newRelocAddr,
                          "Should have added enough nops to cover the space "
                          "to be taken up by instrumentation commands.");

                        // Instrumentation point created! Get the next one.
                        if (instPts.empty())
                            nextInstPt = INVALID_PTR;
                        else {
                            nextInstPt = instPts.front();
                            instPts.pop();
                        }
                    // if not relocating an insn or inlining inst pt, then we
                    // are creating inst pt
                    } else {
                        EPAXAssert(IS_VALID_PTR(nextInstPt), "Supposed to add "
                          "an inst pt to the relocated function but there are "
                          "no more left.");
                        // If we already instrumented this insn, then do not 
                        // change the start of the previous inst point. This 
                        // will be used for links to these inst pts.
                        if (IS_VALID_PTR(prevInstPt) && 
                          prevInstPt->getInstrumentedInsn() == 
                          nextInstPt->getInstrumentedInsn())
                            resetStartOfPrevInstPt = false;
                        else
                            resetStartOfPrevInstPt = true;

                         prevInstPt = nextInstPt;

                        // For dynamic points, we need to capture the size of
                        // instrumentation instructions used to jump to the
                        // instrumentation point -- save the current
                        // relocation address
                        uint64_t relocationStartAddr = currRelocationAddr;

                        // Get a dead register for jumping *to* the 
                        // instrumentation pt
                        bool saveRegTo = true;
                        std::string deadRegToName = "";
                        deadRegToName = nextInstPt->getInstrumentedInsn()->
                          getDeadGPR(true);

                        std::string regToJumpTo = "";
                        if (deadRegToName != "") {
                            saveRegTo = false;
                            regToJumpTo = deadRegToName;
                        } else
                            regToJumpTo = "x8";
                        EPAXAssert(regToJumpTo != "", "Need a register to "
                         "jump to.");

                        BasicBlock* instrumentedBlock = nextInstPt->
                          getInstrumentedInsn()->getBasicBlock();
                        Function* instrumentedFunc = instrumentedBlock->
                          getFunction();

                        // Create trampoline going from our relocated function 
                        // to the next available instrumentation point addr
                        std::vector<std::string> nextJumpInsns;
                        nextJumpInsns.clear();
                        bool longJumpTo = generateUnconditionalJump(
                          nextJumpInsns, currRelocationAddr, currInstPtAddr, 
                          regToJumpTo);

                        if (longJumpTo) {
                            EPAXAssert(nextJumpInsns.size() == 3, "Long jump "
                              "created with != 3 insns");
                        } else
                            saveRegTo = false;

                        // If we are saving a register to jump to the inst pt,
                        // add the save instruction to the jump instructions
                        if (saveRegTo)
                            nextJumpInsns.insert(nextJumpInsns.begin(),
                              getSaveJumpRegString(regToJumpTo));

                        // We're going to need a register (if possible, a dead 
                        // one) for the trampolining back *from* the 
                        // instrumentation point
                        bool saveRegFrom = true;
                        std::string deadRegFromName = "";
                        std::string regToJumpBack = "";

                        // If we did a long jump to the inst pt, we'll need a 
                        // long jump back. So get a dead "out" register from 
                        // the instrumented instruction
                        if (longJumpTo) {
                            deadRegFromName = nextInstPt->getInstrumentedInsn()
                              ->getDeadGPR(false);
                            if (deadRegFromName != "") {
                                saveRegFrom = false;
                                regToJumpBack = deadRegFromName;
                            } else
                                regToJumpBack = "x8";
                        // Didn't need long jump there *probably* won't need 
                        // it back. Use x8 as a placeholder
                        } else {
                            saveRegFrom = false;
                            regToJumpBack = "x8";
                        }
                        EPAXAssert(regToJumpBack != "", "Need a register to "
                          "jump back.")


                        // Set the file offset and start address for this
                        // instrumentation point
                        nextInstPt->setStartAddr(currInstPtAddr);
                        uint64_t currInstPtOffset = 
                          getInstrumentedTextStartOffset() + 
                          (currInstPtAddr - getInstrumentedTextStartAddress());
                        nextInstPt->setFileOffset(currInstPtOffset);
                        InstrumentationInstruction* trampolineBack =
                          INVALID_PTR;

                        // Add to our relocated function (entryInstPt) the 
                        // trampoline to the inst pt
                        for (uint32_t jidx = 0; jidx < nextJumpInsns.size(); 
                          jidx++) {
                            InstrumentationInstruction* jumpInsn = 
                              InstrumentationInstruction::
                              createInstrumentationInstruction(
                              nextJumpInsns[jidx], currRelocationAddr,
                              entryInstPt);
                            entryInstPt->addInstrumentationInsn(jumpInsn);
                            currRelocationAddr += jumpInsn->getNumBytes();
                            if (jidx == 0 && resetStartOfPrevInstPt)
                                startOfPrevInstPt = jumpInsn;
                            trampolineBack = jumpInsn;
                        }

                        // Add register restore at inst pt
                        if (saveRegTo) { 
                            InstrumentationInstruction* restoreRegInsn = 
                              InstrumentationInstruction::
                              createInstrumentationInstruction(
                              getRestoreJumpRegString(regToJumpTo), 
                              currInstPtAddr, nextInstPt);
                            nextInstPt->addInstrumentationInsn(
                              restoreRegInsn);
                            currInstPtAddr += restoreRegInsn->getNumBytes();
                        }

                        // Add save state (for inst pt)
                        if (is64Bit()) {
                            std::vector<std::string> saveInsns;
                            saveInsns.clear();
                            generateRegisterSave(saveInsns);

                            for (auto sItr = saveInsns.begin(); sItr != 
                              saveInsns.end(); sItr++) {
                                currInsn = InstrumentationInstruction::
                                  createInstrumentationInstruction((*sItr),
                                  currInstPtAddr, nextInstPt);
                                nextInstPt->addInstrumentationInsn(currInsn);  
                                currInstPtAddr += currInsn->getNumBytes();
                            }
                        } else {
                            ShouldNotArrive;
                        }

                        // Add the user's commands to the inst pt
                        currInstPtAddr = nextInstPt->createInsnsFromCommands(
                          currInstPtAddr);

                        // Restore state
                        if (is64Bit()) {
                            std::vector<std::string> restoreInsns;
                            restoreInsns.clear();
                            generateRegisterRestore(restoreInsns);

                            for (auto rItr = restoreInsns.begin(); rItr != 
                              restoreInsns.end(); rItr++) {
                                currInsn = InstrumentationInstruction::
                                  createInstrumentationInstruction((*rItr),
                                  currInstPtAddr, nextInstPt);
                                nextInstPt->addInstrumentationInsn(currInsn);  
                                currInstPtAddr += currInsn->getNumBytes();
                            }
                        } else {
                            ShouldNotArrive;
                        }

                        // If we are going to save a register to get back to
                        // the relocated function, add the save and restore
                        if (saveRegFrom) { 
                            InstrumentationInstruction* saveRegInsn = 
                              InstrumentationInstruction::
                              createInstrumentationInstruction(
                              getSaveJumpRegString(regToJumpBack), 
                              currInstPtAddr, nextInstPt);
                            nextInstPt->addInstrumentationInsn(saveRegInsn);
                            currInstPtAddr += saveRegInsn->getNumBytes();

                            InstrumentationInstruction* restoreRegInsn = 
                              InstrumentationInstruction::
                              createInstrumentationInstruction(
                              getRestoreJumpRegString(regToJumpBack), 
                              currRelocationAddr, entryInstPt);
                            entryInstPt->addInstrumentationInsn(
                              restoreRegInsn);
                            currRelocationAddr += restoreRegInsn->getNumBytes();
                            trampolineBack = restoreRegInsn;
                        }

                        // get trampolineBack address and create instrumentation
                        // insn strings for jumping back
                        uint64_t trampolineBackAddress = 
                          trampolineBack->getMemoryAddress() + 4;

                        std::vector<std::string> jumpBackInsns;
                        jumpBackInsns.clear();
                        bool longJumpBack = generateUnconditionalJump(
                          jumpBackInsns, currInstPtAddr, trampolineBackAddress,
                          regToJumpBack);

                        if (saveRegFrom)
                            EPAXAssert(longJumpBack, "We added reg save/restore"
                              " but it wasn't needed.");

                        // Add jumpBackInsns to inst pt
                        for (auto jumpBackInsn = jumpBackInsns.begin(); 
                          jumpBackInsn != jumpBackInsns.end(); jumpBackInsn++) {
                            currInsn = InstrumentationInstruction::
                              createInstrumentationInstruction((*jumpBackInsn),
                              currInstPtAddr, nextInstPt);
                            nextInstPt->addInstrumentationInsn(currInsn);
                            currInstPtAddr += currInsn->getNumBytes();
                        }

                        // If this is a dynamic instrumentation point, set
                        // it up with the size of this instrumentation point
                        // For trampoline points, this is the size of the
                        // extra jump instructions
                        uint64_t instPointSize = currRelocationAddr -
                          relocationStartAddr;
                        if (nextInstPt->isDynamic()) {
                            nextInstPt->setDynamicSize(instPointSize);
                            nextInstPt->setDynamicVirtualAddress(
                              relocationStartAddr);
                        }

                        // Instrumentation point created! Get the next one.
                        if (instPts.empty())
                            nextInstPt = INVALID_PTR;
                        else {
                            nextInstPt = instPts.front();
                            instPts.pop();
                        }

                    } // if create instrumentation point
                } // while instructions and/or instrumentation points

                // get trampolineBack address and create instrumentation insn
                // strings for jumping back
                // This should go unused, but its useful to have anyway
                // Get a dead register for jumping back to original function
                bool saveRegForLastInsn = true;
                std::string deadRegForJumpBackToOriginal = "";
                deadRegForJumpBackToOriginal = lastInsn->getDeadGPR(false);

                std::string regToJumpBackToOriginal = "";
                if (deadRegForJumpBackToOriginal != "") {
                    saveRegForLastInsn = false;
                    regToJumpBackToOriginal = deadRegForJumpBackToOriginal;
                } else
                    regToJumpBackToOriginal = "x8";
                EPAXAssert(regToJumpBackToOriginal != "", "Need a register to "
                 "jump to.");
                std::vector<std::string> jumpBackInsns;
                jumpBackInsns.clear();
                bool jumpBackLongJump = generateUnconditionalJump(jumpBackInsns,
                  currRelocationAddr, lastInsnAddress, regToJumpBackToOriginal);

                if (jumpBackLongJump && saveRegForLastInsn)
                    EPAXWarn("Could not find a dead register for relocated "
                      "function " << instrumentedFunc->getName() << " to jump " 
                      "back to original. This will overwrite register x8 "
                      "without saving/restoring it. This code should not be "
                      "executed, but is a safeguard. If you encounter a "
                      "seg fault or other odd behavior, check this out.");

                // Add jumpBackInsns to relocated function
                for (auto jumpBackInsn = jumpBackInsns.begin(); 
                  jumpBackInsn != jumpBackInsns.end(); jumpBackInsn++) {
                    currInsn = InstrumentationInstruction::
                      createInstrumentationInstruction((*jumpBackInsn),
                      currRelocationAddr, entryInstPt);
                    entryInstPt->addInstrumentationInsn(currInsn);
                    currRelocationAddr += currInsn->getNumBytes();
                }

                // We estimated where the instrumentation points would begin. 
                // If we did not allow enough space for our relocated function
                // then we overwrote the instrumentation points. Abort.
                EPAXAssert(currRelocationAddr <= beginInstPtsAddr, 
                  "Did not allocate enough space for relocated instructions.")
                // If we allocated too much space, fill the space with nops
                if (currInstPtAddr > beginInstPtsAddr){
                    while (currRelocationAddr < beginInstPtsAddr) {
                        currInsn = InstrumentationInstruction::
                          createInstrumentationInstruction("nop",
                          currRelocationAddr, entryInstPt);
                        entryInstPt->addInstrumentationInsn(currInsn);
                        currRelocationAddr += currInsn->getNumBytes();
                    }

                    currRelocationAddr = currInstPtAddr;
                // If didn't add instrumentation (possible if all inlined)
                // reset the current instrumentation point address
                } else
                    currInstPtAddr = currRelocationAddr;
            } // for each instrumented function
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: relocate all functions: " << DEC(te - ts));
            ts = te;

            regenerateLinkedInstructions();
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: regenerate links: " << DEC(te - ts));
            ts = te;


            // Reset the size of the init section:
            uint64_t newSize = currInstPtAddr - instSection->getVirtAddr();
            instSection->setSize(newSize);
            // Reset the size of the text segment:
            ProgramHeader* instSegment = getInstrumentationSegment();
            EPAXAssert(IS_VALID_PTR(instSegment), "Could not find "
              "instrumentation segment.");
            newSize = currInstPtAddr - instSegment->getVaddr();
            instSegment->setFSize(newSize);
            instSegment->setMSize(newSize);
        }

        void InstrumentedElfBinary::setUpInstrumentationPointsWithTrampolines(){
            // Moved mergeSameInstrumentationPoints() to
            // setUpInstrumentationVariables() since the variables depend on
            // how many dynamic instrumentation points there are in the end.

            // Reset the instrumentation point indices
            uint64_t cur = 0;
            for (std::vector<InstrumentationPoint*>::const_iterator it =
              instrumentationPoints->begin(); it != 
              instrumentationPoints->end(); it++) {
                InstrumentationPoint* instPt = (InstrumentationPoint*)(*it);
                EPAXAssert(IS_VALID_PTR(instPt), "Could not find "
                  "instrumentation point.");
                instPt->setIndex(cur++);
            }

            // Find address where we can start adding instrumentation insns
            // TODO there is probably a better way to find it but for now
            // we'll just pick that last section
            SectionHeader* instSection = sections->back();
            EPAXAssert(IS_VALID_PTR(instSection), "Could not find "
              "instrumentation section.");
            EPAXAssert(instSection->isText(), "Instrumentation section should "
              "be a text section.");
            uint64_t currInstAddr = getInstrumentedTextStartAddress();
            uint64_t currInstOffset = getInstrumentedTextStartOffset();

            // The global offset table moved so the functions in the plt 
            // section need to be rewritten. New functions for runtime 
            // instrumentation functions need to be written as well. 
            // They will be the first code in our instrumentation section
            uint64_t newBytes = fixPLTStubs(currInstAddr, currInstOffset);
            currInstAddr += newBytes;
            currInstOffset += newBytes;

            // Next, set up the code for each instrumentation point
            for (uint64_t idx = 0; idx < instrumentationPoints->size(); idx++) {
                InstrumentationPoint* instPt = instrumentationPoints->at(idx);
                EPAXAssert(IS_VALID_PTR(instPt), "Could not find "
                  "instrumentation point.");

                // Double-check that instrumentation points merged correctly
                if (idx > 0) {
                    InstrumentationPoint* prevInstPt = instrumentationPoints->
                      at(idx-1);
                    EPAXAssert(instPt->getMemoryAddress() != prevInstPt->
                      getMemoryAddress(), "Instruction at " << std::hex <<
                      instPt->getMemoryAddress() << " was instrumented than "
                      << "once but not merged");
                }

                // Generate instructions for jump
                // First determine if we need to save a register
                bool saveReg = true;
                BasicBlock* instrumentedBlock = instPt->getInstrumentedInsn()->
                  getBasicBlock();

                Function* instrumentedFunc = instrumentedBlock->getFunction();
                // Dead reg analysis - I don't think these are necessary anymore
                // since we should be able to get a dead reg...but keeping 
                // these for now. In case we find that we still need them
                //if (instrumentedFunc->isName("_fini") || 
                //    instrumentedFunc->isName("_start")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Finalize") || 
                //  instrumentedFunc->isName("mpi_finalize_")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Comm_rank") || 
                //  instrumentedFunc->isName("mpi_comm_rank_")) {
                //    saveReg = false;
                //} else if (instrumentedFunc->isName("MPI_Comm_size") || 
                //  instrumentedFunc->isName("mpi_comm_size_")) {
                //    saveReg = false;
                //}

                // Get a dead register for jumping *to* the instrumentation pt
                bool saveRegTo = true;
                std::string deadRegToName = "";
                deadRegToName = instPt->getInstrumentedInsn()->getDeadGPR(true);

                std::string regToJumpTo = "";
                if (deadRegToName != "") {
                    saveReg = false;
                    saveRegTo = false;
                    regToJumpTo = deadRegToName;
                } else
                    regToJumpTo = "x8";
                EPAXAssert(regToJumpTo != "", "Need a register to jump to.");

                // Going from instrumented insn to instrumentation address
                std::vector<std::string> jumpInsns;
                jumpInsns.clear();
                bool longJumpTo = generateUnconditionalJump(jumpInsns, 
                  instPt->getInstrumentedInsn()->getMemoryAddress(), 
                  currInstAddr, regToJumpTo);

                if (longJumpTo) {
                    EPAXAssert(jumpInsns.size() == 3, "Long jump created with "
                      "!= 3 insns");
                } else
                    saveRegTo = false;

                // If we are saving a register to jump to the inst pt, add this
                // instruction to the jump instructions
                if (saveRegTo)
                    jumpInsns.insert(jumpInsns.begin(), getSaveJumpRegString(
                      regToJumpTo));

                // Check that we have enough room to set up the trampoline
                // If the trampoline is going to overwrite branches or 
                // accesses to memory too far away, skip for now
                uint32_t numInsnsNeeded = jumpInsns.size();
                uint32_t indexInBBL = instrumentedBlock->getInstructionIndex(
                  instPt->getInstrumentedInsn());
                uint32_t numInsnsLeft = instrumentedBlock->countInstructions() 
                  - indexInBBL;

                if (numInsnsLeft < numInsnsNeeded) {
                    EPAXWarn("Instruction at " << HEX(instPt->
                      getMemoryAddress())
                      << " does not have enough space to instrument ("
                      << (numInsnsNeeded) << " or more"
                      << " insns needed), bbl only has " 
                      << DEC(numInsnsLeft) << ", continuing"); 
                    continue;
                }

                if (instPt->isFarLdSt(currInstAddr, numInsnsNeeded)) {
                    EPAXWarn("Instructions at " << HEX(instPt->
                      getMemoryAddress())
                      << " have a load or a store that attempts to access "
                      << "memory from more than 12 bits away, can not handle"
                      << " currently, skipping");
                    continue;
                }

                if (instPt->isBranch(currInstAddr, numInsnsNeeded)) {
                    EPAXWarn("Instructions at " << HEX(instPt->
                      getMemoryAddress())
                      << " have a branch that jumps to nearby "
                      << "memory from more than we can handle"
                      << " currently, skipping");
                    continue;
                }

                // We're going to need a register (if possible, a dead one) for 
                // trampolining back *from* the instrumentation point
                bool saveRegFrom = true;
                std::string deadRegFromName = "";
                std::string regToJumpBack = "";

                // If we did a long jump to the inst pt, we'll need a long jump 
                // back. So get a dead "out" register from the last instruction
                // that will be replaced. In this case, the last insn is the 3rd
                // if no reg was saved coming in and 4th if a reg was saved
                if (longJumpTo) {
                    DetailedInstruction* lastInsnToReplace;
                    if (saveRegTo)
                        lastInsnToReplace = instrumentedBlock->
                          getInstruction(indexInBBL + 3);
                    else
                        lastInsnToReplace = instrumentedBlock->
                          getInstruction(indexInBBL + 2);

                    deadRegFromName = lastInsnToReplace->getDeadGPR(false);

                    if (deadRegFromName != "") {
                        saveRegFrom = false;
                        regToJumpBack = deadRegFromName;
                    } else
                        regToJumpBack = "x8";
                // Didn't need long jump there *probably* won't need it back
                // Use x8 as a placeholder
                } else {
                    saveRegFrom = false;
                    regToJumpBack = "x8";
                }
                EPAXAssert(regToJumpBack != "", "Need a register to jump back.")

                // If we are going to have a restore, add this instruction to
                // the jump instructions
                if (saveRegFrom) {
                    jumpInsns.push_back(getRestoreJumpRegString(regToJumpBack));

                    // Check that we have enough room to set up the trampoline
                    // If the trampoline is going to overwrite branches or 
                    // accesses to memory too far away, skip for now
                    numInsnsNeeded = jumpInsns.size();

                    if (numInsnsLeft < numInsnsNeeded) {
                        EPAXWarn("Instruction at " << HEX(instPt->
                          getMemoryAddress())
                          << " does not have enough space to instrument ("
                          << (numInsnsNeeded) << " or more"
                          << " insns needed), bbl only has " 
                          << DEC(numInsnsLeft) << ", continuing"); 
                        continue;
                    }

                    if (instPt->isFarLdSt(currInstAddr, numInsnsNeeded)) {
                        EPAXWarn("Instructions at " << HEX(instPt->
                          getMemoryAddress())
                          << " have a load or a store that attempts to access "
                          << "memory from more than 12 bits away, can not handle"
                          << " currently, skipping");
                        continue;
                    }

                    if (instPt->isBranch(currInstAddr, numInsnsNeeded)) {
                        EPAXWarn("Instructions at " << HEX(instPt->
                          getMemoryAddress())
                          << " have a branch that jumps to nearby "
                          << "memory from more than we can handle"
                          << " currently, skipping");
                        continue;
                    }
                }

                // Set the file offset and start address for this
                // instrumentation section
                instPt->setStartAddr(currInstAddr);
                currInstOffset = getInstrumentedTextStartOffset() + 
                  (currInstAddr - getInstrumentedTextStartAddress());
                instPt->setFileOffset(currInstOffset);
                
                std::vector<InstrumentationInstruction*> instInsnCopies;
                instInsnCopies.clear();
                // Keep track of the last instrumentation copy. If it is a 
                // return, we won't need to add some trampoline back insns
                // (see if statement below that uses this)
                bool lastInstInsnIsReturn = false;

                std::string currInsnString;
                InstrumentationInstruction* currInsn;
                std::stringstream stream;


                // If instruction is supposed to be executed first, add it
                if (instPt->executeInsnBefore()) {
                    // Restore the register that is saved to trampoline here
                    if (saveRegTo) { 
                        InstrumentationInstruction* restoreRegInsn = 
                          InstrumentationInstruction::
                          createInstrumentationInstruction(
                          getRestoreJumpRegString(regToJumpTo), 
                          currInstAddr, instPt);
                        instPt->addInstrumentationInsn(restoreRegInsn);
                        currInstAddr += restoreRegInsn->getNumBytes();
                    }

                    std::vector<uint8_t> insnBytes;
                    uint32_t numJumpInsns = jumpInsns.size();
                    bool needsTrampolineBack = longJumpTo;

                    // Go through instructions and replace them
                    for (uint32_t jidx = 0; jidx < numJumpInsns; jidx++) {
                        // Make a copy of the instruction we're going to
                        // replace
                        DetailedInstruction* original = instrumentedBlock->
                          getInstruction(indexInBBL + jidx);
                        InstrumentationInstruction* copy =
                          InstrumentationInstruction::
                          createInstrumentationInstruction(original,
                          currInstAddr, instPt);
                        instInsnCopies.push_back(copy);
                        currInstAddr += copy->getNumBytes();
                        lastInstInsnIsReturn = (original->isReturn()) ? true :
                          false;

                        // Create instruction from the string
                        insnBytes.clear();
                        (void) InstructionBase::assembleFromString(insnBytes,
                          jumpInsns[jidx], original->getMemoryAddress());
                        // Note: Just replaces the bytes
                        original->replaceInstruction(insnBytes);

                        // Ugh. Hack for now. If there is only one insn, 
                        // in the jump, then the trampoline back is set 
                        // just fine in Function.cpp
                        if (needsTrampolineBack) {
                            instPt->setTrampolineBackInsn(original);
                            // Can use original for this check since the
                            // replacement only replaces bytes and doesn't
                            // regenerate details
                            if (original->isUnconditionalBranch() && 
                              !original->isCall())
                                needsTrampolineBack = false;
                            else if (original->isReturn())
                                needsTrampolineBack = false;
                        }
                    }


                    // Trampoline back currently set to the last jump insn
                    // This is only accurate if we're restoring a register.
                    // Otherwise, its the next instruction
                    if (!saveRegFrom && needsTrampolineBack) {
                        DetailedInstruction* lastJumpInsn = instPt->
                          getTrampolineBackInsn();
                        DetailedInstruction* nextInsn = instrumentedFunc->
                          findInstruction(lastJumpInsn->getMemoryAddress() + 
                          lastJumpInsn->getMemorySize());
                        EPAXAssert(IS_VALID_PTR(nextInsn), "Could not find "
                          "the next insn");
                        instPt->setTrampolineBackInsn(nextInsn);
                    }

                    // Add the instrumented instruction (and the rest of 
                    // the replaced instructions) to the inst pt
                    for (auto insnItr = instInsnCopies.begin(); insnItr != 
                      instInsnCopies.end(); insnItr++) {
                        instPt->addInstrumentationInsn(*insnItr);
                    }
                }

                // Save state
                if (is64Bit()) {
                    std::vector<std::string> saveInsns;
                    saveInsns.clear();
                    generateRegisterSave(saveInsns);

                    for (auto sItr = saveInsns.begin(); sItr != saveInsns.end();
                      sItr++) {
                        currInsn = InstrumentationInstruction::
                          createInstrumentationInstruction((*sItr),
                          currInstAddr, instPt);
                        instPt->addInstrumentationInsn(currInsn);  
                        currInstAddr += currInsn->getNumBytes();
                    }
                } else {
                    ShouldNotArrive;
                }

                currInstAddr = instPt->createInsnsFromCommands(currInstAddr);

                // Restore state
                if (is64Bit()) {
                    std::vector<std::string> restoreInsns;
                    restoreInsns.clear();
                    generateRegisterRestore(restoreInsns);

                    for (auto rItr = restoreInsns.begin(); rItr != 
                      restoreInsns.end(); rItr++) {
                        currInsn = InstrumentationInstruction::
                          createInstrumentationInstruction((*rItr),
                          currInstAddr, instPt);
                        instPt->addInstrumentationInsn(currInsn);  
                        currInstAddr += currInsn->getNumBytes();
                    }
                } else {
                    ShouldNotArrive;
                }

                // If instruction is supposed to be executed last, add it
                if (!instPt->executeInsnBefore()) {
                    EPAXAssert(instInsnCopies.empty(), "Already created "
                    "copies of the instrumented instruction!");

                    if (saveRegTo) { 
                        InstrumentationInstruction* restoreRegInsn = 
                          InstrumentationInstruction::
                          createInstrumentationInstruction(
                          getRestoreJumpRegString(regToJumpTo), 
                          currInstAddr, instPt);
                        instPt->addInstrumentationInsn(restoreRegInsn);
                        currInstAddr += restoreRegInsn->getNumBytes();
                    }

                    std::vector<uint8_t> insnBytes;
                    uint32_t numJumpInsns = jumpInsns.size();
                    bool needsTrampolineBack = longJumpTo;

                    // Go through instructions and replace them
                    for (uint32_t jidx = 0; jidx < numJumpInsns; jidx++) {
                        // Make a copy of the instruction we're going to
                        // replace
                        DetailedInstruction* original = instrumentedBlock->
                          getInstruction(indexInBBL + jidx);
                        InstrumentationInstruction* copy =
                          InstrumentationInstruction::
                            createInstrumentationInstruction(original,
                            currInstAddr, instPt);
                        instInsnCopies.push_back(copy);
                        currInstAddr += copy->getNumBytes();
                        lastInstInsnIsReturn = (original->isReturn()) ? true :
                          false;

                        // Create instruction from the string
                        insnBytes.clear();
                        (void) InstructionBase::assembleFromString(insnBytes,
                          jumpInsns[jidx], original->getMemoryAddress());
                        // Note: just exchanges bytes
                        original->replaceInstruction(insnBytes);

                        // Ugh. Hack for now. If there is only one insn, 
                        // in the jump, then the trampoline back is set 
                        // just fine in Function.cpp
                        if (needsTrampolineBack) {
                            instPt->setTrampolineBackInsn(original);
                            // Can use original for this check since the
                            // replacement only replaces bytes and doesn't
                            // regenerate details
                            if (original->isUnconditionalBranch() && 
                              !original->isCall())
                                needsTrampolineBack = false;
                            else if (original->isReturn())
                                needsTrampolineBack = false;
                        }
                    }

                    // Trampoline back currently set to the last jump insn
                    // This is only accurate if we're saving a register.
                    // Otherwise, its the next instruction
                    if (!saveRegFrom && needsTrampolineBack) {
                        DetailedInstruction* lastJumpInsn = instPt->
                          getTrampolineBackInsn();
                        DetailedInstruction* nextInsn = instrumentedFunc->
                          findInstruction(lastJumpInsn->getMemoryAddress() + 
                          lastJumpInsn->getMemorySize());
                        EPAXAssert(IS_VALID_PTR(nextInsn), "Could not find "
                          "the next insn");
                        instPt->setTrampolineBackInsn(nextInsn);
                    }

                    // Add the instrumented instruction (and the rest of 
                    // the replaced instructions) to the inst pt
                    for (auto insnItr = instInsnCopies.begin(); insnItr != 
                      instInsnCopies.end(); insnItr++) {
                        instPt->addInstrumentationInsn(*insnItr);
                    }
                }
                EPAXAssert(!instInsnCopies.empty(), "Never created a "
                  "copy of the instrumented instruction! Abort!");

                // Save the jump register if we restored it
                if (saveRegFrom) { 
                    InstrumentationInstruction* saveRegInsn = 
                      InstrumentationInstruction::
                      createInstrumentationInstruction(
                      getSaveJumpRegString(regToJumpBack), currInstAddr,instPt);
                    instPt->addInstrumentationInsn(saveRegInsn);
                    currInstAddr += saveRegInsn->getNumBytes();
                }

                // Can't BL cuz we would need to save x30
                // If our instrumented insn is a return then we don't need to
                // add anymore code
                if (lastInstInsnIsReturn) {
                    continue;
                }
                
                //get trampolineBack address and create instrumentation insn
                //strings for jumping back
                DetailedInstruction* trampolineBack = instPt->getTrampolineBackInsn();
                EPAXAssert(IS_VALID_PTR(trampolineBack), 
                  "If the instrumented insn isn't a return, we should know "
                  "where to jump back to. ");
                uint64_t trampolineBackAddress = 
                  trampolineBack->getMemoryAddress();

                jumpInsns.clear();
                bool longJumpBack = generateUnconditionalJump(jumpInsns, 
                  currInstAddr, trampolineBackAddress, regToJumpBack);

                EPAXAssert(longJumpTo == longJumpBack, "This algorithm "
                  "assumes that we will only long jump back if we long "
                  "jumped to the inst pt!");

                // Add jumpInsns to inst pt
                for (auto jumpInsn = jumpInsns.begin(); jumpInsn !=
                  jumpInsns.end(); jumpInsn++) {
                    currInsn = InstrumentationInstruction::
                      createInstrumentationInstruction((*jumpInsn),
                      currInstAddr, instPt);
                    instPt->addInstrumentationInsn(currInsn);
                    currInstAddr += 4;
                }
            }

            // Reset the size of the init section:
            uint64_t newSize = currInstAddr - instSection->getVirtAddr();
            instSection->setSize(newSize);
            // Reset the size of the text segment:
            ProgramHeader* instSegment = getInstrumentationSegment();
            EPAXAssert(IS_VALID_PTR(instSegment), "Could not find "
              "instrumentation segment.");
            newSize = currInstAddr - instSegment->getVaddr();
            instSegment->setFSize(newSize);
            instSegment->setMSize(newSize);
        }

        void InstrumentedElfBinary::setUpInstrumentationVariables() {
            // First merge instrumentation points! This is more important for
            // dynamic instrumentation points since we will set up an array
            // variable based on the dynamic data. Since some dynamic data
            // will be rendered useless by merging, let's just merge now.
            double ts, te; // timers (start and end)
            ts = EPAX::getTimeStamp();
            // User may have instrumented same point multiple times. Merge
            // the information into one point
            mergeSameInstrumentationPoints();
            te = EPAX::getTimeStamp();
            EPAXOut("EPAX Timing: merge inst pts: " << DEC(te - ts));
            ts = te;

            // Find address where we can continue adding instrumentation data
            uint64_t currInstAddr = getInstrumentedDataStartAddress() + 
              getInstrumentedDataSize();
            uint64_t currInstOffset = getInstrumentedDataStartOffset() +
              getInstrumentedDataOffsetSize();

            // Create a dummy instrumentation point for keeping instrumentation
            // for initializing variables at runtime
            InstrumentationPoint dummyPt = InstrumentationPoint(this,
              INVALID_PTR, InsnPosition_INVLD);

            // Allocate each variable
            InstrumentationVariable* dynCountVar = INVALID_PTR;
            InstrumentationVariable* dynArrayVar = INVALID_PTR;
            for (uint64_t idx = 0; idx < instrumentationVars->size(); idx++) {
                InstrumentationVariable* instVar = 
                  instrumentationVars->at(idx);
                EPAXAssert(IS_VALID_PTR(instVar), "Could not find "
                  "instrumentation variable.");

                // Set variable location
                instVar->setStartAddr(currInstAddr);
                instVar->setFileOffset(currInstOffset);

                // Find next address based off of size of variable
                currInstAddr = getNextAlignedAddress(instVar->getStartAddr() +
                  instVar->getVariableSize(), sizeof(uint64_t));
                currInstOffset = getNextAlignedAddress(
                  instVar->getFileOffset() + instVar->getVariableSize(), 
                  sizeof(uint64_t));

                if (instVar->isName("_internal_EPAX_dynamicCount"))
                    dynCountVar = instVar;
                if (instVar->isName("_internal_EPAX_dynamicArray"))
                    dynArrayVar = instVar;
            }

            // Initialize variables created for dynamic instrumentation
            if (useDynamicInst) {
                // Initialize dynamic count to the number of dynamics
                EPAXAssert(IS_VALID_PTR(dynCountVar), "Could not find an "
                  "instrumentation variable that describes the dynamic count.");
                dynCountVar->initialize(0, dynamicData->size());
                // Initialize dynamic array to the start of the dynamics
                EPAXAssert(IS_VALID_PTR(dynArrayVar), "Could not find an "
                  "instrumentation variable that describes the dynamics "
                  "array.");
                dynArrayVar->initialize(0, currInstAddr);
                std::stringstream dummyStream;

                // Adjust DynInst** (if offset is required, ptr will be wrong)
                dummyPt.addMoveValueIntoRegCommand(EPAXRegister_x1,
                  currInstAddr);
                dummyPt.addLoadAddrCommand(EPAXRegister_x2, dynArrayVar, 0);
                dummyStream.str("");
                dummyStream << "ldr x3, [x2]";
                dummyPt.addSimpleCommand(dummyStream.str());
                dummyStream.str("");
                dummyStream << "str x1, [x2]";
                dummyPt.addSimpleCommand(dummyStream.str());

                // Calculate offset
                dummyStream.str("");
                dummyStream << "sub x3, x1, x3";
                dummyPt.addSimpleCommand(dummyStream.str());

                // Allocate the dynamics
                for (uint64_t idx = 0; idx < dynamicData->size(); idx++) {
                    DynamicInstrumentationData* instVar = dynamicData->at(idx);
                    EPAXAssert(IS_VALID_PTR(instVar), "Could not find "
                      "instrumentation variable.");

                    // Set variable location
                    instVar->setStartAddr(currInstAddr);
                    instVar->setFileOffset(currInstOffset);

                    // Adjust the dynamic pointers using the calculated offset
                    // (stored in x3 -- only necessary for pie binaries)
                    dummyPt.addLoadAddrCommand(EPAXRegister_x2, instVar, 0);
                    dummyStream.str("");
                    dummyStream << "ldr x1, [x2]";
                    dummyPt.addSimpleCommand(dummyStream.str());
                    dummyStream.str("");
                    dummyStream << "add x1, x1, x3";
                    dummyPt.addSimpleCommand(dummyStream.str());
                    dummyStream.str("");
                    dummyStream << "str x1, [x2]";
                    dummyPt.addSimpleCommand(dummyStream.str());

                    // Find next address based off of size of variable
                    currInstAddr = getNextAlignedAddress(instVar->getStartAddr()
                      + instVar->getVariableSize(), sizeof(uint64_t));
                    currInstOffset = getNextAlignedAddress(
                      instVar->getFileOffset() + instVar->getVariableSize(),
                      sizeof(uint64_t));
                }

                // Adjust all other pointers with offset stored in x3
                std::set<uint64_t> ptrOffsets;
                for (uint64_t idx = 0; idx < instrumentationVars->size();
                  idx++) {
                    InstrumentationVariable* instVar =
                      instrumentationVars->at(idx);
                    EPAXAssert(IS_VALID_PTR(instVar), "Could not find "
                      "instrumentation variable.");
                    ptrOffsets.clear();
                    instVar->getPointerLocations(ptrOffsets);
                    for (auto oItr = ptrOffsets.begin(); oItr !=
                      ptrOffsets.end(); oItr++) {
                        dummyPt.addLoadAddrCommand(EPAXRegister_x2, instVar,
                          (*oItr));
                        dummyStream.str("");
                        dummyStream << "ldr x1, [x2]";
                        dummyPt.addSimpleCommand(dummyStream.str());
                        dummyStream.str("");
                        dummyStream << "add x1, x1, x3";
                        dummyPt.addSimpleCommand(dummyStream.str());
                        dummyStream.str("");
                        dummyStream << "str x1, [x2]";
                        dummyPt.addSimpleCommand(dummyStream.str());
                    }
                }
            } // if dynamic inst pts

            // Update initialization inst points (initPtItr) with the pointer
            // adjustment code (newCommands) by adding the code to the front
            // of the initialization inst point. The commands can only be added
            // to a single inst pt. If there is more than one (e.g. in a
            // shared library with no clear start), then we need to create a
            // copy of the code before adding them.
            std::vector<InstrumentationPoint*> initPts;
            getInitializationPoints(initPts);
            std::vector<InstrumentationCommand*>* newCommands =
              dummyPt.getCommands();
            // Only do runtime initialization if this is position-independent
            // code. Otherwise, it is a waste of time/space to re-initialize
            if (isSharedObject()) {
                auto initPtItr = initPts.begin();
                (*initPtItr)->addCommandsToFront(newCommands);
                initPtItr++;
                std::vector<InstrumentationCommand*> copyOfCommands;
                // If there is more than one initialization point, then make
                // copies of the commands and add those
                while(initPtItr != initPts.end()) {
                    copyOfCommands.clear();
                    dummyPt.getCopyOfCommands(copyOfCommands);
                    (*initPtItr)->addCommandsToFront(&copyOfCommands);
                    initPtItr++;
                }
            }
            newCommands->clear();
  
            // Set size of data section
            setInstrumentedDataSize(currInstAddr - 
              getInstrumentedDataStartAddress());
            setInstrumentedDataOffsetSize(currInstOffset - 
              getInstrumentedDataStartOffset());

            // Set the start of the text section:
            setInstrumentedTextStartAddress(currInstAddr);
            setInstrumentedTextStartOffset(currInstOffset);
        }

        // When we add data to a section, the sections following it need to 
        // be moved. Push the sections back by updating their offsets
        void InstrumentedElfBinary::updateSectionOffsets(SectionHeader* 
          increasedSectionHeader) {
            // Move all sections after the given section and before the 
            // text section
            SectionHeader* textSection = getFirstTextSection();
            std::map<uint64_t, uint64_t> changedAddresses;
            for (auto i = increasedSectionHeader->getIndex() + 1; i < 
              textSection->getIndex(); i++) {
                SectionHeader* sectionToMove = sections->at(i);
                SectionHeader* previousSection = sections->at(i - 1);
                uint64_t moveBy = previousSection->getFOffset() +
                  previousSection->getSize();
                uint64_t nextOffset = getNextAlignedAddress(moveBy,
                  sectionToMove->getAlignment());
                // If we no longer would be overwriting a section, then
                // we are done
                if (nextOffset <= sectionToMove->getFOffset())
                    break;
                uint64_t originalAddress = sectionToMove->getVirtAddr();
                uint64_t nextAddress = (originalAddress -
                  sectionToMove->getFOffset()) + nextOffset;
                changedAddresses[originalAddress] = nextAddress;
                sectionToMove->setFOffset(nextOffset);
                sectionToMove->setVirtAddr(nextAddress);

                // If the section we moved is the dynamic string table,
                // update the offset
                if (dynamicStringTable->getIndex() == i)
                    dynamicStringTable->setFileOffset(sectionToMove->
                      getFOffset());

                // If the section we moved is the hash table, update the offset
                for (auto it = hashTables.begin(); it != hashTables.end(); 
                  it++) {
                    ElfHashTable* hashTable = (*it);
                    if (hashTable->getIndex() == i)
                        hashTable->setFileOffset(sectionToMove->getFOffset());
                }

                // If the section we moved is the symbol versioning table,
                // update the offset
                if (symbolVersionTable->getIndex() == i)
                    symbolVersionTable->setFileOffset(sectionToMove->
                      getFOffset());

                if (gotPLT->getIndex() == i) {
                    gotPLT->setFileOffset(sectionToMove->getFOffset());
                    gotPLT->moveEntriesToFileOffset(sectionToMove->
                      getFOffset());
                }
            } 

            // If a dynamic points to a changed section, update it
            dynamicTable->updateAddresses(changedAddresses);

            // If relocation tables moved, then the relocation offsets 
            // need to be updated too
            for (auto it = reltabs->begin(); it != reltabs->end(); it++) {
                ElfRelocationTable* relTable = (ElfRelocationTable*) (*it);
                SectionHeader* shdr = sections->at(relTable->getIndex());
                relTable->moveRelocationsToFileOffset(shdr->getFOffset());
            }

            // If symbol tables moved, then the symbol offsets need to 
            // be updated too
            for (auto it = symtabs->begin(); it != symtabs->end(); it++) {
                ElfSymbolTable* symTable = (ElfSymbolTable*)(*it);
                SectionHeader* shdr = sections->at(symTable->getIndex());
                symTable->moveSymbolsToFileOffset(shdr->getFOffset());
            }

            // Then potentially move the Section Header Table, which is 
            // located before the first text section
            SectionHeader* previousSection = sections->at(textSection->
              getIndex() - 1);
            uint64_t moveBy = previousSection->getFOffset() +
              previousSection->getSize();
            uint64_t nextOffset = getNextAlignedAddress(moveBy,
              previousSection->getAlignment());
            if (nextOffset > fileheader->getSecTableOffset()) {
                fileheader->setSecTableOffset(nextOffset);
                for (auto itr = sections->begin(); itr != sections->end();
                  itr++) {
                    SectionHeader* currHeader = (*itr);
                    currHeader->setFileOffset(nextOffset);
                    nextOffset += fileheader->getShdrSize();
                }
            }
        }

        // If there is not enough room to extend the text segment, we need
        // to insert a wedge. This involves shifting all virtual addresses up
        // by the given amount (but the offsets do not change)
        // To do this, we need to update the addresses that are used by the
        // ELF structures:
        //   1. The entry point
        //   2. The addresses in the program header table
        //   3. The addresses in the section header table
        //   4. The symbols
        //   5. The dynamics referencing addresses
        //   6. The entries in the global offset table
        // We also need to update addresses in our internal EPAX objects:
        //   1. Relocation Tables and relocations
        //   2. Symbol Tables and symbols
        //   3. The global offset table and its entries
        //   4. String tables
        //   5. Functions, Basic Blocks, and Instructions
        //   6. Links
        void InstrumentedElfBinary::wedge(uint64_t wedgeSize) {
            ProgramHeader* textSegment = getFirstTextSegment();

            // Figure out the new address for our text segment
            uint64_t newTextSegmentAddress = getNextAlignedAddress(wedgeSize +
              textSegment->getVaddr(), textSegment->getAlignment());
            uint64_t oldTextSegmentAddress = textSegment->getVaddr();
            EPAXAssert(newTextSegmentAddress > oldTextSegmentAddress, "Did not "
              "find an address to wedge text segment to");
            uint64_t addressDifference = newTextSegmentAddress -
              oldTextSegmentAddress;
            EPAXAssert(addressDifference > 0, "Something went wrong calculating"
              " the new address for the text segment");

            // 1. Update the entry point
            fileheader->setStartAddr(fileheader->getStartAddr() +
              addressDifference);

            // 2. Update the address for each segment in the program header
            // table
            for (auto it = segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                // If this segment does not have a size, just ignore it
                if (phdr->getMSize() == 0)
                    continue;

                // Update the addresses for each segment
                phdr->setVaddr(phdr->getVaddr() + addressDifference);
                phdr->setPaddr(phdr->getPaddr() + addressDifference);
            }

            // 3. Update address for each section in the section header table
            for (auto it = sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                // If the section is at address 0, don't move it
                if (shdr->getVirtAddr() == 0)
                    continue;

                // Update the address of the section entry
                shdr->setVirtAddr(shdr->getVirtAddr() + addressDifference);
            }

            // 4. Update the symbols
            // Note: Update the class internals here (2)
            for (auto it = symtabs->begin(); it != symtabs->end(); it++) {
                ElfSymbolTable* symTab = (ElfSymbolTable*)(*it);
                EPAXAssert(IS_VALID_PTR(symTab), "Could not find symbol table");
                symTab->wedgeMemoryAddress(addressDifference);

                for (uint32_t symIdx = 0; symIdx < symTab->countSymbols();
                  symIdx++) {
                    ElfSymbol* sym = (ElfSymbol*)symTab->getSymbol(symIdx);
                    sym->wedgeMemoryAddress(addressDifference);
                    // If this symbol is an address (i.e. not 0) then update it
                    if (sym->getValue())
                        sym->setValue(sym->getValue() + addressDifference);
                }
            }

            EPAXAssert(IS_VALID_PTR(dynamicTable), "Is there a dynamic table?");
            // 5. The dynamic table has links to some section and needs to be
            // updated
            for (auto dynIdx = 0; dynIdx < dynamicTable->countDynamics();
              dynIdx++) {
                ElfDynamic* dyn = (ElfDynamic*)dynamicTable->getDynamic(dynIdx);
                // Update dynamics that hold address values
                if (dyn->isAddressDynamic() && (dyn->getAddrValue() != 0))
                    dyn->setAddrValue(dyn->getAddrValue() + addressDifference);
            }

            // 6. Update the global offset table entries
            // Note: Update the class internals here (3)
            for (auto i = 0; i < gotPLT->countEntries(); i++) {
                ElfGlobalOffsetEntry* gotEntry = gotPLT->getEntry(i);
                gotEntry->wedgeMemoryAddress(addressDifference);
                if (gotEntry->getValue() > 0)
                    gotEntry->setValue(gotEntry->getValue() +
                      addressDifference);
            }

            // Next: Update internal objects

            // 1. Update RelocationTables and the relocations
            for (auto it = reltabs->begin(); it != reltabs->end(); it++) {
                RelocationTable* relTab = (*it);
                relTab->wedgeMemoryAddress(addressDifference);
                for (auto i = 0; i < relTab->countRelocations(); i++) {
                    ElfRelocation* r = (ElfRelocation*)relTab->getRelocation(i);
                    r->wedge(addressDifference);
                }
            }

            // 2. Update Symbol Tables and the symbols (this was done earlier)

            // 3. Update the GOT and its entries
            // Note: Entries were updated earlier
            gotPLT->wedgeMemoryAddress(addressDifference);

            // 4. Update StringTables
            for (auto it = strtabs->begin(); it != strtabs->end(); it++) {
                StringTable* strTab = (*it);
                strTab->wedgeMemoryAddress(addressDifference);
            }

            // 5. Update Functions -- Will update blocks and insns
            pltStubFunction->wedge(addressDifference);
            for (auto it = functions->begin(); it != functions->end(); it++) {
                Function* func = (Function*)(*it);
                func->wedge(addressDifference);
            }

            // 6. Update Links -- This must be done after all instructions are
            // updated
            for (auto it = functions->begin(); it != functions->end(); it++) {
                Function* func = (Function*)(*it);
                for (auto i = 0; i < func->countLinks(); i++) {
                    Link* l = func->getLink(i);
                    l->refresh();
                }
            }
        }

        // An instrumented elf binary doesn't necessarily make the same 
        // assumptions that we make for a regular binary. Thus, we create a 
        // verification function that's similar to the ElfBinary::verify()
        // function
        bool InstrumentedElfBinary::verify(){
            // check that file header exists and is in the correct format
            EPAXAssert(IS_VALID_PTR(fileheader), "File header should exist");
            EPAXAssert(fileheader->verifyFormat(), "File header does not have "
              "correct format");

            // verify that the # of segments is consistent w/ file header
            EPAXAssert(segments->size() == fileheader->getSegmentCount(),
              "Number of segments (internal) does not match file header segment"
              " count");
            // verify that the # of sections is consistent w/ file header
            EPAXAssert(sections->size() == fileheader->getSectionCount(),
              "Number of segments (internal) does not match file header segment"
              " count");

            // verify that there are up to 2 text and 1 data segments
            int32_t foundTextSegments = 0;
            int32_t foundDataSegments = 0;
            for (std::vector<ProgramHeader*>::const_iterator it = 
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                // If this segment is a loadable program segment then it 
                // contains text or data
                if (phdr->getSegmentType() == PT_LOAD) {
                    if(phdr->isExec() && phdr->isRead()) {
                        foundTextSegments++;
                    } else if (phdr->isRead() && phdr->isWrite()) {
                        foundDataSegments++;
                    } else {
                        EPAXOut("isExec() = " << phdr->isExec());
                        EPAXOut("isRead() = " << phdr->isRead());
                        EPAXOut("isWrite() = " << phdr->isWrite());
                        EPAXDie("Found segment with loadable with loadable "
                          "attributes, but does not have properties of a text "
                          "or data segment.");
                        return false;
                    }
                }
            }
            EPAXAssert(foundTextSegments <= 2, "Instrumented binaries cannot "
              "have more than 2 text segments.");
            EPAXAssert(foundTextSegments > 0, "Instrumented binaries must "
              "have at least 1 text segment.");
            EPAXAssert(foundDataSegments == 1, "Instrumented binaries must "
              "have exactly 1 data segment.");

            // verify that there is only one program interpreter segment
            bool foundInterpSegment = false;
            ProgramHeader* interpSegment;
            for (std::vector<ProgramHeader*>::const_iterator it =
              segments->begin(); it != segments->end(); it++) {
                ProgramHeader* phdr = (ProgramHeader*)(*it);
                EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                if (phdr->getSegmentType() == PT_INTERP) {
                    EPAXAssert(!foundInterpSegment, "Cannot have more than one "
                      "program interpreter segment.");
                    foundInterpSegment = true;
                    interpSegment = phdr;
                }
            }

            // TODO: Do we care to distinguish between static v dynamic linked?             // TODO: PEBIL enforced a constraint that a PT_INTERP segment had 
            // to preceed any loadable segment, but this doesn't appear to be 
            // true for segments. It DOES appear to be true for sections.
            /* // verify that the interpreter segment comes before any loadable
            // segment
            if (foundInterpSegment) {
                for (std::vector<ProgramHeader*>::const_iterator it = 
                  segments->begin(); it != segments->end(); it++) {
                    ProgramHeader* phdr = (ProgramHeader*)(*it);
                    EPAXAssert(IS_VALID_PTR(phdr), "Segment does not exist");
                    if (phdr->getSegmentType() == PT_LOAD) {
                        EPAXOut << "INTERP = " << HEX(interpSegment->getVaddr()) << ENDL;
                        EPAXOut << "LOAD = " << HEX(phdr->getVaddr()) << ENDL;
                        EPAXAssert(interpSegment->getVaddr() < phdr->getVaddr(),
                          "Program interpreter segment must preceed any \
                          loadable segment.");
                    }
                }
            }
            */

            // Verfiy that address ranges for each section do not overlap
            // Format:
            //    1. ELF header
            //    2. Program header table
            //    3. Section 1
            //    .....
            //    n. Section header table
            // For now, only enforce that ranges do not overlap (not order)
            // First, add all ranges. Then, go through (ordered) map and test
            // that range does not overlap with preceeding element

            // Create map that is ordered by first address, and value is the 
            // section size
            std::map<uint64_t, uint64_t, addrRangeCompare> addrRanges;
            // Add Elf File Header
            addrRanges[0] = fileheader->getSize();
            // Add Program header table
            addrRanges[fileheader->getSegTableOffset()] = 
              fileheader->getPhdrSize() * fileheader->getSegmentCount();
            // Add Section header table
            addrRanges[fileheader->getSecTableOffset()] = 
              fileheader->getShdrSize() * fileheader->getSectionCount();
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                SectionHeader* shdr = (SectionHeader*)(*it);
                // First section is NULL section with size 0
                if (it == sections->begin()) {
                    EPAXAssert(shdr->getSize() == 0, "First section should be "
                      "NULL section with size 0");
                    continue;
                }
                EPAXAssert(IS_VALID_PTR(shdr), "Section does not exist");
                EPAXAssert(shdr->getSize() > 0, "Section size must be greater "
                  "than 1");
                EPAXAssert(shdr->getFileOffset() > 0, "Section should not have "
                  "offset of 0");
                // Access by file offset, not virtual address. Sections that 
                // will not appear in the memory image of a process will have an
                // address of 0. Also, if the section type is SHT_NOBITS then it
                // occupies no space in the file. So do not add to the map.
                if (shdr->getType() != SHT_NOBITS) {
                    addrRanges[shdr->getFOffset()] = shdr->getSize();
                }
            }

            uint64_t prevAddr = 0; 
            uint64_t prevSize = 0;
            for (std::map<uint64_t, uint64_t>::const_iterator it =
              addrRanges.begin(); it != addrRanges.end(); it++) {
                if (it == addrRanges.begin()) {
                    prevAddr = it->first;
                    prevSize = it->second; 
                    continue;
                }
                uint64_t currAddr = it->first;
                uint64_t currSize = it->second;
                if (currAddr < prevAddr + prevSize) {
                    EPAXErr << "Address range [" << HEX(currAddr) << ", " <<
                      HEX(currAddr+currSize) << ") intersects address range [" 
                      << HEX(prevAddr) << ", " << HEX(prevAddr+prevSize) << ")"
                      << ENDL;
                    EPAXDie("Section address ranges should not intersect");
                }
                prevAddr = currAddr;
                prevSize = currSize;
                
            }

            // Verify each segment
            for (std::vector<ProgramHeader*>::const_iterator it =
              segments->begin(); it != segments->end(); it++) {
                if (!((ProgramHeader*)(*it))->verify()) {
                    EPAXDie("Could not verify segment");
                }
            }

            // Verify each section
            for (std::vector<SectionHeader*>::const_iterator it =
              sections->begin(); it != sections->end(); it++) {
                if (!((SectionHeader*)(*it))->verify()) {
                    EPAXDie("Could not verify section");
                }
            }
        
            // Done!
            return true;
        }

        void InstrumentedElfBinary::deleteOriginals() {
            for (auto it = functions->begin();it != functions->end();it++) {
                InstrumentedFunction* instFunc = (InstrumentedFunction*)(*it);
                instFunc->deleteOriginals();
            }
        }

        ElfBinary32::ElfBinary32(std::string n)
            : ElfBinary(n)
        {
            fileheader = new FileHeader32(this, 0);
        }

        BinaryFormat ElfBinary32::getFormat() {
            return BinaryFormat_Elf32;
        }

        ElfBinary64::ElfBinary64(std::string n)
            : ElfBinary(n)
        {
            fileheader = new FileHeader64(this, 0);
        }

        BinaryFormat ElfBinary64::getFormat() {
            return BinaryFormat_Elf64;
        }

        InstrumentedElfBinary32::InstrumentedElfBinary32(std::string n)
            : InstrumentedElfBinary(n)
        {
            fileheader = new FileHeader32(this, 0);
            original = new ElfBinary32(n);
        }

        BinaryFormat InstrumentedElfBinary32::getFormat() {
            return BinaryFormat_Elf32;
        }

        BinaryFormat InstrumentedElfBinary64::getFormat() {
            return BinaryFormat_Elf64;
        }

        InstrumentedElfBinary64::InstrumentedElfBinary64(std::string n)
            : InstrumentedElfBinary(n)
        {
            fileheader = new FileHeader64(this, 0);
            original = new ElfBinary64(n);
        }

        InstrumentedElfBinary::~InstrumentedElfBinary() {
            if (IS_VALID_PTR(original)) {
                delete original;
            }
            if (IS_VALID_PTR(instrumentationFunctions)) {
                while (instrumentationFunctions->size()) {
                    delete instrumentationFunctions->back();
                    instrumentationFunctions->pop_back();
                }
                delete instrumentationFunctions;
            }
            if (IS_VALID_PTR(instrumentationLibraries)) {
                while (instrumentationLibraries->size()) {
                    delete instrumentationLibraries->back();
                    instrumentationLibraries->pop_back();
                }
                delete instrumentationLibraries;
            }
            if (IS_VALID_PTR(instrumentationPoints)) {
                while (instrumentationPoints->size()) {
                    delete instrumentationPoints->back();
                    instrumentationPoints->pop_back();
                }
                delete instrumentationPoints;
            }
            if (IS_VALID_PTR(instrumentationVars)) {
                while (instrumentationVars->size()) {
                    delete instrumentationVars->back();
                    instrumentationVars->pop_back();
                }
                delete instrumentationVars;
            }
            if (IS_VALID_PTR(dynamicData)) {
                delete dynamicData;
            }
            if (IS_VALID_PTR(relocatedFunctions)) {
                while (relocatedFunctions->size()) {
                    delete relocatedFunctions->back();
                    relocatedFunctions->pop_back();
                }
                delete relocatedFunctions;
            }
        }

        FileHeader::FileHeader(BaseBinary* b, uint64_t o, uint64_t s)
            : FileBase(b, 0, s),
              entry(INVALID_PTR)
        {
        }

        FileHeader::~FileHeader(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        uint64_t FileHeader32::getSecTableOffset(){
            return EHDR32_ENTRY->e_shoff;
        }

        uint64_t FileHeader64::getSecTableOffset(){
            return EHDR64_ENTRY->e_shoff;
        }

        uint32_t FileHeader32::getShdrSize(){
            return EHDR32_ENTRY->e_shentsize;
        }

        uint32_t FileHeader64::getShdrSize(){
            return EHDR64_ENTRY->e_shentsize;
        }

        uint64_t FileHeader32::getSegTableOffset(){
            return EHDR32_ENTRY->e_phoff;
        }

        uint64_t FileHeader64::getSegTableOffset(){
            return EHDR64_ENTRY->e_phoff;
        }

        uint32_t FileHeader32::getSize(){
            return EHDR32_ENTRY->e_ehsize;
        }

        uint32_t FileHeader64::getSize(){
            return EHDR64_ENTRY->e_ehsize;
        }

        uint32_t FileHeader32::getPhdrSize(){
            return EHDR32_ENTRY->e_phentsize;
        }

        uint32_t FileHeader64::getPhdrSize(){
            return EHDR64_ENTRY->e_phentsize;
        }

        uint32_t FileHeader32::getShdrStringIndex(){
            return EHDR32_ENTRY->e_shstrndx;
        }

        uint32_t FileHeader64::getShdrStringIndex(){
            return EHDR64_ENTRY->e_shstrndx;
        }

        uint32_t FileHeader32::getSectionCount(){
            return EHDR32_ENTRY->e_shnum;
        }

        uint32_t FileHeader64::getSectionCount(){
            return EHDR64_ENTRY->e_shnum;
        }

        uint32_t FileHeader32::getSegmentCount(){
            return EHDR32_ENTRY->e_phnum;
        }

        uint32_t FileHeader64::getSegmentCount(){
            return EHDR64_ENTRY->e_phnum;
        }

        uint32_t FileHeader32::getFileType(){
            return EHDR32_ENTRY->e_type;
        }

        uint32_t FileHeader64::getFileType(){
            return EHDR64_ENTRY->e_type;
        }

        void FileHeader32::incrementSectionCount(){
            EHDR32_ENTRY->e_shnum++;
        }

        void FileHeader64::incrementSectionCount(){
            EHDR64_ENTRY->e_shnum++;
        }

        void FileHeader32::incrementSegmentCount(){
            EHDR32_ENTRY->e_phnum++;
        }

        void FileHeader64::incrementSegmentCount(){
            EHDR64_ENTRY->e_phnum++;
        }

        void FileHeader32::setSecTableOffset(uint64_t offset){
            EHDR32_ENTRY->e_shoff = offset;
        }

        void FileHeader64::setSecTableOffset(uint64_t offset){
            EHDR64_ENTRY->e_shoff = offset;
        }

        void FileHeader32::setStartAddr(uint64_t addr){
            EHDR32_ENTRY->e_entry = addr;
        }

        void FileHeader64::setStartAddr(uint64_t addr){
            EHDR64_ENTRY->e_entry = addr;
        }

        FileHeader32::FileHeader32(BaseBinary* b, uint64_t o)
            : FileHeader(b, o, sizeof(Elf32_Ehdr))
        {
            entry = (rawbyte_t*)new Elf32_Ehdr();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        FileHeader64::FileHeader64(BaseBinary* b, uint64_t o)
            : FileHeader(b, o, sizeof(Elf64_Ehdr))
        {
            entry = (rawbyte_t*)new Elf64_Ehdr();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        uint64_t FileHeader32::getStartAddr(){
            return EHDR32_ENTRY->e_entry;
        }

        uint64_t FileHeader64::getStartAddr(){
            return EHDR64_ENTRY->e_entry;
        }

        bool FileHeader32::verify(){
            if (EHDR32_ENTRY->e_ident[EI_MAG0] == ELFMAG0 &&
                EHDR32_ENTRY->e_ident[EI_MAG1] == ELFMAG1 &&
                EHDR32_ENTRY->e_ident[EI_MAG2] == ELFMAG2 &&
                EHDR32_ENTRY->e_ident[EI_MAG3] == ELFMAG3){

                if (EHDR32_ENTRY->e_ident[EI_CLASS] == ELFCLASS32){
                    return true;
                }
            }

            return false;
        }
  
        bool FileHeader32::verifyFormat(){
            if (EHDR32_ENTRY->e_ident[EI_MAG0] == ELFMAG0 &&
                EHDR32_ENTRY->e_ident[EI_MAG1] == ELFMAG1 &&
                EHDR32_ENTRY->e_ident[EI_MAG2] == ELFMAG2 &&
                EHDR32_ENTRY->e_ident[EI_MAG3] == ELFMAG3){

                if (EHDR32_ENTRY->e_ident[EI_CLASS] == ELFCLASS32){
                    return true;
                }
            }

            return false;
        }

        bool FileHeader64::verify(){
            if (EHDR64_ENTRY->e_ident[EI_MAG0] == ELFMAG0 &&
                EHDR64_ENTRY->e_ident[EI_MAG1] == ELFMAG1 &&
                EHDR64_ENTRY->e_ident[EI_MAG2] == ELFMAG2 &&
                EHDR64_ENTRY->e_ident[EI_MAG3] == ELFMAG3){

                if (EHDR64_ENTRY->e_ident[EI_CLASS] == ELFCLASS64){
                    return true;
                }
            }

            return false;
        }

        bool FileHeader64::verifyFormat(){
            if (EHDR64_ENTRY->e_ident[EI_MAG0] == ELFMAG0 &&
                EHDR64_ENTRY->e_ident[EI_MAG1] == ELFMAG1 &&
                EHDR64_ENTRY->e_ident[EI_MAG2] == ELFMAG2 &&
                EHDR64_ENTRY->e_ident[EI_MAG3] == ELFMAG3){

                if (EHDR64_ENTRY->e_ident[EI_CLASS] == ELFCLASS64){
                    return true;
                }
            }

            return false;
        }

        bool FileHeader32::isARM(){
            return (EHDR32_ENTRY->e_machine == EM_ARM); 
        }

        bool FileHeader64::isARM(){
            // TODO: have a good idea, but not totally sure what ARM64 looks like here
            return false;
        }

        bool ElfBinary::isExecutable(){
            return (fileheader->getFileType() == ET_EXEC);
        }

        bool ElfBinary::isSharedObject() {
            return (fileheader->getFileType() == ET_DYN);
        }

        void FileHeader::describe(){
            EPAXOut("format=elf" << TAB);
            EPAXOut("bits=" << DEC(getBits()));
            switch(getISA()){
#define CASE(__typ__) case EM_ ## __typ__: EPAXOut("isa=" << #__typ__ ); break
                CASE(SPARC);
                CASE(386);
                CASE(MIPS);
                CASE(PPC);
                CASE(PPC64);
                CASE(ARM);
                CASE(IA_64);
                CASE(X86_64);
                CASE(VAX);
                CASE(AARCH64);
            default:
                EPAXOut("isa=unknown");
                EPAXAssert(false, "Unkown ISA found: " << std::dec << getISA());
            }
        }

        void FileHeader::emit() {
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        uint32_t FileHeader32::getISA(){
            return EHDR32_ENTRY->e_machine;
        }

        uint32_t FileHeader64::getISA(){
            return EHDR64_ENTRY->e_machine;
        }

        uint32_t FileHeader32::getBits(){
            return 32;
        }

        uint32_t FileHeader64::getBits(){
            return 64;
        }

        ElfSymbol::ElfSymbol(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : Symbol(b, o, s, i),
              entry(INVALID_PTR),
              gnuBucket(0),
              gnuHash(0)
        {
        }

        ElfSymbol::~ElfSymbol(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        // Add the given symbols and put them in the symbol table
        void ElfSymbolTable::addSymbolsToTable(std::vector<ElfSymbol*>&
          newSymbols) {
            uint64_t offsetIncrement = getSizeOfSymbol();
            
            for (auto it = newSymbols.begin(); it != newSymbols.end(); it++) {
                ElfSymbol* newSymbol = *it;
                ElfSymbol* lastSymbol = (ElfSymbol*)symbols->back();
                newSymbol->setFileOffset(lastSymbol->getFileOffset() + 
                  offsetIncrement);
                newSymbol->setIndex(lastSymbol->getIndex() + 1);
                symbols->push_back(newSymbol);
            }
        }

        void ElfSymbolTable::emit() {
            // Emit each symbol in the symbol table
            for (std::vector<Symbol*>::const_iterator it = symbols->begin(); 
              it != symbols->end(); it++){
                ElfSymbol* symbol = (ElfSymbol*)(*it);
                symbol->emit();
            }
        }

        // Move first symbol in table to the given offset and then 
        // shift all the other symbols accordingly
        void ElfSymbolTable::moveSymbolsToFileOffset(uint64_t newOffset) {
            uint64_t nextOffset = newOffset;
            for (auto it = symbols->begin(); it != symbols->end();
              it++) {
                ElfSymbol* symbol = (ElfSymbol*)(*it);
                symbol->setFileOffset(nextOffset);
                nextOffset += symbol->getFileSize();
            }
        }

        void ElfSymbolTable::print(std::ostream& stream){
            stream << "ElfSymbolTable scn=" << DEC(getIndex()) << " count=" << DEC(countSymbols()) << ENDL;
            for (std::vector<Symbol*>::const_iterator it = symbols->begin(); it != symbols->end(); it++){
                ElfSymbol* sym = (ElfSymbol*)(*it);
                sym->print(stream);
            }
        }

        void ElfSymbolTable::sortForGnuHash(uint32_t firstSymIndex, uint32_t 
          numBuckets) {
            ElfSymbolVersionTable* versionTable = ((ElfBinary*)getBinary())->
              getSymbolVersionTable();
            uint64_t startingOffset = symbols->front()->getFileOffset();

            EPAXAssert(versionTable->getNumberOfSymbols() == symbols->size(), 
              "symbol version table does not match symbol table");
            for (auto i = 0; i < symbols->size(); i++) {
                EPAXAssert(symbols->at(i)->getIndex() == i, "symbol indices "
                  "out of order");
            }

            // Set hash and bucket for each symbol
            for (uint32_t i = firstSymIndex; i < symbols->size(); i++) {
                ElfSymbol* symbol = (ElfSymbol*)symbols->at(i);
                symbol->setHash(elf_gnu_hash(symbol->getName().c_str()));
                symbol->setBucket(symbol->getHash() % numBuckets);
            }

            // Make a copy of the symbols before sorting. We'll use this
            // to reset the relocations in the relocation table
            std::vector<Symbol*> copyOfSymbols;
            copyOfSymbols.insert(copyOfSymbols.begin(), symbols->begin(), 
              symbols->end());

            // Sort the symbols according to the new buckets
            std::sort(symbols->begin()+firstSymIndex, symbols->end(), 
              [](Symbol* a, Symbol* b) { return (*(ElfSymbol*)a) < 
              (*(ElfSymbol*)b); });

            // Reorder the symbol versions to match the order of the symbols
            // Reset symbol indices and file offsets while we're at it
            std::vector<uint32_t> indices;
            uint32_t currIndex = 0;
            uint64_t currentOffset = startingOffset;
            for (auto it = symbols->begin(); it != symbols->end(); it++) {
                indices.push_back((*it)->getIndex());
                (*it)->setIndex(currIndex);
                (*it)->setFileOffset(currentOffset);
                currIndex++;
                currentOffset += (*it)->getFileSize();
            }
            versionTable->reorderSymbols(indices);

            // Reset the symbol indices of the relocation tables
            ElfRelocationTable* relocationTable = ((ElfBinary*)getBinary())->
              getPLTTable();
            for (auto tableIndex = 0; tableIndex < getBinary()->
              countRelocationTables(); tableIndex++) {
                RelocationTable* relocationTable = getBinary()->
                  getRelocationTable(tableIndex);
                for (auto i = 0; i < relocationTable->countRelocations(); i++) {
                    ElfRelocation* relocation = (ElfRelocation*)
                      relocationTable->getRelocation(i);
                    uint32_t oldSymbol = relocation->getSymbolIndex();
                    uint32_t newSymbol = (copyOfSymbols[oldSymbol])->getIndex();
                    relocation->setSymbolIndex(newSymbol);
                }
            }
        }

        void ElfSymbol::emit(){
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        void ElfSymbol::print(std::ostream& stream){
            stream << TAB "[" << DEC(getIndex()) << "]";

            if (isFunction()){
                if (isThumbFunction()){
                    stream << "*T";
                } else {
                    stream << "*A";
                }
            }
            stream << TAB "val=" << HEX(getValue())
                      << TAB "size=" << DEC(getSize())
                      << TAB "nameIndex=" << DEC(getNameIndex())
                      << TAB "name=" << getName()
                      << TAB "hash=" << HEX(elf_gnu_hash(getName().c_str()))
                      << ENDL;
        }

        bool ElfSymbol::operator<(const ElfSymbol &b) {
            return ((*this).gnuBucket < b.gnuBucket);
        }

        ElfSymbol32::ElfSymbol32(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfSymbol(b, o, sizeof(Elf32_Sym), i)
        {
            entry = (rawbyte_t*)new Elf32_Sym();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        ElfSymbol64::ElfSymbol64(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfSymbol(b, o, sizeof(Elf64_Sym), i)
        {
            entry = (rawbyte_t*)new Elf64_Sym();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        uint64_t ElfSymbol32::getNameIndex(){
            return SYM32_ENTRY->st_name;
        }

        uint64_t ElfSymbol64::getNameIndex(){
            return SYM64_ENTRY->st_name;
        }

        uint64_t ElfSymbol32::getValue(){
            return SYM32_ENTRY->st_value;
        }

        uint64_t ElfSymbol64::getValue(){
            return SYM64_ENTRY->st_value;
        }

        uint32_t ElfSymbol32::getSize(){
            return SYM32_ENTRY->st_size;
        }

        uint32_t ElfSymbol64::getSize(){
            return SYM64_ENTRY->st_size;
        }

        uint32_t ElfSymbol32::getSection(){
            return SYM32_ENTRY->st_shndx;
        }

        uint32_t ElfSymbol64::getSection(){
            return SYM64_ENTRY->st_shndx;
        }

        uint32_t ElfSymbol32::getType(){
            return ELF32_ST_TYPE(SYM32_ENTRY->st_info);
        }

        uint32_t ElfSymbol64::getType(){
            return ELF64_ST_TYPE(SYM64_ENTRY->st_info);
        }

        uint32_t ElfSymbol32::getBinding(){
            return ELF32_ST_BIND(SYM32_ENTRY->st_info);
        }

        uint32_t ElfSymbol64::getBinding(){
            return ELF64_ST_BIND(SYM64_ENTRY->st_info);
        }

        uint64_t ElfSymbol32::getVisibility(){
            return SYM32_ENTRY->st_other;
        }

        uint64_t ElfSymbol64::getVisibility(){
            return SYM64_ENTRY->st_other;
        }

        void ElfSymbol32::setNameIndex(uint64_t i){
            SYM32_ENTRY->st_name = i;
        }

        void ElfSymbol64::setNameIndex(uint64_t i){
            SYM64_ENTRY->st_name = i;
        }

        void ElfSymbol32::setValue(uint64_t val){
            SYM32_ENTRY->st_value = val;
        }

        void ElfSymbol64::setValue(uint64_t val){
            SYM64_ENTRY->st_value = val;
        }

        void ElfSymbol32::setSection(uint32_t i){
            SYM32_ENTRY->st_shndx = i;
        }

        void ElfSymbol64::setSection(uint32_t i){
            SYM64_ENTRY->st_shndx = i;
        }

        void ElfSymbol32::setSize(uint32_t s){
            SYM32_ENTRY->st_size = s;
        }

        void ElfSymbol64::setSize(uint32_t s){
            SYM64_ENTRY->st_size = s;
        }

        void ElfSymbol32::setType(uint32_t t){
            SYM32_ENTRY->st_info = ELF32_ST_INFO(getBinding(), t);
        }

        void ElfSymbol64::setType(uint32_t t){
            SYM64_ENTRY->st_info = ELF64_ST_INFO(getBinding(), t);
        }

        void ElfSymbol32::setBinding(uint32_t b){
            SYM32_ENTRY->st_info = ELF32_ST_INFO(b, getType());
        }

        void ElfSymbol64::setBinding(uint32_t b){
            SYM64_ENTRY->st_info = ELF64_ST_INFO(b, getType());
        }

        void ElfSymbol32::setVisibility(uint64_t v){
            SYM32_ENTRY->st_other = v;
        }

        void ElfSymbol64::setVisibility(uint64_t v){
            SYM64_ENTRY->st_other = v;
        }

        SectionHeader* ElfSymbol::inSection(){
            ElfBinary* b = (ElfBinary*)getBinary();
            // First try index
            if (getSection() > 0) {
                return b->getSection(getSection());
            }
            // If address is not 0, figure out the section by the address
            if (getValue() > 0) {
                return b->getSectionWithAddr(getValue()); 
            }
            return INVALID_PTR;
            //return (getType() == STT_FUNC);
        }

        bool ElfSymbol::isFunction(){
            return (getType() == STT_FUNC);
        }

        bool ElfSymbol::isSection(){
            return (getType() == STT_SECTION);
        }

        bool ElfSymbol::isThumbFunction(){
            return (isFunction() && ADDRESS_IS_THUMB(getValue()));
        }

        uint64_t ElfSymbol::getFunctionAddress(){
            EPAXAssert(isFunction(), "This may only call this for function "
              "symbols");
            if (isThumbFunction()){
                return getValue() - 1;
            } else {
                return getValue();
            }
        }

        ElfRelocation::ElfRelocation(BaseBinary* b, uint64_t o, uint64_t s, 
          uint32_t i)
            : Relocation(b, o, s, i),
              entry(INVALID_PTR),
              gotEntry(INVALID_PTR),
              symbol(INVALID_PTR),
              withInstFunction(false),
              withPLTFunction(false),
              instFunction(INVALID_PTR),
              pltFunction(INVALID_PTR)
        {
        }

        ElfRelocation::~ElfRelocation(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        void ElfRelocation::emit(){ 
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        void ElfRelocation::print(std::ostream& stream){
            stream << TAB "[" << DEC(getIndex()) << "]";

            if (isPLTRelocation()){
                stream << "JUMP";
            } else {
                stream << "OTHER";
            }
            stream << TAB "addr=" << HEX(getAddress())
                      << TAB "SymInd=" << DEC(getSymbolIndex())
                      << ENDL;
        }

        InstrumentationFunction* ElfRelocation::getInstrumentationFunction() {
            EPAXAssert(hasInstrumentationFunction(), "Not an instrumentation "
              "function relocation");
            return instFunction;
        }

        Function* ElfRelocation::getPLTFunction() {
            EPAXAssert(hasPLTFunction(), "Not a PLT function relocation");
            return pltFunction;
        }

        void ElfRelocation::setInstrumentationFunction(InstrumentationFunction* 
          i) {
            EPAXAssert(!hasPLTFunction(), "Relocation already set with PLT "
              "function");
            withInstFunction = true;
            instFunction = i;
        }

        void ElfRelocation::setPLTFunction(Function* f) {
            EPAXAssert(!hasInstrumentationFunction(), "Relocation already set "
              "with instrumentation function");
            withPLTFunction = true;
            pltFunction = f;
        }

        void ElfRelocation::wedge(uint64_t wedgeSize) {
            wedgeMemoryAddress(wedgeSize);
            if (getAddress() > 0)
                setAddress(getAddress() + wedgeSize);
            if (isRelativeRelocation() && getAddend() > 0)
                setAddend(getAddend() + wedgeSize);
        }

        ElfRelocation32::ElfRelocation32(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfRelocation(b, o, sizeof(Elf32_Rela), i)
        {
            entry = (rawbyte_t*)new Elf32_Rela();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        ElfRelocation64::ElfRelocation64(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfRelocation(b, o, sizeof(Elf64_Rela), i)
        {
            entry = (rawbyte_t*)new Elf64_Rela();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        uint64_t ElfRelocation32::getAddress() {
            return RELA32_ENTRY->r_offset;
        }

        uint64_t ElfRelocation64::getAddress() {
            return RELA64_ENTRY->r_offset;
        }

        uint64_t ElfRelocation32::getInfo() {
            return RELA32_ENTRY->r_info;
        }

        uint64_t ElfRelocation64::getInfo() {
            return RELA64_ENTRY->r_info;
        }

        uint64_t ElfRelocation32::getSymbolIndex() {
            return ELF32_R_SYM(RELA32_ENTRY->r_info);
        }

        uint64_t ElfRelocation64::getSymbolIndex() {
            return ELF64_R_SYM(RELA64_ENTRY->r_info);
        }

        uint64_t ElfRelocation32::getRelType() {
            return ELF32_R_TYPE(RELA32_ENTRY->r_info);
        }

        uint64_t ElfRelocation64::getRelType() {
            return ELF64_R_TYPE(RELA64_ENTRY->r_info);
        }

        uint64_t ElfRelocation32::getAddend() {
            return RELA32_ENTRY->r_addend;
        }

        uint64_t ElfRelocation64::getAddend() {
            return RELA64_ENTRY->r_addend;
        }

        bool ElfRelocation32::isPLTRelocation() {
            // TODO Not sure this is right so break for now
            ShouldNotArrive;
            if (getRelType() == R_ARM_JUMP_SLOT) {
                return true;
            }
            return false;
        }

        bool ElfRelocation64::isPLTRelocation() {
            if (getRelType() == R_AARCH64_JUMP_SLOT) {
                return true;
            }
            return false;
        }

        bool ElfRelocation32::isRelativeRelocation() {
            ShouldNotArrive;
            return false;
        }

        bool ElfRelocation64::isRelativeRelocation() {
            if (getRelType() == R_AARCH64_RELATIVE) {
                return true;
            }
            return false;
        }

        void ElfRelocation32::setAddress(uint64_t a) {
            RELA32_ENTRY->r_offset = a;
        }

        void ElfRelocation64::setAddress(uint64_t a) {
            RELA64_ENTRY->r_offset = a;
        }

        void ElfRelocation32::setSymbolIndex(uint64_t i) {
            RELA32_ENTRY->r_info = ELF32_R_INFO(i, getRelType());
        }

        void ElfRelocation64::setSymbolIndex(uint64_t i) {
            RELA64_ENTRY->r_info = ELF64_R_INFO(i, getRelType());
        }

        void ElfRelocation32::setRelType(uint64_t t) {
            RELA32_ENTRY->r_info = ELF32_R_INFO(getSymbolIndex(), t);
        }

        void ElfRelocation64::setRelType(uint64_t t) {
            RELA64_ENTRY->r_info = ELF64_R_INFO(getSymbolIndex(), t);
        }

        void ElfRelocation32::setAddend(uint64_t a) {
            RELA32_ENTRY->r_addend = a;
        }

        void ElfRelocation64::setAddend(uint64_t a) {
            RELA64_ENTRY->r_addend = a;
        }

        ElfStringTable::ElfStringTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : StringTable(b, o, fs, ma, ms, i, n),
              entry(INVALID_PTR)
        {
            entry = new rawbyte_t[getFileSize()];
            bzero(entry, getFileSize());
            getInputFile()->getBytes(getFileOffset(), getFileSize(), entry);
        }

        ElfStringTable::~ElfStringTable(){
            if (IS_VALID_PTR(entry)){
                delete[] entry;
            }
        }

        // Returns offset of the new string
        uint64_t ElfStringTable::addStringToTable(std::string newString) {
            uint64_t newOffset = getFileSize();
            uint64_t strLength = newString.length();
            setFileSize(newOffset + strLength + 1);

            rawbyte_t* newEntry = new rawbyte_t[getFileSize()];
            memcpy(newEntry, entry, newOffset);
            memcpy(newEntry + newOffset, newString.c_str(), strLength);
            newEntry[newOffset + strLength] = '\0';
            delete[] entry;
            entry = newEntry;

            return newOffset;            
        }

        void ElfStringTable::emit() {
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        char* ElfStringTable::getStringAt(uint32_t i){
            EPAXAssert(i < getFileSize(), "StringTable index (" << DEC(i) 
              << ") out of bounds (" << DEC(getFileSize()) << ")");
            return (char*)&(entry[i]);
        }

        void ElfStringTable::print(std::ostream& stream){
            stream << "ElfStringTable scn=" << DEC(getIndex()) << ENDL;
            uint32_t cur = 1;
            while (cur < getFileSize()){
                char* t = getStringAt(cur);
                stream << TAB << "[" << DEC(cur) << "]" << TAB << t << ENDL;
                cur += strlen(t) + 1;
            }
        }

        ElfSymbolTable::ElfSymbolTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n, ElfStringTable* st)
            : SymbolTable(b, o, fs, ma, ms, i, n),
              stringtab(NULL)
        {
            stringtab = st;
            EPAXAssert(IS_VALID_PTR(stringtab), "A symbol table in ELF requires"
              " a valid string table");

            uint32_t tablesize = 0;
            symbols = new std::vector<Symbol*>();

            uint32_t cur = 0;
            while (tablesize < getFileSize()){
                ElfSymbol* e;
                if (is32Bit()){
                    e = new ElfSymbol32(getBinary(), getFileOffset() + tablesize, cur);
                } else {
                    e = new ElfSymbol64(getBinary(), getFileOffset() + tablesize, cur);
                }
                tablesize += e->getFileSize();
                e->setName(st->getStringAt(e->getNameIndex()));

                symbols->push_back(e);
                cur++;
            }

            EPAXAssert(tablesize == getFileSize(), "Symbol table size (" 
              << DEC(tablesize) << ") does not match expected size (" 
              << DEC(getFileSize()) << ")");
        }

        ElfRelocationTable::ElfRelocationTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : RelocationTable(b, o, fs, ma, ms, i, n)
        {
            uint32_t tablesize = 0;
            relocations = new std::vector<Relocation*>();

            uint32_t cur = 0;
            while (tablesize < getFileSize()){
                ElfRelocation* rela;
                if (is32Bit()){
                    rela = new ElfRelocation32(getBinary(), getFileOffset() + 
                      tablesize, cur);
                } else {
                    rela = new ElfRelocation64(getBinary(), getFileOffset() + 
                      tablesize, cur);
                }
                tablesize += rela->getFileSize();

                relocations->push_back(rela);
                cur++;
            }

            EPAXAssert(tablesize == getFileSize(), "Relocation table size (" 
              << DEC(tablesize) << ") does not match expected size (" 
              << DEC(getFileSize()) << ")");
        }

        ElfRelocationTable::~ElfRelocationTable() {
            if (IS_VALID_PTR(relocations)) {
                while (relocations->size() > 0) {
                    delete relocations->back();
                    relocations->pop_back();
                }
                delete relocations;
            }
        }

        void ElfRelocationTable::addRelocationsToTable(
          std::vector<ElfRelocation*>& newRelocations) {
            uint64_t offsetIncrement = getSizeOfRelocation();
            
            for (auto it = newRelocations.begin(); it != newRelocations.end(); 
              it++) {
                ElfRelocation* newRelocation = *it;
                ElfRelocation* lastRelocation = (ElfRelocation*)relocations->
                  back();
                newRelocation->setFileOffset(lastRelocation->getFileOffset() + 
                  offsetIncrement);
                newRelocation->setIndex(lastRelocation->getIndex() + 1);
                relocations->push_back(newRelocation);
            }
        }

        ElfRelocation* ElfRelocationTable::getRelocationWithAddr(uint64_t addr){
            for (std::vector<Relocation*>::const_iterator it =
              relocations->begin(); it != relocations->end(); it++) {
                ElfRelocation* rela = (ElfRelocation*)(*it);
                EPAXAssert(IS_VALID_PTR(rela), "Relocation entry does not "
                  "exist");
                if (rela->getAddress() == addr) {
                    return rela;
                }
            }
            return INVALID_PTR;
        }

        ElfRelocation* ElfRelocationTable::getRelocationWithSymbol(uint64_t 
          symIndex) {
            for (std::vector<Relocation*>::const_iterator it =
              relocations->begin(); it != relocations->end(); it++) {
                ElfRelocation* rela = (ElfRelocation*)(*it);
                EPAXAssert(IS_VALID_PTR(rela), "Relocation entry does not "
                  "exist");
                if (rela->getSymbolIndex() == symIndex) {
                    return rela;
                }
            }
            return INVALID_PTR;

        }

        uint64_t ElfRelocationTable::getSizeOfRelocation() {
            return relocations->front()->getFileSize();
        }

        void ElfRelocationTable::emit() {
            // Emit each relocation in the table
            for (auto it = relocations->begin(); it != relocations->end(); 
              it++){
                ElfRelocation* relocation = (ElfRelocation*)(*it);
                relocation->emit();
            }
        }

        // Move first relocation in table to the given offset and then 
        // shift all the other relocations accordingly
        void ElfRelocationTable::moveRelocationsToFileOffset(uint64_t 
          newOffset) {
            uint64_t nextOffset = newOffset;
            for (auto it = relocations->begin(); it != relocations->end();
              it++) {
                ElfRelocation* relocation = (ElfRelocation*)(*it);
                relocation->setFileOffset(nextOffset);
                nextOffset += relocation->getFileSize();
            }
        }

        void ElfRelocationTable::print(std::ostream& stream){
            stream << "ElfRelocationTable scn=" << DEC(getIndex()) << " count="
              << DEC(countRelocations()) << ENDL;
            for (std::vector<Relocation*>::const_iterator it = 
              relocations->begin(); it != relocations->end(); it++){
                ElfRelocation* rela = (ElfRelocation*)(*it);
                rela->print(stream);
            }
        }

        void ElfRelocationTable::refreshAddresses() {
            for (auto itr = relocations->begin(); itr != relocations->end();
              itr++) {
                ElfRelocation* relocation = (ElfRelocation*)(*itr);
                ElfGlobalOffsetEntry* gotEntry = relocation->getEntry();
                if (IS_VALID_PTR(gotEntry))
                    relocation->setAddress(gotEntry->getMemoryAddress());
            }
        }

        void ElfRelocationTable::setGOTEntries(ElfGlobalOffsetTable* gotTable) {
            for (auto it = relocations->begin(); it != relocations->end(); 
              it++) {
                ElfRelocation* relocation = (ElfRelocation*)(*it);
                uint64_t relocAddress = (relocation)->getAddress();
                ElfGlobalOffsetEntry* gotEntry = gotTable->
                  getEntryWithAddress(relocAddress);
                relocation->setEntry(gotEntry);
            }
        }

        void ElfRelocationTable::setPLTFunctions(std::vector<Function*>& 
          functions) {
            // Do EXTREMELY naive search
            for (auto fItr = functions.begin(); fItr != functions.end();
              fItr++) {
                Function* function = (*fItr);
                for (auto rItr = relocations->begin(); rItr != relocations->
                  end(); rItr++) {
                    ElfRelocation* relocation = (ElfRelocation*)(*rItr);
                    if (function->getSymbol() == relocation->getSymbol()) {
                        relocation->setPLTFunction(function);
                    }
                }
            }
        }

        void ElfRelocationTable::setSymbols(ElfSymbolTable* symTable) {
            for (auto it = relocations->begin(); it != relocations->end(); 
              it++) {
                ElfRelocation* relocation = (ElfRelocation*)(*it);
                ElfSymbol* symbol = (ElfSymbol*)symTable->getSymbol(relocation->
                  getSymbolIndex());
                relocation->setSymbol(symbol);
            }
        }

        SectionHeader::SectionHeader(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : FileBase(b, o, s),
              NameBase(),
              IndexBase(i),
              entry(INVALID_PTR)
        {
        }

        SectionHeader::~SectionHeader(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        ProgramHeader::ProgramHeader(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : FileBase(b, o, s),
              IndexBase(i),
              entry(INVALID_PTR)
        {
        }

        ProgramHeader::~ProgramHeader(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        void ElfBinary::printSections(std::ostream& stream){
            stream << ENDL;
            stream << "Printing all Section Headers in " << getName() << ENDL;
            stream << "ELF_SHDR [" << std::setw(2) << "ID" << "]"
                      << TAB << std::setw(18) << "NAME"
                      << TAB << "VIRTADDR"
                      << TAB << "MEM_SIZE"
                      << TAB << "FLOFFSET"
                      << TAB << "ALGN"
                      << TAB << "FLAGS"
                      << TAB << "SECTYP"
                      << ENDL;
            if (IS_VALID_PTR(sections)){
                for (std::vector<SectionHeader*>::const_iterator it = sections->begin(); it != sections->end(); it++){
                    SectionHeader* shdr = (*it);
                    shdr->print(stream);
                }
            }
        }

        void ElfBinary::printProgramEntry(std::ostream& stream){
            stream << "\tEntry Address: " << HEX(getStartAddr()) << ENDL;
        }

        void ElfBinary::printProgramExit(std::ostream& stream){
            if (IS_VALID_PTR(sections)){
                for (std::vector<SectionHeader*>::const_iterator it = 
                  sections->begin(); it != sections->end(); it++){
                    SectionHeader* shdr = (*it);
                    if(shdr->isFini()) {
                      stream << "\tExit Address: " << HEX(shdr->getVirtAddr()) 
                        << ENDL;
                    }
                }
            }
        }

        // All functions should be disassembled by this point
        // Links should have a parent insn/address by this point
        // Links should have at least a child address by this point
        // Find the instruction that the child address refers to and 
        // update the link
        // Additionally, update the index
        void ElfBinary::updateLinks() {
            uint32_t linkIndex = 0;
            #pragma omp parallel
            {
            #pragma omp for schedule(dynamic)
                for (std::vector<Function*>::const_iterator it =
                  functions->begin(); it != functions->end(); it++) {
                    Function* f = (*it);
                    std::vector<Link*> linksToKeep;

                    for (uint32_t linkNum = 0; linkNum < f->countLinks();
                      linkNum++)
                    {
                        Link* l = f->getLink(linkNum);

                        // Get the child address
                        uint32_t linkingAddress = l->getLinkAddress();
                        DetailedInstruction* linkingInsn =
                          findInstruction(linkingAddress);
                        // Ignore links to addresses that aren't insns
                        if (!IS_VALID_PTR(linkingInsn)) {
                            #pragma omp critical
                            {
                                l->getParentInstruction()->resetLinkTo();
                                delete l;
                            }
                            continue;
                        }
                        EPAXAssert(IS_VALID_PTR(linkingInsn),
                          "Could not find the linking insn for address "
                          << std::hex << linkingAddress << " linked by insn at "
                          << l->getParentAddress());
                        linksToKeep.push_back(l);
                        l->setChildInstruction(linkingInsn);
                        #pragma omp critical
                        {
                            // Set the index
                            l->setIndex(linkIndex);
                            linkIndex++;
                        }
                    }
                    #pragma omp critical
                    {
                        f->clearLinks();
                        for (auto litr = linksToKeep.begin(); litr != linksToKeep.end();
                          litr++)
                            f->addLink(*litr);
                    }
                }
            }
        }

        void SectionHeader::emit() {
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        // Function to emit a sectionHeader's section directly from the 
        // original binary
        void SectionHeader::emitOriginalSection(SectionHeader* origSection) {
            EPAXAssert(IS_VALID_PTR(origSection), "Can't emit the original "
              "section without a pointer to it.");
            // Do not emit NULL section or one without bits
            if ((getType() != SHT_NOBITS) && (getType() != SHT_NULL)) {
              // Assume that our original section isn't NULL or empty
              EPAXAssert(origSection->getType() != SHT_NOBITS, "Trying to copy "
                "from an empty section");
              EPAXAssert(origSection->getType() != SHT_NULL, "Trying to copy "
                "from a NULL section");
              rawbyte_t* sectionContents = 
                new rawbyte_t[origSection->getSize()];
              bzero(sectionContents, origSection->getSize());
              // Get bits from original section header binary
              origSection->getInputFile()->getBytes(origSection->getFOffset(), 
                origSection->getSize(), sectionContents);
              // And put them in our current binary
              getOutputFile()->putBytes(getFOffset(), origSection->getSize(), 
                sectionContents);
              delete[] sectionContents;
            }
        }

        void SectionHeader::print(std::ostream& stream){
            stream << "ELF_SHDR [" << std::setw(2) << DEC(getIndex()) << "]"
                      << TAB << std::setw(18) << getName() 
                      << TAB << "(" << getNameIndex() << ")" 
                      << TAB << HEX(getVirtAddr())
                      << TAB << HEX(getSize())
                      << TAB << HEX(getFOffset())
                      << TAB << std::setw(4) << DEC(getAlignment())
                      << TAB << (isRead()? "R":" ") << (isWrite()? "W":" ") << (isExec()? "X":" ") << (isAlloc()? "A":" ") << (isMerge()? "M":" ")
                      << TAB << (isText()? "T":" ") << (isData()? "D":" ") << (isBSS()? "B":" ") << (isDebug()? "D":" ") << (isString()? "R":" ") << (isSymbol()? "Y":" ")
                      << ENDL;
        }

        bool SectionHeader::inRange(uint64_t a){
            if (a >= getVirtAddr() && a < getVirtAddr() + getSize()){
                return true;
            }
            return false;
        }

        bool SectionHeader::verify() {
            // Verify that first section is NULL section
            if (getIndex() == 0) {
              EPAXAssert(getType() == SHT_NULL, "First section should be the "
                "NULL section");
            }

            // Verify that we recognize the type
            uint64_t headerType = getType();
            switch(headerType) {
                case SHT_NULL:
                case SHT_PROGBITS:
                case SHT_SYMTAB:
                case SHT_STRTAB:
                case SHT_RELA:
                case SHT_HASH:
                case SHT_DYNAMIC:
                case SHT_NOTE:
                case SHT_NOBITS:
                case SHT_REL:
                case SHT_DYNSYM:
                case SHT_INIT_ARRAY:
                case SHT_FINI_ARRAY:
                case SHT_PREINIT_ARRAY:
                case SHT_GROUP:
                case SHT_SYMTAB_SHNDX:
                case SHT_NUM:
                case SHT_LOOS:
                case SHT_GNU_ATTRIBUTES:
                case SHT_GNU_HASH:
                case SHT_GNU_LIBLIST:
                case SHT_CHECKSUM:
                case SHT_LOSUNW:
                case SHT_GNU_verdef:
                case SHT_GNU_verneed:
                case SHT_GNU_versym:
                case SHT_LOPROC:
                case SHT_HIPROC:
                case SHT_LOUSER:
                case SHT_HIUSER:
                    break;
                default:
                    EPAXDie("Do not recognize this section type " 
                      << headerType);
                    break;
            }

            // TODO: Could make sure that the section isn't a reserved index
            // Verify that the section is not a reserved index
            if (getIndex() >= SHN_LORESERVE) {
                EPAXAssert(getIndex() >= SHN_HIRESERVE, "Section index is a "
                  "reserved section index. Section header table cannot use it");
            }

            // Verify that the section has an address if it will reside in 
            // memory
            if (isAlloc()) {
                EPAXAssert(getVirtAddr() > 0, "This section does not have an "
                  "address, but it will reside in memory");
            }

            // Verify that the alignment is 0 or a power of 2 
            EPAXAssert(hasValidAlignment(), "Section alignment must be 0 or a "
              "a power of 2.");

            // Verify that header address is aligned
            if (getAlignment() > 0) {
                EPAXAssert(getVirtAddr() % getAlignment() == 0, "Address must "
                  "aligned if alignment is not 0");
            }
            return true;
        }
        
        bool SectionHeader::hasValidAlignment() {
            // Segment alignment must either be 0 or a power of 2
            uint32_t currVal = 1;
            uint32_t alignment = getAlignment();
            if (alignment != 0) {
                // alignment is size uint32_t
                for (uint32_t i = 0; i < sizeof(uint32_t) * 8; i++) {
                    if (alignment == currVal) {
                        return true;
                    }
                    currVal *= 2;
                }
            } else {
                return true;
            }
            return false;
        }

        bool SectionHeader::isBSS(){
            return (getType() == SHT_NOBITS && isWrite());
        }

        bool SectionHeader::isData(){
            return (getType() == SHT_PROGBITS && isWrite());
        }

        bool SectionHeader::isDebug(){
            return (getType() == SHT_PROGBITS && !isAlloc() && !isWrite() && !isExec());
        }

        bool SectionHeader::isDynamic(){
            return (getType() == SHT_DYNAMIC);
        }

        bool SectionHeader::isFini(){
            std::string finiStr (".fini");
            return isName(finiStr);
        }

        bool SectionHeader::isGnuHash(){
            return (getType() == SHT_GNU_HASH);
        }

        bool SectionHeader::isGOT() {
            std::string gotStr (".got.plt");
            return isName(gotStr);
        }

        bool SectionHeader::isPLT(){
            std::string pltStr (".plt");
            return isName(pltStr);
        }

        bool SectionHeader::isRelocation(){
            EPAXAssert(getType() != SHT_REL, "Relocation object currently "
              "assumes relocation entries with addends...If we fine "
              "relocation entries without addends, things may break.");
            return (getType() == SHT_RELA || getType() == SHT_REL);
        }

        bool SectionHeader::isString(){
            return (getType() == SHT_STRTAB);
        }

        bool SectionHeader::isSymbol(){
            return (getType() == SHT_SYMTAB || getType() == SHT_DYNSYM);
        }

        bool SectionHeader::isSysvHash(){
            return (getType() == SHT_HASH);
        }

        bool SectionHeader::isText(){
            return (getType() == SHT_PROGBITS && isExec());
        }

        bool SectionHeader::isVersym() {
            return (getType() == SHT_GNU_versym);
        }

        bool SectionHeader::isRead(){
            return true;
        }

        bool SectionHeader::isWrite(){
            return ((getFlags() & SHF_WRITE) != 0);
        }

        bool SectionHeader::isExec(){
            return ((getFlags() & SHF_EXECINSTR) != 0);
        }

        bool SectionHeader::isAlloc(){
            return ((getFlags() & SHF_ALLOC) != 0);
        }

        bool SectionHeader::isMerge(){
            return ((getFlags() & SHF_MERGE) != 0);
        }

        SectionHeader32::SectionHeader32(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : SectionHeader(b, o, s, i)
        {
            entry = (rawbyte_t*)new Elf32_Shdr();
            getInputFile()->getBytes(o, sizeof(Elf32_Shdr), entry);
        }

        SectionHeader64::SectionHeader64(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : SectionHeader(b, o, s, i)
        {
            entry = (rawbyte_t*)new Elf64_Shdr();
            getInputFile()->getBytes(o, sizeof(Elf64_Shdr), entry);
        }

        uint64_t SectionHeader32::getNameIndex(){
            return SHDR32_ENTRY->sh_name;
        }

        uint64_t SectionHeader64::getNameIndex(){
            return SHDR64_ENTRY->sh_name;
        }

        uint64_t SectionHeader32::getType(){
            return SHDR32_ENTRY->sh_type;
        }

        uint64_t SectionHeader64::getType(){
            return SHDR64_ENTRY->sh_type;
        }

        uint64_t SectionHeader32::getSize(){
            return SHDR32_ENTRY->sh_size;
        }

        uint64_t SectionHeader64::getSize(){
            return SHDR64_ENTRY->sh_size;
        }

        uint64_t SectionHeader32::getVirtAddr(){
            return SHDR32_ENTRY->sh_addr;
        }

        uint64_t SectionHeader64::getVirtAddr(){
            return SHDR64_ENTRY->sh_addr;
        }

        uint64_t SectionHeader32::getFOffset(){
            return SHDR32_ENTRY->sh_offset;
        }

        uint64_t SectionHeader64::getFOffset(){
            return SHDR64_ENTRY->sh_offset;
        }

        uint64_t SectionHeader32::getSectionLink(){
            return SHDR32_ENTRY->sh_link;
        }

        uint64_t SectionHeader64::getSectionLink(){
            return SHDR64_ENTRY->sh_link;
        }

        uint64_t SectionHeader32::getAlignment(){
            return SHDR32_ENTRY->sh_addralign;
        }

        uint64_t SectionHeader64::getAlignment(){
            return SHDR64_ENTRY->sh_addralign;
        }

        uint64_t SectionHeader32::getEntrySize(){
            return SHDR32_ENTRY->sh_entsize;
        }

        uint64_t SectionHeader64::getEntrySize(){
            return SHDR64_ENTRY->sh_entsize;
        }

        uint64_t SectionHeader32::getFlags(){
            return SHDR32_ENTRY->sh_flags;
        }

        uint64_t SectionHeader64::getFlags(){
            return SHDR64_ENTRY->sh_flags;
        }        

        void SectionHeader32::setType(uint64_t t){
            SHDR32_ENTRY->sh_type = t;
        }

        void SectionHeader64::setType(uint64_t t){
            SHDR64_ENTRY->sh_type = t;
        }

        void SectionHeader32::setVirtAddr(uint64_t addr){
            SHDR32_ENTRY->sh_addr = addr;
        }

        void SectionHeader64::setVirtAddr(uint64_t addr){
            SHDR64_ENTRY->sh_addr = addr;
        }

        void SectionHeader32::setFOffset(uint64_t offset){
            SHDR32_ENTRY->sh_offset = offset;
        }

        void SectionHeader64::setFOffset(uint64_t offset){
            SHDR64_ENTRY->sh_offset = offset;
          }

        void SectionHeader32::setAlignment(uint64_t alignment) {
            SHDR32_ENTRY->sh_addralign = alignment;
        }

        void SectionHeader64::setAlignment(uint64_t alignment) {
            SHDR64_ENTRY->sh_addralign = alignment;
        }

        void SectionHeader32::setSize(uint64_t sz){
            SHDR32_ENTRY->sh_size = sz;
        }

        void SectionHeader64::setSize(uint64_t sz){
            SHDR64_ENTRY->sh_size = sz;
        }

        bool ProgramHeader::hasValidAlignment() {
            // Segment alignment must either be 0 or a power of 2
            uint32_t currVal = 1;
            uint32_t alignment = getAlignment();
            if (alignment != 0) {
                // alignment is size uint32_t
                for (uint32_t i = 0; i < sizeof(uint32_t) * 8; i++) {
                    if (alignment == currVal) {
                        return true;
                    }
                    currVal *= 2;
                }
            } else {
                return true;
            }
            return false;
        }

        bool ProgramHeader::isExec(){
            uint64_t flags = this->getFlags();
            if (((flags >> 0) & 0x0000000000000001) == 1) {
              return true;
            }
            return false;
        }

        bool ProgramHeader::isRead(){
            uint64_t flags = this->getFlags();
            if (((flags >> 2) & 0x0000000000000001) == 1) {
              return true;
            }
            return false;
        }

        bool ProgramHeader::isWrite(){
            uint64_t flags = this->getFlags();
            if (((flags >> 1) & 0x0000000000000001) == 1) {
              return true;
            }
            return false;
        }
        
        bool ProgramHeader::isPHDRSegment() {
            return (getSegmentType() == PT_PHDR);
        }

        bool ProgramHeader::isValidVaddr(uint64_t v){
            return (v >= getVaddr() && v < getVaddr() + getMSize());
        }

        void ProgramHeader::setWrite(){
            uint64_t flags = this->getFlags();
            uint64_t writeFlag = (0x0000000000000001 << 1);
            this->setFlags(flags | writeFlag);
        }

        uint64_t ProgramHeader::vaddrToFileaddr(uint64_t v){
            if (!isValidVaddr(v)){
                return 0;
            }
            return v - getVaddr() + getFOffset();
        }

        bool ProgramHeader::verify() {
            // Verify that file size is not greater than memory size if this is
            // a loadable segment
            if (getSegmentType() == PT_LOAD) {
                EPAXAssert(getFSize() <= getMSize(), "Segment file size may "
                  "not be greater than memory size for this loadable segment.");
            }

            // Segment alignment must either be 0 or a power of 2
            EPAXAssert(hasValidAlignment(), "Segment alignment must be either "
              "0 or a power of 2.");

            // Virtual address and offset should be congruent, modulo the page 
            // size (if alignment is not 0 or 1)
            if (getAlignment() > 1) {
                EPAXAssert(getVaddr() % getAlignment() == getFOffset() %
                  getAlignment(), "Segment virtual address and segment offset "
                  "must be aligned congruently");
            }

            // Physical and virtual address must be aligned to the page size
            // TODO Get page alignment
            return true;
        }

        void ProgramHeader::emit() {
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        void ProgramHeader::print(std::ostream& stream) {
            stream << "ELF_PHDR [" << std::setw(2) << DEC(getIndex()) << "]"
//                      << TAB << std::setw(18) << get() 
                      << TAB << HEX(getVaddr())
                      << TAB << HEX(getFSize())
                      << TAB << HEX(getMSize())
                      << TAB << HEX(getFOffset())
                      << TAB << std::setw(4) << DEC(getAlignment())
                      << ENDL;
        }

        ProgramHeader32::ProgramHeader32(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : ProgramHeader(b, o, s, i)
        {
            entry = (rawbyte_t*)new Elf32_Phdr();
            getInputFile()->getBytes(o, sizeof(Elf32_Phdr), entry);
        }

        ProgramHeader64::ProgramHeader64(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
            : ProgramHeader(b, o, s, i)
        {
            entry = (rawbyte_t*)new Elf64_Phdr();
            getInputFile()->getBytes(o, sizeof(Elf64_Phdr), entry);
        }

        uint64_t ProgramHeader32::getVaddr(){
            return PHDR32_ENTRY->p_vaddr;
        }

        uint64_t ProgramHeader64::getVaddr(){
            return PHDR64_ENTRY->p_vaddr;
        }

        uint64_t ProgramHeader32::getPaddr(){
            return PHDR32_ENTRY->p_paddr;
        }

        uint64_t ProgramHeader64::getPaddr(){
            return PHDR64_ENTRY->p_paddr;
        }

        uint64_t ProgramHeader32::getFSize(){
            return PHDR32_ENTRY->p_filesz;
        }

        uint64_t ProgramHeader64::getFSize(){
            return PHDR64_ENTRY->p_filesz;
        }

        uint64_t ProgramHeader32::getMSize(){
            return PHDR32_ENTRY->p_memsz;
        }

        uint64_t ProgramHeader64::getMSize(){
            return PHDR64_ENTRY->p_memsz;
        }

        uint64_t ProgramHeader32::getFlags(){
            return PHDR32_ENTRY->p_flags;
        }

        uint64_t ProgramHeader64::getFlags(){
            return PHDR64_ENTRY->p_flags;
        }

        uint32_t ProgramHeader32::getAlignment(){
            return PHDR32_ENTRY->p_align;
        }

        uint32_t ProgramHeader64::getAlignment(){
            return PHDR64_ENTRY->p_align;
        }

        uint32_t ProgramHeader32::getSegmentType(){
            return PHDR32_ENTRY->p_type;
        }

        uint32_t ProgramHeader64::getSegmentType(){
            return PHDR64_ENTRY->p_type;
        }

        uint64_t ProgramHeader32::getFOffset(){
            return PHDR32_ENTRY->p_offset;
        }

        uint64_t ProgramHeader64::getFOffset(){
            return PHDR64_ENTRY->p_offset;
        }

        void ProgramHeader32::setVaddr(uint64_t addr){
            PHDR32_ENTRY->p_vaddr = addr;
        }

        void ProgramHeader64::setVaddr(uint64_t addr){
            PHDR64_ENTRY->p_vaddr = addr;
        }

        void ProgramHeader32::setPaddr(uint64_t addr){
            PHDR32_ENTRY->p_paddr = addr;
        }

        void ProgramHeader64::setPaddr(uint64_t addr){
            PHDR64_ENTRY->p_paddr = addr;
        }

        void ProgramHeader32::setFSize(uint64_t size){
            PHDR32_ENTRY->p_filesz = size;
        }

        void ProgramHeader64::setFSize(uint64_t size){
            PHDR64_ENTRY->p_filesz = size;
        }

        void ProgramHeader32::setMSize(uint64_t size){
            PHDR32_ENTRY->p_memsz = size;
        }

        void ProgramHeader64::setMSize(uint64_t size){
            PHDR64_ENTRY->p_memsz = size;
        }

        void ProgramHeader32::setFlags(uint64_t flags){
            PHDR32_ENTRY->p_flags = flags;
        }

        void ProgramHeader64::setFlags(uint64_t flags){
            PHDR64_ENTRY->p_flags = flags;
        }

        void ProgramHeader32::setFOffset(uint64_t offset){
            PHDR32_ENTRY->p_offset = offset;
        }

        void ProgramHeader64::setFOffset(uint64_t offset){
            PHDR64_ENTRY->p_offset = offset;
        }

        ElfDynamic::ElfDynamic(BaseBinary* b, uint64_t o, uint64_t s, 
              uint32_t i)
            : FileBase(b, o, s),
              IndexBase(i),
              entry(INVALID_PTR)
        {
        }

        ElfDynamic::~ElfDynamic(){
            if (IS_VALID_PTR(entry)){
                delete entry;
            }
        }

        void ElfDynamic::emit(){
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        // Returns whether this dynamic has an address value
        bool ElfDynamic::isAddressDynamic() {
            if (isFini() || isFiniArray() ||
                isGNUHash() || isHash() ||
                isInit() || isInitArray() ||
                isJmpRel() || isRel() || isRela() ||
                isStrTab() || isSymTab() ||
                isVerNeed() || isVerSym())
                return true;
            return false;
        }

        bool ElfDynamic::isFini(){
            return (getTag() == DT_FINI);
        }

        bool ElfDynamic::isFiniArray(){
            return (getTag() == DT_FINI_ARRAY);
        }

        bool ElfDynamic::isGNUHash(){
            return (getTag() == DT_GNU_HASH);
        }

        bool ElfDynamic::isHash(){
            return (getTag() == DT_HASH);
        }

        bool ElfDynamic::isInit(){
            return (getTag() == DT_INIT);
        }

        bool ElfDynamic::isInitArray(){
            return (getTag() == DT_INIT_ARRAY);
        }

        bool ElfDynamic::isJmpRel(){
            return (getTag() == DT_JMPREL);
        }

        bool ElfDynamic::isPLTGOT() {
            return (getTag() == DT_PLTGOT);
        }

        bool ElfDynamic::isPLTRelSz() {
            return (getTag() == DT_PLTRELSZ);
        }

        bool ElfDynamic::isRel(){
            return (getTag() == DT_REL);
        }

        bool ElfDynamic::isRela(){
            return (getTag() == DT_RELA);
        }

        bool ElfDynamic::isStrTab(){
            return (getTag() == DT_STRTAB);
        }

        bool ElfDynamic::isSymTab(){
            return (getTag() == DT_SYMTAB);
        }

        bool ElfDynamic::isVerNeed(){
            return (getTag() == DT_VERNEED);
        }

        bool ElfDynamic::isVerSym(){
            return (getTag() == DT_VERSYM);
        }

        uint64_t ElfDynamic32::getAddrValue(){
            return DYN32_ENTRY->d_un.d_ptr;
        }

        uint64_t ElfDynamic64::getAddrValue(){
            return DYN64_ENTRY->d_un.d_ptr;
        }

        uint64_t ElfDynamic32::getIntValue(){
            return DYN32_ENTRY->d_un.d_val;
        }

        uint64_t ElfDynamic64::getIntValue(){
            return DYN64_ENTRY->d_un.d_val;
        }

        uint64_t ElfDynamic32::getTag(){
            return DYN32_ENTRY->d_tag;
        }

        uint64_t ElfDynamic64::getTag(){
            return DYN64_ENTRY->d_tag;
        }

        void ElfDynamic32::setAddrValue(uint64_t addr){
            DYN32_ENTRY->d_un.d_ptr = addr;
        }

        void ElfDynamic64::setAddrValue(uint64_t addr){
            DYN64_ENTRY->d_un.d_ptr = addr;
        }

        void ElfDynamic32::setIntValue(uint64_t val){
            DYN32_ENTRY->d_un.d_val = val;
        }

        void ElfDynamic64::setIntValue(uint64_t val){
            DYN64_ENTRY->d_un.d_val = val;
        }

        void ElfDynamic32::setTag(uint64_t tag){
            DYN32_ENTRY->d_tag = tag;
        }

        void ElfDynamic64::setTag(uint64_t tag){
            DYN64_ENTRY->d_tag = tag;
        }

        ElfDynamic32::ElfDynamic32(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfDynamic(b, o, sizeof(Elf32_Dyn), i)
        {
            entry = (rawbyte_t*)new Elf32_Dyn();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        ElfDynamic64::ElfDynamic64(BaseBinary* b, uint64_t o, uint32_t i)
            : ElfDynamic(b, o, sizeof(Elf64_Dyn), i)
        {
            entry = (rawbyte_t*)new Elf64_Dyn();
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        ElfDynamicTable::ElfDynamicTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : Section(b, o, fs, ma, ms, i, n),
              dynamics(INVALID_PTR)
        {

            uint32_t tablesize = 0;
            dynamics = new std::vector<ElfDynamic*>();

            uint32_t cur = 0;
            while (tablesize < getFileSize()){
                ElfDynamic* e;
                if (is32Bit()){
                    e = new ElfDynamic32(getBinary(), getFileOffset() + tablesize, cur);
                } else {
                    e = new ElfDynamic64(getBinary(), getFileOffset() + tablesize, cur);
                }
                tablesize += e->getFileSize();

                dynamics->push_back(e);
                cur++;
            }

            EPAXAssert(tablesize == getFileSize(), "Dynamic table size (" 
              << DEC(tablesize) << ") does not match expected size (" 
              << DEC(getFileSize()) << ")");
        }

        ElfDynamicTable::~ElfDynamicTable() {
            if (IS_VALID_PTR(dynamics)) {
                while (dynamics->size()) {
                    delete dynamics->back();
                    dynamics->pop_back();
                }
                delete dynamics;
            }
        }

        // Add the given dynamics and put them at the top of the dynamic 
        // table. The first dynamic in the given vector will be at the 
        // top of the table
        void ElfDynamicTable::addDynamicsToFront(std::vector<ElfDynamic*>&
          newDynamics) {
            // First, set the offset and index for the new dynamics. 
            // The first dynamic in the given vector will go first
            uint64_t offsetIncrement = getSizeOfDynamic();
            uint64_t beginFileOffset = getDynamic(0)->getFileOffset();
            uint64_t newDynamicNumber = 0;
            
            for (auto it = newDynamics.begin(); it != newDynamics.end(); it++) {
                ElfDynamic* newDynamic = *it;
                newDynamic->setFileOffset(beginFileOffset + (newDynamicNumber *
                  offsetIncrement));
                newDynamic->setIndex(newDynamicNumber);
                newDynamicNumber++;
            }

            // Next, modify each of the dynamics currently in the table 
            // to reflect the additional dynamics
            offsetIncrement = newDynamics.size() * getSizeOfDynamic();
            uint64_t indexIncrement = newDynamics.size();
            for (auto it = dynamics->begin(); it != dynamics->end(); it++) {
                ElfDynamic* oldDynamic = *it;
                uint64_t oldOffset = oldDynamic->getFileOffset();
                uint64_t oldIndex = oldDynamic->getIndex();
                oldDynamic->setFileOffset(oldOffset + offsetIncrement);
                oldDynamic->setIndex(oldIndex + indexIncrement);
            }

            // Finally, add the new dynamics to the front of the table
            dynamics->insert(dynamics->begin(), newDynamics.begin(), 
              newDynamics.end());
        }

        void ElfDynamicTable::emit() {
            // Emit each dynamic in the dynamic table
            for (std::vector<ElfDynamic*>::const_iterator it = 
              dynamics->begin(); it != dynamics->end(); it++){
                ElfDynamic* dynamic = (ElfDynamic*)(*it);
                dynamic->emit();
            }
        }

        ElfDynamic* ElfDynamicTable::getDynamic(uint32_t i) {
            EPAXAssert(i < countDynamics(), "Index for dynamic table out of "
              "range");
            return dynamics->at(i);
        }

        // Move first dynamic in table to the given offset and then 
        // shift all the other dynamics accordingly
        void ElfDynamicTable::moveDynamicsToFileOffset(uint64_t newOffset) {
            uint64_t nextOffset = newOffset;
            for (auto it = dynamics->begin(); it != dynamics->end();
              it++) {
                ElfDynamic* dynamic = (ElfDynamic*)(*it);
                dynamic->setFileOffset(nextOffset);
                nextOffset += dynamic->getFileSize();
            }
        }

        void ElfDynamicTable::moveGOTToAddress(uint64_t newAddress) {
            bool foundGOT = false;
            for (auto it = dynamics->begin(); it != dynamics->end(); it++) {
                ElfDynamic* dynamic = (*it);
                if (dynamic->isPLTGOT()) {
                    foundGOT = true;
                    dynamic->setAddrValue(newAddress);
                }
            }
            EPAXAssert(foundGOT, "Did not find a dynamic for the GOT");
        }

        void ElfDynamicTable::updateAddress(uint64_t old, uint64_t current) {
            for (auto it = dynamics->begin(); it != dynamics->end(); it++) {
                ElfDynamic* dynamic = *it;
                if (dynamic->getAddrValue() == old)
                    dynamic->setAddrValue(current);
            }
        }

        void ElfDynamicTable::updateAddresses(std::map<uint64_t, uint64_t>& 
          changedAddresses) {
            for (auto it = dynamics->begin(); it != dynamics->end(); it++) {
                ElfDynamic* dynamic = *it;
                if (changedAddresses.count(dynamic->getAddrValue()) > 0)
                    dynamic->setAddrValue(changedAddresses[dynamic->getAddrValue()]);
            }
        }
        

        ElfHashTable::ElfHashTable(BaseBinary* b, uint64_t o, uint64_t fs, 
          uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : Section(b, o, fs, ma, ms, i, n)
        {
        }

        ElfHashTable::~ElfHashTable() {
            buckets.clear();
            entries.clear();
        }

        void ElfHashTable::print(std::ostream& stream) {
            stream << "ElfHashTable scn=" << DEC(getIndex()) << " buckets="
              << numberOfBuckets << " entries=" << numberOfEntries << ENDL; 
            for (auto i = 0; i < buckets.size(); i++) {
              stream << TAB <<  "[B" << DEC(i) << "] ";
              stream << DEC(buckets[i]) << ENDL;
            }
            for (auto i = 0; i < entries.size(); i++) {
              stream << TAB << "[E" << DEC(i) << "] ";
              stream << HEX(entries[i]) << ENDL;
            }
        }

        ElfSysvHashTable::ElfSysvHashTable(BaseBinary* b, uint64_t o, uint64_t 
          fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : ElfHashTable(b, o, fs, ma, ms, i, n)
        {
            // All uint32_t and in this order:
            // nbuckets
            // nchain
            // bucket[0] ... bucket[nbucket - 1]
            // chain[0] ... chain[nchain - 1]
            entrySize = sizeof(uint32_t);    
            uint32_t* table = new uint32_t[getFileSize() / entrySize];
            getInputFile()->getBytes(o, getFileSize(), (rawbyte_t*)table);

            // Populate object
            numberOfBuckets = table[0];
            numberOfEntries = table[1];
            for (int i = 0; i < numberOfBuckets; i++)
                buckets.push_back(table[i + 2]);
            for (int i = 0; i < numberOfEntries; i++)
                entries.push_back(table[i + 2 + numberOfBuckets]);
            delete[] table;
        }

        uint64_t ElfSysvHashTable::buildTable(ElfSymbolTable* symTable, 
          uint64_t numNewEntries) {
            // If not adding any entries, then no need to rebuild
            if (numNewEntries == 0)
                return getSizeOfTable();

            // Set new values
            numberOfEntries += numNewEntries;
            numberOfBuckets = numberOfEntries / 2;

            // Initialize buckets to 0 (0th index is UNDEF)
            buckets.clear();
            buckets.insert(buckets.begin(), numberOfBuckets, 0);

            // Set entry - Initialize to bucket
            entries.clear();
            for (uint32_t i = 0; i < symTable->countSymbols(); i++){
                ElfSymbol* currSymbol = (ElfSymbol*)symTable->getSymbol(i);
                uint32_t sysvBucket = elf_sysv_hash(currSymbol->getName().
                  c_str()) % numberOfBuckets;
                entries.push_back(sysvBucket);
            }

            for (uint32_t i = 1; i < entries.size(); i++) {
                uint32_t bucket = entries[i];
                entries[i] = buckets[bucket];
                buckets[bucket] = i;
            }

            // Reset size of table
            uint64_t newTableSize = getSizeOfTable();
            setFileSize(newTableSize);
            return newTableSize;
        }

        void ElfSysvHashTable::emit() {
            // Table looks like
            // uint32_t nbuckets
            // uint32_t nchain
            // uint32_t bucket[nbuckets]
            // uint32_t chain[nchain]
            uint64_t currentOffset = getFileOffset();
            uint64_t tableSize = getSizeOfTable();
            uint32_t* table = new uint32_t[getSizeOfTable() / sizeof(uint32_t)];
            table[0] = numberOfBuckets;
            table[1] = numberOfEntries;

            for (int i = 0; i < numberOfBuckets; i++)
                table[i + 2] = buckets[i];
            for (int i = 0; i < numberOfEntries; i++)
                table[i + 2 + numberOfBuckets] = entries[i];

            getOutputFile()->putBytes(currentOffset, tableSize, 
              (rawbyte_t*)table);

            delete[] table;
        }
        
        uint64_t ElfSysvHashTable::getSizeOfTable() { 
            uint64_t sizeOfTable = 2 + numberOfBuckets + numberOfEntries;
            sizeOfTable *= sizeof(uint32_t);
            return sizeOfTable;
        }

        ElfGnuHashTable::ElfGnuHashTable(BaseBinary* b, uint64_t o, uint64_t 
          fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : ElfHashTable(b, o, fs, ma, ms, i, n)
        {
            // Table looks like
            // uint32_t nbuckets
            // uint32_t symndx
            // uint32_t bloom_size
            // uint32_t bloom_shift
            // entrysize bloom[bloom_size]
            // uint32_t bucket[nbuckets]
            // uint32_t chain[]
            uint64_t currentOffset = o;
            uint32_t metadata[4];
            getInputFile()->getBytes(currentOffset, sizeof(uint32_t) * 4, 
              (rawbyte_t*)metadata);
            numberOfBuckets = metadata[0];
            firstSymIndex = metadata[1];
            numberOfBloomFilters = metadata[2];
            shiftCount = metadata[3];
            currentOffset += sizeof(uint32_t) * 4;

            if (is32Bit()) {
                entrySize = sizeof(uint32_t);
                uint32_t* filters = new uint32_t[numberOfBloomFilters];
                getInputFile()->getBytes(currentOffset, numberOfBloomFilters * 
                  entrySize, (rawbyte_t*)filters);
                for (i = 0; i < numberOfBloomFilters; i++)
                    bloomFilters.push_back((uint64_t)filters[i]);
                delete[] filters;
            } else {
                entrySize = sizeof(uint64_t);
                uint64_t* filters = new uint64_t[numberOfBloomFilters];
                getInputFile()->getBytes(currentOffset, numberOfBloomFilters * 
                  entrySize, (rawbyte_t*)filters);
                for (i = 0; i < numberOfBloomFilters; i++)
                    bloomFilters.push_back(filters[i]);
                delete[] filters;
            }
            currentOffset += numberOfBloomFilters * entrySize;

            uint32_t sizeOfRest = getFileSize() - (currentOffset - o);
            numberOfEntries = (sizeOfRest / sizeof(uint32_t)) - numberOfBuckets;
            uint32_t* table = new uint32_t[sizeOfRest / sizeof(uint32_t)];
            getInputFile()->getBytes(currentOffset, sizeOfRest, 
              (rawbyte_t*)table);

            for (int i = 0; i < numberOfBuckets; i++)
                buckets.push_back(table[i]);
            for (int i = 0; i < numberOfEntries; i++)
                entries.push_back(table[i + numberOfBuckets]);
            delete[] table;
        }

        uint64_t ElfGnuHashTable::buildTable(ElfSymbolTable* symTable, uint64_t 
          numNewEntries) {
            // If not adding any entries, then no need to rebuild
            if (numNewEntries == 0)
                return getSizeOfTable();

            // Potentially reset firstSymIndex --
            // When there are no symbols that need to be looked up in the
            // original hash table, then there will be 0 entries and the
            // firstSymIndex may not be the correct number. If we run into
            // this case, fix the firstSymIndex
            if (numberOfEntries == 0)
                firstSymIndex = symTable->countSymbols() - numNewEntries;

            // Set new values -- only change number of buckets if it makes 
            // sense to
            numberOfEntries += numNewEntries;
            int64_t newBuckets = (numberOfEntries / 2) + numberOfBloomFilters 
              - 1;
            if (newBuckets > numberOfBuckets)
                numberOfBuckets = newBuckets;
            EPAXAssert(numberOfBuckets > 0, "Issue calculating number of "
              "buckets.");

            // Resort symbol table
            symTable->sortForGnuHash(firstSymIndex, numberOfBuckets);

            // Build hash table
            buckets.clear();
            uint32_t firstBucket = ((ElfSymbol*)symTable->getSymbol(
              firstSymIndex))->getBucket();
            if (firstBucket > 0)
                buckets.insert(buckets.begin(), firstBucket, 0);
            buckets.push_back(firstSymIndex);
            uint32_t previousBucket = firstBucket;

            // Set first symbol index for each bucket
            // If bucket is empty, must be set to 0
            for (uint32_t i = firstSymIndex + 1; i < symTable->countSymbols(); 
              i++){
                ElfSymbol* currSymbol = (ElfSymbol*)symTable->getSymbol(i);
                uint32_t newBucket = currSymbol->getBucket();
                EPAXAssert(previousBucket <= newBucket, "Symbols not sorted "
                  "by gnu bucket!");
                // Use + 1 in check (instead of newBucket - 1) in case 
                // newBucket is 0
                if (previousBucket + 1 < newBucket) {
                    buckets.insert(buckets.end(), newBucket - previousBucket
                      - 1, 0);
                    previousBucket = newBucket - 1;
                } 

                if (previousBucket + 1 == newBucket) {
                    buckets.push_back(i);
                    previousBucket = newBucket;
                }
                EPAXAssert(previousBucket == newBucket, "Symbols not sorted "
                  "by gnu bucket!");
            }

            // buckets indexed by 0, so last bucket is numBuckets - 1
            if (previousBucket < numberOfBuckets - 1)
                buckets.insert(buckets.end(), (numberOfBuckets - 1) -
                  previousBucket , 0);

            EPAXAssert(numberOfBuckets == buckets.size(), "Issue with bucket "
              "size.");

            // Set entry - Same as hash except for least sig bit
            // Set least sig bit to 1 if it is the last entry in the bucket
            bool isLastInBucket[numberOfEntries];
            bzero(isLastInBucket, sizeof(bool) * numberOfEntries);
            for (auto i = 1; i < numberOfBuckets; i++) {
                if (buckets[i] && (buckets[i] > firstSymIndex))
                    isLastInBucket[buckets[i] - firstSymIndex - 1] = true;
            }
            isLastInBucket[numberOfEntries - 1] = true;
            
            entries.clear();
            for (uint32_t i = firstSymIndex; i < symTable->countSymbols(); i++){
                ElfSymbol* currSymbol = (ElfSymbol*)symTable->getSymbol(i);
                uint32_t newEntry = currSymbol->getHash() & ~1;
                uint32_t newEntryIndex = entries.size();
                if(isLastInBucket[newEntryIndex])
                    newEntry |= 1;

                entries.push_back(newEntry);
            }

            // Set bloom filter to filter nothing --> therefore it will be 
            // correct, although there will be a performance cost. This is 
            // what we do in PEBIL
            bloomFilters[0] = (uint64_t)(0xffffffffffffffff);

            // Reset size of table
            uint64_t newTableSize = getSizeOfTable();
            setFileSize(newTableSize);
            return newTableSize;
        }

        void ElfGnuHashTable::emit() {
            // Table looks like
            // uint32_t nbuckets
            // uint32_t symndx
            // uint32_t bloom_size
            // uint32_t bloom_shift
            // entrysize bloom[bloom_size]
            // uint32_t bucket[nbuckets]
            // uint32_t chain[]
            uint64_t currentOffset = getFileOffset();
            uint32_t metadata[4];
            metadata[0] = numberOfBuckets;
            metadata[1] = firstSymIndex;
            metadata[2] = numberOfBloomFilters;
            metadata[3] = shiftCount;
            getOutputFile()->putBytes(currentOffset, sizeof(uint32_t) * 4, 
              (rawbyte_t*)metadata);
            currentOffset += sizeof(uint32_t) * 4;

            if (is32Bit()) {
                entrySize = sizeof(uint32_t);
                uint32_t* filters = new uint32_t[numberOfBloomFilters];
                for (int i = 0; i < numberOfBloomFilters; i++)
                    filters[i] = (uint32_t)bloomFilters[i];
                getOutputFile()->putBytes(currentOffset, numberOfBloomFilters * 
                  entrySize, (rawbyte_t*)filters);
                delete[] filters;
            } else {
                entrySize = sizeof(uint64_t);
                uint64_t* filters = new uint64_t[numberOfBloomFilters];
                for (int i = 0; i < numberOfBloomFilters; i++)
                    filters[i] = bloomFilters[i];
                getOutputFile()->putBytes(currentOffset, numberOfBloomFilters * 
                  entrySize, (rawbyte_t*)filters);
                delete[] filters;
            }
            currentOffset += numberOfBloomFilters * entrySize;

            uint32_t* table = new uint32_t[numberOfBuckets + numberOfEntries];
            for (int i = 0; i < numberOfBuckets; i++)
                table[i] = buckets[i];
            for (int i = 0; i < numberOfEntries; i++)
                table[i + numberOfBuckets] = entries[i];
            getOutputFile()->putBytes(currentOffset, (numberOfBuckets + 
              numberOfEntries) * sizeof(uint32_t), (rawbyte_t*)table);

            delete[] table;
        }
        
        uint64_t ElfGnuHashTable::getSizeOfTable() { 
            uint64_t sizeOfTable = 4 * sizeof(uint32_t);
            sizeOfTable += numberOfBloomFilters * entrySize;
            sizeOfTable += (numberOfBuckets + numberOfEntries) * 
              sizeof(uint32_t);
            return sizeOfTable;
        }

        ElfSymbolVersionTable::ElfSymbolVersionTable(BaseBinary* b, uint64_t o, 
          uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : Section(b, o, fs, ma, ms, i, n),
              entrySize(sizeof(uint16_t))
        {
            uint32_t numSymbols = getFileSize() / entrySize;
            uint16_t* table = new uint16_t[numSymbols];
            getInputFile()->getBytes(o, getFileSize(), (rawbyte_t*)table);

            for (uint32_t i = 0; i < numSymbols; i++)
                symbols.push_back(table[i]);
            delete[] table;
        }

        ElfSymbolVersionTable::~ElfSymbolVersionTable() {
            symbols.clear();
        }

        void ElfSymbolVersionTable::addSymbol(uint16_t s) {
            symbols.push_back(s);
        }

        void ElfSymbolVersionTable::emit() {
            uint16_t* table = new uint16_t[symbols.size()];
            for (uint32_t i = 0; i < symbols.size(); i++)
                table[i] = symbols[i];
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), 
              (rawbyte_t*)table);
            delete[] table;
        }

        // Rearrange symbols according to given indices
        // If symbols was originally: A B C D
        // and newIndices is: 2 3 1 0
        // The symbols will be: C D B A
        void ElfSymbolVersionTable::reorderSymbols(std::vector<uint32_t>
          &newIndices) {
            std::vector<uint16_t> oldSymbols;

            // Fill oldSymbols with the symbols
            oldSymbols.insert(oldSymbols.begin(), symbols.begin(), 
              symbols.end());

            symbols.clear();

            // Fill symbols in the order as given by newIndices
            for (auto i = 0; i < newIndices.size(); i++)
                symbols.push_back(oldSymbols[newIndices[i]]);
        }

        ElfGlobalOffsetEntry::ElfGlobalOffsetEntry(BaseBinary* b, uint64_t o, 
          uint64_t s, uint64_t ma, uint64_t ms, uint32_t i)
            : FileBase(b, o, s),
            MemoryBase(ma, ms),
            IndexBase(i),
            entry(INVALID_PTR),
            matchingFunction(INVALID_PTR)
        {
        }

        ElfGlobalOffsetEntry::~ElfGlobalOffsetEntry(){
            if (IS_VALID_PTR(entry)){
                free(entry);
            }
        }

        void ElfGlobalOffsetEntry::emit(){
            getOutputFile()->putBytes(getFileOffset(), getFileSize(), entry);
        }

        void ElfGlobalOffsetEntry::print(std::ostream& stream){
            stream << TAB "[" << DEC(getIndex()) << "]";

            stream << TAB "val=" << HEX(getValue())
                      << TAB "offset=" << HEX(getFileOffset())
                      << TAB "addr=" << HEX(getMemoryAddress())
                      << ENDL;
        }

        ElfGlobalOffsetEntry32::ElfGlobalOffsetEntry32(BaseBinary* b, 
          uint64_t o, uint64_t a, uint32_t i)
            : ElfGlobalOffsetEntry(b, o, sizeof(uint32_t), a, sizeof(uint32_t),
            i)
        {
            entry = (rawbyte_t*)malloc(getFileSize());
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        void ElfGlobalOffsetEntry32::setValue(uint64_t v) {
            (*(uint32_t*)entry) = v;
        }

        ElfGlobalOffsetEntry64::ElfGlobalOffsetEntry64(BaseBinary* b, 
          uint64_t o, uint64_t a, uint32_t i)
            : ElfGlobalOffsetEntry(b, o, sizeof(uint64_t), a, sizeof(uint64_t),
            i)
        {
            entry = (rawbyte_t*)malloc(getFileSize());
            getInputFile()->getBytes(o, getFileSize(), entry);
        }

        void ElfGlobalOffsetEntry64::setValue(uint64_t v) {
            (*(uint64_t*)entry) = v;
        }

        ElfGlobalOffsetTable::ElfGlobalOffsetTable(BaseBinary* b, uint64_t o, 
          uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n)
            : Section(b, o, fs, ma, ms, i, n)
        {
            uint32_t tablesize = 0;

            uint32_t cur = 0;
            while (tablesize < getFileSize()){
                ElfGlobalOffsetEntry* e;
                if (is32Bit()){
                    e = new ElfGlobalOffsetEntry32(getBinary(), getFileOffset() 
                      + tablesize, getMemoryAddress() + tablesize, cur);
                } else {
                    e = new ElfGlobalOffsetEntry64(getBinary(), getFileOffset() 
                      + tablesize, getMemoryAddress() + tablesize, cur);
                }
                tablesize += e->getFileSize();

                entries.push_back(e);
                cur++;
            }

            EPAXAssert(tablesize == getFileSize(), "GOT size (" 
              << DEC(tablesize) << ") does not match expected size (" 
              << DEC(getFileSize()) << ")");
        }

        ElfGlobalOffsetTable::~ElfGlobalOffsetTable() {
            while (entries.size() > 0) {
                delete entries.back();
                entries.pop_back();
            }
        }

        // Add the given entries and put them in the offset table
        void ElfGlobalOffsetTable::addEntriesToTable(
          std::vector<ElfGlobalOffsetEntry*>& newEntries) {
            uint64_t offsetIncrement = getSizeOfEntry();
            
            for (auto it = newEntries.begin(); it != newEntries.end(); it++) {
                ElfGlobalOffsetEntry* newEntry = *it;
                ElfGlobalOffsetEntry* lastEntry = entries.back();
                newEntry->setFileOffset(lastEntry->getFileOffset() + 
                  offsetIncrement);
                newEntry->setMemoryAddress(lastEntry->getMemoryAddress() + 
                  offsetIncrement);
                newEntry->setIndex(lastEntry->getIndex() + 1);
                entries.push_back(newEntry);
                InstrumentationFunction* matchingFunction = newEntry->
                  getInstrumentationFunction();
                if (matchingFunction != INVALID_PTR)
                    matchingFunction->setRelocationAddress(newEntry->
                      getMemoryAddress());
            }
        }

        void ElfGlobalOffsetTable::emit() {
            for (auto itr = entries.begin(); itr != entries.end(); itr++)
                (*itr)->emit();
        }

        ElfGlobalOffsetEntry* ElfGlobalOffsetTable::getEntry(uint32_t i) {
            EPAXAssert(i < countEntries(), "Index for GOT out of range");
            return entries[i];
        }

        ElfGlobalOffsetEntry* ElfGlobalOffsetTable::getEntryWithAddress(
          uint64_t a) {
            for (auto it = entries.begin(); it != entries.end(); it++) {
                if ((*it)->getMemoryAddress() == a)
                    return (*it);
            }

            return INVALID_PTR;
        }

        // Move first entry in table to the given address and then 
        // shift all the other entries accordingly
        void ElfGlobalOffsetTable::moveEntriesToAddress(uint64_t newAddress) {
            uint64_t nextAddress = newAddress;
            for (auto it = entries.begin(); it != entries.end(); it++) {
                ElfGlobalOffsetEntry* entry = (*it);
                entry->setMemoryAddress(nextAddress);
                nextAddress += entry->getMemorySize();
                InstrumentationFunction* matchingFunction = entry->
                  getInstrumentationFunction();
                if (matchingFunction != INVALID_PTR)
                    matchingFunction->setRelocationAddress(entry->
                      getMemoryAddress());
            }
        }

        // Move first entry in table to the given offset and then 
        // shift all the other entries accordingly
        void ElfGlobalOffsetTable::moveEntriesToFileOffset(uint64_t newOffset) {
            uint64_t nextOffset = newOffset;
            for (auto it = entries.begin(); it != entries.end(); it++) {
                ElfGlobalOffsetEntry* entry = (*it);
                entry->setFileOffset(nextOffset);
                nextOffset += entry->getFileSize();
            }
        }

        void ElfGlobalOffsetTable::print(std::ostream& stream){
            stream << "ElfGlobalOffsetTable scn=" << DEC(getIndex()) << " count=" << DEC(countEntries()) << ENDL;
            for (auto it = entries.begin(); it != entries.end(); it++) {
                (*it)->print(stream);
            }
        }

    } // namespace Elf

} // namespace EPAX
