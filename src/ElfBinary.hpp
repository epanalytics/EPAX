/**
 * @file ElfBinary.hpp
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


#ifndef __EPAX_ElfBinary_hpp__
#define __EPAX_ElfBinary_hpp__

namespace EPAX {

    // Forward declarations from EPAX namespace
    class DynamicInstrumentationData;
    class InstrumentationFunction;
    class InstrumentationVariable;
    class InstrumentationPoint;

    namespace Elf {

        class ElfDynamicTable;
        class ElfGlobalOffsetEntry;
        class ElfGlobalOffsetTable;
        class ElfHashTable;
        class ElfRelocation;
        class ElfRelocationTable;
        class ElfStringTable;
        class ElfSymbolTable;
        class ElfSymbolVersionTable;
        class FileHeader;
        class SectionHeader;
        class ProgramHeader;

/*
 *  Note: Most ELF structures are based off of the same base components:
 *      - BaseBinary
 *      - FileBase
 *      - MemoryBase
 *      - SymbolBase
 *      - IndexBase
 *      - NameBase
 *
 *  These are located in the BaseClass files. See them for more information.
 *
 *  Constructors in this file then use the following naming conventions:
 *      - b:   The BaseBinary
 *      - o:   The FileBase offset
 *      - s:   The FileBase size
 *      - ma:  The MemoryBase address
 *      - ms:  The MemoryBase size
 *      - i:   The IndexBase index
 *      - n:   The NameBase name
*/
        

        class ElfBinary : public BaseBinary {
        protected:
            FileHeader* fileheader;

            bool foundsections;
            std::vector<SectionHeader*>* sections;
            bool foundsegments;
            std::vector<ProgramHeader*>* segments;

            ElfStringTable* dynamicStringTable;
            ElfSymbolTable* dynamicSymbolTable;
            ElfDynamicTable* dynamicTable;

            uint64_t fileID;
            char* fileSha1sum;

            ElfGlobalOffsetTable* gotPLT;
            std::vector<ElfHashTable*> hashTables;
            ProgramHeader* instrumentationSegment;
            ElfRelocationTable* pltTable;
            ElfSymbolVersionTable* symbolVersionTable;

            Function* pltStubFunction;
        
        public:
            ElfBinary(std::string n);
            virtual ~ElfBinary();

            virtual BinaryFormat getFormat() = 0;
            uint64_t getStartAddr();

            bool verify();
            bool verifyFormat();
            bool isARM();
            void describe();

            void findFunctions();
            void findSymbols();
            void findSections();
            void findSegments();
            void findPLTFunctions();

            ElfStringTable* getDynamicStringTable() {
              return dynamicStringTable; }
            ElfSymbolTable* getDynamicSymbolTable() {
              return dynamicSymbolTable; }
            ElfDynamicTable* getDynamicTable() { return dynamicTable; }
            ElfGlobalOffsetTable* getGOTPLT() { return gotPLT; }
            ProgramHeader* getInstrumentationSegment() { return 
              instrumentationSegment; }
            ElfRelocationTable* getPLTTable() { return pltTable; }
            SectionHeader* getSection(uint64_t index);
            ElfSymbolVersionTable* getSymbolVersionTable() { return 
              symbolVersionTable; }
            Function* getPLTStubFunction() { return pltStubFunction; } 

            bool is32Bit();
            bool is64Bit();

            bool isExecutable();
            bool isSharedObject();

            ElfStringTable* findStringTable(uint32_t i);
            bool insideTextRange(uint64_t a);

            SectionHeader* getDataSection();
            SectionHeader* getDynamicSection();
            ProgramHeader* getDynamicSegment();
            ProgramHeader* getFirstTextSegment();
            SectionHeader* getFirstTextSection();
            SectionHeader* getGOTPLTSection();
            SectionHeader* getPLTSection();

            ElfRelocation* getRelocationWithAddr(uint64_t addr);
            ElfRelocation* getRelocationWithSymbol(uint64_t symIndex);
            SectionHeader* getSectionWithAddr(uint64_t addr);

            uint64_t getUniqueID() { return fileID; }
            char* getSHA1Sum() { return fileSha1sum; }

            void printSections(std::ostream& stream = std::cout);
            void printFunctions(std::ostream& stream = std::cout);  
            void printProgramEntry(std::ostream& stream = std::cout);
            void printProgramExit(std::ostream& stream = std::cout);

            void setInstrumentationSegment(ProgramHeader* h) { 
              instrumentationSegment = h; }

            void updateLinks();

            uint64_t vaddrToFile(uint64_t v);
            uint64_t functionEndAddress(Function* f, Function* nextf);
            struct addrRangeCompare {
                bool operator () (const uint64_t& lhs, const uint64_t& rhs) 
                  const { return lhs < rhs; }
            };

            // Instrumentation functions
            // Should only be executed by InstrumentedXBinary objects
            InstrumentationFunction* addInstrumentationFunction(std::string 
              funcName)
              { ShouldNotArrive; }
            void addInstrumentationLibrary(std::string libName)
              { ShouldNotArrive; }
            void addInstrumentationPoint(InstrumentationPoint* instPt) 
              { ShouldNotArrive; }
            InstrumentationVariable* addInstrumentationVariable(
              std::string varName, uint64_t eSize, uint64_t num) 
              { ShouldNotArrive; }
            InstrumentationStringVariable* addInstrumentationStringVariable(
              std::string varName, uint64_t num) { ShouldNotArrive; }
            void emit() { ShouldNotArrive; }
            void extendTextSegment() { ShouldNotArrive; }
            InstrumentationVariable* getGlobalVariable(std::string varName) 
              { ShouldNotArrive; }
            uint64_t getInstrumentedDataStartAddress() { ShouldNotArrive; }
            bool insnIsInstrumentable(DetailedInstruction* insn, InsnPosition pos)
              { ShouldNotArrive; }
            InstrumentationPoint* instrumentInstruction(DetailedInstruction* insn,
              InsnPosition pos, bool makeDynamic, uint64_t dynamicKey, bool
              isRelocatedFunction = false) { ShouldNotArrive; }
            bool isGlobalVariable(std::string varName) { ShouldNotArrive; } 
            void makeRoomForInstrumentation() { ShouldNotArrive; }
            void regenerateLinkedInstructions() { ShouldNotArrive; }
            void setUpForDynamicInstrumentation() { ShouldNotArrive; }
            void setUpInstrumentationFunctions() { ShouldNotArrive; }
            void setUpInstrumentationLibraries() { ShouldNotArrive; }
            void setUpInstrumentationPoints() { ShouldNotArrive; }
            void setUpInstrumentationPointsWithRelocation() { 
              ShouldNotArrive; }
            void setUpInstrumentationPointsWithTrampolines() { 
              ShouldNotArrive; }
            void setUpInstrumentationVariables() { ShouldNotArrive; }


        }; // class ElfBinary

        // Instrumented version of the ElfBinary that has
        // all the functionality of an ElfBinary plus extra
        // instrumentation functionality. It also contains
        // a copy of the ElfBinary in case this is ever
        // necessary.
        class InstrumentedElfBinary : public ElfBinary {
        protected:
            ElfBinary* original;
            std::vector<InstrumentationFunction*>* instrumentationFunctions;
            std::vector<NameBase*>* instrumentationLibraries;
            std::vector<InstrumentationVariable*>* instrumentationVars;
            std::vector<DynamicInstrumentationData*>* dynamicData;
            std::vector<InstrumentationPoint*>* instrumentationPoints;
            // TODO verify that each instruction here is an instrumentation
            // instruction
            std::vector<DetailedInstruction*>* instrumentationInsns;
            std::vector<InstrumentationPoint*>* relocatedFunctions;

            // Variables to marks certain sections
            uint64_t instDataStartAddr; // Where plt addrs + variables start
            uint64_t instDataStartOffset; // ''
            uint64_t instDataSize;      // Total size of data section
            uint64_t instDataOffsetSize; // ''
            uint64_t instTextStartAddr; // Where code starts
            uint64_t instTextStartOffset; // ''

            bool useDynamicInst;

        public:
            InstrumentedElfBinary(std::string n);
            virtual ~InstrumentedElfBinary();

            void findFunctions();
            bool verify();

            void deleteOriginals();

            // Virtual instrumentation functions
            // Should only be executed by InstrumentedXBinary objects
            InstrumentationFunction* addInstrumentationFunction(std::string 
              funcName);
            void addInstrumentationLibrary(std::string libName);
            void addInstrumentationPoint(InstrumentationPoint* instPt);
            InstrumentationVariable* addInstrumentationVariable(
              std::string varName, uint64_t eSize, uint64_t num);
            InstrumentationStringVariable* addInstrumentationStringVariable(
              std::string varName, uint64_t num);
            void addInstrumentationVariable(InstrumentationVariable* var);
            void addRelocatedFunction(InstrumentationPoint* instPt);
            uint64_t fixPLTStubs(uint64_t currentInstAddr, uint64_t 
              currentInstOffset);
            bool generateJump(DetailedInstruction* jumpFromInsn, 
              std::vector<std::string>& insnsStrs, uint64_t jumpFromAddr, 
              uint64_t jumpToAddr, std::string deadReg);
            bool generateUnconditionalJump(std::vector<std::string>& insnsStrs, 
              uint64_t jumpFromAddr, uint64_t jumpToAddr, std::string deadReg);
            void generatePLTStub(std::vector<std::string>& insnStrs, uint64_t
              startInstAddr, uint64_t GOTAddr);
            void generateRegisterRestore(std::vector<std::string>& insnStrs);
            void generateRegisterSave(std::vector<std::string>& insnStrs);
            InstrumentationVariable* getGlobalVariable(std::string varName);
            void getInitializationPoints(std::vector<InstrumentationPoint*>&
              initInstPts);
            uint64_t getInstrumentedDataStartAddress();
            uint64_t getInstrumentedDataStartOffset();
            uint64_t getInstrumentedDataSize() { return instDataSize; }
            uint64_t getInstrumentedDataOffsetSize() { 
              return instDataOffsetSize; }
            uint64_t getInstrumentedTextStartAddress();
            uint64_t getInstrumentedTextStartOffset();
            std::string getRestoreJumpRegString(std::string reg);
            std::string getSaveJumpRegString(std::string reg);
            bool insnIsInstrumentable(DetailedInstruction* insn, InsnPosition pos);
            InstrumentationPoint* instrumentInstruction(DetailedInstruction* insn,
              InsnPosition pos, bool makeDynamic, uint64_t dynamicKey, bool
              isRelocatedFunction = false);
            bool isGlobalVariable(std::string varName);
            void setInstrumentedDataStartAddress(uint64_t addr);
            void setInstrumentedDataStartOffset(uint64_t o);
            void setInstrumentedDataSize(uint64_t sz) { instDataSize = sz; }
            void setInstrumentedDataOffsetSize(uint64_t sz) { 
              instDataOffsetSize = sz; }
            void setInstrumentedTextStartAddress(uint64_t addr);
            void setInstrumentedTextStartOffset(uint64_t o);
            void emit();
            void extendTextSegment();
            uint64_t getNextAlignedAddress(uint64_t address, 
              uint64_t alignment);
            void makeRoomForInstrumentation();
            void mergeSameInstrumentationPoints();
            void regenerateLinkedInstructions();
            void relocateJump(DetailedInstruction* jumpFromInsn, 
              std::vector<std::string>& insnsStrs, uint64_t jumpFromAddr, 
              uint64_t jumpToAddr);
            void setUpForDynamicInstrumentation();
            void setUpInstrumentationFunctions();
            void setUpInstrumentationLibraries();
            void setUpInstrumentationPoints();
            void setUpInstrumentationPointsWithRelocation();
            void setUpInstrumentationPointsWithTrampolines();
            void setUpInstrumentationVariables();
            void updateSectionOffsets(SectionHeader* increasedSectionHeader);
            void wedge(uint64_t wedgeSize);

        }; // class InstrumentedElfBinary


        class ElfBinary32 : public ElfBinary {
        public:
            ElfBinary32(std::string n);
            virtual ~ElfBinary32() {}

            BinaryFormat getFormat();
        }; // class ElfBinary32

        class ElfBinary64 : public ElfBinary {
        public:
            ElfBinary64(std::string n);
            virtual ~ElfBinary64() {}

            BinaryFormat getFormat();
        }; // class ElfBinary64

        class InstrumentedElfBinary32 : public InstrumentedElfBinary {
        public:
            InstrumentedElfBinary32(std::string n);
            virtual ~InstrumentedElfBinary32() {}

            BinaryFormat getFormat();
        }; // class InstrumentedElfBinary32

        class InstrumentedElfBinary64 : public InstrumentedElfBinary {
        public:
            InstrumentedElfBinary64(std::string n);
            virtual ~InstrumentedElfBinary64() {}

            BinaryFormat getFormat();
        }; // class InstrumentedElfBinary64

        class FileHeader : public FileBase {
        protected:
            rawbyte_t* entry;

        public:
            FileHeader(BaseBinary* b, uint64_t o, uint64_t s);
            virtual ~FileHeader();

            virtual uint64_t getStartAddr() = 0;
            virtual bool verify() = 0;
            virtual bool verifyFormat() = 0;
            virtual bool isARM() = 0;
            virtual void describe();
            virtual uint32_t getISA() = 0;
            virtual uint32_t getBits() = 0;

            void emit();

            virtual uint32_t getSectionCount() = 0;
            virtual uint64_t getSecTableOffset() = 0;
            virtual uint32_t getShdrSize() = 0;
            virtual uint32_t getShdrStringIndex() = 0;
            virtual uint32_t getSegmentCount() = 0;
            virtual uint64_t getSegTableOffset() = 0;
            virtual uint32_t getSize() = 0;
            virtual uint32_t getPhdrSize() = 0;
            virtual uint32_t getFileType() = 0;

            virtual void incrementSectionCount() = 0;
            virtual void incrementSegmentCount() = 0;
            virtual void setSecTableOffset(uint64_t) = 0;
            virtual void setStartAddr(uint64_t) = 0;

        }; // class FileHeader

        class FileHeader32 : public FileHeader {
        public:

            FileHeader32(BaseBinary* b, uint64_t o);
            virtual ~FileHeader32() {}

            uint64_t getStartAddr();
            bool verify();
            bool verifyFormat();
            bool isARM();
            uint32_t getISA();
            uint32_t getBits();

            uint32_t getSectionCount();
            uint64_t getSecTableOffset();
            uint32_t getShdrSize();
            uint32_t getShdrStringIndex();
            uint32_t getSegmentCount();
            uint64_t getSegTableOffset();
            uint32_t getSize();
            uint32_t getPhdrSize();
            uint32_t getFileType();

            void incrementSectionCount();
            void incrementSegmentCount();
            void setSecTableOffset(uint64_t);
            void setStartAddr(uint64_t);

        }; // class FileHeader32

        class FileHeader64 : public FileHeader {
        public:
            FileHeader64(BaseBinary* b, uint64_t o);
            virtual ~FileHeader64() {}

            uint64_t getStartAddr();
            bool verify();
            bool verifyFormat();
            bool isARM();
            uint32_t getISA();
            uint32_t getBits();

            uint32_t getSectionCount();
            uint64_t getSecTableOffset();
            uint32_t getShdrSize();
            uint32_t getShdrStringIndex();
            uint32_t getSegmentCount();
            uint64_t getSegTableOffset();
            uint32_t getSize();
            uint32_t getPhdrSize();
            uint32_t getFileType();

            void incrementSectionCount();
            void incrementSegmentCount();
            void setSecTableOffset(uint64_t);
            void setStartAddr(uint64_t);

        }; // class FileHeader64

        class ElfSymbol : public Symbol {
        protected:
            rawbyte_t* entry;

            uint32_t gnuBucket;
            uint32_t gnuHash;

        public:
            ElfSymbol(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ElfSymbol();

            void emit();
            void print(std::ostream& stream = std::cout);

            virtual uint64_t getNameIndex() = 0;
            virtual uint64_t getValue() = 0;
            virtual uint32_t getSection() = 0; // Section Index
            virtual uint32_t getSize() = 0;
            virtual uint32_t getType() = 0;
            virtual uint32_t getBinding() = 0;
            virtual uint64_t getVisibility() = 0;

            SectionHeader* inSection(); // Section the address is located in
            bool isFunction();
            bool isSection();
            bool isThumbFunction();
            uint32_t getBucket() { return gnuBucket; }
            uint64_t getFunctionAddress();
            uint32_t getHash() { return gnuHash; }

            virtual void setNameIndex(uint64_t) = 0;
            virtual void setValue(uint64_t) = 0;
            virtual void setSection(uint32_t) = 0;
            virtual void setSize(uint32_t) = 0;
            virtual void setType(uint32_t) = 0;
            virtual void setBinding(uint32_t) = 0;
            virtual void setVisibility(uint64_t) = 0;

            void setBucket(uint32_t b) { gnuBucket = b; }
            void setHash(uint32_t h) { gnuHash = h; }

            bool operator<(const ElfSymbol &b);


        }; // class ElfSymbol

        class ElfSymbol32 : public ElfSymbol {
        public:
            ElfSymbol32(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfSymbol32() {}

            uint64_t getNameIndex();
            uint64_t getValue();
            uint32_t getSection();
            uint32_t getSize();
            uint32_t getType();
            uint32_t getBinding();
            uint64_t getVisibility();

            void setNameIndex(uint64_t);
            void setValue(uint64_t);
            void setSection(uint32_t);
            void setSize(uint32_t);
            void setType(uint32_t);
            void setBinding(uint32_t);
            void setVisibility(uint64_t);
  
        }; // class ElfSymbol32

        class ElfSymbol64 : public ElfSymbol {
        public:
            ElfSymbol64(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfSymbol64() {}

            uint64_t getNameIndex();
            uint64_t getValue();
            uint32_t getSection();
            uint32_t getSize();
            uint32_t getType();
            uint32_t getBinding();
            uint64_t getVisibility();

            void setNameIndex(uint64_t);
            void setValue(uint64_t);
            void setSection(uint32_t);
            void setSize(uint32_t);
            void setType(uint32_t);
            void setBinding(uint32_t);
            void setVisibility(uint64_t);

        }; // class ElfSymbol64

        class ElfRelocation : public Relocation {
        protected:
            rawbyte_t* entry;

            ElfGlobalOffsetEntry* gotEntry;
            ElfSymbol* symbol;

            bool withInstFunction;
            bool withPLTFunction;
            InstrumentationFunction* instFunction;
            Function* pltFunction;

        public:
            ElfRelocation(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ElfRelocation();

            void emit();
            void print(std::ostream& stream = std::cout);

            virtual uint64_t getAddress() = 0;
            virtual uint64_t getInfo() = 0;
            virtual uint64_t getSymbolIndex() = 0;
            virtual uint64_t getRelType() = 0;
            virtual uint64_t getAddend() = 0;

            ElfGlobalOffsetEntry* getEntry() { return gotEntry; }
            InstrumentationFunction* getInstrumentationFunction();
            Function* getPLTFunction();
            ElfSymbol* getSymbol() { return symbol; }

            bool hasInstrumentationFunction() { return withInstFunction; }
            bool hasPLTFunction() { return withPLTFunction; }

            virtual bool isPLTRelocation() = 0;
            virtual bool isRelativeRelocation() = 0;

            virtual void setAddress(uint64_t) = 0;
            virtual void setSymbolIndex(uint64_t) = 0;
            virtual void setRelType(uint64_t) = 0;
            virtual void setAddend(uint64_t) = 0;

            void setEntry(ElfGlobalOffsetEntry* e) { gotEntry = e; }
            void setInstrumentationFunction(InstrumentationFunction* i);
            void setPLTFunction(Function* f);
            void setSymbol(ElfSymbol* sym) { symbol = sym; }

            void wedge(uint64_t);
  
        }; // class ElfRelocation

        class ElfRelocation32 : public ElfRelocation {
        public:
            ElfRelocation32(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfRelocation32() {}

            uint64_t getAddress();
            uint64_t getInfo();
            uint64_t getSymbolIndex();
            uint64_t getRelType();
            uint64_t getAddend();

            bool isPLTRelocation();
            bool isRelativeRelocation();
  
            void setAddress(uint64_t);
            void setSymbolIndex(uint64_t);
            void setRelType(uint64_t);
            void setAddend(uint64_t);

        }; // class ElfRelocation32

        class ElfRelocation64 : public ElfRelocation {
        public:
            ElfRelocation64(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfRelocation64() {}

            uint64_t getAddress();
            uint64_t getInfo();
            uint64_t getSymbolIndex();
            uint64_t getRelType();
            uint64_t getAddend();

            bool isPLTRelocation();
            bool isRelativeRelocation();
  
            void setAddress(uint64_t);
            void setSymbolIndex(uint64_t);
            void setRelType(uint64_t);
            void setAddend(uint64_t);

        }; // class ElfRelocation64

        class ElfStringTable : public StringTable {
        private:
            rawbyte_t* entry;

        public:
            ElfStringTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n);
            ~ElfStringTable();

            uint64_t addStringToTable(std::string newString);

            void emit();

            char* getStringAt(uint32_t i);

            void print(std::ostream& stream = std::cout);
        }; // class ElfStringTable

        class ElfSymbolTable : public SymbolTable {
        private:
            ElfStringTable* stringtab;

        public:
            ElfSymbolTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n, ElfStringTable* st);
            ~ElfSymbolTable() {}

            void addSymbolsToTable(std::vector<ElfSymbol*>& newSymbols);

            void emit();
            uint32_t getSizeOfSymbol() { return 
              symbols->front()->getFileSize(); }

            void moveSymbolsToFileOffset(uint64_t newOffset);

            void print(std::ostream& stream = std::cout);

            void sortForGnuHash(uint32_t firstSymIndex, uint32_t numBuckets);
            
        }; // class ElfSymbolTable

        class ElfRelocationTable : public RelocationTable {
        public:
            ElfRelocationTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n);
            ~ElfRelocationTable();

            void addRelocationsToTable(std::vector<ElfRelocation*>& 
              newRelocations);

            ElfRelocation* getRelocationWithAddr(uint64_t addr);
            ElfRelocation* getRelocationWithSymbol(uint64_t symIndex);
            uint64_t getSizeOfRelocation();

            void emit();
            void moveRelocationsToFileOffset(uint64_t newOffset);
            void print(std::ostream& stream = std::cout);

            void refreshAddresses();

            void setGOTEntries(ElfGlobalOffsetTable* gotTable);
            void setPLTFunctions(std::vector<Function*>& functions);
            void setSymbols(ElfSymbolTable* symTable);


        }; // class ElfRelocationTable

        class SectionHeader : public FileBase, public NameBase, public
          IndexBase {
        protected:
            rawbyte_t* entry;

        public:
            SectionHeader(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~SectionHeader();

            virtual void emit();
            void emitOriginalSection(SectionHeader* origSection);

            virtual void print(std::ostream& stream = std::cout);

            bool hasValidAlignment();

            bool isBSS();
            bool isData();
            bool isDebug();
            bool isDynamic();
            bool isFini();
            bool isGnuHash();
            bool isGOT();
            bool isPLT();
            bool isRelocation();
            bool isString();
            bool isSymbol();
            bool isSysvHash();
            bool isText();
            bool isVersym();

            bool isRead();
            bool isWrite();
            bool isExec();
            bool isAlloc();
            bool isMerge();

            bool inRange(uint64_t a);
            bool verify();

            rawbyte_t* getEntry() { return entry; }

            virtual uint64_t getNameIndex() = 0;
            virtual uint64_t getType() = 0;
            virtual uint64_t getVirtAddr() = 0;
            virtual uint64_t getFOffset() = 0;
            virtual uint64_t getSectionLink() = 0;
            virtual uint64_t getAlignment() = 0;
            virtual uint64_t getEntrySize() = 0;
            virtual uint64_t getFlags() = 0;
            virtual uint64_t getSize() = 0;

            virtual void setType(uint64_t) = 0;
            virtual void setVirtAddr(uint64_t) = 0;
            virtual void setFOffset(uint64_t) = 0;
            virtual void setAlignment(uint64_t) = 0;
            virtual void setSize(uint64_t) = 0;

        }; // class SectionHeader

        class SectionHeader32 : public SectionHeader {
        public:
            SectionHeader32(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~SectionHeader32() {}

            uint64_t getNameIndex() override;
            uint64_t getType() override;
            uint64_t getVirtAddr() override;
            uint64_t getFOffset() override;
            uint64_t getSectionLink() override;
            uint64_t getAlignment() override;
            uint64_t getEntrySize() override;
            uint64_t getFlags() override;
            uint64_t getSize() override;

            void setType(uint64_t) override;
            void setVirtAddr(uint64_t) override;
            void setFOffset(uint64_t) override;
            void setAlignment(uint64_t) override;
            void setSize(uint64_t) override;

        }; // class SectionHeader32

        class SectionHeader64 : public SectionHeader {
        public:
            SectionHeader64(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~SectionHeader64() {}

            uint64_t getNameIndex() override;
            uint64_t getType() override;
            uint64_t getVirtAddr() override;
            uint64_t getFOffset() override;
            uint64_t getSectionLink() override;
            uint64_t getAlignment() override;
            uint64_t getEntrySize() override;
            uint64_t getFlags() override;
            uint64_t getSize() override;

            void setType(uint64_t) override;
            void setVirtAddr(uint64_t) override;
            void setFOffset(uint64_t) override;
            void setAlignment(uint64_t) override;
            void setSize(uint64_t) override;

        }; // class SectionHeader64

        class ProgramHeader : public FileBase, public MemoryBase, public IndexBase {
        protected:
            rawbyte_t* entry;

        public:
            // TODO MemoryBase is never initialized. Does it make sense to 
            // have it?
            ProgramHeader(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ProgramHeader();

            bool hasValidAlignment();
            bool isExec();
            bool isRead();
            bool isWrite();
            bool isPHDRSegment();
            bool isValidVaddr(uint64_t v);
            void setWrite();
            uint64_t vaddrToFileaddr(uint64_t v);
            bool verify();

            void emit();
            virtual void print(std::ostream& stream = std::cout);

            virtual uint64_t getVaddr() = 0;
            virtual uint64_t getPaddr() = 0;
            virtual uint64_t getFSize() = 0;
            virtual uint64_t getMSize() = 0;
            virtual uint32_t getSegmentType() = 0;
            virtual uint64_t getFlags() = 0;
            virtual uint32_t getAlignment() = 0;
            virtual uint64_t getFOffset() = 0;

            virtual void setVaddr(uint64_t) = 0;
            virtual void setPaddr(uint64_t) = 0;
            virtual void setFSize(uint64_t) = 0;
            virtual void setMSize(uint64_t) = 0;
            virtual void setFlags(uint64_t) = 0;
            virtual void setFOffset(uint64_t) = 0;

        }; // class ProgramHeader

        class ProgramHeader32 : public ProgramHeader {
        public:
            ProgramHeader32(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ProgramHeader32() {}

            uint64_t getVaddr();
            uint64_t getPaddr();
            uint64_t getFSize();
            uint64_t getMSize();
            uint32_t getSegmentType();
            uint64_t getFlags();
            uint32_t getAlignment();
            uint64_t getFOffset();

            void setVaddr(uint64_t);
            void setPaddr(uint64_t);
            void setFSize(uint64_t);
            void setMSize(uint64_t);
            void setFlags(uint64_t);
            void setFOffset(uint64_t);
        }; // class ProgramHeader32

        class ProgramHeader64 : public ProgramHeader {
        public:
            ProgramHeader64(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ProgramHeader64() {}

            uint64_t getVaddr();
            uint64_t getPaddr();
            uint64_t getFSize();
            uint64_t getMSize();
            uint32_t getSegmentType();
            uint64_t getFlags();
            uint32_t getAlignment();
            uint64_t getFOffset();

            void setVaddr(uint64_t);
            void setPaddr(uint64_t);
            void setFSize(uint64_t);
            void setMSize(uint64_t);
            void setFlags(uint64_t);
            void setFOffset(uint64_t);
        }; // class ProgramHeader32

        // The Dynamic table includes a set of dynamic structures (ElfDynamic)
        class ElfDynamic : public FileBase, public IndexBase {
        protected:
            rawbyte_t* entry;

        public:
            ElfDynamic(BaseBinary* b, uint64_t o, uint64_t s, uint32_t i);
            virtual ~ElfDynamic();
            
            void emit();

            virtual uint64_t getAddrValue() = 0;
            virtual uint64_t getIntValue() = 0;
            virtual uint64_t getTag() = 0;

            bool isAddressDynamic();
            bool isFini();
            bool isFiniArray();
            bool isGNUHash();
            bool isHash();
            bool isInit();
            bool isInitArray();
            bool isJmpRel();
            bool isPLTGOT();
            bool isPLTRelSz();
            bool isRel();
            bool isRela();
            bool isStrTab();
            bool isSymTab();
            bool isVerNeed();
            bool isVerSym();

            virtual void setAddrValue(uint64_t) = 0;
            virtual void setIntValue(uint64_t) = 0;
            virtual void setTag(uint64_t) = 0;

        }; // class ElfDynamic

        class ElfDynamic32 : public ElfDynamic {
        public:
            ElfDynamic32(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfDynamic32() {}

            uint64_t getAddrValue();
            uint64_t getIntValue();
            uint64_t getTag();

            void setAddrValue(uint64_t);
            void setIntValue(uint64_t);
            void setTag(uint64_t);

        }; // class ElfDynamic32

        class ElfDynamic64 : public ElfDynamic {
        public:
            ElfDynamic64(BaseBinary* b, uint64_t o, uint32_t i);
            virtual ~ElfDynamic64() {}

            uint64_t getAddrValue();
            uint64_t getIntValue();
            uint64_t getTag();

            void setAddrValue(uint64_t);
            void setIntValue(uint64_t);
            void setTag(uint64_t);

        }; // class ElfDynamic64

        // The Dynamic section includes a table, which is a set of dymamic
        // structures, which we will store as ElfDynamics
        class ElfDynamicTable : public Section {
        protected:
            std::vector<ElfDynamic*>* dynamics;

        public:
            ElfDynamicTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma, uint64_t ms, uint32_t i, std::string n);
            ~ElfDynamicTable();

            void addDynamicsToFront(std::vector<ElfDynamic*>& newDynamics);
            uint32_t countDynamics() { return dynamics->size(); }
            void emit();
            ElfDynamic* getDynamic(uint32_t i);
            uint32_t getSizeOfDynamic() { return 
              dynamics->front()->getFileSize(); }
            void moveDynamicsToFileOffset(uint64_t newOffset);
            void moveGOTToAddress(uint64_t newAddress);
            void updateAddress(uint64_t old, uint64_t current);
            void updateAddresses(std::map<uint64_t, uint64_t>& 
              changedAddresses);

        }; // class ElfDynamicTable

        // ELF hash tables. Currently there are two kinds: one that uses
        // a chain (this is the SYSV Hash) and one that uses a bloom filter 
        // (this is the GNU Hash). For more information on the former:
        //   https://flapenguin.me/elf-dt-hash
        //   https://docs.oracle.com/cd/E23824_01/html/819-0690/chapter6-48031.
        //     html
        // For more information on the GNU hash:
        //   https://blogs.oracle.com/solaris/post/gnu-hash-elf-sections
        class ElfHashTable : public Section {
        protected:
            uint32_t entrySize;
            uint32_t numberOfBuckets;
            uint32_t numberOfEntries;

            std::vector<uint32_t> buckets;
            std::vector<uint32_t> entries;
        public:
            ElfHashTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t ma,
              uint64_t ms, uint32_t i, std::string n);
            virtual ~ElfHashTable();

            // Return size of table
            virtual uint64_t buildTable(ElfSymbolTable* symTable, uint64_t 
              numNewEntries) = 0;
            virtual uint64_t getSizeOfTable() = 0;
            virtual void print(std::ostream& stream = std::cout);
        }; // ElfHashTable

        class ElfSysvHashTable : public ElfHashTable {
        public:
            ElfSysvHashTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t 
              ma, uint64_t ms, uint32_t i, std::string n);
            virtual ~ElfSysvHashTable() {}

            // TODO: Still need to implement
            uint64_t buildTable(ElfSymbolTable* symTable, uint64_t 
              numNewEntries);
            void emit();
            uint64_t getSizeOfTable();
        }; // ElfSysvHashTable

        class ElfGnuHashTable : public ElfHashTable {
        protected:
            uint32_t firstSymIndex;
            uint32_t numberOfBloomFilters;
            uint32_t shiftCount;

            std::vector<uint64_t> bloomFilters;
        public:
            ElfGnuHashTable(BaseBinary* b, uint64_t o, uint64_t fs, uint64_t 
              ma, uint64_t ms, uint32_t i, std::string n);
            virtual ~ElfGnuHashTable() {}

            uint64_t buildTable(ElfSymbolTable* symTable, uint64_t 
              numNewEntries);
            void emit();
            uint64_t getSizeOfTable();

        }; // ElfGnuHashTable

        class ElfSymbolVersionTable : public Section {
        protected:
            uint32_t entrySize;
            std::vector<uint16_t> symbols;
        public:
            ElfSymbolVersionTable(BaseBinary* b, uint64_t o, uint64_t fs, 
              uint64_t ma, uint64_t ms, uint32_t i, std::string n);
            virtual ~ElfSymbolVersionTable();

            void addSymbol(uint16_t s);

            void emit();
            uint64_t getNumberOfSymbols() { return symbols.size(); }
            uint32_t getSizeOfSymbol() { return entrySize; }

            void reorderSymbols(std::vector<uint32_t> &newIndices);
        }; // ElfSymbolVersionTable

        class ElfGlobalOffsetEntry : public FileBase, public MemoryBase, 
          public IndexBase {
        protected:
            rawbyte_t* entry;

            InstrumentationFunction* matchingFunction;
        public:
            ElfGlobalOffsetEntry(BaseBinary* b, uint64_t o, uint64_t fs, 
              uint64_t ma, uint64_t ms, uint32_t i);
            virtual ~ElfGlobalOffsetEntry();
            
            void emit();
            InstrumentationFunction* getInstrumentationFunction() {
              return matchingFunction; }
            uint64_t getValue() { return *((uint64_t*)(entry)); }
            void print(std::ostream& stream = std::cout);
            void setInstrumentationFunction(InstrumentationFunction* f) {
              matchingFunction = f; }
            virtual void setValue(uint64_t v) = 0;
        }; // ElfGlobalOffsetEntry

        class ElfGlobalOffsetEntry32 : public ElfGlobalOffsetEntry {
        public:
            ElfGlobalOffsetEntry32(BaseBinary* b, uint64_t o, uint64_t ma, 
              uint32_t i);
            virtual ~ElfGlobalOffsetEntry32() {}

            void setValue(uint64_t v);
        }; // class ElfGlobalOffsetEntry32

        class ElfGlobalOffsetEntry64 : public ElfGlobalOffsetEntry {
        public:
            ElfGlobalOffsetEntry64(BaseBinary* b, uint64_t o, uint64_t ma, 
              uint32_t i);
            virtual ~ElfGlobalOffsetEntry64() {}

            void setValue(uint64_t v);
        }; // class ElfGlobalOffsetEntry64

        class ElfGlobalOffsetTable : public Section {
        protected:
            uint32_t numberOfEntries;
            uint32_t entrySize;

            std::vector<ElfGlobalOffsetEntry*> entries;
        public:
            ElfGlobalOffsetTable(BaseBinary* b, uint64_t o, uint64_t fs,
              uint64_t ma, uint64_t ms, uint32_t i, std::string n);
            virtual ~ElfGlobalOffsetTable();

            void addEntriesToTable(std::vector<ElfGlobalOffsetEntry*>& 
              newEntries);
            uint32_t countEntries() { return entries.size(); }
            void emit();
            ElfGlobalOffsetEntry* getEntry(uint32_t i);
            ElfGlobalOffsetEntry* getEntryWithAddress(uint64_t a);
            uint32_t getSizeOfEntry() { return entries.front()->getFileSize(); }
            void moveEntriesToAddress(uint64_t newAddress);
            void moveEntriesToFileOffset(uint64_t newOffset);
            void print(std::ostream& stream = std::cout);
        };
            
    } // namespace Elf    

} // namespace EPAX

#endif // __EPAX_ElfBinary_hpp__

