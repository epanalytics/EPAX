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

    class InstrumentationInstruction;

    enum PredCondition_e : int;
    typedef PredCondition_e PredCondition;

    // InstrumentationCommands are a limited interface for users to
    // generate instrumentation code. For the most part, a user can
    // just use a string to generate assembly. For more complicated
    // assembly that may require the use of user-defined variables,
    // this interface will hopefully be useful for generating that
    class InstrumentationCommand : public IndexBase {
    protected:
        InstrumentationPoint* instPoint;
        bool instructionsSubmitted;
        // Internal function to submit instructions. InstrumentationCommand
        // classes must implement this function
        virtual uint64_t submitInstructions(uint64_t startAddr)
          { ShouldNotArrive; }
        uint64_t submitInstructionFromString(std::string insnString, uint64_t
          startAddr);
    public:
        InstrumentationCommand(InstrumentationPoint* pt);
        InstrumentationCommand(InstrumentationCommand& c);
        virtual ~InstrumentationCommand();
   
        InstrumentationInstruction* createInstrumentationInstruction(
          std::string insnString, uint64_t addr, InstrumentationPoint* instPt); 
        // Submits the instructions -- Users should use this one to submit
        // and it can only be performed once. Returns the next address
        uint64_t generateCommandInstructions(uint64_t addr);
        virtual InstrumentationCommand* makeCopy() { ShouldNotArrive; }
        void setInstrumentationPoint(InstrumentationPoint* newPt) 
          { instPoint = newPt; }
 
        virtual void print() { ShouldNotArrive; };
    }; // class InstrumentationCommand

    // Simplest command - It is a single string that the user wants 
    // to execute. There are no variables
    class SimpleInstrumentationCommand : public InstrumentationCommand {
    protected:
        std::string insnString;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        SimpleInstrumentationCommand(InstrumentationPoint* pt, 
          std::string insnAssembly);
        SimpleInstrumentationCommand(SimpleInstrumentationCommand& c);
        virtual ~SimpleInstrumentationCommand() {}

        virtual InstrumentationCommand* makeCopy();
        void print();


    }; // class SimpleInstrumentationCommand

    // Create a branch command
    class BranchCommand : public InstrumentationCommand {
    protected:
        PredCondition compType;
        int32_t insnsToJump;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        BranchCommand(InstrumentationPoint* pt, PredCondition compType, 
          int32_t insnsToJump) : InstrumentationCommand(pt), compType(compType),
          insnsToJump(insnsToJump) {};
        virtual ~BranchCommand() {}

        void print();
    }; // class BranchCommand

    // Call a function (for now, call an instrumentation function)
    class CallCommand : public InstrumentationCommand {
    protected:
        InstrumentationFunction* function;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        CallCommand(InstrumentationPoint* pt, InstrumentationFunction* func);
        virtual ~CallCommand() {}

        void print();
    }; // class CallCommand

    // Add a register and an immediate together
    class AddRegImmCommand : public InstrumentationCommand {
    protected:
        EPAXRegister destinationReg;
        EPAXRegister sourceReg;
        EPAXRegister tempReg;   // Needed for adding immediates >= 0xfff
        int64_t immediate;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        AddRegImmCommand(InstrumentationPoint* pt, EPAXRegister dest,
          EPAXRegister source, EPAXRegister temp, int64_t imm);
        virtual ~AddRegImmCommand() {}

        void print();
    }; // class AddRegImmCommand

    // Move the 64 bits indicated by the passed in val into the specified reg
    class MoveValueIntoRegCommand : public InstrumentationCommand {
    protected:
        EPAXRegister loadRegister;
        uint64_t value;
        uint64_t sizeOfValue;
        virtual uint64_t getValue();
        uint64_t submitInstructions(uint64_t startAddr);
        uint64_t submitInstructionsForHugeValue(uint64_t startAddr);
        uint64_t submitInstructionsForSmallValue(uint64_t startAddr);
        bool valueIsHuge();
        bool valueIsSmall();
    public: 
        MoveValueIntoRegCommand(InstrumentationPoint* pt, EPAXRegister reg,
          uint64_t val, uint64_t valSize = sizeof(uint64_t));
        MoveValueIntoRegCommand(MoveValueIntoRegCommand& c);
        virtual ~MoveValueIntoRegCommand() {}

        virtual InstrumentationCommand* makeCopy();
        void print();
    }; // class MoveValueIntoRegCommand

    // Load the address for a user variable into a register
    class LoadAddressIntoRegCommand : public MoveValueIntoRegCommand {
    protected:
        int64_t loadOffset;
        InstrumentationVariable* variable;
        virtual uint64_t getValue();
    public:
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, InstrumentationVariable* variable, int64_t offset);
        LoadAddressIntoRegCommand(InstrumentationPoint* pt,
          EPAXRegister reg, std::string varName);
        LoadAddressIntoRegCommand(LoadAddressIntoRegCommand& c);
        virtual ~LoadAddressIntoRegCommand() {}

        virtual InstrumentationCommand* makeCopy();
        void print();
    }; // class LoadAddressIntoRegCommand

    // This class creates a ptrue command with the specified elem size
    // and predicate register to set to true, this is a stand alone command
    // because the assembler doesn't do sve specific instructions
    class PtrueCommand : public InstrumentationCommand {
    protected:
        uint64_t elemSize;
        uint64_t predRegNum;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        PtrueCommand(InstrumentationPoint* instPoint, uint64_t elementSize,
          uint64_t predRegNumber) : InstrumentationCommand(instPoint),
          elemSize(elementSize), predRegNum(predRegNumber) {}
        virtual ~PtrueCommand() {}

        void print();
    }; // class PtrueCommand

    // This class restores a specified X Register, that was saved before
    // entering into the instrumentation code by saving onto the stack, into 
    // the specified x Register. Can restore from any x reg into any x reg.
    class RestoreFromStackCommand : public InstrumentationCommand {
    protected:
        EPAXRegister destRegEnum; // Where we are restoring the value too
        // The register that originally had our value. This register was stored
        // to the stack before we started instrumenting and we use that info
        // to figure out where to restore from on the stack
        EPAXRegister origRegEnum; 
        std::string destRegStr; // the string representation of the enum
        std::string origRegStr; // the string representation of the enum
        uint64_t loadSPFromOffsetInto(uint64_t startAddr, uint64_t offset);
        uint64_t movSPPlusOffsetInto(uint64_t startAddr, uint64_t offset);
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        RestoreFromStackCommand(InstrumentationPoint* instPoint, 
          EPAXRegister destRegEnum, EPAXRegister origRegEnum);
        virtual ~RestoreFromStackCommand() {}

        void print();
    }; // class RestoreFromStackCommand

    // Restore a predicate register, currently only p0 - p7, from where we saved
    // it on the stack. 
    class RestorePredicateFromStackCommand : public InstrumentationCommand {
    protected:
        uint64_t predRegNum;
        EPAXRegister tempReg;   // Temporary x register for saving an address
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        RestorePredicateFromStackCommand(InstrumentationPoint* instPoint,
          uint64_t p, EPAXRegister t);
        virtual ~RestorePredicateFromStackCommand() {}

        void print();
    };

    // This class restores the specified Z Register that, if it was saved onto 
    // the stack before entering into the instrumentation code, back into itself
    class RestoreZRegFromStackCommand : public InstrumentationCommand {
    protected:
        uint64_t zRegNum;
        EPAXRegister tempReg;   // Temporary x register for saving an address
        uint64_t loadSPFromOffsetIntoZReg(uint64_t startAddr, uint64_t offset);
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        RestoreZRegFromStackCommand(InstrumentationPoint* instPoint, int zReg,
          EPAXRegister t);
        virtual ~RestoreZRegFromStackCommand() {}

        void print();
    }; // class RestoreZRegFromStackCommand

    // Store value in srcReg to address in destReg
    // str srcReg, [destReg]    
    class StoreRegAtRegCommand : public InstrumentationCommand {
    protected:
        EPAXRegister srcReg;
        EPAXRegister destReg;
        std::string storeMnemonic;
        uint64_t submitInstructions(uint64_t startAddr);
    public: 
        StoreRegAtRegCommand(InstrumentationPoint* instPoint,
          EPAXRegister srcReg, EPAXRegister destReg);
        // Inludes size of the value being stored.  Set to 0 to base the size
        // off of passed srcReg (or use other constructor)
        StoreRegAtRegCommand(InstrumentationPoint* instPoint,
          EPAXRegister srcReg, EPAXRegister destReg, uint64_t storeSize);
        virtual ~StoreRegAtRegCommand() {}

        void print();
    }; // class StoreRegAtRegCommand

    class StorePredicateRegAtRegCommand : public StoreRegAtRegCommand {
    protected:
        // srcReg must be predicate reg and destReg must be X reg
        uint64_t submitInstructions(uint64_t startAddr);
    public: 
        StorePredicateRegAtRegCommand(InstrumentationPoint* instPoint,
          EPAXRegister srcReg, EPAXRegister destReg);
        virtual ~StorePredicateRegAtRegCommand() {}
    }; // class StorePredicateRegAtRegCommand

    class StoreZRegAtRegCommand : public StoreRegAtRegCommand {
    protected:
        // srcReg must be z reg and destReg must be X reg
        uint64_t submitInstructions(uint64_t startAddr);
    public: 
        StoreZRegAtRegCommand(InstrumentationPoint* instPoint,
          EPAXRegister srcReg, EPAXRegister destReg);
        virtual ~StoreZRegAtRegCommand() {}
    }; // class StoreZRegAtRegCommand

    // load from srcReg into destReg eg
    // ldr destReg, [srcReg]
    class LoadRegFromRegCommand : public InstrumentationCommand {
    protected:
        EPAXRegister srcReg;
        EPAXRegister destReg;
        uint64_t submitInstructions(uint64_t startAddr);
    public:
        LoadRegFromRegCommand(InstrumentationPoint* instPoint, 
          EPAXRegister srcReg, EPAXRegister destReg) : 
          InstrumentationCommand(instPoint), srcReg(srcReg), destReg(destReg) {}
        virtual ~LoadRegFromRegCommand() {}

        void print();
    }; // class LoadRegFromRegCommand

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

