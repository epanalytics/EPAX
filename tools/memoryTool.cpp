/*
 * @COPYRIGHT
 * Copyright 2022, EP Analytics, Inc., All Rights Reserved.
 */

/* 
 * The memory tools use EP Analytics AddressStreamStats structure to
 * collect address information for each memory operation (see the 
 * epa-inst-libs submodule).
 * There are currently two tools which collect the address stream.
 * AddressStream instruments each memory operation, placing assembly to 
 * calculate the accessed address (and size) into a buffer to be processed 
 * by a runtime library.
 * The Ariel tool does the same as the Address Stream tool but it also 
 * tracks the number of non-memory instructions. This requires instrumenting 
 * all blocks, not just ones with memory operations.
 */

#include <boost/program_options.hpp>
#include <iostream>
#include <sstream>

#include <EPAX.hpp>
#include <epaxTool.hpp>
#include "memoryTool.hpp"

// PEBIL libs
#include "Metasim.hpp"
#include "AddressStreamStats.hpp"

#define BUFFER_ENTRIES 0x10000


/*
 * Implementation of the MemoryTool base class
 */

MemoryTool::MemoryTool(std::string tool, std::string ext)
    : EpaxTool(tool, ext),
      instrumentNonMemopBlocks(false),
      trackNonMemopCount(false),
      numMemops(0),
      addressData(nullptr),
      buffer(nullptr),
      bbIDArray(nullptr),
      isDPArray(nullptr),
      isFPArray(nullptr),
      sizeInBytesArray(nullptr),
      bbCountTypeArray(nullptr),
      bbCountArray(nullptr),
      bbMemopCountArray(nullptr),
      bbHasNonDeterminismArray(nullptr),
      bbFileArray(nullptr),
      bbLineArray(nullptr),
      funcNameArray(nullptr),
      bbHashArray(nullptr),
      bbAddressArray(nullptr),
      bbGroupArray(nullptr),
      groupCountArray(nullptr),
      imageIDVar(nullptr),
      threadData(nullptr),
      processFunction(nullptr) {
}

MemoryTool::~MemoryTool() {
    // Base class destructor will handle EPAX::BIN cleanup
}

void MemoryTool::modifyCommandLineDefaults() {
    argumentStatus["svelen"] = EpaxToolArgumentStatus_required;
}

// Default implementation -- link the address stream library
void MemoryTool::linkRuntimeLibrary() {
    EPAX::BIN_linkLibrary(epaxBinary, "libaddressstream.so");
}

