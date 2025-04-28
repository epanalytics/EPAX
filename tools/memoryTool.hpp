/*
 * @COPYRIGHT
 * Copyright 2021, EP Analytics, Inc., All Rights Reserved.
 */


#ifndef __EPAX_Memory_Tool_hpp__
#define __EPAX_Memory_Tool_hpp__

#include <vector>
#include <set>
#include <string>


/**
 * Base class for memory-analysis tools like AddressStream and Ariel.
 * Encapsulates common functionality for collecting memory operation data.
 */
class MemoryTool : public EpaxTool {
protected:
    // Configuration flags
    // -- Whether to instrument blocks without memops
    bool instrumentNonMemopBlocks;
    // -- Whether to track count of non-memory operations
    bool trackNonMemopCount;
    
    // Data structures for instrumentation
    uint32_t numMemops;       // ??
    std::vector<EPAX::BBL> blocksToInstrument;    // All blocks to instrument
                                                  // Ariel: ALL blocks
                                                  // Else: Only ones w/ memops
    std::vector<uint32_t> numMemopsPerBlock;
    std::vector<EPAX::INSN> firstMemops;
    std::vector<bool> hasPredicatedMemopVector;
    
    // AddressStreamStats Variables
    EPAX::VAR addressData;
    EPAX::VAR buffer;
    EPAX::VAR bbIDArray;
    EPAX::VAR isDPArray;
    EPAX::VAR isFPArray;
    EPAX::VAR sizeInBytesArray;
    EPAX::VAR bbCountTypeArray;
    EPAX::VAR bbCountArray;
    EPAX::VAR bbMemopCountArray;
    EPAX::VAR bbHasNonDeterminismArray;
    EPAX::VAR bbFileArray;
    EPAX::VAR bbLineArray;
    EPAX::VAR funcNameArray;
    EPAX::VAR bbHashArray;
    EPAX::VAR bbAddressArray;
    EPAX::VAR bbGroupArray;
    EPAX::VAR groupCountArray;

    // Other Instrumentation Variables
    EPAX::VAR imageIDVar;
    EPAX::VAR threadData;
    EPAX::IFUNC processFunction;
    
    // Virtual methods for specialized behavior
    virtual void linkRuntimeLibrary();
    virtual void collectBlocksToInstrument(std::set<std::string>&
      includedFunctions);
    virtual void instrumentMemoryOperations();
    
    // Common implementation methods
    void initializeAddressStreamStats(uint64_t numberOfBlocks);
    void instrumentFirstInstructions();
    void declareInstrumentationVariables(uint64_t numberOfBlocks);

public:
    MemoryTool(std::string tool, std::string ext);
    virtual ~MemoryTool();
    
    void modifyCommandLineDefaults() override;
    
    // Getters and setters for configuration
    bool shouldInstrumentNonMemopBlocks() const { return
      instrumentNonMemopBlocks; }
    void setInstrumentNonMemopBlocks(bool value) {
      instrumentNonMemopBlocks = value; }
    
    bool shouldTrackNonMemopCount() const { return trackNonMemopCount; }
    void setTrackNonMemopCount(bool value) { trackNonMemopCount = value; }
    
    // Main functionality method
    void instrument();
};

/**
 * Specialized implementation for the AddressStream tool
 */
class AddressStreamTool : public MemoryTool {
protected:
//    void linkAppropriateLibrary() override;
//    void collectBlocksToInstrument(std::set<std::string>& includedFunctions, EPAX::FUNC finiFunc) override;
    void instrumentMemoryOperations() override;

public:
    AddressStreamTool();
    virtual ~AddressStreamTool();
};

/**
 * Specialized implementation for the Ariel tool
 */
class ArielTool : public MemoryTool {
protected:
    void linkRuntimeLibrary() override;
//    void collectBlocksToInstrument(std::set<std::string>& includedFunctions, EPAX::FUNC finiFunc) override;
    void instrumentMemoryOperations() override;

public:
    ArielTool();
    virtual ~ArielTool();
};

#endif // __EPAX_Memory_Tool_hpp__
