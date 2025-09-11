// Mocks and fakes for classes in src/BaseClass.hpp

#ifndef _BASE_CLASS_MOCKS_HPP_
#define _BASE_CLASS_MOCKS_HPP_

class MockBaseBinary : public EPAX::BaseBinary {
  public:
    MockBaseBinary(std::string n) : BaseBinary(n) {}

    MOCK_METHOD(void, findFunctions, (), (override));
    MOCK_METHOD(void, findSymbols, (), (override));

    MOCK_METHOD(EPAX::BinaryFormat, getFormat, (), (override));
    MOCK_METHOD(uint64_t, getStartAddr, (), (override));
    MOCK_METHOD(uint64_t, getUniqueID, (), (override));
    MOCK_METHOD(void, emit, (), (override));
    MOCK_METHOD(bool, verify, (), (override));
    MOCK_METHOD(bool, verifyFormat, (), (override));
    MOCK_METHOD(bool, isARM, (), (override));
    MOCK_METHOD(void, describe, (), (override));

    MOCK_METHOD(bool, is32Bit, (), (override));
    MOCK_METHOD(bool, is64Bit, (), (override));
    MOCK_METHOD(bool, isExecutable, (), (override));
    MOCK_METHOD(bool, isSharedObject, (), (override));
    MOCK_METHOD(uint64_t, functionEndAddress, (EPAX::Function*,
      EPAX::Function*), (override));

    MOCK_METHOD(EPAX::InputFile*, getInputFile, (), (override));
    MOCK_METHOD(EPAX::OutputFile*, getOutputFile, (), (override));
#ifdef HAVE_CAPSTONE
    MOCK_METHOD(csh, getCapstoneHandle, (), (override));
#endif

    MOCK_METHOD(bool, insideTextRange, (uint64_t), (override));
    MOCK_METHOD(void, printSections, (std::ostream&), (override));
    MOCK_METHOD(void, printFunctions, (std::ostream&), (override));
    MOCK_METHOD(void, printProgramEntry, (std::ostream&), (override));
    MOCK_METHOD(void, printProgramExit, (std::ostream&), (override));

    MOCK_METHOD(EPAX::InstrumentationFunction*, addInstrumentationFunction,
      (std::string), (override));
    MOCK_METHOD(void, addInstrumentationLibrary, (std::string), (override));
    MOCK_METHOD(void, addInstrumentationPoint, (EPAX::InstrumentationPoint*),
      (override));
    MOCK_METHOD(EPAX::InstrumentationVariable*, addInstrumentationVariable,
      (std::string, uint64_t, uint64_t), (override));
    MOCK_METHOD(EPAX::InstrumentationStringVariable*,
      addInstrumentationStringVariable, (std::string, uint64_t), (override));
    MOCK_METHOD(void, extendTextSegment, (), (override));
    MOCK_METHOD(EPAX::InstrumentationVariable*, getGlobalVariable,
      (std::string), (override));
    MOCK_METHOD(uint64_t, getInstrumentedDataStartAddress, (), (override));
    MOCK_METHOD(bool, insnIsInstrumentable, (EPAX::DetailedInstruction*,
      InsnPosition), (override));
    MOCK_METHOD(EPAX::InstrumentationPoint*, instrumentInstruction,
      (EPAX::DetailedInstruction*, InsnPosition, bool, uint64_t, bool),
      (override));
    MOCK_METHOD(bool, isGlobalVariable, (std::string), (override));
    MOCK_METHOD(void, makeRoomForInstrumentation, (), (override));
    MOCK_METHOD(void, regenerateLinkedInstructions, (), (override));
    MOCK_METHOD(void, setUpForDynamicInstrumentation, (), (override));
    MOCK_METHOD(void, setUpInstrumentationFunctions, (), (override));
    MOCK_METHOD(void, setUpInstrumentationLibraries, (), (override));
    MOCK_METHOD(void, setUpInstrumentationPoints, (), (override));
    MOCK_METHOD(void, setUpInstrumentationVariables, (), (override));
};

#endif // _BASE_CLASS_MOCKS_HPP_