// Default implementation for collecting blocks with memory operations
void MemoryTool::collectBlocksToInstrument(std::set<std::string>&
  includedFunctions) {    
    EPAX::FUNC finiFunc = getFiniFunction();
    // The standard MemoryTool only instruments blocks with memory operations
    for (std::set<std::string>::iterator it = includedFunctions.begin();
      it != includedFunctions.end(); it++) {

        EPAX::FUNC f = EPAX::BIN_getFunction(epaxBinary, *it);
        // Do not collect addresses from the fini function -- there will likely
        // be addresses after our call to our finalization code which would not
        // get processed, so better not give the user any data for it
        if (f == finiFunc)
            continue;
        for (EPAX::BBL bbl = EPAX::FUNC_firstBbl(f); bbl != NULL;
          bbl = EPAX::FUNC_nextBbl(f, bbl)) {  
            //blocksToInstrument.push_back(bbl);

            // The first memop is treated specially so keep track of it
            bool isFirstMemop = true;
            bool hasPredicatedMemop = false;
            for (EPAX::INSN insn = EPAX::BBL_firstInsn(bbl); insn != NULL;
              insn = EPAX::BBL_nextInsn(bbl, insn)) {
                // Is this a memory operation that we want to instrument?
                if (EPAX::INSN_isLoad(insn) || EPAX::INSN_isStore(insn)) {
                    // Get the virtual address for this instruction
                    uint64_t addr = EPAX::INSN_addr(insn);
                    // Increment the total number of memory operations
                    numMemops++;
                    // If there are two memops here, increment it again
                    // NOTE: As of 06/09/2023, BBL_countMemops does NOT
                    // include this case. This will need to be fixed below
                    if (EPAX::INSN_isLoad(insn) && EPAX::INSN_isStore(insn)){
                        printWarning("Found insn that is "
                          "both load and store, this is an untested feature\n");
                        numMemops++;
                    }

                    // Check if this memop uses a predicate register
                    if (EPAX::INSN_isPredicated(insn))
                        hasPredicatedMemop = true;

                    // If this is the first memop, add the block to our vector
                    // and add the first memop info to our vectors.
                    if (isFirstMemop) {
                        isFirstMemop = false;
                        firstMemops.push_back(insn);

                        // get mem ops in block
                        // countMemops counts all the instructions that are
                        // loads or stores only, similar to the above || check
                        // FIXME for load && store case if we encounter it
                        uint32_t memopCount = EPAX::BBL_countMemops(bbl);
                        numMemopsPerBlock.push_back(memopCount);
                    }// if first memop
                }// if memop
            } // for insn in block
            if (!isFirstMemop) { // only push this if we found a memop
                hasPredicatedMemopVector.push_back(hasPredicatedMemop);
                blocksToInstrument.push_back(bbl);
            } else if (instrumentNonMemopBlocks) {
                // Handle blocks without memops when configured to do so
                blocksToInstrument.push_back(bbl);
                firstMemops.push_back(EPAX::BBL_firstInsn(bbl));
                numMemopsPerBlock.push_back(0);
                //hasPredicatedMemopVector.push_back(false);
            }
        } // for block in function
    } // for function in included functions
}

// Declare all the instrumentation variables
void MemoryTool::declareInstrumentationVariables(uint64_t numberOfBlocks) {
    // Create an AddressStreamStats object and allocate arrays for it
    addressData = EPAX::BIN_declareVariable(epaxBinary, "EPAX_addressData",
      sizeof(AddressStreamStats), 1);
    // Add an extra entry since we will use the first block to store metadata
    buffer = EPAX::BIN_declareVariable(epaxBinary, "buffer",
      sizeof(BufferEntry), BUFFER_ENTRIES + 1);

#ifndef SLIMSTATS
    // Per-Memop Data
    bbIDArray = EPAX::BIN_declareVariable(epaxBinary, "bbIDArray",
      sizeof(uint64_t), numMemops);
    isDPArray = EPAX::BIN_declareVariable(epaxBinary, "isDPArray",
      sizeof(bool), numMemops);
    isFPArray = EPAX::BIN_declareVariable(epaxBinary, "isFPArray",
      sizeof(bool), numMemops);
    sizeInBytesArray = EPAX::BIN_declareVariable(epaxBinary,
      "sizeInBytesArray", sizeof(uint32_t), numMemops);
    
    // Per-Block Data
    bbCountTypeArray = EPAX::BIN_declareVariable(epaxBinary,
      "bbCountTypeArray", sizeof(CounterTypes), numberOfBlocks);
    bbCountArray = EPAX::BIN_declareVariable(epaxBinary, "bbCountArray",
      sizeof(uint64_t), numberOfBlocks);
    bbMemopCountArray = EPAX::BIN_declareVariable(epaxBinary,
      "bbMemopCountArray", sizeof(uint32_t), numberOfBlocks);
    bbHasNonDeterminismArray = EPAX::BIN_declareVariable(epaxBinary,
      "bbHasNonDeterminismArray", sizeof(bool), numberOfBlocks);
    bbFileArray = EPAX::BIN_declareVariable(epaxBinary, "bbFileArray",
      sizeof(char*), numberOfBlocks);
    bbLineArray = EPAX::BIN_declareVariable(epaxBinary, "bbLineArray",
      sizeof(uint32_t), numberOfBlocks);
    funcNameArray = EPAX::BIN_declareVariable(epaxBinary, "funcNameArray",
      sizeof(char*), numberOfBlocks);
    bbHashArray = EPAX::BIN_declareVariable(epaxBinary, "bbHashArray",
      sizeof(uint64_t), numberOfBlocks);
    bbAddressArray = EPAX::BIN_declareVariable(epaxBinary,
      "bbAddressArray", sizeof(uint64_t), numberOfBlocks);
    bbGroupArray = EPAX::BIN_declareVariable(epaxBinary, "bbGroupArray",
      sizeof(uint64_t), numberOfBlocks);
    // Per-Group Data
    groupCountArray = EPAX::BIN_declareVariable(epaxBinary,
      "groupCountArray", sizeof(uint64_t), 1);
#endif
}