#ifdef HAVE_EPA_INST_LIBS
    class CheckBufferForFlushSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* threadDataVariable;
        uint64_t numMemopsInBlock; // number of memops in the block
        InstrumentationFunction* flushFunction;
        InstrumentationVariable* imageIDVar;
        uint64_t bbIndex;   // Block index -- used for incrementing count

        // Instrumentation Data
        bool saveRegs = true;
        EPAXRegister reg1;
        EPAXRegister reg2;
        EPAXRegister reg3;
        std::string reg1Str;
        std::string reg2Str;
        std::string reg3Str;

    public:
        CheckBufferForFlushSnippet(InstrumentationVariable* threadVar, uint64_t
          numMemops, InstrumentationFunction* func, InstrumentationVariable*
          imageID, uint64_t bbID);
        virtual ~CheckBufferForFlushSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);

        void putStartOfAddressStreamStatsInReg1(InstrumentationPoint* pt);
        void putStartOfBufferInReg2(InstrumentationPoint* pt);
    }; // class CheckBufferForFlushSnippet
#endif // HAVE_EPA_INST_LIBS

#ifdef HAVE_EPAX_TOOLS
    // A command to store the predicate bytes of the indidicated predicate
    // register at the indicated address. The amount of space allocated is for
    // the maximum number of predicate bytes possible so it works with sve 
    // registers of all size
    class GetPredicateBytesSnippet : public InstrumentationSnippet {
    protected:
        DetailedInstruction* insn; // Do we need this?
        InstrumentationVariable* threadDataVariable;
        int predID;
    public:
        GetPredicateBytesSnippet(DetailedInstruction* origInsn, 
          InstrumentationVariable* tdv, int predIDInBin) 
          : insn(origInsn), threadDataVariable(tdv), predID(predIDInBin) {}
        virtual ~GetPredicateBytesSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class GetPredicateBytesSnippet
#endif // HAVE_EPAX_TOOLS

    // Close a file
    class CloseFileSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* fileDescriptor;
    public:
        CloseFileSnippet(InstrumentationVariable* var) : fileDescriptor(var) {}
        virtual ~CloseFileSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CloseFileSnippet

    // Add the int value pointed to by a var to the passed int and save to the
    // corresponding register
    class AddIntToVarSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* counterVariable;
        int64_t counterVariableOffset;
        uint32_t srcInt;
        bool storeBack;
    public:
        AddIntToVarSnippet(InstrumentationVariable* countVar, 
          int64_t countVarOffset, uint32_t srcInt, bool storeBack, bool inLine);
        virtual ~AddIntToVarSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class AddIntToVarSnippet

    // Increment a given counter by 1
    class CounterSnippet : public AddIntToVarSnippet {
    public:
        CounterSnippet(InstrumentationVariable* countVar, 
          int64_t countVarOffset, bool storeBack, bool inLine) :
          AddIntToVarSnippet(countVar, countVarOffset, 1, storeBack, inLine) {}
        virtual ~CounterSnippet() {}

        void insertInstructions(InstrumentationPoint* pt) {
            AddIntToVarSnippet::insertInstructions(pt);
        }
    }; // class CounterSnippet

    // Increment a given thread-safe counter by 1
    // TODO: Assume storing back value and inlined for now
    class ThreadSafeCounterSnippet : public CounterSnippet {
    protected:
    public:
        ThreadSafeCounterSnippet(InstrumentationVariable* threadVar,
          int64_t offset) : CounterSnippet(threadVar, offset, true, true) {}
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

#ifdef HAVE_EPA_INST_LIBS
    // Fill a BufferEntry structure
    class FillBufferEntrySnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* threadDataVariable;
        int64_t memopNumberInBlock;   // 0-indexed

        // BufferEntry Data
        uint8_t isSWPrefetch;
        uint8_t isLoad;
        uint64_t imageID;
        uint64_t memseq;

        // Instrumentation Data
        bool saveRegs = true;
        EPAXRegister reg1;
        EPAXRegister reg2;
        EPAXRegister reg3;
        EPAXRegister sPredReg;  // scratch predicate register
        std::string reg1Str;
        std::string reg2Str;
        std::string reg3Str;

        // SVE Data
        uint64_t vectorLength;  // In bits
        uint8_t predicateReg;
    public:
        FillBufferEntrySnippet(InstrumentationVariable* threadVar, int64_t
          memopInBlock);
        virtual ~FillBufferEntrySnippet() {}

        // Setters
        void setPrefetch(uint8_t p) { isSWPrefetch = p; }
        void setIsLoad(uint8_t l) { isLoad = l; }
        void setImageID(uint64_t i) { imageID = i; }
        void setMemseq(uint64_t s) { memseq = s; }
        void setVectorLength(uint64_t l) { vectorLength = l; }

        virtual void insertInstructions(InstrumentationPoint* pt);
        bool isScratchReg(EPAXRegister reg);

        void putStartOfBufferEntryInReg2(InstrumentationPoint* pt);
        void putStartOfBufferInReg2(InstrumentationPoint* pt);

        void setBufferEntryValue(InstrumentationPoint* pt, int64_t value,
          int64_t offset, int64_t intSize);
        void setAddressValueFromImm(InstrumentationPoint* pt);
        void setAddressValueWithIndex(InstrumentationPoint* pt);
        void setAddressValueWithoutIndex(InstrumentationPoint* pt);
        void setAddressInfoForContiguousSVE(InstrumentationPoint* pt);
        void setAddressInfoForIndirectSVE(InstrumentationPoint* pt);
        void setAddressInfoForSVEScalarPlusImm(InstrumentationPoint* pt);
        void setAddressInfoForSVEScalarPlusScalar(InstrumentationPoint* pt);
    };

#endif // HAVE_EPA_INST_LIBS


    // Initialize an instrumentation variable field (base class)
    class InitializeFieldSnippet : public InstrumentationSnippet {
    protected:
        InstrumentationVariable* destVar;
        int64_t destOffset;
    public:
        InitializeFieldSnippet(InstrumentationVariable* destVar, 
          int64_t destOffset) : destVar(destVar), destOffset(destOffset) {}
        virtual ~InitializeFieldSnippet() {}

        void insertInstructions(InstrumentationPoint* pt) { ShouldNotArrive; }
    }; // class InitializeFieldSnippet

    // Initialize an instrumentation variable field with an integer value
    class InitializeFieldWithIntSnippet : public InitializeFieldSnippet {
    protected:
        int64_t srcVal;
        int64_t intSize;
    public:
        InitializeFieldWithIntSnippet(InstrumentationVariable* destVar, 
          int64_t destOffset, int64_t val, int64_t size);
        virtual ~InitializeFieldWithIntSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeFieldWithIntSnippet

    // Initialize an instrumentationVariable (dest with offset) with the value
    // of another InstrumentationVariable (src with offset).
    class InitializeFieldWithFieldSnippet : public InitializeFieldSnippet {
    protected:
        InstrumentationVariable* srcVar;
        int64_t srcOffset;
    public:
        InitializeFieldWithFieldSnippet(InstrumentationVariable* destVar,
          int64_t destOffset, InstrumentationVariable* srcVar, 
          int64_t srcOffset) : InitializeFieldSnippet(destVar, destOffset),
          srcVar(srcVar), srcOffset(srcOffset) {}
        virtual ~InitializeFieldWithFieldSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeFieldWithFieldSnippet

    // Initialize an instrumentation variable's field (dest with offset) with 
    // the address of another instrumentation variable (src, no offset)
    class InitializeFieldWithVariablePtrSnippet : 
      public InitializeFieldWithFieldSnippet {
    public: 
        InitializeFieldWithVariablePtrSnippet( InstrumentationVariable* destVar, 
          int64_t destOffset, InstrumentationVariable* srcVar) :
          InitializeFieldWithFieldSnippet(destVar, destOffset, srcVar, 0) {}
        virtual ~InitializeFieldWithVariablePtrSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeFieldWithVariablePtrSnippet

    // Initialize an instrumentation variable (dest, no offset) with the 
    // address of another instrumentation variable's offset (src with offset)
    class InitializeVariableWithFieldPtrSnippet :
      public InitializeFieldWithFieldSnippet {
    public:
        InitializeVariableWithFieldPtrSnippet( InstrumentationVariable* destVar,
          InstrumentationVariable* srcVar, int64_t srcOffset) :
          InitializeFieldWithFieldSnippet(destVar, 0, srcVar, srcOffset) {}
        virtual ~InitializeVariableWithFieldPtrSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeVariableWithFieldPtrSnippet

    // Instrument a memory op instruction
    class InitializeFieldWithRegSnippet : public InitializeFieldSnippet {
    protected:
        EPAXRegister srcReg;
    public:
        InitializeFieldWithRegSnippet(EPAXRegister srcReg, 
          InstrumentationVariable* destVar, int64_t destOffset) : 
          InitializeFieldSnippet(destVar, destOffset), srcReg(srcReg) {}
        virtual ~InitializeFieldWithRegSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeFieldWithRegSnippet

    // Initializes the field of a ptr with an int. The comparisson to 
    // InitializeFieldWithInt is that one is like var.field while this 
    // implementation is more like var->field
    class StoreValAtPtrFieldSnippet : public InitializeFieldWithIntSnippet {
    public:
        StoreValAtPtrFieldSnippet(InstrumentationVariable* destPtr, 
          int64_t destOffset , int64_t srcVal, int64_t intSize) 
          : InitializeFieldWithIntSnippet(destPtr, destOffset, srcVal, intSize)
          {}
        virtual ~StoreValAtPtrFieldSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    };

    // Initializes an instrumentation variable (dest, no offset) with the 
    // address of the element in another array. 
    // Looks kinda like *dest = src + ((*srcOffset)*elemSize)
    class InitializeVariableWithVariableOffsetPtrSnippet 
      : public InitializeFieldSnippet {
    protected:
      InstrumentationVariable* src;
      InstrumentationVariable* srcOffset;
      uint64_t elemSize;
    public:
        InitializeVariableWithVariableOffsetPtrSnippet(
          InstrumentationVariable* destVar, InstrumentationVariable* src, 
          InstrumentationVariable* srcOffset, uint64_t elemSize) 
          : InitializeFieldSnippet(destVar, 0), src(src), srcOffset(srcOffset),
          elemSize(elemSize) {}
        virtual ~InitializeVariableWithVariableOffsetPtrSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InitializeVariableWithVariableOffsetPtrSnippet 

    // Instrument a memory op that reads from a single address
    class InstrumentMemOpMemSnippet : public InstrumentationSnippet {
    protected:
        arm64_reg base; //int64_t??
        int32_t disp;
        EPAXRegister destReg;
        EPAXRegister scratchReg;
        bool zReg;
    public:
        InstrumentMemOpMemSnippet(arm64_reg base, int32_t disp, EPAXRegister
          destReg, EPAXRegister scratchReg, bool zReg) : base(base), disp(disp), 
          destReg(destReg), scratchReg(scratchReg), zReg(zReg) {}
        virtual ~InstrumentMemOpMemSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InstrumentMemOpMemSnippet

    // Instrument a memory op that reads from an immediate value
    class InstrumentMemOpImmSnippet : public InstrumentationSnippet {
    protected:
        int64_t dispSigned;     // The immediate value
        EPAXRegister destReg;   // x4
        EPAXRegister scratchReg;  // x5
    public:
        InstrumentMemOpImmSnippet(int64_t dispSigned, EPAXRegister destReg,
          EPAXRegister scratchReg) : dispSigned(dispSigned), destReg(destReg),
          scratchReg(scratchReg) {}
        virtual ~InstrumentMemOpImmSnippet() {}
        void insertInstructions(InstrumentationPoint* pt);
    }; // class InstrumentMemOpImmSnippet

    // Instrument a memory op that reads from two registers and a possible shift
    class InstrumentMemOpRegSnippet : public InstrumentationSnippet {
    protected:
        int64_t base;  // really a capstone enum
        int64_t index;
        int64_t shift;
        EPAXRegister destReg; // change to ints?
        EPAXRegister scratchReg;
        bool zReg;
    public:
        InstrumentMemOpRegSnippet(int64_t base, int64_t index, int64_t shift,
          EPAXRegister destReg, EPAXRegister scratchReg, bool zReg) : base(base), 
          index(index), shift(shift), destReg(destReg), scratchReg(scratchReg),
          zReg(zReg) {}
        virtual ~InstrumentMemOpRegSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InstrumentMemOpRegSnippet

    // Instrument an SVE memory op to read the predicate register and store it
    // at the indicated destination + offset
    class InstrumentSveMemOpSnippet : public InstrumentationSnippet {
    protected: 
        InstrumentationVariable* dest;
        int64_t destOffset;
        std::string storePredString;
    public:
        InstrumentSveMemOpSnippet(InstrumentationVariable* dest, int64_t 
          destOffset, std::string storePredString) : dest(dest), 
          destOffset(destOffset), storePredString(storePredString) {}
        virtual ~InstrumentSveMemOpSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class InstrumentSveMemOpSnippet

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

    // Compare the reg x1 to an int, meant to be used with a branch generally
    class CompareRegIntSnippet : public InstrumentationSnippet {
    protected:
        int64_t theInt;
    public:
        CompareRegIntSnippet(int64_t theInt) : theInt(theInt) {}
        virtual ~CompareRegIntSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class CompareRegIntSnippet

    // Usually used in conjuction with a compare, Branch the indicated number of
    // insns, negative numbers means jump backwards
    // TODO change to branchCondSnippet and pass in condition
    class BranchLESnippet : public InstrumentationSnippet {
    protected:
        int32_t insnsToJump;
    public:
        BranchLESnippet(int32_t insnsToJump) : insnsToJump(insnsToJump) {}
        virtual ~BranchLESnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class BranchLESnippet

    // Store the value contained in register x1 to the passed instrumentation
    // variable. 
    class StoreRegAtVarSnippet : public InitializeFieldSnippet {
    public:
        StoreRegAtVarSnippet(InstrumentationVariable* destVar) 
          : InitializeFieldSnippet(destVar, 0) {}
        virtual ~StoreRegAtVarSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    };

//    // Load the address of start of array + ( index * elemSize) into x1
//    class LoadAddressOfIndexSnippet : public InstrumentationSnippet {
//    protected:
//        InstrumentationVariable* dest;
//        InstrumentationVariable* size;
//        InstrumentationVariable* index;
//    public:
//        LoadAddressOfIndexSnippet(InstrumentationVariable* dest,
//          InstrumentationVariable* size, InstrumentationVariable* index)
//          : dest(dest), size(size), index(index) {}
//        virtual ~LoadAddressOfIndexSnippet() {}
//
//        void insertInstructions(InstrumentationPoint* pt);
//    }; // class LoadAddressOfIndexSnippet
//
//    // Save the indicated zReg to the address contained in x1
//    class SaveOutZRegSnippet : public InstrumentationSnippet {
//    protected:
//        int scaledDownZ;
//    public:
//        SaveOutZRegSnippet(int scaledDownZ) : scaledDownZ(scaledDownZ) {}
//        virtual ~SaveOutZRegSnippet() {}
//
//        void insertInstructions(InstrumentationPoint* pt);
//    }; // class SaveOutZRegSnippet

    // a class for easily adding a simple command as a snippet
    class SimpleSnippet : public InstrumentationSnippet {
    protected:
        std::string passThrough;
    public:
        SimpleSnippet(std::string passThrough) : passThrough(passThrough) {}
        virtual ~SimpleSnippet() {}

        void insertInstructions(InstrumentationPoint* pt);
    }; // class SimpleSnippet

} // namespace EPAX

#endif // __EPAX_InstrumnetationCommand_hpp__

