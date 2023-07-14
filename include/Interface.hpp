/**
 * @file Interface.hpp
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

#ifndef __EPAX_Interface_hpp__
#define __EPAX_Interface_hpp__

// keep this list as small as possible
#include <stdint.h>
#include <string>
#include <vector>

namespace EPAX {

    class Binary;
    class Section;
    class Function;
    class ControlFlow;
    class Loop;
    class BasicBlock;
    class Instruction;
    class CapstoneInstruction;
    class Symbol;
    class FlowEquation; // TODO: DNE. will represent a scheme for general data flow analysis, a la http://en.wikipedia.org/wiki/Data-flow_analysis
    // TODO: do we really want stl in this interface? (std::string and std::vector)
    // TODO: "const" for input params, label all params as in/out?
    class InstrumentationFunction;
    class InstrumentationVariable;

    typedef Binary*                   BIN;
    typedef Section*                  SECT;
    typedef Function*                 FUNC;
    typedef ControlFlow*              CFG;
    typedef Loop*                     LOOP;
    typedef BasicBlock*               BBL;
    typedef Instruction*              INSN;
    typedef Symbol*                   SYM;
    typedef FlowEquation*             FLOW;
    typedef InstrumentationFunction*  IFUNC;
    typedef InstrumentationVariable*  VAR;

    /**
     * Creates a BIN object
     * 
     * @param fileName The name of a binary file. Allowed formats are: ELF,
     *   MachO
     * @return a BIN object created using the input parameter
     */
    extern BIN BIN_create(std::string fileName);

	  /**
	   * Sets up the BIN object to use dynamic instrumentation
	   * Will set up call to tool_dynamic_init, so it needs the function for where
	   * that will go
	   * @param bin the BIN that we will instrument
	   * @param initFunction the FUNC we will instrument to call tool_dynamic_init
	   * @param threaded whether or not this is a threaded binary
	   */
    extern void BIN_setUpDynamicInstrumentation(BIN bin, FUNC initFunction,
      bool threaded);

	  /**
	   * Sets up the BIN object to call tool_image_fini
	   * Will set up call to tool_image_fini, so it needs the function for where
	   * that will go
	   * @param bin the BIN that we will instrument
	   * @param finiFunction the FUNC we will instrument to call tool_image_fini
	   * @param imageID a pointer to an image ID (see BIN_declareImageIDVariable)
	   */
    extern void BIN_setUpImageFinalizationInstrumentation(BIN bin, FUNC
      finiFunction, VAR imageID);

	  /**
	   * Sets up the BIN object to call tool_image_init
	   * Will set up call to tool_image_init, so it needs the function for where
	   * that will go
	   * @param bin the BIN that we will instrument
	   * @param initFunction the FUNC we will instrument to call tool_image_init
	   * @param args a pointer to a data structure that the runtime tool will
	   *    use
	   * @param imageID a pointer to an image ID (see BIN_declareImageIDVariable)
	   * @param threadData a pointer to a threadData table
	   *    (see BIN_declareThreadDataTableVariable)
	   */
    extern void BIN_setUpImageInitializationInstrumentation(BIN bin, FUNC
      initFunction, VAR args, VAR imageID, VAR threadData);

	  /**
	   * Sets the length of the SVE Register
	   * @param the bin that we are setting the sveLength register on
	   * @param the length to use in bits.
	   *        128 < length < 2048 and length % 128 = 0
	   */
    extern void BIN_setSVERegisterLength(BIN bin, int sveLength);

	  /**
	   * Returns the unique ID for the binary
	   *
	   * @param bin the BIN object
	   * @return the unique ID (also known as image ID) for bin
	   */
    extern uint64_t BIN_getImageID(BIN bin);

	  /**
	   * Returns the length of the SVE Register
	   *
	   * @param the bin that we are retrieving the sve length for
	   * @return the sve length that was set or the default of 512
	   */
    extern uint32_t BIN_getSVELength(BIN bin);
    
    /**
     * Declares a global string variable to be used in instrumentation,
     * but does not add null terminating character at the end of the string
     * 
     * @param bin a BIN object
     * @param varName The name that the variable will be referred to
     * @param s the string to initialize the string variable
     * @return a VAR object created using the input parameters
     */
    extern VAR BIN_declareAbsoluteStringVariable(BIN bin, std::string varName, 
      std::string s);

    /**
     * Adds a given library function of the given name to the BIN
     *
     * @param bin a BIN
     * @param funcName string representation of the library function
     * @return an IFUNC object created using the input parameters
     */
    extern IFUNC BIN_declareLibraryFunction(BIN bin, std::string funcName);
    
    /**
     * Declares a global string variable to be used in instrumentation
     * 
     * @param bin a BIN object
     * @param varName The name that the variable will be referred to
     * @param s the string to initialize the string variable
     * @return a VAR object created using the input parameters
     */
    extern VAR BIN_declareStringVariable(BIN bin, std::string varName, 
      std::string s);

    /**
     * Declares a global variable to be used in instrumentation
     * Note: Not recommended for strings
     *
     * @param bin a BIN object
     * @param varName The name that the variable will be referred to
     * @param eSize The size of each element
     * @param num The number of elements of size eSize
     * @return a VAR object created using the input parameters
     */
    extern VAR BIN_declareVariable(BIN bin, std::string varName, 
      uint64_t eSize, uint64_t num);

    /**
     * Declares a global variable to be used in instrumentation and
     * initializes it to a given integer value
     * Note: Not recommended for strings
     *
     * @param bin a BIN object
     * @param varName The name that the variable will be referred to
     * @param eSize The size of each element
     * @param initialValue The integer to initialize the variable to
     * @return a VAR object created using the input parameters
     */
    extern VAR BIN_declareVariableWithInt(BIN bin, std::string varName,
      uint64_t eSize, int64_t initialValue);

    /**
     * Declares a global variable with the image ID that can be passed to
     *   runtime functions
     *
     * @param bin a BIN object
     */
    extern VAR BIN_declareImageIDVariable(BIN bin);

    /**
     * Declares a global variable with a thread data table that can be passed to
     *   runtime functions
     *
     * @param bin a BIN object
     */
    extern VAR BIN_declareThreadDataTableVariable(BIN bin);

    /**
     * Creates an instrumented binary from the given BIN and sets the name to 
     *  the given file name
     * 
     * @param bin a BIN object
     * @param fileName The name of the instrumented binary file. 
     * @return none
     */
    extern void BIN_setInstrumentedBinaryName(BIN bin, std::string fileName);

    /**
     * Makes instrumentation changes binary bin
     * 
     * @param bin a BIN object
     * @return none
     */
    void BIN_finalizeInstrumentation(BIN bin);


    /**
     * returns the name of a BIN object
     *
     * @param bin a BIN
     * @return the name of the file used to create bin
     */
    extern std::string BIN_getName(BIN bin);

    /**
     * returns the function with the given name
     *
     * @param bin a BIN
     * @param funcName string representation of the function
     * @return the FUNC object with the given name (NULL if it doesn't exist)
     */
    extern FUNC BIN_getFunction(BIN bin, std::string funcName);

    /**
     * returns the user-defined variable with the given name
     *
     * @param bin a BIN
     * @param varName string representation of the variable 
     * @return the VAR object with the given name (NULL if it doesn't exist)
     */
    extern VAR BIN_getVariable(BIN bin, std::string varName);

    /**
     * returns true if the BIN has a function by the given name
     *
     * @param bin a BIN
     * @param funcName string representation of the function
     * @return true iif there is a FUNC object with the given name
     */
    extern bool BIN_hasFunction(BIN bin, std::string funcName);

    /**
     * links a given library of the given name to the BIN
     *
     * @param bin a BIN
     * @param libName string representation of the library
     * @return none
     */
    extern void BIN_linkLibrary(BIN bin, std::string libName);

    /**
     * frees all memory associated with a BIN object
     *
     * @param bin a BIN object, which is set to NULL during this operation.
     * @return none
     */
    extern void BIN_destroy(BIN bin);

    /**
     * Runs a the program represented by BIN with arguments; does not return.
     *
     * @param bin a BIN object for which BIN_isExecutable returns true
     * @param argc the number of program arguments
     * @param argv the program arguments
     * @return none
     */
    extern void BIN_run(BIN bin, int argc, char** argv);

    /**
     * Gets the first function in a BIN object
     *
     * @param bin a BIN object
     * @return the first logical function in binary
     */
    extern FUNC BIN_firstFunc(BIN bin);
    
    /**
     * Gets the next logical function in a BIN object
     *
     * @param bin a BIN object 
     * @param func a FUNC from binary
     * @return the logical function following func from bin, or NULL if func is the last such function
     */
    extern FUNC BIN_nextFunc(BIN bin, FUNC func);

    /**
     * Is a FUNC the last logical function in its BIN
     *
     * @param bin a BIN
     * @param func a FUNC from bin
     * @return true iff func is the last logical function in bin
     */
    extern bool BIN_isLastFunc(BIN bin, FUNC func);

    /**
     * Count the functions in a BIN
     *
     * @param bin a BIN
     * @return the number of FUNCs in bin
     */
    extern uint32_t BIN_countFunc(BIN bin);

    /**
     * Is the BIN executable
     *
     * @param bin a BIN
     * @return true iff bin is an executable file
     */
    extern bool BIN_isExecutable(BIN bin);

    /**
     * Find the file size of a BIN
     *
     * @param bin a BIN
     * @return the size of the file used to create bin
     */
    extern uint32_t BIN_fileSize(BIN bin);

    /**
     * Print a static file containing detailed information about the structures
     * found in a BIN
     *
     * @param bin a BIN
     * @param fname the name of the output file to catch static analysis
     * @return none
     */
    extern void BIN_printStaticFile(BIN bin, std::string fname);

    /**
     * Find the function at a given virtual address
     *
     * @param bin a BIN
     * @param addr a virtual address
     * @return the FUNC at addr in bin
     */
    extern FUNC BIN_findFuncAt(BIN bin, uint64_t addr);

    /**
     * Does this binary have line information
     *
     * @param bin a BIN
     * @return true iff this binary has line information
     */
    extern bool BIN_hasDebugLineInfo(BIN bin);

    /**
     * Does this binary have MPI
     *
     * @param bin a BIN
     * @return true iff this binary has MPI
     */
    extern bool BIN_hasMPI(BIN bin);

    /**
     * Get the line number for a virtual address
     *
     * @param bin a BIN
     * @param addr a virtual address
     * @return the line number for addr, undefined if BIN_hasDebugLineInfo(BIN)==false
     */
    extern uint32_t BIN_debugLineNumber(BIN bin, uint64_t addr);

    /**
     * Get the file name for a virtual address
     *
     * @param bin a BIN
     * @param addr a virtual address
     * @return the file name for addr, undefined if BIN_hasDebugLineInfo(BIN)==false
     */
    extern std::string BIN_debugFileName(BIN bin, uint64_t addr);

    /**
     * Print a human-readable version of the BIN
     *
     * @param bin a BIN
     * @return none
     */
    extern void BIN_printReadableBin(BIN bin);

    /**
     * Print the contents of the current BIN to an already set file
     *
     * @param bin a BIN
     * @return none
     */
    extern void BIN_printBinToFile(BIN bin);

    /**
     * Verify that the binary still makes sense
     *
     * @param bin a BIN
     * @return bool
     */
    extern bool BIN_sanityCheck(BIN bin);

    /**
     * Debug function: prints instrumentation points
     *
     * @param bin a BIN
     */
    extern void BIN_printInstrumentationPoints(BIN bin);

    /**
     * Generate a function using the supplied bytes. Note that the size of the function
     * found may be smaller than the size of the input buffer supplied. Use FUNC_size
     * on the returned FUNC to find its size.
     *
     * @param bytes a buffer of raw instruction bytes
     * @param size the size of the buffer
     * @return a FUNC generated using the bytes supplied in buf
     */
    extern FUNC FUNC_create(uint8_t* bytes, uint32_t size);

    /**
     * Destroy a function; note that it is an error to destroy a function that was
     * not created with FUNC_create
     *
     * @param func a FUNC object that was created with FUNC_create
     * @return none
     */
    extern void FUNC_destroy(FUNC func);

    /**
     * Get the index of a FUNC
     *
     * @param func a FUNC object
     * @return the index of func
     */
    extern uint64_t FUNC_index(FUNC func);

    /**
     * Print a FUNC
     *
     * @param func a FUNC object
     * @return none
     */
    extern void FUNC_print(FUNC func);

    /**
     * Get the name of a FUNC
     *
     * @param func a FUNC object
     * @return the name of func, or NULL if no name can be found
     */
    extern std::string FUNC_name(FUNC func);

    /**
     * Get the size of a FUNC
     *
     * @param func a FUNC object
     * @return the size of func in bytes
     */
    extern uint32_t FUNC_size(FUNC func);

    /**
     * Get the virtual address of a FUNC
     * 
     * @param func a FUNC object
     * @return the virtual address of func
     */
    extern uint64_t FUNC_addr(FUNC func);

    /**
     * Get the name of the section that contains a FUNC
     *
     * @param func a FUNC object
     * @return the name of the section containing func, or NULL if it is unknown
     */
    extern std::string FUNC_secName(FUNC func);

    /**
     * Get the BIN object that contains a FUNC
     *
     * @param func a FUNC object
     * @return the BIN object associated with func
     */
    extern BIN FUNC_bin(FUNC func);
    
    /**
     * Get the number of BBL objects in a FUNC
     *
     * @param func a FUNC object
     * @return the number of BBL objects in func
     */
    extern uint32_t FUNC_countBbl(FUNC func);

    /**
     * Find the BBL within a FUNC at a given address
     *
     * @param func a FUNC object
     * @param addr a virtual address
     * @return the BBL within FUNC that intersects with addr, or NULL if no such BBL exists
     */
    extern BBL FUNC_findBbl(FUNC func, uint64_t addr);

    /**
     * Get the first BBL object in a FUNC
     *
     * @param func a FUNC object
     * @return the first BBL in func
     */
    extern BBL FUNC_firstBbl(FUNC func);

    /**
     * Get the next BBL object in a FUNC
     *
     * @param func a FUNC object
     * @param bbl a BBL object
     * @return the BBL from func that is subsequent to bbl, or NULL if no such BBL exists
     */
    extern BBL FUNC_nextBbl(FUNC func, BBL bbl);
    
    /**
     * Returns a function's name
     *
     * @param func a FUNC object
     * @return a string representation of the function's name
     */
    std::string FUNC_getName(FUNC func);
    
    /**
     * Tests whether the FUNC has the given name
     *
     * @param func a FUNC object
     * @param funcName a string representing a function name
     * @return true iff FUNC's name matches funcName
     */
    bool FUNC_hasName(FUNC func, std::string funcName);

    /**
     * Tests whether the FUNC is the "_fini" function. Useful place to
     * finish instrumentation
     *
     * @param func a FUNC object
     * @return true iff FUNC is the "_fini" function, false otherwise
     */
    extern bool FUNC_isFiniFunc(FUNC func);

    /**
     * Tests whether the FUNC is the "_init" function. Note that this 
     * function will likely be called multiple times. It is not the 
     * program entry. For that, use "isStartFunc"
     *
     * @param func a FUNC object
     * @return true iff FUNC is the "_init" function, false otherwise
     */
    extern bool FUNC_isInitFunc(FUNC func);

    /**
     * Tests whether the FUNC is a printf function.
     *
     * @param func a FUNC object
     * @return true iff FUNC is the printf function, false otherwise
     */
    extern bool FUNC_isPrintfFunc(FUNC func);

    /**
     * Tests whether the FUNC is the "_start" function. Useful place to
     * initialize instrumentation
     *
     * @param func a FUNC object
     * @return true iff FUNC is the "_start" function, false otherwise
     */
    extern bool FUNC_isStartFunc(FUNC func);

    /**
     * Tests whether a BBL is the last in a FUNC
     *
     * @param func a FUNC object
     * @param bbl a BBL object
     * @return true iff bbl is the last BBL object in func, false otherwise
     */
    extern bool FUNC_isLastBbl(FUNC func, BBL bbl);

    /**
     * Get the number of INSNs in a FUNC
     *
     * @param func a FUNC object
     * @return the number of INSNs in a FUNC
     */
    extern uint32_t FUNC_countInsn(FUNC func);

    /**
     * Find the INSN within a FUNC at a given address
     *
     * @param func a FUNC object
     * @param addr a virtual address
     * @return the INSN within FUNC that intersects with addr, or NULL if no such INSN exists
     */
    extern INSN FUNC_findInsn(FUNC func, uint64_t addr);

    /**
     * Get the first INSN object in a FUNC
     *
     * @param func a FUNC object
     * @return the first INSN in func
     */
    extern INSN FUNC_firstInsn(FUNC func);

    /**
     * Get the next INSN object in a FUNC
     *
     * @param func a FUNC object
     * @param insn a INSN object
     * @return the INSN from func that is subsequent to insn, or NULL if no such INSN exists
     */
    extern INSN FUNC_nextInsn(FUNC func, INSN insn);

    /**
     * Tests whether a INSN is the last in a FUNC
     *
     * @param func a FUNC object
     * @param insn a INSN object
     * @return true iff insn is the last INSN object in func, false otherwise
     */
    extern bool FUNC_isLastInsn(FUNC func, INSN insn);

    /**
     * Get the CFG attached to a FUNC
     *
     * @param func a FUNC object
     * @return the CFG attached to func
     */
    extern CFG FUNC_cfg(FUNC func);

    /**
     * Get the number of targets of (functions called by) a FUNC
     *
     * @param func a FUNC object
     * @return the number of unique targets of the text of func
     */
    extern uint32_t FUNC_countTargets(FUNC func);

    /**
     * Get the unique targets of (functions called by) a FUNC
     *
     * @param func a FUNC object
     * @param (out) funcList the unique targets of func
     * @return the number of unique targets of func
     */
    extern uint32_t FUNC_targets(FUNC func, std::vector<FUNC>& funcList);

    extern void FUNC_assignArgumentWithVariableAddress(FUNC func, uint64_t arg, 
      VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    extern void FUNC_assignArgumentWithVariableAddressReturn(FUNC func, 
      uint64_t arg, VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    extern void FUNC_assignArgumentWithVariableValue(FUNC func, uint64_t 
      arg, VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    extern void FUNC_assignArgumentWithVariableValueReturn(FUNC func, uint64_t 
      arg, VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    /**
     * Instruments a function's (FUNC) entry with a call to a given 
     * instrumentation library function
     *
     * @param func a FUNC object to instrument
     * @param ifunc the IFUNC to call
     */
    extern void FUNC_callLibraryFunction(FUNC func, IFUNC ifunc, bool dynamic
      = false, uint64_t dynamicKey = 0);

    extern void FUNC_callLibraryFunctionReturn(FUNC func, IFUNC ifunc, bool
      dynamic = false, uint64_t dynamicKey = 0);

    /**
     * Instruments a function's (FUNC) entry to close a file for a
     * given file descriptor
     *
     * @param func a FUNC object to instrument
     * @param fd a VAR object with the file descriptor
     */
    extern void FUNC_closeFile(FUNC func, VAR fd);

    /**
     * Checks to see if a function's entry instruction would 
     * be instrumentable
     *
     * @param func a FUNC object to instrument
     * @param after true if the instruction should be executed
     * after the instrumentation
     * @return true iff the entry instruction is instrumentable
     */
    extern bool FUNC_entryIsInstrumentable(FUNC func, bool after);

    /**
     * Checks to see if a function's return instructions are
     * instrumentable
     *
     * @param func a FUNC object to instrument
     * @param after true if the instruction should be executed
     * after the instrumentation
     * @return true iff the return instructions are instrumentable
     */
    extern bool FUNC_returnsAreInstrumentable(FUNC func, bool after);
  
    /**
     * Instruments a function's (FUNC) entry with a call to 
     * MPI_Comm_rank, and stores the value in a user-defined
     * variable
     *
     * @param func a FUNC object to instrument
     * @param commRank the FUNC representing MPI_Comm_rank
     * @param worldVar VAR object with address to MPI_COMM_WORLD
     * @param var a VAR object to hold the rank value
     * @param errVar a VAR object to hold an error (FORTRAN)
     */
    extern void FUNC_getRankNumber(FUNC func, FUNC commRank, 
      VAR worldVar, VAR var, VAR errVar);

    /**
     * Initializes an instrumentation variable's field by instrumenting a
     * function (FUNC) entry
     *
     * @param func a FUNC object
     * @param var a VAR object to initialize
     * @param ptr a VAR who's address we want to save
     * @param offset the offset of the field into var
     */
    extern void FUNC_initializeVariableAtOffsetWithAddress(FUNC func, VAR var, 
      VAR ptr, int64_t offset = 0);

    /**
     * Initializes an instrumentation variable's field by instrumenting a
     * function (FUNC) entry
     *
     * @param func a FUNC object
     * @param var a VAR object to initialize
     * @param initValue decimal value to initialize variable to
     * @param offset the offset of the field into var
     * @param instSize the size of the integer being written
     */
    extern void FUNC_initializeVariableAtOffsetWithInt(FUNC func, VAR var, 
      int64_t initValue, int64_t offset, int64_t intSize = 0);

    /**
     * Initializes an instrumentation variable by instrumenting a
     * function (FUNC) entry
     *
     * @param func a FUNC object
     * @param var a VAR object to initialize
     * @param initValue decimal value to initialize variable to
     * @param intSize size of the integer to initialize (default value <= 0
     *        will default to var element size)
     */
    extern void FUNC_initializeVariableWithInt(FUNC func, VAR var, 
      int64_t initValue, int64_t intSize = 0);


    /**
     * Initializes an instrumentation variable by instrumenting a
     * function (FUNC) entry, functionally equivalent to
     * dest[destOffset] = src[srcOffset]
     *
     * @param func the FUNC object who's entry we will be instrumenting
     * @param dest a VAR object to initialize
     * @param destOffset a signed int for the offset into dest to store the 
     *   value
     * @param src a VAR object that holds the value we will be using for
     *   initialization. 
     * @param srcOffset a signed int for the offset into source from which to
     *   grab the value
     */
    extern void FUNC_initializeFieldWithField(FUNC func,
      VAR dest, int64_t destOffset, VAR src, int64_t srcOffset);
    /**
     * Initializes an instrumentation variable by instrumenting a
     * function (FUNC) entry, functionally equivalent to
     * dest = src[srcOffset]
     *
     * @param func the FUNC object who's entry we will be instrumenting
     * @param dest a VAR object to initialize
     * @param src a VAR object that holds the value we will be using for
     *   initialization. 
     * @param srcOffset a signed int for the offset into source from which to
     *   grab the value
     */
    extern void FUNC_initializeVariableWithFieldPtr(FUNC func, VAR dest,
      VAR src, int64_t srcOffset);

    /**
     * Instruments a function (FUNC) entry with a counter
     *
     * @param func a FUNC object
     * @param counterVar VAR object that will store count
     */
    extern void FUNC_instrumentEntryWithCounter(FUNC func, VAR counterVar, 
      int64_t offset = 0);

    /**
     * Instruments a function (FUNC) entry with a thread-safe counter
     *
     * @param func a FUNC object
     * @param threadDataVar VAR object that represents the ThreadData table
     *   which stores thread data
     * @param offset offset into counterVar (integer)
     */
    extern void FUNC_instrumentEntryWithThreadSafeCounter(FUNC func,
      VAR threadDataVar, int64_t offset = 0);

    /**
     * Instruments a function (FUNC) entry with a nop
     *
     * @param func a FUNC object
     */
    extern void FUNC_instrumentEntryWithNop(FUNC func);

    /**
     * Instruments a function (FUNC) entry with a ret
     *
     * @param func a FUNC object
     */
    extern void FUNC_instrumentEntryWithRet(FUNC func);

    /**
     * Instruments a function (FUNC) entry with a call to tau_print_entry
     *
     * @param func a FUNC object
     * @param entryFunc a FUNC object with tau_print_entry
     * @param funcNameVar VAR object that holds the function name
     */
    extern void FUNC_instrumentEntryWithTauPrintEntry(FUNC func, FUNC entryFunc,
      VAR funcNameVar);

    /**
     * Instruments a function's (FUNC) returns with a call to tau_print_exit
     *
     * @param func a FUNC object
     * @param exitFunc a FUNC object with tau_print_exit_
     * @param funcNameVar VAR object that holds the function name
     */
    extern void FUNC_instrumentReturnsWithTauPrintExit(FUNC func, FUNC exitFunc,
      VAR funcNameVar);

    /**
     * Instruments a function (FUNC) entry with an assembly timer
     *
     * @param func a FUNC object
     * @param timerVar VAR object that will store the recorded time
     */
    extern void FUNC_instrumentEntryWithAssemblyTimer(FUNC func, VAR timerVar,
      int64_t offset = 0);

    /**
     * Instruments a function's (FUNC) exits with a nop
     *
     * @param func a FUNC object
     */
    extern void FUNC_instrumentExitsWithNop(FUNC func);
    
    /**
     * Instruments a function (FUNC) entry with a state squasher
     * (overwrites registers and flags)
     *
     * @param func a FUNC object
     */
    extern void FUNC_instrumentEntryWithStateSquash(FUNC func);

    /**
     * Instruments a function's (FUNC) exits with a state squasher
     * (overwrites registers and flags)
     *
     * @param func a FUNC object
     */
    extern void FUNC_instrumentExitsWithStateSquash(FUNC func);

    /**
     * Instruments a function's (FUNC) RETURNS with an assembly timer
     *
     * @param func a FUNC object
     * @param timerVar VAR object that will store the recorded time
     */
    extern void FUNC_instrumentReturnsWithAssemblyTimer(FUNC func, VAR timerVar,
      int64_t offset = 0);

    /**
     * Instruments a function's (FUNC) entry with logic that calculates the
     * the time between two timespec variables and adds it to the value in diff.
     * Note that diff should be a double
     *
     * @param func a FUNC object
     * @param start VAR object storing a timespec where the timer started
     * @param end VAR object storing a timespec where the timer ended
     * @param diff VAR object that accumulates the total time between start and end
     */
    extern void FUNC_instrumentEntryWithTimeDiff(FUNC func, VAR start, 
      VAR end, VAR diff, int64_t diffOffset = 0);

    /**
     * Instruments a function's (FUNC) RETURNS with logic that calculates the
     * the time between two timespec variables and adds it to the value in diff.
     * Note that diff should be a double
     *
     * @param func a FUNC object
     * @param start VAR object storing a timespec where the timer started
     * @param end VAR object storing a timespec where the timer ended
     * @param diff VAR object that accumulates the total time between start and end
     */
    extern void FUNC_instrumentReturnsWithTimeDiff(FUNC func, VAR start, 
      VAR end, VAR diff, int64_t diffOffset = 0);
    
    /**
     * Instruments a function's (FUNC) entry to open a file for 
     * writing. It creates a new file if it doesn't already exist,
     * and cleares it if it already existed. The underlying system
     * call is "openat"
     *
     * @param func a FUNC object to instrument
     * @param fileName VAR object containing the file name
     * @param fd a VAR object to store the returned file descriptor
     */
    extern void FUNC_openFileTrunc(FUNC func, VAR fileName, VAR fd);
    
    /**
     * Instruments a function's (FUNC) entry to open a file for 
     * writing. Similar to FUNC_openFileTrunc but gives the file a
     * unique name for each rank. 
     *
     * @param func a FUNC object to instrument
     * @param fileName VAR object containing the file name
     * @param fd a VAR object to store the returned file descriptor
     * @param rankAddress a VAR object that has the address where the rank # 
     * is stored
     * @param byteToOverwrite location in file name to overwrite with rank,
     * where the first byte in the string is location 0
     */
    extern void FUNC_openFileTruncMPI(FUNC func, VAR fileName, VAR fd,
      VAR rankAddr, uint64_t byteToOverwrite);
    
    /**
     * Instruments a function's (FUNC) entry with a stdout print
     * statement. The user must define the print string and can only
     * print a single non-string variable. The user must also pass the printf 
     * function
     *
     * @param func a FUNC object to instrument
     * @param printFunc the FUNC to use to print
     * @param formatStr VAR object containing formatted string
     * @param var a VAR object that doesn't represent a string to print in           * instrumentation
     */
    extern void FUNC_printNonStringVariable(FUNC func, FUNC printFunc, 
      VAR formatStr, VAR var);
    
    /**
     * Instruments a function's (FUNC) entry with a stdout print
     * statement. The user must define the print string and can only
     * print a single string variable. The user must also pass the printf 
     * function
     *
     * @param func a FUNC object to instrument
     * @param printFunc the FUNC to use to print
     * @param formatStr VAR object containing formatted string
     * @param var a VAR object (representing a string) to print in 
     * instrumentation
     */
    extern void FUNC_printStringVariable(FUNC func, FUNC printFunc, 
      VAR formatStr, VAR var);
    
    /**
     * Instruments a function's (FUNC) entry with logic to store the 
     * address of MPI_COMM_WORLD
     * Should only instrument MPI_Comm_xxxx functions
     *
     * @param func a FUNC object to instrument
     * @param worldVar a VAR object to store the MPI_COMM_WORLD address at 
     */
    extern void FUNC_storeMPIWorldAddress(FUNC func, VAR worldVar);
    
    /**
     * Instruments a function's (FUNC) entry to write the value of a 
     * variable to a file. NOTE: This uses the underlying "write"
     * system call. This means that a file descriptor with the 
     * value of 1 can be used to write to stdout. It also means that
     * any non-char variable will be written as a string (so ASCII).
     * To convert back, go char by char in reverse, converting the
     * ASCII value back to the int.
     *
     * @param func a FUNC object to instrument
     * @param fd a VAR object with the file descriptor
     * @param var the VAR object whose value will be written to the file
     */
    extern void FUNC_writeVarToFile(FUNC func, VAR fd, VAR var);
    
    /**
     * Count the number of loops in a CFG
     *
     * @param cfg a CFG object
     * @return the number of loops in cfg
     */
    extern uint32_t CFG_countLoop(CFG cfg);

    /**
     * Find the LOOP within a CFG ad a given address
     *
     * @param cfg a CFG object
     * @param addr a virtual address
     * @return the loop within cfg at addr, or NULL if no such loop exists
     */
    extern LOOP CFG_findLoop(CFG cfg, uint64_t addr);

    /**
     * Get the first loop in a CFG
     *
     * @param cfg a CFG object
     * @return the first loop in cfg
     */
    extern LOOP CFG_firstLoop(CFG cfg);

    /**
     * Get the next loop in a CFG
     *
     * @param cfg a CFG object
     * @param loop a LOOP object
     * @return the successor to loop within cfg, or NULL if no such LOOP exists
     */
    extern LOOP CFG_nextLoop(CFG cfg, LOOP loop);

    /**
     * Tests whether a LOOP is the last in a CFG
     *
     * @param cfg a CFG object
     * @param loop a LOOP object
     * @return true iff loop is the last LOOP in cfg
     */
    extern bool CFG_isLastLoop(CFG cfg, LOOP loop);

    /**
     * Get the CFG associated with a LOOP
     *
     * @param loop a LOOP object
     * @return the CFG associated with loop
     */
    extern CFG LOOP_cfg(LOOP loop);

    /**
     * Get the FUNC associated with a LOOP
     *
     * @param loop a LOOP object
     * @return the FUNC associated with loop
     */
    extern FUNC LOOP_func(LOOP loop);

    /**
     * Get the size of a LOOP
     *
     * @param loop a LOOP object
     * @return the size in bytes of loop
     */
    extern uint32_t LOOP_size(LOOP loop);

    /**
     * Get the number of BBL objects in a LOOP
     *
     * @param loop a LOOP object
     * @return the number of BBL objects in loop
     */
    extern uint32_t LOOP_countBbl(LOOP loop);

    /**
     * Find the BBL within a LOOP at a given address
     *
     * @param loop a LOOP object
     * @param addr a virtual address
     * @return the BBL within LOOP that intersects with addr, or NULL if no such BBL exists
     */
    extern BBL LOOP_findBbl(LOOP loop, uint64_t addr);

    /**
     * Get the first BBL object in a LOOP
     *
     * @param loop a LOOP object
     * @return the first BBL in loop
     */
    extern BBL LOOP_firstBbl(LOOP loop);

    /**
     * Get the next BBL object in a LOOP
     *
     * @param loop a LOOP object
     * @param bbl a BBL object
     * @return the BBL from loop that is subsequent to bbl, or NULL if no such BBL exists
     */
    extern BBL LOOP_nextBbl(LOOP loop, BBL bbl);

    /**
     * Tests whether a BBL is the last in a LOOP
     *
     * @param loop a LOOP object
     * @param bbl a BBL object
     * @return true iff bbl is the last BBL object in loop, false otherwise
     */
    extern bool LOOP_isLastBbl(LOOP loop, BBL bbl);

    /**
     * Get the number of INSNs in a LOOP
     *
     * @param loop a LOOP object
     * @return the number of INSNs in a LOOP
     */
    extern uint32_t LOOP_countInsn(LOOP loop);

    /**
     * Find the INSN within a LOOP at a given address
     *
     * @param loop a LOOP object
     * @param addr a virtual address
     * @return the INSN within LOOP that intersects with addr, or NULL if no such INSN exists
     */
    extern INSN LOOP_findInsn(LOOP loop, uint64_t addr);

    /**
     * Get the first INSN object in a LOOP
     *
     * @param loop a LOOP object
     * @return the first INSN in loop
     */
    extern INSN LOOP_firstInsn(LOOP loop);

    /**
     * Get the next INSN object in a LOOP
     *
     * @param loop a LOOP object
     * @param insn a INSN object
     * @return the INSN from loop that is subsequent to insn, or NULL if no such INSN exists
     */
    extern INSN LOOP_nextInsn(LOOP loop, INSN insn);

    /**
     * Tests whether a INSN is the last in a LOOP
     *
     * @param loop a LOOP object
     * @param insn a INSN object
     * @return true iff insn is the last INSN object in loop, false otherwise
     */
    extern bool LOOP_isLastInsn(LOOP loop, INSN insn);

    /**
     * Get the head basic block from a LOOP
     *
     * @param loop a LOOP object
     * @return the head (target of the back edge) BBL in loop
     */
    extern BBL LOOP_head(LOOP loop);

    /**
     * Get the tail basic block from a LOOP
     *
     * @param loop a LOOP object
     * @return the tail (source of the back edge) BBL in loop
     */
    extern BBL LOOP_tail(LOOP loop);

    /**
     * Get the number of exit points from a LOOP
     *
     * @param loop a LOOP object
     * @return the number of exit points in loop
     */
    extern uint32_t LOOP_countExits(LOOP loop);

    /**
     * Get the instructions that are exit points from a particular LOOP
     *
     * @param loop a LOOP object
     * @param (out) insnList loop's exit points
     * @return the number of exit points in loop
     */
    extern uint32_t LOOP_exits(LOOP loop, std::vector<INSN>& insnList);

    /**
     * Find out whether a LOOP is an inner loop of another LOOP
     *
     * @param loop a LOOP object
     * @param other a LOOP object
     * @return true iff loop2 is an inner loop of loop1 
     */
    extern bool LOOP_isInnerLoop(LOOP loop1, LOOP loop2);

    /**
     * Get the parent LOOP of a LOOP
     *
     * @param loop a LOOP object
     * @return the parent LOOP of loop, or NULL no such loop exists
     */
    extern LOOP LOOP_parent(LOOP loop);

    /**
     * Get the index of a LOOP
     *
     * @param loop a LOOP object
     * @return the index of loop, which is unique within the containing FUNC/CFG
     */
    extern uint32_t LOOP_index(LOOP loop);

    /**
     * Get the depth of a LOOP
     *
     * @param loop a LOOP object
     * @return the depth of loop
     */
    extern uint32_t LOOP_depth(LOOP loop);

    extern void BBL_assignArgumentWithVariableAddress(BBL bbl, uint64_t arg,
      VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    extern void BBL_assignArgumentWithVariableValue(BBL bbl, uint64_t arg,
      VAR v, bool dynamic = false, uint64_t dynamicKey = 0);

    /**
     * Instruments a basic block's (BBL) entry with a call to a given
     * instrumentation library function
     *
     * @param bbl a BBL object to instrument
     * @param ifunc the IFUNC to call
     * @param dynamic make the instrumentation dynamic (default is false)
     * @param dynamicKey the key to give the instrumentation if dynamic
     */
    extern void BBL_callLibraryFunction(BBL bbl, IFUNC ifunc, bool dynamic =
      false, uint64_t dynamicKey = 0);

    /**
     * Checks to see if a basic block's entry instruction would
     * be instrumentable
     *
     * @param bbl a BBL object to instrument
     * @param after true if the instruction should be executed
     * after the instrumentation
     * @return true iff the entry instruction is instrumentable
     */
    extern bool BBL_entryIsInstrumentable(BBL bbl, bool after);

    /**
     * Checks to see if a basic block's exit instruction would
     * be instrumentable
     *
     * @param bbl a BBL object to instrument
     * @param after true if the instruction should be executed
     * after the instrumentation
     * @return true iff the exit instruction is instrumentable
     */
    extern bool BBL_exitIsInstrumentable(BBL bbl, bool after);

    /**
     * Instruments a Basic Block (BBL) entry with a counter
     *
     * @param bbl a BBL object
     * @param counterVar VAR object that will store count
     * @param offset an offset from counterVar that will store the count
     */
    extern void BBL_instrumentEntryWithCounter(BBL bbl, VAR counterVar,
      int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) entry with a thread-safe counter
     *
     * @param bbl a BBL object
     * @param threadDataVar VAR object that represents the ThreadData table
     *   which stores thread data
     * @param offset offset into counterVar (integer)
     */
    extern void BBL_instrumentEntryWithThreadSafeCounter(BBL bbl,
      VAR threadDataVar, int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) entry with a counter decrement (by 1)
     *
     * @param bbl a BBL object
     * @param counterVar VAR object that will store count
     * @param offset an offset from counterVar that will store the count
     */
    extern void BBL_instrumentEntryWithCounterDecrement(BBL bbl, VAR counterVar,
      int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) entry with a thread-safe counter
     * decrement (by 1)
     *
     * @param bbl a BBL object
     * @param threadDataVar VAR object that represents the ThreadData table
     *   which stores thread data
     * @param offset offset into counterVar (integer)
     */
    extern void BBL_instrumentEntryWithThreadSafeCounterDecrement(BBL bbl,
      VAR threadDataVar, int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) exit with a counter
     *
     * @param bbl a BBL object
     * @param counterVar VAR object that will store count
     * @param offset an offset from counterVar that will store the count
     */
    extern void BBL_instrumentExitWithCounter(BBL bbl, VAR counterVar,
      int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) exit with a thread-safe counter
     *
     * @param bbl a BBL object
     * @param threadDataVar VAR object that represents the ThreadData table
     *   which stores thread data
     * @param offset offset into counterVar (integer)
     */
    extern void BBL_instrumentExitWithThreadSafeCounter(BBL bbl,
      VAR threadDataVar, int64_t offset = 0);

    /**
     * Instruments a Basic Block (BBL) entry with dead register squashing
     * instructions
     *
     * @param bbl a BBL object
     */
    extern void BBL_instrumentEntryWithDeadRegSquash(BBL bbl);

    /**
     * Is an insn the head of a BBL
     *
     * @param bbl a BBL object
     * @param insn an INSN object
     * @return true iff insn is the head of bbl
     */
    extern bool BBL_isHead(BBL bbl, INSN insn);

    /**
     * Is an insn the tail of a BBL
     *
     * @param bbl a BBL object
     * @param insn an INSN object
     * @return true iff insn is the tail of bbl
     */
    extern bool BBL_isTail(BBL bbl, INSN insn);

    /**
     * Get the head INSN of a BBL
     *
     * @param bbl a BBL object
     * @return the head INSN of bbl
     */
    extern INSN BBL_head(BBL bbl);

    /**
     * Get the tail INSN of a BBL
     *
     * @param bbl a BBL object
     * @return the tail INSN of bbl
     */
    extern INSN BBL_tail(BBL bbl);

    /**
     * Get the function containing a BBL
     *
     * @param bbl a BBL object
     * @return the FUNC containing bbl
     */
    extern FUNC BBL_func(BBL bbl);

    /**
     * Get the loop containing a BBL
     *
     * @param bbl a BBL object
     * @return the LOOP containing bbl, of NULL if no such LOOP exists
     */
    extern LOOP BBL_loop(BBL bbl);

    /**
     * Get the size of a BBL
     *
     * @param bbl a BBL object
     * @return the size in bytes of bbl
     */
    extern uint32_t BBL_size(BBL bbl);

    /*
     * Get the virtual address of a BBL
     *
     * @param bbl a BBL object
     * @return the virtual address of bbl
     */
    extern uint64_t BBL_addr(BBL bbl);

    /**
     * Get the number of INSNs in a BBL
     *
     * @param bbl a BBL object
     * @return the number of INSNs in a BBL
     */
    extern uint32_t BBL_countInsn(BBL bbl);

    /**
     * Find the INSN within a BBL at a given address
     *
     * @param bbl a BBL object
     * @param addr a virtual address
     * @return the INSN within BBL that intersects with addr, or NULL if no such INSN exists
     */
    extern INSN BBL_findInsn(BBL bbl, uint64_t addr);

    /**
     * Get the first INSN object in a BBL
     *
     * @param bbl a BBL object
     * @return the first INSN in bbl
     */
    extern INSN BBL_firstInsn(BBL bbl);

    /**
     * Get the index # of a BBL
     *
     * @param bbl a BBL object
     * @return the first INSN in bbl
     */
    extern uint32_t BBL_index(BBL bbl);

    /**
     * Get the next INSN object in a BBL
     *
     * @param bbl a BBL object
     * @param insn a INSN object
     * @return the INSN from bbl that is subsequent to insn, or NULL if no such INSN exists
     */
    extern INSN BBL_nextInsn(BBL bbl, INSN insn);

    /**
     * Tests whether a INSN is the last in a BBL
     *
     * @param bbl a BBL object
     * @param insn a INSN object
     * @return true iff insn is the last INSN object in bbl, false otherwise
     */
    extern bool BBL_isLastInsn(BBL bbl, INSN insn);

    /**
     * Gets the number of control flow targets for a BBL
     *
     * @param bbl a BBL object
     * @return the number of BBLs that are control flow targets for bbl
     */
    extern uint32_t BBL_countTargets(BBL bbl);

    /**
     * Gets the number of loads and stores in a BBL.
     * Note: does not include software prefetches.
     *
     * @param bbl the BBL object to count the loads and stores in
     */
    extern uint32_t BBL_countMemops(BBL bbl);

    /**
     * Gets the number of predicated instructions in a BBL.
     *
     * @param bbl the BBL object to count the predicated insns in
     */
    extern uint32_t BBL_countPredicates(BBL bbl);

    /**
     * Gets the control flow targets for a BBL
     *
     * @param bbl a BBL object
     * @param (out) the BBLs that are control flow targets for bbl
     * @return the number of BBLs that are control targets for bbl
     */
    extern uint32_t BBL_targets(BBL bbl, std::vector<BBL>& bblList);

    /**
     * Tells whether control can fall through the end of a BBL
     *
     * @param bbl a BBL object
     * @return true iff control can fall through the end of bbl
     */
    extern bool BBL_hasFallthroughTarget(BBL bbl);

    /**
     * Gets the fallthrough target for a BBL
     *
     * @param bbl a BBL object
     * @return the BBL that is the fallthrough target of bbl, or NULL if no such BBL exists
     */
    extern BBL BBL_fallthroughTarget(BBL bbl);

    /**
     * Counts the number of non-fallthrough targets for a BBL
     *
     * @param bbl a BBL object
     * @return the number of targets for bbl that are not fallthrough targets
     */
    extern uint32_t BBL_countJumpTargets(BBL bbl);

    /**
     * Gets the non-fallthrough targets for a BBL
     *
     * @param bbl a BBL object
     * @param (out) the non-fallthrough targets for bbl
     * @return the number of non-fallthrough targets for bbl
     */
    extern uint32_t BBL_jumpTargets(BBL bbl, std::vector<BBL>& bblList);

    /**
     * Counts the number of control source blocks for a BBL
     *
     * @param bbl a BBL object
     * @return the number of control source blocks for bbl
     */
    extern uint32_t BBL_countSources(BBL bbl);

    /**
     * Gets the control source blocks for a BBL
     *
     * @param bbl a BBL object
     * @param (out) bblList the control source blocks for bbl
     * @return the number of control source blocks for bbl
     */
    extern uint32_t BBL_sources(BBL bbl, std::vector<BBL>& bblList);

    /**
     * A debug function that puts the through the assembler and then back
     * through the disassembler
     *
     * @param insn an INSN
     * @return none
     */
    extern void INSN_assembleDisassemble(INSN insn);

    /**
     * Get the control target INSNs for an INSN
     *
     * @param insn an INSN object
     * @param tlist (out) the target INSNs of insn
     * @return the number of control targets of insn
     */
    extern uint32_t INSN_targets(INSN insn, std::vector<uint64_t>& tlist);

    /**
     * Get the basic block of an INSN
     *
     * @param insn an INSN object
     * @return the BBL that contains insn, or NULL if no such BBL exists
     */
    extern BBL INSN_bbl(INSN insn);

    /**
     * Get the function of an INSN
     *
     * @param insn an INSN object
     * @return the FUNC that contains insn, or NULL if no such FUNC exists
     */
    extern FUNC INSN_func(INSN insn);

    /**
     * Get the loop of an INSN
     *
     * @param insn an INSN object
     * @return the LOOP that contains insn, or NULL if no such LOOP exists
     */
    extern LOOP INSN_loop(INSN insn);

    /**
     * Get the virtual address of an INSN
     *
     * @param insn an INSN object
     * @return the virtual address of insn
     */
    extern uint64_t INSN_addr(INSN insn);

    /**
     * Get a string representation of an INSN
     *
     * @param insn an INSN object
     * @return the decoded string representation of insn
     */
    extern std::string INSN_string(INSN insn);

    /**
     * Get the branch target of an INSN
     *
     * @param insn an INSN object
     * @return the address of the branch target of insn, or 0 if the target cannot be found
     */
    extern uint64_t INSN_branchTarget(INSN insn);

    /**
     * Get the call target of an INSN
     *
     * @param insn an INSN object
     * @return the address of the call target of insn, or 0 if the target cannot be found
     */
    extern uint64_t INSN_callTarget(INSN insn);

    /**
     * Is an INSN an alias for another mnemonic
     *
     * @param insn an INSN object
     * @return true iff insn is an alias for another instruction
     */
    extern bool INSN_isAlias(INSN insn);

    /**
     * Is an INSN predicated (or masked)
     *
     * @param insn an INSN object
     * @return true iff insn is predicated
     */
    extern bool INSN_isPredicated(INSN insn);

    /**
     * Grab the controlling predicate register number
     * only call on instructions that would return true if INSN_isPredicated was
     * called on it
     *
     * @param insn a preidcated INSN to grab the controlling predicate register
     * from
     * @return the controlling predicate register number
     */
    extern uint16_t INSN_getControlPredicate(INSN insn);

    /**
     * Store the predicate bytes into the variable passed at the passed offset
     *
     * @param insn a predicated INSN to grab the controlling predicate bytes
     * from
     * @param var a VAR that we will be storing the bytes to
     * @param offset the offset into var to store the bytes at
     */
    extern void INSN_getPredicateBytes(INSN insn, VAR var, uint64_t offset);

    /**** ALU OPS ****/

    /**
     * Is an INSN an SVE op
     *
     * @param insn an INSN object
     * @return true if insn is an sve op
     */
    extern bool INSN_isSveOp(INSN insn);

    /**
     * Is an INSN an arithmetic op
     *
     * @param insn an INSN object
     * @return true iff insn is a arithmetic op of any kind
     */
    extern bool INSN_isALUOp(INSN insn);

    /**
     * Is an INSN a floating-point op
     * @param insn an INSN object
     * @return true iff either source or destination operands is fp data
     */
    extern bool INSN_isFpOp(INSN insn);

    /**
     * Is an INSN an integer op
     * @param insn an INSN object
     * @return true iff source or destination operands are neither
     *   fp nor polynomial
     */
    extern bool INSN_isIntOp(INSN insn);

    /**
     * Is an INSN a polynomial op
     * @param insn an INSN object
     * @return true iff either source or destination operands is poly data
     */
    extern bool INSN_isPolyOp(INSN insn);

    /**
     * Is an INSN an add or sub op
     *
     * @param insn an INSN object
     * @return true iff insn is an add or sub op
     */
    extern bool INSN_isAddSubOp(INSN insn);

    /**
     * Is an INSN a comparison op
     *
     * @param insn an INSN object
     * @return true iff insn is a comparison op
     */
    extern bool INSN_isComparisonOp(INSN insn);

    /**
     * Is an INSN a division op
     *
     * @param insn an INSN object
     * @return true iff insn is a division op
     */
    extern bool INSN_isDivideOp(INSN insn);

    /**
     * Is an INSN a logic op
     *
     * @param insn an INSN object
     * @return true iff insn is a logib op
     */
    extern bool INSN_isLogicOp(INSN insn);

    /**
     * Is an INSN a min/max op
     *
     * @param insn an INSN object
     * @return true iff insn is a min/max op
     */
    extern bool INSN_isMinMaxOp(INSN insn);

    /**
     * Is an INSN a multiplication
     *
     * @param insn an INSN object
     * @return true iff insn is a multiplication op
     */
    extern bool INSN_isMultiplyOp(INSN insn);

    /**
     * Is an INSN an ALU op that doesn't fit into the other categories
     *
     * @param insn an INSN object
     * @return true iff insn is an ALU op that doesn't fit into the other 
     *  categories
     */
    extern bool INSN_isOtherALUOp(INSN insn);

    /**
     * Is an INSN a permutation op
     *
     * @param insn an INSN object
     * @return true iff insn is a permutation op
     */
    extern bool INSN_isPermutationOp(INSN insn);

    /**
     * Is an INSN a reduction op
     *
     * @param insn an INSN object
     * @return true iff insn is a reduction op
     */
    extern bool INSN_isReductionOp(INSN insn);

    /**
     * Is an INSN a square root op
     *
     * @param insn an INSN object
     * @return true iff insn is a square root op
     */
    extern bool INSN_isSqrtOp(INSN insn);

    /**** BRANCH OPS ****/

    /**
     * Is an INSN a branch
     *
     * @param insn an INSN object
     * @return true iff insn is a branch instruction of any kind
     */
    extern bool INSN_isBranch(INSN insn);

    /**
     * Is an INSN a conditional branch
     *
     * @param insn an INSN object
     * @return true iff insn is a conditional branch instruction of any kind
     */
    extern bool INSN_isConditionalBranch(INSN insn);

    /**
     * Is an INSN an unconditional branch
     *
     * @param insn an INSN object
     * @return true iff insn is an unconditional branch instruction of any kind
     */
    extern bool INSN_isUnconditionalBranch(INSN insn);

    /**
     * Is an INSN a function call
     *
     * @param insn an INSN object
     * @return true iff insn is a function call instruction of any kind
     */
    extern bool INSN_isFunctionCall(INSN insn);

    /**
     * Is an INSN a return
     *
     * @param insn an INSN object
     * @return true iff insn is a return instruction of any kind
     */
    extern bool INSN_isReturn(INSN insn);

    /**** HELPER OPS ****/

    /**
     * Is an INSN a helper op
     *
     * @param insn an INSN object
     * @return true iff insn is a helper instruction of any kind. These are
     * filler insns that don't branch, touch memory, or do arithmetic
     */
    extern bool INSN_isHelperOp(INSN insn);

    /**
     * Is an INSN a address generation op
     *
     * @param insn an INSN object
     * @return true iff insn is one that generates an address
     */
    extern bool INSN_isAddrGenHelperOp(INSN insn);

    /**
     * Is an INSN a bit logic op
     *
     * @param insn an INSN object
     * @return true iff insn is one that does logic on the bits (like a shift)
     */
    extern bool INSN_isBitLogicHelperOp(INSN insn);

    /**
     * Is an INSN a data conversion op
     *
     * @param insn an INSN object
     * @return true iff insn converts the data (e.g. from fp to int)
     */
    extern bool INSN_isConversionHelperOp(INSN insn);

    /**
     * Is an INSN a helper move op
     *
     * @param insn an INSN object
     * @return true iff insn is a reg-reg move (or reg-imm move)
     */
    extern bool INSN_isMoveHelperOp(INSN insn);

    /**
     * Is an INSN a helper op that doesn't fit in the other categories
     *
     * @param insn an INSN object
     * @return true iff insn is a helper insn that doesn't fit in the other 
     *   categories
     */
    extern bool INSN_isOtherHelperOp(INSN insn);

    /**** MEMOPS ****/

    /**
     * Is an INSN an atomic memop
     * @param insn an INSN object
     * @return true iff the insn does memory operation atomically
     */
    extern bool INSN_isAtomicMemop(INSN insn);

    /**
     * Is an INSN a hinting memop
     * @param insn an INSN object
     * @return true iff the insn hints to hardware
     */
    extern bool INSN_isHintingMemop(INSN insn);

    /**
     * Is an INSN a mem op
     * @param insn an INSN object
     * @return true iff the insn touches memory
     */
    extern bool INSN_isMemop(INSN insn);

    /**
     * Is an INSN a load op
     * @param insn an INSN object
     * @return true iff the insn reads memory
     */
    extern bool INSN_isLoad(INSN insn);

    /**
     * Is an INSN a store op
     * @param insn an INSN object
     * @return true iff the insn writes memory
     */
    extern bool INSN_isStore(INSN insn);

    /**
     * Is an INSN a prefetch op
     * @param insn an INSN object
     * @return true iff the insn prefetches memory
     */
    extern bool INSN_isPrefetch(INSN insn);

    /**
     * Is an INSN a single memop
     * @param insn an INSN object
     * @return true iff the insn does one memory operation
     */
    extern bool INSN_isSingleMemop(INSN insn);

    /**
     * Is an INSN a pair of memops
     * @param insn an INSN object
     * @return true iff the insn does two memory operation
     */
    extern bool INSN_isPairMemop(INSN insn);

    /**
     * Is an INSN multiple memops
     * @param insn an INSN object
     * @return true iff the insn can do more than two memory operations (but
     *  it may not do more than one!)
     */
    extern bool INSN_isMultipleMemop(INSN insn);

    /**
     * Get the size in of an INSN in bytes
     *
     * @param insn an INSN object
     * @return the size (in bytes) of insn
     */
    extern uint32_t INSN_size(INSN insn);

    /**
     * Get the string rep of the predicate condition of an INSN
     *
     * @param insn an INSN object
     * @return the string representation of the predicate condition of insn
     */
    extern std::string INSN_condName(INSN insn);

    /**
     * Can control fall through an INSN
     *
     * @param insn an INSN object
     * @return true iff control can fall through insn
     */
    extern bool INSN_fallsThrough(INSN insn);

    /**
     * Size of a destination register in bits
     *
     * @param insn an INSN object
     * @return the number of bits in a destination register
     */
    extern uint32_t INSN_destinationRegisterSizeInBits(INSN insn);

    /**
     * Size of a destination data type in bits
     *
     * @param insn an INSN object
     * @return the number of bits in the destination data type
     */
    extern uint32_t INSN_destinationDatatypeSizeInBits(INSN insn);

    /**
     * Size of a source register in bits
     *
     * @param insn an INSN object
     * @return the number of bits in a source register
     */
    extern uint32_t INSN_sourceRegisterSizeInBits(INSN insn);

    /**
     * Size of source datatype in bits
     *
     * @param insn an INSN object
     * @return the number of bits in a source operand
     */
    extern uint32_t INSN_sourceDatatypeSizeInBits(INSN insn);

	/**
	 * Number of elements in source registers
	 *
	 * @param insn an INSN object
	 * @return the number of elements found in the source operand
	 */
    extern uint32_t INSN_sourceNumberOfElements(INSN insn);

    /**
     * Names of the groups this instruction belongs to
     *
     * @param insn an INSN object
     * @param grp a vector that is filled with the group names
     * @return the number of groups
     */
    extern uint32_t INSN_groupNames(INSN insn, std::vector<std::string>& groups);

    /**
     * The number of groups this instruction belongs to
     *
     * @param insn an INSN object
     * @return the number of groups
     */
    extern uint32_t INSN_groupCount(INSN insn);

    /**
     * The number of bytes that are accessed from this insn
     *
     * @param insn an INSN object, this should only be called on memops
     * @return the number of bytes accessed by this insn
     */
    extern uint32_t INSN_getWriteSize(INSN insn);

    /**
     * Instrument an instruction with assembly to check if an epa-inst-libs
     * Buffer is full and flushes with given function if it is.
     * This instrumentation is very specific and should probably only be used
     * with AddressStreamTool. Can be used not with that tool but its 
     * implementation is very specific
     *
     * @param insn an INSN object, this should only be called on memops and
     *    should only be called once per block
	   * @param threadDataVAR a pointer to a threadData table
	   *    (see BIN_declareThreadDataTableVariable)
     * @param numMemops  the number of memops in the BBL
     * @param flush  the function to flush with
     * @param imageID an epa-inst-libs image ID (see the repo for more info)
     * @param bbID the unique BB ID (index into Counters)
     * @param dynamicKey the key to give the instrumentation
     */
    extern void INSN_instrumentWithCheckBufferForFlush(INSN insn, VAR
      threadDataVar, uint64_t numMemops, IFUNC flush, VAR imageID, uint64_t
      bbID, uint64_t dynamicKey);

    /**
     * Instrument an instruction with assembly to fill an epa-inst-libs
     * BufferEntry object
     * This instrumentation is very specific and should probably only be used
     * with AddressStreamTool. Can be used not with that tool but its 
     * implementation is very specific
     *
     * @param insn an INSN object, this should only be called on memops
	   * @param threadDataVAR a pointer to a threadData table
	   *    (see BIN_declareThreadDataTableVariable)
     * @param memopIndex  the index of this memory operation within the BBL
     * @param isLoad  whether instrumenting a load or store
     * @param imageID an epa-inst-libs image ID (see the repo for more info)
     * @param memseq  a unique ID for this memory operation (within the app)
     * @param vectorLength  the SVE vector register length (only used by
     *     SVE memory operations)
     * @param dynamicKey the key to give the instrumentation
     */
    extern void INSN_instrumentWithFillBufferEntry(INSN insn, VAR threadDataVar,
      int64_t memopIndex, bool isLoad, uint64_t imageID, uint64_t memseq,
      uint64_t vectorLength, uint64_t dynamicKey);

    /** EEO FIXME delete
     * Instrument a predicated instruction with assembly to fill an epa-inst-libs
     * BufferEntry object with only the things needed for mask analysis
     * This instrumentation is very specific and should probably ony be used with
     * VecMeterTool. Can be use with other tools but its implementation is very 
     * specific
     *
     * @param insn an INSN ojbect, this should only be called on predicated
     * instructions
     * @param threadDataVAR a pointer to a threadData table (see
     *   BIN_declareThreadDataTableVariable)
     * @param predInsnIndex the index of this memory operation within the BBL
     * @param imageID an epa-inst-libs image ID (see the repo for more info)
     * //@param predInsnIDInBits a unique ID for this predicated instruction
     * @param vectorLength the SVE vector register length
     * @param dynamicKey the key to give the instrumentation a way to toggle 
     *   this insn during sampling
     */
    /*extern void INSN_instrumentPredicateBufferEntry(INSN insn, VAR threadDataVar,
      int64_t predInsnIndex, uint64_t imageID, uint64_t vectorLength, uint64_t
      dynamicKey);*/

    /*
     * @param insn an INSN object, this should only be called on predicated
     * instructions
     * @param func and IFUNC object that is a function call inside our library
     * code to do the heavy lifting
     */
    //extern void INSN_instrumentPredicateInstruction(INSN insn, IFUNC func);

    /**
     * Set the Var to be passed as the Nth (arg) parameter in preperation for
     * a function call at the specified insn
     *
     * @param insn the INSN object where we will be doing the work
     * @param arg the argument number we are setting (1 indexed)
     * @param VAR the variable we want to pass to the IFUNC that will be called 
     *   soon
     */
    extern void INSN_assignArgumentWithVariableAddress(INSN insn, uint64_t arg,
      VAR v);

    /**
     * Instruments an instruction with a call to a given 
     * instrumentation library function
     *
     * @param insn a INSN object to instrument
     * @param ifunc the IFUNC to call
     */
    extern void INSN_callLibraryFunction(INSN insn, IFUNC ifunc);

    /**
     * Initialize a variable at an offset with an int at the indicated
     * Instruction (INSN) functionally equivalent to
     * myVar[diffOffset] = myVal
     *
     * @param insn the INSN object where this initialization will occur at
     * @param var the VAR that will hold the value
     * @param val the integer value that we are saving
     * @param diffOffset the offset into  var to save the value
     */
    extern void INSN_initializeFieldWithInt(INSN insn, VAR var, 
      int64_t val, int64_t diffOffset, int64_t size);

    /**
     * Initializes an instrumentation variable by instrumenting an
     * instruction (INSN) functionally equivalent to
     * dest[destOffset] = src[srcOffset]
     *
     * @param func the FUNC object who's entry we will be instrumenting
     * @param dest a VAR object to initialize
     * @param destOffset a signed int for the offset into dest to store the 
     *   value
     * @param src a VAR object that holds the value we will be using for
     *   initialization. 
     * @param srcOffset a signed int for the offset into source from which to
     *   grab the value
     */
    extern void INSN_initializeFieldWithField(INSN insn,
      VAR dest, int64_t destOffset, VAR src, int64_t srcOffset);

    /**
     * Initializes a variable at an offset with the address value of a ptr at 
     * the indicated Instruction (INSN) functionally equivalent to
     * myVar[diffOffset] = myPtr (myPtr is a pointer)
     *
     * @param insn the INSN object where this initialization will occur at
     * @param var the VAR object we will be storing the pointer at
     * @param ptr the pointer (of type VAR) we will be storing
     * @param diffOffset, the offset into var we will be storing the pointer 
     */
    extern void INSN_initializeFieldWithVariablePtr(INSN insn, VAR var,
      VAR ptr, int64_t diffOffset);

    /**
     * Initialize a variable with the address of an element in an array. Does
     * this by taking the address of the array, the size of the element, and
     * the index into the array.
     * 
     * @param insn the INSN object where this initialization will occur at
     * @param dest the VAR object where we will be storing the final address
     * @param src the VAR ojbect that holds the address of the array/the start
     *        of the array
     * @param srcOffset the VAR object that holds where in the array we would
     *        like to access
     * @param elemSize the uint64_t that helps us caculate our final address.
     */
    extern void INSN_initializeVariableWithVariableOffsetPtr(INSN insn, VAR dest, VAR
      src, VAR srcOffset, uint64_t elemSize);

    /**
     * Adds an int to a var and stores it at the var
     *
     * @param insn the INSN object where this addition will occur at
     * @param var the VAR object we will reading and writing from
     * @param offset the offset into var where we will be storing the value
     * @param val the uint32_t we will be adding to our variable
     */
    extern void INSN_addIntToVar(INSN insn, VAR var, int64_t offset, 
      uint32_t val);

    /**
     * Loads the ptr stored at an instrumentationVariable into a reg
     * then loads from that reg into another reg. Then store the indicated int
     * at the indicated offset
     *
     * @param insn the INSN object where this work will take place
     * @param destPtr the VAR object that holds a pointer to an underlying 
     *        variable
     * @param destOffset the offset into the underlying var to store the int
     * @param srcVal the int64_t to store
     * @param intSize size of the integer to initialize (default value <= 0
     *        will default to var element size)
     */
    extern void INSN_initializePtrFieldWithInt(INSN insn, VAR destPtr, 
      int64_t destOffset, int64_t srcVal, int64_t intSize = 0);

    /**
     * Initializes a part of an instrumentation variable directly in the binary
     * with a pointer to a variable
     *
     * @param var a VAR object to initialize with address of ptr
     * @param ptr a VAR object -- initailize with the address of ptr
     * @param offset offset into variable to place &ptr
     */
    extern void VAR_initializeAtOffsetWithAddress(VAR var, VAR ptr, int64_t
      offset);

    /**
     * Initializes a part of an instrumentation variable directly in the binary
     *
     * @param var a VAR object to initialize
     * @param initValue decimal value to initialize variable to
     * @param offset offset into variable to place initValue
     * @param intSize size of the integer to initialize (default value <= 0
     *        will default to var element size)
     */
    extern void VAR_initializeAtOffsetWithInt(VAR var, int64_t initValue,
      int64_t offset, int64_t intSize = 0);

    /**
     * Initializes an instrumentation variable directly in the binary
     *
     * @param var a VAR object to initialize
     * @param initValue decimal value to initialize variable to
     * @param intSize size of the integer to initialize (default value <= 0
     *        will default to var element size)
     */
    extern void VAR_initializeWithInt(VAR var, int64_t initValue, int64_t
      intSize = 0);
    
    /*
    // TODO: documentation/implementation needed starting here

    typedef void InstructionMode;
    extern InstructionMode INSN_mode(INSN insn); // regular, thumb, jazelle, etc
    typedef void InstructionType;
    extern InstructionType INSN_type(INSN insn); // data processing, ld/st, etc

    extern bool INSN_readsMem(INSN insn);
    extern bool INSN_writesMem(INSN insn);
    extern std::string INSN_mnemonic(INSN insn);
    */

} // namespace EPAX

#endif // __EPAX_Interface_hpp__
