/**
 * @file Binary.hpp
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


#ifndef __EPAX_Binary_hpp__
#define __EPAX_Binary_hpp__

namespace EPAX {

    /**
     * Binary format
     */
    typedef enum BinaryFormat_e : int {
        BinaryFormat_undefined = 0,
        BinaryFormat_Elf32,
        BinaryFormat_Elf64,
        BinaryFormat_MachO32,
        BinaryFormat_MachO64,
        BinaryFormat_PE,
        BinaryFormat_total
    } BinaryFormat;

    /**
     * Binary format names
     */
    static const char* BinaryFormatName[BinaryFormat_total] = {
        "undefined",
        "Elf32",
        "Elf64",
        "MachO32",
        "MachO64",
        "PE"
    };

    class BaseBinary;
    class Function;
    class InstrumentationFunction;
    class InstrumentationVariable;
    class LineInformation;

    /**
     * A thin wrapper around the classes which will hold all of the useful information about program binaryies.
     * The idea is that this class will provide a single interface on top of any number of different formats.
     */
    class Binary : public EPAXExport {
    private:

        BinaryFormat format;
        BaseBinary* binary;
        LineInformation* lineinfo;
        bool allowDynamic;

        void construct(std::string n, BinaryFormat f);

        /**
         * Emits an Binary instance to disk.
         *
         * @param none
         * @return none
         */
        void emit();

    public:

        /**
         * Constructs an Binary object.
         *
         * @param n  The name of a file. Format will be set based on the file's contents.
         */
        Binary(std::string n);

        /**
         * Constructs an Binary object.
         *
         * @param n  The name of a file.
         * @param f  The format of the file.
         */
        Binary(std::string n, BinaryFormat f);

        /**
         * Destroys an Binary instance. Should not be called directly.
         */
        virtual ~Binary();

        /*
         * Creates the instrumented binary from the original binary
         *
         * @param filename The name to give the new binary
         *
         */
        void createInstrumentedBinary(std::string fname);

        /*
         * Sets the SVE Register length for BaseBinary
         *
         * @param the length to use for the SVE Register
         */
        void setSVERegisterLength(int sveLength);

        /*
         * Gets the SVE Register length from BaseBinary
         *
         * @return the sve register length in bits
         */
        uint32_t getSVELength();

        /** 
         * Sets wether or not a valid SVE Register was passed via environment
         * variable
         */
        void setUsesSVELen(bool nonDefault);

        /**
         * Gets wether or not the SVE Register has been properly set
         *
         * @return wether sve has been set
         */
        bool hasSetSVELen();

        uint64_t getUniqueID();

        void runBasic(int argc, char* argv[]);

        /**
         * Attempts to guess the format of an binary file
         *
         * @return the format of the binary file, or BinaryFormat_undefined(0) 
         * if the format cannot be found
         */
        static BinaryFormat detectFormat(std::string n);

        uint64_t getStartAddr();
        std::string getName();

        /**
         * Gets the format of the binary.
         *
         * @return the format of this binary
         */
        BinaryFormat getFormat() { return format; }

        /**
         * Gets a string representation of the format of this binary.
         *
         * @ return a string representation of the format of this binary
         */
        const char* getFormatName();

        BaseBinary* getBaseBinary() { return binary; }


        /**
         * Counts the functions in the binary
         *
         * @return the number of functions in the binary
         */
        uint32_t countFunctions();

        /**
         * Gets the first function in the binary
         *
         * @return the first function in the binary
         */
        Function* getFirstFunction();

        /**
         * Gets the next function in the binary
         * 
         * @param f a function in the binary
         *
         * @return the function following f
         */
        Function* getNextFunction(Function* f);

        InstrumentationVariable* getVariable(std::string varName);

        /**
         * Tells whether this is the last function in the binary
         *
         * @param f a function in the binary
         *
         * @return true iff f is the last function in the binary
         */
        bool isLastFunction(Function* f);

        Function* findFunctionAt(uint64_t addr);

        bool isExecutable();
        bool isELF();
        bool sanityCheck();

        void printStaticFile(std::string& fname);
        void printStaticFile(const char* fname);
        void printFunctions(std::ostream& stream);
        void printSections(std::ostream& stream);
        void printBinaryToFile();
        void printProgramEntry(std::ostream& stream);
        void printProgramExit(std::ostream& stream);

        uint32_t getFileSize();

        bool hasDebugLineInfo();
        uint32_t getDebugLineNumber(uint64_t addr);
        std::string getDebugLineFile(uint64_t addr);

        /*
         *
         * Instrumentation Functions
         *
         */

        InstrumentationFunction* addInstrumentationFunction(std::string 
          funcName);
        void addInstrumentationLibrary(std::string libName);

        InstrumentationVariable* createInstrumentationVariable(
          std::string varName, uint64_t eSize, uint64_t numElements);
        InstrumentationVariable* createInstrumentationVariable(
          std::string varName, uint64_t eSize, uint64_t numElements,
          int64_t initialValue);
        InstrumentationStringVariable* createInstrumentationStringVariable(
          std::string varName, uint64_t numElements);

        void setUpForDynamicInstrumentation();

        /**
         * Once all instrumentation commands have been given,
         * actually instrument the binary
         *
         * @param none
         *
         * @return none (could maybe return if successful)
         */
        void finalizeInstrumentation();

    }; // class Binary

} // namespace EPAX

#endif // __EPAX_Binary_hpp__

