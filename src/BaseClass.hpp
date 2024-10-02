/**
 * @file BaseClass.hpp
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


#ifndef __EPAX_BaseClass_hpp__
#define __EPAX_BaseClass_hpp__

#if HAVE_CAPSTONE
extern "C" {
#include "capstone.h"
};
#endif

namespace EPAX {

    enum BinaryFormat_e : int;
    typedef BinaryFormat_e BinaryFormat;

    class BaseBinary;
    class Function;
    class InputFile;
    class InstrumentationFunction;
    class InstrumentationPoint;
    class InstrumentationVariable;
    class InstrumentationStringVariable;
    class DetailedInstruction;
    class OutputFile;
    class RelocationTable;
    class StringTable;
    class Symbol;
    class SymbolTable;


    // Information regarding a binary file
    // (e.g. "offset" refers to the number of bytes into a given file)
    class FileBase {
    private:
        BaseBinary* binary;
        uint64_t offset;
        uint64_t size;

    public:
        FileBase(BaseBinary* b, uint64_t o, uint64_t s)
            : binary(b), offset(o), size(s) {}
        virtual ~FileBase() {}

        BaseBinary* getBinary() { return binary; }
#if HAVE_CAPSTONE
        csh getCapstoneHandle();
#endif
        uint64_t getFileOffset() { return offset; }
        uint64_t getFileSize() { return size; }
        InputFile* getInputFile();
        OutputFile* getOutputFile();

        bool is32Bit();

        void setFileOffset(uint64_t o) { offset = o; }
        void setFileSize(uint64_t s) { size = s; }
    }; // class FileBase
  
    class IndexBase {
    private:
        uint32_t index;
        
    public:
        IndexBase(uint32_t i)
            : index(i) {}
        virtual ~IndexBase() {}

        uint32_t getIndex() { return index; }
        void setIndex(uint32_t i) { index = i; }
    }; // class IndexBase

    // Information for when the binary is loaded into memory
    // (e.g. "addr" refers to the virtual address of a structure)  
    class MemoryBase {
    protected:
        uint64_t addr;
    private:
        uint64_t size;

    public:
        MemoryBase(uint64_t a, uint64_t s)
            : addr(a), size(s) {}
        MemoryBase()
            : addr(0), size(0) {}
        virtual ~MemoryBase() {}

        uint64_t getMemoryAddress() { return addr; }
        uint64_t getMemorySize() { return size; }
        void setMemoryAddress(uint64_t a) { addr = a; }
        void setMemorySize(uint64_t s) { size = s; }

        bool inRange(uint64_t a);
        void wedgeMemoryAddress(int64_t wedgeSize);
    }; // class MemoryBase


    class NameBase {
    private:
        std::string name;

    public:
        NameBase() {}
        NameBase(std::string n) { setName(n); }
        virtual ~NameBase() {}

        std::string getName() { return name; }
        bool isName(std::string n);
        void setName(std::string n) { name.clear(); name.append(n); }
    }; // class NameBase

    class BaseBinary : public NameBase {
    protected:

        /**
         * The image file
         */
        InputFile* inputfile;

        /**
         * The instrumented file
         */
        OutputFile* outputfile;

#if HAVE_CAPSTONE
        /**
         * If Capstone exists we need to create a Capstone handle 
         * to disassemble instructions for this binary
         */
        csh capstoneHandle;
#endif

        /**
         * Finds and internally stores all functions in the image
         *
         * @return none
         */
        virtual void findFunctions() = 0;
        void lazyFunctions();
        bool foundfunctions;
        std::vector<Function*>* functions;

        /**
         * Finds and internally stores all symbols in the image
         *
         * @return none
         */
        virtual void findSymbols() = 0;
        void lazySymbols();
        bool foundsymbols;
        std::vector<RelocationTable*>* reltabs; // relocation tables
        std::vector<SymbolTable*>* symtabs;
        std::vector<StringTable*>* strtabs;
        int sveRegLength;
        bool sveLenSet;

    public:
        BaseBinary(std::string n);
        virtual ~BaseBinary();

#if HAVE_CAPSTONE
        void openCapstoneHandle();
        void closeCapstoneHandle();