void MemoryTool::initializeAddressStreamStats(uint64_t numberOfBlocks) {
    std::string appName(getFileName());
    EPAX::VAR appNameVar = EPAX::BIN_declareStringVariable(epaxBinary,
      "EPAX_appNameVar", appName);
    std::string extName(getExtension());
    EPAX::VAR extNameVar = EPAX::BIN_declareStringVariable(epaxBinary,
      "EPAX_extNameVar", extName);
    
    // Initialize the AddressStreamStats object
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, buffer, offsetof(
      AddressStreamStats, Buffer));
    // threadid, imageid and FirstImage are set by runtime library
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 1, offsetof(
      AddressStreamStats, Initialized), sizeof(bool));
    EPAX::VAR_initializeAtOffsetWithInt(addressData,
      isMainImage(), offsetof(AddressStreamStats, Master),
      sizeof(bool));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 0, offsetof(
      AddressStreamStats, Phase), sizeof(uint32_t));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, getSveLength(), offsetof(
      AddressStreamStats, SVEVectorLength), sizeof(uint32_t));

#ifndef SLIMSTATS
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 0, offsetof(
      AddressStreamStats, PerInstruction), sizeof(bool));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 0, offsetof(
      AddressStreamStats, LoopInclusion), sizeof(bool));
    // AllocCount set by runtime library
    EPAX::VAR_initializeAtOffsetWithInt(addressData, numberOfBlocks, offsetof(
      AddressStreamStats, BlockCount), sizeof(uint32_t));
    // TODO
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 1, offsetof(
      AddressStreamStats, GroupCount), sizeof(uint32_t));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, numMemops, offsetof(
      AddressStreamStats, MemopCount), sizeof(uint32_t));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, appNameVar, offsetof(
      AddressStreamStats, Application));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, extNameVar, offsetof(
      AddressStreamStats, Extension));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 0, offsetof(
      AddressStreamStats, ThreadSeq), sizeof(uint32_t));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbIDArray, offsetof(
      AddressStreamStats, BlockIds));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, isDPArray, offsetof(
      AddressStreamStats, IsDP));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, isFPArray, offsetof(
      AddressStreamStats, IsFP));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, sizeInBytesArray,
      offsetof(AddressStreamStats, SizeInBytes));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbCountTypeArray,
      offsetof(AddressStreamStats, Types));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbCountArray, offsetof(
      AddressStreamStats, Counters));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbMemopCountArray,
      offsetof(AddressStreamStats, MemopsPerBlock));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData,
      bbHasNonDeterminismArray, offsetof(AddressStreamStats,
      HasNonDeterministicMemop));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbFileArray, offsetof(
      AddressStreamStats, Files));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbLineArray, offsetof(
      AddressStreamStats, Lines));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, funcNameArray,
      offsetof(AddressStreamStats, Functions));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbHashArray, offsetof(
      AddressStreamStats, Hashes));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbAddressArray,
      offsetof(AddressStreamStats, Addresses));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, bbGroupArray,
      offsetof(AddressStreamStats, GroupIds));
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, groupCountArray,
      offsetof(AddressStreamStats, GroupCounters));
