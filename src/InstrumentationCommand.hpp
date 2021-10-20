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

#include "BaseClass.hpp"
#include "InstrumentationPoint.hpp"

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

    // Load the address for a user variable into a register
    class LoadAddressIntoRegCommand : public InstrumentationCommand {
    protected:
        EPAXRegister loadReg;
        InstrumentationVariable* variable;
    public:
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, InstrumentationVariable* variable);
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, std::string varName);
        virtual ~LoadAddressIntoRegCommand() {}

        void print();
        uint64_t submitInstructions(uint64_t startAddr);
    }; // class LoadAddressIntoRegCommand

    // An interface for generating a common series of Instrumentation Commands
    class InstrumentationSnippet {
    public:
        InstrumentationSnippet() {}
        virtual ~InstrumentationSnippet() {}

        virtual void insertInstructions(InstrumentationPoint* pt) = 0;
    }; // class InstrumentationSnippet

    class CounterSnippet : public InstrumentationSnippet {
        InstrumentationVariable* counterVariable;
        int64_t counterVariableOffset;
    public:
        CounterSnippet(InstrumentationVariable* var);
        CounterSnippet(InstrumentationVariable* var, int64_t offset);
        virtual ~CounterSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CounterSnippet

} // namespace EPAX

#endif // __EPAX_InstrumnetationCommand_hpp__