#endif

        void setSVELength(int sveLength);
        uint32_t getSVELength();
        void setUsesSVELen(bool nonDefault);
        bool hasSetSVELen();
        static const char* getFormatName(BinaryFormat f);
        virtual BinaryFormat getFormat() = 0;
        virtual uint64_t getStartAddr() = 0;
        virtual uint64_t getUniqueID() = 0;
        virtual void emit() = 0;
        virtual bool verify() = 0;
        virtual bool verifyFormat() = 0;
        virtual bool isARM() = 0;
        virtual void describe() = 0;

        virtual bool is32Bit() = 0;
        virtual bool is64Bit() = 0;
        virtual bool isExecutable() = 0;
        virtual bool isSharedObject() = 0;

        virtual uint64_t functionEndAddress(Function* f, Function* nextf) = 0;

        uint32_t countFunctions();
        uint32_t countRelocationTables() { return reltabs->size(); }
        Function* getFirstFunction();
        Function* getNextFunction(Function* f);
        bool isLastFunction(Function* f);

        Function* findFunctionAt(uint64_t addr);

        virtual InputFile* getInputFile() { return inputfile; }
        virtual OutputFile* getOutputFile() { return outputfile; }
#if HAVE_CAPSTONE
        virtual csh getCapstoneHandle() { return capstoneHandle; }
#endif
        void setOutputFile(std::string n);

        virtual void deleteOriginals() { ShouldNotArrive; }
        
        virtual uint64_t getFileSize();

        virtual uint32_t getID() { return 0; } // TODO: should be some kind of unique id
        RelocationTable* getRelocationTable(uint32_t i);
        SymbolTable* getSymbolTable(uint32_t i);
        uint32_t getSymTabIndexWithSymbol(Symbol* sym);
        virtual bool insideTextRange(uint64_t a) = 0;

        virtual DetailedInstruction* findInstruction(uint64_t addr);

        virtual void printSections(std::ostream& stream = std::cout) = 0;
        virtual void printFunctions(std::ostream& stream = std::cout) = 0;
        virtual void printProgramEntry(std::ostream& stream = std::cout) = 0;
        virtual void printProgramExit(std::ostream& stream = std::cout) = 0;

        // Virtual instrumentation functions
        // Should only be executed by InstrumentedXBinary objects
        virtual InstrumentationFunction* addInstrumentationFunction(std::string
          funcName) = 0;
        virtual void addInstrumentationLibrary(std::string libName) = 0;
        virtual void addInstrumentationPoint(InstrumentationPoint* instPt) = 0;
        virtual InstrumentationVariable* addInstrumentationVariable(
          std::string varName, uint64_t eSize, uint64_t num) = 0;
        virtual InstrumentationStringVariable* addInstrumentationStringVariable(
          std::string varName, uint64_t num) = 0;
        virtual void extendTextSegment() = 0;
        virtual InstrumentationVariable* getGlobalVariable(std::string varName) 
          = 0;
        virtual uint64_t getInstrumentedDataStartAddress() = 0;
        virtual bool insnIsInstrumentable(DetailedInstruction* insn,
          InsnPosition pos) = 0;
        virtual InstrumentationPoint* instrumentInstruction(
          DetailedInstruction* insn, InsnPosition pos, bool makeDynamic,
          uint64_t dynamicKey, bool isRelocatedFunction = false) = 0;
        virtual bool isGlobalVariable(std::string varName) = 0;
        virtual void makeRoomForInstrumentation() = 0;
        virtual void regenerateLinkedInstructions() = 0;
        virtual void setUpForDynamicInstrumentation() = 0;
        virtual void setUpInstrumentationFunctions() = 0;
        virtual void setUpInstrumentationLibraries() = 0;
        virtual void setUpInstrumentationPoints() = 0;
        virtual void setUpInstrumentationVariables() = 0;

    }; // class BaseBinary

    extern bool compareMemory(MemoryBase* m1, MemoryBase* m2);
    extern double getTimeStamp();
    extern char* sha1sum(char* buffer, uint32_t size, uint64_t* first64);


} // namespace EPAX
#endif // __EPAX_BaseClass_hpp__