#endif

    // Initialize the first entry of the Buffer, which holds information about
    // the buffer
    EPAX::VAR_initializeAtOffsetWithInt(buffer, 0, offsetof(BufferEntry,
      __buf_current), sizeof(uint64_t));
    EPAX::VAR_initializeAtOffsetWithInt(buffer, 0, offsetof(BufferEntry,
      __buf_oldPosition), sizeof(uint64_t));
    EPAX::VAR_initializeAtOffsetWithInt(buffer, BUFFER_ENTRIES,
      offsetof(BufferEntry, __buf_capacity), sizeof(uint64_t));
}

void MemoryTool::instrumentFirstInstructions() {
    std::stringstream varNameStream;
    uint64_t bbIndex = 0;
    std::vector<uint32_t>::iterator countsIt = numMemopsPerBlock.begin();
    EPAX::FUNC finiFunc = getFiniFunction();
    
    for (std::vector<EPAX::INSN>::iterator insnIt = firstMemops.begin();
      insnIt != firstMemops.end(); insnIt++, countsIt++, bbIndex++) {

        uint32_t numMemopsInBlock = *(countsIt);
        EPAX::INSN firstMemop = *(insnIt);
        EPAX::BBL bbl = INSN_bbl(firstMemop);
        EPAX::FUNC f = BBL_func(bbl);

#ifdef SLIMSTATS
        if (f == finiFunc) {
            continue;
        }
#endif

#ifndef SLIMSTATS
        // Initialize per-block data
        // Types -- all BasicBlock type
        EPAX::VAR_initializeAtOffsetWithInt(bbCountTypeArray,
          CounterType_basicblock, sizeof(CounterTypes) * bbIndex);
        // Counters -- initialize count to 0
        EPAX::VAR_initializeAtOffsetWithInt(bbCountArray, 0,
          sizeof(uint64_t) * bbIndex, sizeof(uint64_t));
        // MemopsPerBlock -- number of memops in the block
        EPAX::VAR_initializeAtOffsetWithInt(bbMemopCountArray, numMemopsInBlock,
          sizeof(uint32_t) * bbIndex, sizeof(uint32_t));
        // HasNonDeterministicMemop -- is this has a masked/predicated insn
        EPAX::VAR_initializeAtOffsetWithInt(bbHasNonDeterminismArray,
          hasPredicatedMemopVector[bbIndex], sizeof(bool) * bbIndex,
          sizeof(bool));
        // Files -- initialize with file name
        varNameStream.str("");
        varNameStream << "EPAX_bbFileName_" << bbIndex;
        EPAX::VAR bbFileName = EPAX::BIN_declareStringVariable(epaxBinary,
          varNameStream.str(), EPAX::BIN_debugFileName(epaxBinary,
          EPAX::BBL_addr(bbl)));
        EPAX::VAR_initializeAtOffsetWithAddress(bbFileArray, bbFileName,
          sizeof(char*) * bbIndex);
        // Lines -- the line number for the block
        EPAX::VAR_initializeAtOffsetWithInt(bbLineArray,
          EPAX::BIN_debugLineNumber(epaxBinary, EPAX::BBL_addr(bbl)),
          sizeof(uint32_t) * bbIndex);
        // Functions -- initialize with function name
        varNameStream.str("");
        varNameStream << "EPAX_funcName_" << bbIndex;
        EPAX::VAR funcName = EPAX::BIN_declareStringVariable(epaxBinary,
          varNameStream.str(), EPAX::FUNC_name(f));
        EPAX::VAR_initializeAtOffsetWithAddress(funcNameArray, funcName,
          sizeof(char*) * bbIndex);
        // Hashes -- the bb hash
        EPAX::VAR_initializeAtOffsetWithInt(bbHashArray, EPAX::BBL_hash(bbl),
          sizeof(uint64_t) * bbIndex);
        // Addresses -- the bb address
        EPAX::VAR_initializeAtOffsetWithInt(bbAddressArray, EPAX::BBL_addr(bbl),
          sizeof(uint64_t) * bbIndex);
        // GroupIds -- TODO
        EPAX::VAR_initializeAtOffsetWithInt(bbGroupArray, 0,
          sizeof(uint64_t) * bbIndex);
#endif

        // Extra +1 for blocks that need instruction counts (Ariel)
        uint32_t extraEntries = trackNonMemopCount ? 1 : 0;
        
        EPAX::INSN_instrumentWithCheckBufferForFlush(firstMemop, threadData,
          numMemopsInBlock + extraEntries, processFunction, imageIDVar, bbIndex,
          GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_buffercheck));
    }
}

