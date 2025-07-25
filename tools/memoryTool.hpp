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
    bool instrumentNonMemInsnBlocks;
    // -- Whether to track count of non-memory instructions
    bool trackNonMemInsnCount;
    
    // Data structures for instrumentation
    uint32_t numGroups;       // # of groups
    uint32_t numMemids;       // # buffer entries produced by each mem insn
    std::vector<EPAX::BBL> blocksToInstrument;  // All blocks to instrument
                                                // Ariel: ALL blocks
                                                // Else: Only ones w/ memops
    // All should be same length as blocksToInstrument
    std::vector<uint32_t> numMemidsPerBlock;    // # buffer entries produced
                                                // by mem insns in block
    std::vector<EPAX::INSN> firstInsns;         // first insn in block
                                                // Ariel: first bbl insn
                                                // Else: first mem insn
    std::vector<bool> isPredicatedMemInsn;      // iff block has a predicated
                                                // mem insn -- for stats
    std::vector<uint32_t> groupIDs;             // Group ID for each block
    
    // AddressStreamStats Variables
    EPAX::VAR addressData;                  // AddressStreamStats
    EPAX::VAR buffer;                       // The buffer
    // Per-Memid data
    EPAX::VAR bbIDArray;                    // Bbl it is in
    EPAX::VAR isDPArray;                    // Is double-precision
    EPAX::VAR isFPArray;                    // Is floating-point
    EPAX::VAR sizeInBytesArray;             // Element size
    // Per-Block data
    EPAX::VAR bbCountTypeArray;             // CounterType
    EPAX::VAR bbCountArray;                 // Counter -- # times executed
    EPAX::VAR bbMemidCountArray;            // # memids in the block
    EPAX::VAR bbHasNonDeterminismArray;     // Bbl has predicated insn
    EPAX::VAR bbFileArray;                  // File name
    EPAX::VAR bbLineArray;                  // Line Number
    EPAX::VAR funcNameArray;                // Function name
    EPAX::VAR bbHashArray;                  // Bbl hash
    EPAX::VAR bbAddressArray;               // Bbl address
    EPAX::VAR bbGroupArray;                 // Bbl group id
    // Per-Group data
    EPAX::VAR groupCountArray;              // Counter -- # times executed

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
    void initializeGroups();
    void instrumentFirstInstructions();
    void declareInstrumentationVariables(uint64_t numberOfBlocks);

public:
    MemoryTool(std::string tool, std::string ext);
    virtual ~MemoryTool();
    
    void modifyCommandLineDefaults() override;
    
    // Getters and setters for configuration
    bool shouldInstrumentNonMemInsnBlocks() const { return
      instrumentNonMemInsnBlocks; }
    void setInstrumentNonMemInsnBlocks(bool value) {
      instrumentNonMemInsnBlocks = value; }
    
    bool shouldTrackNonMemInsnCount() const { return trackNonMemInsnCount; }
    void setTrackNonMemInsnCount(bool value) { trackNonMemInsnCount = value; }
    
    // Main functionality method
    void instrument();
};

/**
 * Specialized implementation for the AddressStream tool
 */
class AddressStreamTool : public MemoryTool {
protected:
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
    void instrumentMemoryOperations() override;

public:
    ArielTool();
    virtual ~ArielTool();
};

#endif // __EPAX_Memory_Tool_hpp__
