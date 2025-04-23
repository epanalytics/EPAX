/*
 * @COPYRIGHT
 * Copyright 2022, EP Analytics, Inc., All Rights Reserved.
 */

/* 
 * The addressStream tool collects important address information for each
 * memory operation and places it into a buffer. When the buffer fills, it
 * is processed by the epa-inst-libs AddressStreamLibrary. This produces
 * an instrumented binary called <APP>.addstrinst.
 */

#include <boost/program_options.hpp>
#include <iostream>

#include <EPAX.hpp>
#include <epaxTool.hpp>
#include "epaTool.hpp"

// PEBIL libs
#include "Metasim.hpp"
#include "AddressStreamStats.hpp"

#define BUFFER_ENTRIES 0x10000

#ifdef HAVE_ARMV8_NATIVE
int main(int argc, char** argv){

    // Start an EPAX Tool
    AddressStreamTool addressStreamTool("Ariel", "arielinst");
    addressStreamTool.parseArguments(argc, argv);
    EPAX::BIN myBin = addressStreamTool.initializeBinary();
    std::string fname = addressStreamTool.getFileName();

    // link library code and necessary functions
    if (addressStreamTool.isThreaded())
        EPAX::BIN_linkLibrary(myBin, "libaddressstream_omp.so");
    else
        EPAX::BIN_linkLibrary(myBin, "libaddressstream.so");
    EPAX::IFUNC processFunction = EPAX::BIN_declareLibraryFunction(myBin,
      "process_buffer");

    // Filter out any functions from white or black lists
    std::set<std::string> includedFunctions = addressStreamTool.
      getFunctionsToInstrument();

    // Count number of memops and blocks to instrument
    uint32_t numMemops = 0;
    std::vector<EPAX::BBL> blocksToInstrument;
    std::vector<uint32_t> numMemopsPerBlock;
    std::vector<EPAX::INSN> firstMemops;
    std::vector<bool> hasPredicatedMemopVector;

    // Will instrument by block. Place the blocks we're instrumenting in
    // blocksToInstrument. We will also need the first memop of each block
    // and the number of memops in each block. Collect that here too.

    EPAX::FUNC finiFunc = addressStreamTool.getFiniFunction();
    for (std::set<std::string>::iterator it = includedFunctions.begin();
      it != includedFunctions.end(); it++) {

        EPAX::FUNC f = EPAX::BIN_getFunction(myBin, *it);



        if (f == finiFunc)
            continue;
        for (EPAX::BBL bbl = EPAX::FUNC_firstBbl(f); bbl != NULL;
          bbl = EPAX::FUNC_nextBbl(f, bbl)) {  
            blocksToInstrument.push_back(bbl);
            //numMemops++; // one extra buffer entry at the end of each block
            // The first memop is treated specially so keep track of it
            bool isFirstMemop = true;
            bool hasPredicatedMemop = false;
            for (EPAX::INSN insn = EPAX::BBL_firstInsn(bbl); insn != NULL;
              insn = EPAX::BBL_nextInsn(bbl, insn)) {
                // Is this a memory operation that we want to instrument?
                // TODO can we rewrite this to remove the for loop and just use
                // count memops instead? We can also create a BBL_hasPredicated
                // function to replace the instruction version
                if (EPAX::INSN_isLoad(insn) || EPAX::INSN_isStore(insn)) {
                    // Get the virtual address for this instruction
                    uint64_t addr = EPAX::INSN_addr(insn);
                    // Increment the total number of memory operations
                    numMemops++;
                    // If there are two memops here, increment it again
                    // NOTE: As of 06/09/2023, BBL_countMemops does NOT
                    // include this case. This will need to be fixed below
                    if (EPAX::INSN_isLoad(insn) && EPAX::INSN_isStore(insn)){
                        addressStreamTool.printWarning("Found insn that is "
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
              //          blocksToInstrument.push_back(bbl);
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
            if (!isFirstMemop) // only push this if we found a memop
                hasPredicatedMemopVector.push_back(hasPredicatedMemop);
            else {
                //hasPredicatedMemopVector.push_back(false);
                //blocksToInstrument.push_back(bbl);
                firstMemops.push_back(EPAX::BBL_firstInsn(bbl));
                numMemopsPerBlock.push_back(0);
            }
        } // for block in function
    } // for function in included functions

    // Check that we have memops to instrument
    if (numMemops <= 0) {
        addressStreamTool.printError("There are no memops to instrument.");
        exit(1);
    }

//    addressStreamTool.generateStaticAnalysisFile(blocksToInstrument);



    /* Declare Instrumentation Variables */
    uint64_t numberOfBlocks = blocksToInstrument.size();
    int sveLength = addressStreamTool.getSveLength();
    std::string appName(fname);
    EPAX::VAR appNameVar = EPAX::BIN_declareStringVariable(myBin,
      "EPAX_appNameVar", appName);
    std::string extName(addressStreamTool.getExtension());
    EPAX::VAR extNameVar = EPAX::BIN_declareStringVariable(myBin,
      "EPAX_extNameVar", extName);

    // Create an AddressStreamStats object and allocate arrays for it
    EPAX::VAR addressData = EPAX::BIN_declareVariable(myBin, "EPAX_addressData",
      sizeof(AddressStreamStats), 1);
    // Add an extra entry since we will use the first block to store metadata
    EPAX::VAR buffer = EPAX::BIN_declareVariable(myBin, "buffer",
      sizeof(BufferEntry), BUFFER_ENTRIES + 1);


    // Per-Memop Data
    EPAX::VAR bbIDArray = EPAX::BIN_declareVariable(myBin, "bbIDArray",
      sizeof(uint64_t), numMemops);
    EPAX::VAR isDPArray = EPAX::BIN_declareVariable(myBin, "isDPArray",
      sizeof(bool), numMemops);
    EPAX::VAR isFPArray = EPAX::BIN_declareVariable(myBin, "isFPArray",
      sizeof(bool), numMemops);
    EPAX::VAR sizeInBytesArray = EPAX::BIN_declareVariable(myBin,
      "sizeInBytesArray", sizeof(uint32_t), numMemops);
    // Per-Block Data
    EPAX::VAR bbCountTypeArray = EPAX::BIN_declareVariable(myBin,
      "bbCountTypeArray", sizeof(CounterTypes), numberOfBlocks);
    EPAX::VAR bbCountArray = EPAX::BIN_declareVariable(myBin, "bbCountArray",
      sizeof(uint64_t), numberOfBlocks);
    EPAX::VAR bbMemopCountArray = EPAX::BIN_declareVariable(myBin,
      "bbMemopCountArray", sizeof(uint32_t), numberOfBlocks);
    EPAX::VAR bbHasNonDeterminismArray = EPAX::BIN_declareVariable(myBin,
      "bbHasNonDeterminismArray", sizeof(bool), numberOfBlocks);
    EPAX::VAR bbFileArray = EPAX::BIN_declareVariable(myBin, "bbFileArray",
      sizeof(char*), numberOfBlocks);
    EPAX::VAR bbLineArray = EPAX::BIN_declareVariable(myBin, "bbLineArray",
      sizeof(uint32_t), numberOfBlocks);
    EPAX::VAR funcNameArray = EPAX::BIN_declareVariable(myBin, "funcNameArray",
      sizeof(char*), numberOfBlocks);
    EPAX::VAR bbHashArray = EPAX::BIN_declareVariable(myBin, "bbHashArray",
      sizeof(uint64_t), numberOfBlocks);
    EPAX::VAR bbAddressArray = EPAX::BIN_declareVariable(myBin,
      "bbAddressArray", sizeof(uint64_t), numberOfBlocks);
    EPAX::VAR bbGroupArray = EPAX::BIN_declareVariable(myBin, "bbGroupArray",
      sizeof(uint64_t), numberOfBlocks);
    // Stats, Handlers, and RHandlers allocated by runtime library
    // Per-Group Data -- TODO
    EPAX::VAR groupCountArray = EPAX::BIN_declareVariable(myBin,
      "groupCountArray", sizeof(uint64_t), 1);
    // addressesForProcessing declared by runtime library
    //

    // Initialize the AddressStreamStats object
    EPAX::VAR_initializeAtOffsetWithAddress(addressData, buffer, offsetof(
      AddressStreamStats, Buffer));
    // threadid, imageid and FirstImage are set by runtime library
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 1, offsetof(
      AddressStreamStats, Initialized), sizeof(bool));
    EPAX::VAR_initializeAtOffsetWithInt(addressData,
      addressStreamTool.isMainImage(), offsetof(AddressStreamStats, Master),
      sizeof(bool));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, 0, offsetof(
      AddressStreamStats, Phase), sizeof(uint32_t));
    EPAX::VAR_initializeAtOffsetWithInt(addressData, sveLength, offsetof(
      AddressStreamStats, SVEVectorLength), sizeof(uint32_t));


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

    // Initialize the first entry of the Buffer, which holds information about
    // the buffer
    EPAX::VAR_initializeAtOffsetWithInt(buffer, 0, offsetof(BufferEntry,
      __buf_current), sizeof(uint64_t));
    EPAX::VAR_initializeAtOffsetWithInt(buffer, 0, offsetof(BufferEntry,
      __buf_oldPosition), sizeof(uint64_t));
    EPAX::VAR_initializeAtOffsetWithInt(buffer, BUFFER_ENTRIES,
      offsetof(BufferEntry, __buf_capacity), sizeof(uint64_t));

    // Set the Image ID
    EPAX::VAR imageIDVar = EPAX::BIN_declareImageIDVariable(myBin);

    // Table of ThreadDatas to be passed to initialization and used by
    // threads to store counts
    EPAX::VAR threadData = EPAX::BIN_declareThreadDataTableVariable(myBin);

    /* Add Instrumentation */ 

//    EPAX::FUNC startFunc = EPAX::BIN_getFunction(myBin, "_start");
//
//    // Set up call to dynamic_tool_init
//    EPAX::BIN_setUpDynamicInstrumentation(myBin, startFunc,
//      addressStreamTool.isThreaded());

    std::stringstream message;
    message << "Total number of memops to be instrumented: " << std::dec
      << numMemops;
    addressStreamTool.printInfo(message.str());
 
    // Set up image initialization
    addressStreamTool.setUpInitialization(addressData, imageIDVar, threadData);
//    EPAX::BIN_setUpImageInitializationInstrumentation(myBin, startFunc,
//      addressData, imageIDVar, threadData);

    // Wrap MPI_Init with epa-inst-libs wrappers
    addressStreamTool.wrapMPIInit();

    // Instrument the first memops with a check to see if the buffer is going
    // to overflow
    std::stringstream varNameStream;
    uint64_t bbIndex = 0;
    std::vector<uint32_t>::iterator countsIt = numMemopsPerBlock.begin();
    for (std::vector<EPAX::INSN>::iterator insnIt = firstMemops.begin();
      insnIt != firstMemops.end(); insnIt++, countsIt++, bbIndex++) {

        uint32_t numMemopsInBlock = *(countsIt); //include insn count entry
        EPAX::INSN firstMemop = *(insnIt);
        EPAX::BBL bbl = INSN_bbl(firstMemop);
        EPAX::FUNC f = BBL_func(bbl);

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
        EPAX::VAR bbFileName = EPAX::BIN_declareStringVariable(myBin,
          varNameStream.str(), EPAX::BIN_debugFileName(myBin,
          EPAX::BBL_addr(bbl)));
        EPAX::VAR_initializeAtOffsetWithAddress(bbFileArray, bbFileName,
          sizeof(char*) * bbIndex);
        // Lines -- the line number for the block
        EPAX::VAR_initializeAtOffsetWithInt(bbLineArray,
          EPAX::BIN_debugLineNumber(myBin, EPAX::BBL_addr(bbl)),
          sizeof(uint32_t) * bbIndex);
        // Functions -- initialize with function name
        varNameStream.str("");
        varNameStream << "EPAX_funcName_" << bbIndex;
        EPAX::VAR funcName = EPAX::BIN_declareStringVariable(myBin,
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

        EPAX::INSN_instrumentWithCheckBufferForFlush(firstMemop, threadData,
          numMemopsInBlock + 1, processFunction, imageIDVar, bbIndex,
          GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_buffercheck));
    }

    // TODO -- For each group
    EPAX::VAR_initializeAtOffsetWithInt(groupCountArray, 0, sizeof(uint64_t)*0);

    // Instrument each memory operation and collect the address/important info
    // For now, go through each block and instrument each memop
    // FIXME Does this handle stp and others?
    uint64_t memopIDInBin = 0;
    bbIndex = 0;
    uint64_t numNonMemops = 0;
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

                uint64_t imageID = EPAX::BIN_getImageID(myBin);
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, true, imageID, memopIDInBin, numNonMemops,
                  sveLength,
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

                uint64_t imageID = EPAX::BIN_getImageID(myBin);
                EPAX::INSN_instrumentWithFillBufferEntry(insn, threadData,
                  memopIDInBlock, false, imageID, memopIDInBin, numNonMemops,
                  sveLength,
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
                uint64_t imageID = EPAX::BIN_getImageID(myBin);
                EPAX::INSN_instrumentWithFillInsnCountBufferEntry(insn,
                  threadData, memopIDInBlock, imageID, 0,
                  numNonMemops,
                  GENERATE_UNIQUE_KEY(bbIndex, 0, PointType_bufferfill));
                memopIDInBlock++;
            }
        } // for insn(s) in bbl
    } // for bbl in BlocksToInstrument

//    EPAX::FUNC finiFunc = addressStreamTool.getFiniFunction();
//
//    EPAX::BIN_setUpImageFinalizationInstrumentation(myBin, finiFunc,
//      imageIDVar);

    addressStreamTool.setUpFinalization(imageIDVar);
    addressStreamTool.generateInstrumentedBinary();
}

#else // HAVE_ARMV8_NATIVE

int main(int argc, char** argv){
  assert(false && "ARMv8 native support not enabled... this tool is not "
    "operational");
  return -1;
}

#endif // HAVE_ARMV8_NATIVE