// Default implementation for instrumenting memory operations
void MemoryTool::instrumentMemoryOperations() {
    uint64_t memopIDInBin = 0;
    uint64_t bbIndex = 0;
    
    for (std::vector<EPAX::BBL>::iterator bblIt = blocksToInstrument.begin();
      bblIt != blocksToInstrument.end(); bblIt++, bbIndex++) {

        EPAX::BBL bbl = *bblIt;
        uint64_t memopIDInBlock = 0;

#ifdef SLIMSTATS
        if (BBL_func(bbl) == getFiniFunction()) {
            continue;
        }
#endif

        for(EPAX::INSN insn = EPAX::BBL_firstInsn(bbl); insn != NULL;
          insn = EPAX::BBL_nextInsn(bbl, insn)) {
      
            if (EPAX::INSN_isLoad(insn)) {

#ifndef SLIMSTATS
                bool isFP = EPAX::INSN_isResultFP(insn);
                int32_t sizeInBits = EPAX::INSN_getResultElementSize(insn);
                if (EPAX::INSN_isConversion(insn)) {
                    isFP = EPAX::INSN_isInputFP(insn);
                    sizeInBits = EPAX::INSN_getInputElementSize(insn);
                }
                bool isDP = (sizeInBits > 32);
                // BlockIDs -- initialize with the block index
                EPAX::VAR_initializeAtOffsetWithInt(bbIDArray, bbIndex,
                  sizeof(uint64_t) * memopIDInBin, sizeof(uint64_t));
                EPAX::VAR_initializeAtOffsetWithInt(isDPArray, isDP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(isFPArray, isFP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(sizeInBytesArray,
                  sizeInBits/8, sizeof(uint32_t) * memopIDInBin,
                  sizeof(uint32_t));
#endif

                uint64_t imageID = EPAX::BIN_getImageID(epaxBinary);
                uint64_t numNonMemops = 0; // Default implementation doesn't track non-memops
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, true, imageID, memopIDInBin, numNonMemops, getSveLength(),
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
                memopIDInBin++;
            } // if load
            
            if (EPAX::INSN_isStore(insn)) {

#ifndef SLIMSTATS
                bool isFP = EPAX::INSN_isResultFP(insn);
                int32_t sizeInBits = EPAX::INSN_getResultElementSize(insn);
                bool isDP = (sizeInBits > 32);

                // BlockIDs -- initialize with the block index
                EPAX::VAR_initializeAtOffsetWithInt(bbIDArray, bbIndex,
                  sizeof(uint64_t) * memopIDInBin, sizeof(uint64_t));
                EPAX::VAR_initializeAtOffsetWithInt(isDPArray, isDP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(isFPArray, isFP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(sizeInBytesArray,
                  sizeInBits/8, sizeof(uint32_t) * memopIDInBin,
                  sizeof(uint32_t));
#endif

                uint64_t imageID = EPAX::BIN_getImageID(epaxBinary);
                uint64_t numNonMemops = 0; // Default implementation doesn't track non-memops
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, false, imageID, memopIDInBin, numNonMemops, getSveLength(),
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
                memopIDInBin++;
            } // if store
        } // for insn(s) in bbl
    } // for bbl in BlocksToInstrument
}

// Main functionality method
void MemoryTool::instrument() {
    // Parse arguments and initialize
    //parseArguments(argc, argv);
    epaxBinary = initializeBinary();

    // Link appropriate library based on configuration
    linkRuntimeLibrary();
    processFunction = EPAX::BIN_declareLibraryFunction(epaxBinary, "process_buffer");

    // Get functions to instrument
    std::set<std::string> includedFunctions = getFunctionsToInstrument();

    // Reset memops count before collection
    numMemops = 0;
    blocksToInstrument.clear();
    numMemopsPerBlock.clear();
    firstMemops.clear();
    hasPredicatedMemopVector.clear();

    // Collect blocks to instrument
    //EPAX::FUNC finiFunc = getFiniFunction();
    collectBlocksToInstrument(includedFunctions);

    // Check that we have memops to instrument
    if (numMemops <= 0) {
        printError("There are no memops to instrument.");
        exit(1);
    }

    // Output some statistics
    std::stringstream message;
    message << "Total number of memops to be instrumented: " << std::dec
      << numMemops;
    printInfo(message.str());

    // Declare instrumentation variables
    uint64_t numberOfBlocks = blocksToInstrument.size();
    declareInstrumentationVariables(numberOfBlocks);

    // Initialize the AddressStreamStats object
    initializeAddressStreamStats(numberOfBlocks);

    // Set the Image ID and thread data table
    imageIDVar = EPAX::BIN_declareImageIDVariable(epaxBinary);
    threadData = EPAX::BIN_declareThreadDataTableVariable(epaxBinary);

    // Set up initialization and MPI
    setUpInitialization(addressData, imageIDVar, threadData);
    wrapMPIInit();

    // Instrument first instructions in blocks
    instrumentFirstInstructions();

    // Initialize group counter
#ifndef SLIMSTATS
    // TODO -- For each group
    EPAX::VAR_initializeAtOffsetWithInt(groupCountArray, 0, sizeof(uint64_t)*0);
#endif

    // Instrument memory operations
    instrumentMemoryOperations();

    // Finalize
    setUpFinalization(imageIDVar);
    generateInstrumentedBinary();
}

/*
 * Implementation of the AddressStreamTool specialized class
 */

AddressStreamTool::AddressStreamTool()
    : MemoryTool("AddressStream", "addstrinst") {
    // Use default configuration for AddressStream
    setInstrumentNonMemopBlocks(false);
    setTrackNonMemopCount(false);
}

AddressStreamTool::~AddressStreamTool() {
}

//void AddressStreamTool::linkAppropriateLibrary() {
//    // AddressStream always uses the standard library
//    EPAX::BIN_linkLibrary(epaxBinary, "libaddressstream.so");
//}

//void AddressStreamTool::collectBlocksToInstrument(std::set<std::string>&
//  includedFunctions) {
//    // Use the base class implementation - only instrument blocks with memory
//    // operations
//    MemoryTool::collectBlocksToInstrument(includedFunctions);
//}

void AddressStreamTool::instrumentMemoryOperations() {
    // Use the base class implementation - no instruction counting
    MemoryTool::instrumentMemoryOperations();
}

/*
 * Implementation of the ArielTool specialized class
 */

ArielTool::ArielTool()
    : MemoryTool("Ariel", "arielinst") {
    // Configure for Ariel-specific behavior
    setInstrumentNonMemopBlocks(true);
    setTrackNonMemopCount(true);
}

ArielTool::~ArielTool() {
}

void ArielTool::linkRuntimeLibrary() {
    // Ariel uses different libraries based on threading
    if (isThreaded())
        EPAX::BIN_linkLibrary(epaxBinary, "libaddressstream_omp.so");
    else
        EPAX::BIN_linkLibrary(epaxBinary, "libaddressstream.so");
}

//void ArielTool::collectBlocksToInstrument(std::set<std::string>&
//  includedFunctions) {
//    // The base class implementation already handles instrumentNonMemopBlocks
//    // flag
//    MemoryTool::collectBlocksToInstrument(includedFunctions);
//}


// TODO -- This can probably refactored too
void ArielTool::instrumentMemoryOperations() {
    uint64_t memopIDInBin = 0;
    uint64_t bbIndex = 0;
    uint64_t numNonMemops = 0;
    
    // TODO -- stp?
    for (std::vector<EPAX::BBL>::iterator bblIt = blocksToInstrument.begin();
      bblIt != blocksToInstrument.end(); bblIt++, bbIndex++) {
        EPAX::BBL bbl = *bblIt;
        
        uint64_t memopIDInBlock = 0;
        for(EPAX::INSN insn = EPAX::BBL_firstInsn(bbl); insn != NULL;
          insn = EPAX::BBL_nextInsn(bbl, insn)) {
            if (EPAX::INSN_isLoad(insn)) {
                bool isFP = EPAX::INSN_isResultFP(insn);
                int32_t sizeInBits = EPAX::INSN_getResultElementSize(insn);
                if (EPAX::INSN_isConversion(insn)) {
                    isFP = EPAX::INSN_isInputFP(insn);
                    sizeInBits = EPAX::INSN_getInputElementSize(insn);
                }
                bool isDP = (sizeInBits > 32);
                
                // BlockIDs -- initialize with the block index
                EPAX::VAR_initializeAtOffsetWithInt(bbIDArray, bbIndex,
                  sizeof(uint64_t) * memopIDInBin, sizeof(uint64_t));
                EPAX::VAR_initializeAtOffsetWithInt(isDPArray, isDP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(isFPArray, isFP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(sizeInBytesArray,
                  sizeInBits/8, sizeof(uint32_t) * memopIDInBin,
                  sizeof(uint32_t));

                uint64_t imageID = EPAX::BIN_getImageID(epaxBinary);
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, true, imageID, memopIDInBin, numNonMemops,
                  getSveLength(),
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
                memopIDInBin++;
                numNonMemops = 0;
            } // if load
            
            if (EPAX::INSN_isStore(insn)) {
                bool isFP = EPAX::INSN_isResultFP(insn);
                int32_t sizeInBits = EPAX::INSN_getResultElementSize(insn);
                bool isDP = (sizeInBits > 32);
                
                // BlockIDs -- initialize with the block index
                EPAX::VAR_initializeAtOffsetWithInt(bbIDArray, bbIndex,
                  sizeof(uint64_t) * memopIDInBin, sizeof(uint64_t));
                EPAX::VAR_initializeAtOffsetWithInt(isDPArray, isDP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(isFPArray, isFP,
                  sizeof(bool) * memopIDInBin, sizeof(bool));
                EPAX::VAR_initializeAtOffsetWithInt(sizeInBytesArray,
                  sizeInBits/8, sizeof(uint32_t) * memopIDInBin,
                  sizeof(uint32_t));

                uint64_t imageID = EPAX::BIN_getImageID(epaxBinary);
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, false, imageID, memopIDInBin, numNonMemops,
                  getSveLength(),
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
                memopIDInBin++;
                numNonMemops = 0;
            } // if store
            
            // If not a memop, increase the number of non memops
            if(!(EPAX::INSN_isStore(insn) || EPAX::INSN_isLoad(insn))) {
                numNonMemops++;
            } // if not a memop
            
            // If this is the last instruction, instrument with insn entry
            if (EPAX::BBL_nextInsn(bbl, insn) == NULL) {
                uint64_t imageID = EPAX::BIN_getImageID(epaxBinary);
                EPAX::INSN_instrumentWithFillInsnCountBufferEntry(insn,
                  threadData, memopIDInBlock, imageID, 0,
                  numNonMemops,
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
            }
        } // for insn(s) in bbl
    } // for bbl in BlocksToInstrument
}
