/**
 * @file InstrumentationCommand.hpp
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


#ifndef __EPAX_InstrumentationCommand_hpp__
#define __EPAX_InstrumentationCommand_hpp__

namespace EPAX {

    // InstrumentationCommands are a limited interface for users to
    // generate instrumentation code. For the most part, a user can
    // just use a string to generate assembly. For more complicated
    // assembly that may require the use of user-defined variables,
    // this interface will hopefully be useful for generating that
    class InstrumentationCommand : public IndexBase {
    protected:
        InstrumentationPoint* instPoint;
        bool instructionsSubmitted;
    public:
        InstrumentationCommand(InstrumentationPoint* pt);
        virtual ~InstrumentationCommand();
    
        void setInstrumentationPoint(InstrumentationPoint* newPt) 
          { instPoint = newPt; }
 
        virtual void print() = 0;
        // NOTE: Can only submit insructions to inst point ONCE
        // returns next address
        virtual uint64_t submitInstructions(uint64_t startAddr) = 0;

    }; // class InstrumentationCommand

    // Simplest command - It is a single string that the user wants 
    // to execute. There are no variables
    class SimpleInstrumentationCommand : public InstrumentationCommand {
    protected:
        std::string insnString;
    public:
        SimpleInstrumentationCommand(InstrumentationPoint* pt, 
          std::string insnAssembly);
        virtual ~SimpleInstrumentationCommand() {}

        void print();
        uint64_t submitInstructions(uint64_t startAddr);


    }; // class SimpleInstrumentationCommand

    // Call a function (for now, call an instrumentation function)
    class CallCommand : public InstrumentationCommand {
    protected:
        InstrumentationFunction* function;
    public:
      CallCommand(InstrumentationPoint* pt, InstrumentationFunction* func);
      virtual ~CallCommand() {}

      void print();
      uint64_t submitInstructions(uint64_t startAddr);
    }; // class CallCommand

    // Add a register and an immediate together
    class AddRegImmCommand : public InstrumentationCommand {
    protected:
        EPAXRegister destinationReg;
        EPAXRegister sourceReg;
        EPAXRegister tempReg;   // Needed for adding immediates >= 0xfff
        int64_t immediate;
    public:
        AddRegImmCommand(InstrumentationPoint* pt, EPAXRegister dest,
          EPAXRegister source, EPAXRegister temp, int64_t imm);
        virtual ~AddRegImmCommand() {}

        void print();
        uint64_t submitInstructions(uint64_t startAddr);
    }; // class AddRegImmCommand

    // Load the address for a user variable into a register
    class LoadAddressIntoRegCommand : public InstrumentationCommand {
    protected:
        int64_t loadOffset;
        std::string loadReg;
        InstrumentationVariable* variable;
    public:
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, InstrumentationVariable* variable, int64_t offset);
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, std::string varName);
        LoadAddressIntoRegCommand(InstrumentationPoint* pt, std::string reg,
          InstrumentationVariable* variable, int64_t offset);
        virtual ~LoadAddressIntoRegCommand() {}

        void print();
        uint64_t submitInstructions(uint64_t startAddr);
    }; // class LoadAddressIntoRegCommand

    // An interface for generating a common series of Instrumentation Commands
    class InstrumentationSnippet {
    protected:
        bool inlineThis;
    public:
        InstrumentationSnippet() : inlineThis(false) {}
        virtual ~InstrumentationSnippet() {}

        virtual void insertInstructions(InstrumentationPoint* pt) = 0;

        bool isInlined() { return inlineThis; }
    }; // class InstrumentationSnippet

    // Set the argument to a function call
    class AssignFunctionArgumentSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* argumentVariable;
        uint64_t argumentNumber; // First argument is argument 1
        bool assignValue;  // true -> pass by value; else pass by ref
    public:
        AssignFunctionArgumentSnippet(InstrumentationVariable* argToPass, 
          uint64_t argNum, bool passByValue = true) : 
          argumentVariable(argToPass), argumentNumber(argNum), 
          assignValue(passByValue) {}
        virtual ~AssignFunctionArgumentSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class AssignFunctionArgumentSnippet

    // Call a function from an instrumentation library
    // See AssignFunctionArgumentSnippet for passing arguments
    class CallFunctionSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationFunction* functionToCall;
    public:
        CallFunctionSnippet(InstrumentationFunction* instFunc) : 
          functionToCall(instFunc) {}
        virtual ~CallFunctionSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CallFunctionSnippet

    // Call MPI_Comm_rank
    class CallMPICommRankSnippet : public InstrumentationSnippet {
    protected:
        Function* MPICommRank;
        InstrumentationVariable* communicator;
        InstrumentationVariable* rank;
        InstrumentationVariable* error;
    public:
        CallMPICommRankSnippet(Function* func, InstrumentationVariable* commVar,
          InstrumentationVariable* rankVar, InstrumentationVariable* errVar) : 
          MPICommRank(func), communicator(commVar), rank(rankVar), 
          error(errVar) {}
        virtual ~CallMPICommRankSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CallMPICommRankSnippet

    // Close a file
    class CloseFileSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* fileDescriptor;
    public:
        CloseFileSnippet(InstrumentationVariable* var) : fileDescriptor(var) {}
        virtual ~CloseFileSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CloseFileSnippet

    // Increment a given counter by 1
    class CounterSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* counterVariable;
        int64_t counterVariableOffset;
    public:
        CounterSnippet(InstrumentationVariable* var, int64_t offset) :
          counterVariable(var), counterVariableOffset(offset) { 
            inlineThis = true; }
        virtual ~CounterSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CounterSnippet

    // Increment a given thread-safe counter by 1
    class ThreadSafeCounterSnippet : public CounterSnippet {
    protected:
    public:
        ThreadSafeCounterSnippet(InstrumentationVariable* threadVar,
          int64_t offset) : CounterSnippet(threadVar, offset) {}
        virtual ~ThreadSafeCounterSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class ThreadSafeCounterSnippet

    // For debugging: zero out registers that are presumed dead
    class DeadRegSquasherSnippet : public InstrumentationSnippet {
    public:
        DeadRegSquasherSnippet() {}
        virtual ~DeadRegSquasherSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class DeadRegSquasherSnippet

    // Initialize an instrumentation variable (base class)
    class InitializeVariableSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* variableToInitialize;
        int64_t variableOffset;
    public:
        InitializeVariableSnippet(InstrumentationVariable* var, int64_t offset)
          : variableToInitialize(var), variableOffset(offset) {}
        virtual ~InitializeVariableSnippet() {}

        void insertInstructions(InstrumentationPoint* pt) { ShouldNotArrive; }
    }; // class InitializeVariableSnippet

    // Initialize an instrumentation variable with an integer value
    class InitializeVariableWithIntSnippet : public InitializeVariableSnippet {
    protected:
        int64_t initialValue;
        int64_t intSize;
    public:
        InitializeVariableWithIntSnippet(InstrumentationVariable* var, 
          int64_t offset, int64_t val, int64_t size);
        virtual ~InitializeVariableWithIntSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeVariableWithIntSnippet

    // Initialize an instrumentation variable with a pointer (stored in an
    // instrumentation variable)
    class InitializeVariableWithPtrSnippet : public InitializeVariableSnippet {
    protected:
        InstrumentationVariable* initialPtr;
    public:
        InitializeVariableWithPtrSnippet(InstrumentationVariable* var, 
          int64_t offset, InstrumentationVariable* val) : 
          InitializeVariableSnippet(var, offset), initialPtr(val) {}
        virtual ~InitializeVariableWithPtrSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeVariableWithPtrSnippet

    // Place a nop
    class NopSnippet : public InstrumentationSnippet {
    public:
        NopSnippet() {}
        virtual ~NopSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class NopSnippet

    // Open a file
    class OpenFileSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* fileName;
        InstrumentationVariable* fileDescriptor;
    public:
        OpenFileSnippet(InstrumentationVariable* nameVar, 
          InstrumentationVariable* var) : fileName(nameVar), fileDescriptor(var)
          {}
        virtual ~OpenFileSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class OpenFileSnippet

    // Open a file
    class OpenFileForMPISnippet : public OpenFileSnippet {
    protected:
        InstrumentationVariable* rank;
        uint64_t byteToOverwrite;
    public:
        OpenFileForMPISnippet(InstrumentationVariable* nameVar, 
          InstrumentationVariable* var, InstrumentationVariable* rankVar, 
          uint64_t overwrite) : OpenFileSnippet(nameVar, var), rank(rankVar), 
          byteToOverwrite(overwrite)
          {}
        virtual ~OpenFileForMPISnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class OpenFileForMPISnippet

    // For debugging: print variable to stdout
    class PrintVariableSnippet : public InstrumentationSnippet {
    protected:
        Function* printFunction;
        InstrumentationVariable* varToPrint;
        InstrumentationVariable* formatString;
        bool isString;
    public:
        PrintVariableSnippet(InstrumentationVariable* var, 
          InstrumentationVariable* format, Function* print, bool string = false)
          : printFunction(print), varToPrint(var), formatString(format), 
          isString(string) {}
        virtual ~PrintVariableSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class PrintVariableSnippet

    // Place a retrun
    class RetSnippet : public InstrumentationSnippet {
    public:
        RetSnippet() {}
        virtual ~RetSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class RetSnippet

    // For debugging: zero out registers and flags
    class StateSquasherSnippet : public InstrumentationSnippet {
    public:
        StateSquasherSnippet() {}
        virtual ~StateSquasherSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class StateSquahserSnippet

    class SubIntFromVarSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* variable;
        int64_t variableOffset;
        uint64_t amountToSubtract;
    public:
        SubIntFromVarSnippet(InstrumentationVariable* var, int64_t offset,
          uint64_t value) : variable(var), variableOffset(offset),
          amountToSubtract(value) {}
        virtual ~SubIntFromVarSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class SubIntFromVarSnippet

    class ThreadSafeSubIntFromVarSnippet : public SubIntFromVarSnippet {
    protected:
    public:
        ThreadSafeSubIntFromVarSnippet(InstrumentationVariable* threadVar,
          int64_t offset, uint64_t value): SubIntFromVarSnippet(threadVar,
          offset, value) {}
        virtual ~ThreadSafeSubIntFromVarSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class ThreadSafeSubIntFromVarSnippet

    // For instrumenting MPI_Comm_XXX functions
    // Stores the address of MPI_COMM_WORLD to the given variable
    class StoreMPICommWorldSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* commWorldVariable;
    public:
        StoreMPICommWorldSnippet(InstrumentationVariable* var) :
          commWorldVariable(var) {}
        virtual ~StoreMPICommWorldSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class StoreMPICommWorldSnippet

    // Call clock_gettime() and store the value in a given variable
    class AssemblyTimerSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* timeVariable;
        int64_t timeVariableOffset;
    public:
        AssemblyTimerSnippet(InstrumentationVariable* var, int64_t offset) :
          timeVariable(var), timeVariableOffset(offset) {}
        virtual ~AssemblyTimerSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class AssemblyTimerSnippet

    // Calculate the difference between two timespecs and accumulate the time
    class TimespecDifferenceSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* startTimeVariable;
        InstrumentationVariable* endTimeVariable;
        InstrumentationVariable* timeDifferenceVariable;
        int64_t startTimeOffset;
        int64_t endTimeOffset;
        int64_t timeDifferenceOffset;
    public:
        TimespecDifferenceSnippet(InstrumentationVariable* startVar, int64_t 
          startOffset, InstrumentationVariable* endVar, int64_t endOffset, 
          InstrumentationVariable* timeDiffVar, int64_t timeDiffOffset) :
          startTimeVariable(startVar), startTimeOffset(startOffset),
          endTimeVariable(endVar), endTimeOffset(endOffset),
          timeDifferenceVariable(timeDiffVar), 
          timeDifferenceOffset(timeDiffOffset) {}
        virtual ~TimespecDifferenceSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    };

    // Write the value of a variable to a file at the given file descriptor
    class WriteVariableToFileSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* fileDescriptor;
        InstrumentationVariable* varToWrite;
    public:
        WriteVariableToFileSnippet(InstrumentationVariable* fd, 
          InstrumentationVariable* var) : fileDescriptor(fd), varToWrite(var) {}
        virtual ~WriteVariableToFileSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class WriteVariableToFileSnippet

} // namespace EPAX

#endif // __EPAX_InstrumnetationCommand_hpp__

