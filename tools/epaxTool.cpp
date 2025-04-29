/*
 * @COPYRIGHT
 * Copyright 2021, EP Analytics, Inc., All Rights Reserved.
 */

#include <boost/program_options.hpp>
namespace boostOptions = boost::program_options;

#include <arm_sve.h>  // For getting svelen -- can disable
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <set>

#include "EPAX.hpp"
#include "epaxTool.hpp"

// EPA Libs
#include "Metasim.hpp"


/*
 * The EpaxTool class is a basic epax tool which does many common routines
 * like argument parsing or pruning functions through a includelist
 */


// Private methods
void EpaxTool::print(std::string prefix, std::string msg, std::ostream& output){
    std::stringstream toPrint;
    toPrint << "-" << toolName << "- " << prefix << msg << std::endl;
    output << toPrint.str();
}

// Public methods

EpaxTool::~EpaxTool() {
    if (epaxBinary != nullptr)
        EPAX::BIN_destroy(epaxBinary);
}

// Exit if the extension was never set
void EpaxTool::checkExtensionSet() {
    if (!extension.empty())
        return;
    printError("Extension was not set.");
    exit(1);
}

// Exit if the given file does not exists
void EpaxTool::checkFileExists(std::string name) {
    std::ifstream fileCheck(name.c_str());
    if (fileCheck.good())
        return;
    fprintf(stderr, "-%s ERROR: Trying to use file %s, but it does not exist\n",
      toolName.c_str(), name.c_str());
    exit(1);
}

// Exit if the fileName was never set
void EpaxTool::checkFileNameSet() {
    if (!fileName.empty())
        return;
    printError("Binary name was not set.");
    exit(1);
}

// Exit if the tool executable name was never set
void EpaxTool::checkToolExecutableNameSet() {
    if (!toolExecutableName.empty())
        return;
    printError("Call parseArguments().");
    exit(1);
}

// Parse arguments from command line
void EpaxTool::parseArguments(int argc, char** argv) {
    toolExecutableName = argv[0];
    // Override this function if you want to change default settings for 
    // options
    modifyCommandLineDefaults();
    argumentDescription.add_options()
      ("help,h", "display this message")
      ("app", boostOptions::value(&fileName),
        "set the application to instrument")
      ("excl", boostOptions::value(&excludelistName),
        "a file with list of functions to exclude from instrumentation")
      ("incl", boostOptions::value(&includelistName), 
        "a file with list of functions to instrument (only these)")
      ("images", "instrument a supplemental image (e.g., a library)")
      ("lnc", boostOptions::value<std::vector<std::string> >()->multitoken(),
        "space-separated list of libraries to link to instrumented binary")
      ("threaded", "the application is threaded")
      ("svelen", boostOptions::value(&sveLength),
        "an int value of the z register length in bits (0 to have EPAX "
        "determine)")
    ;

    // Allow the app to be placed on the command line without --app
    boostOptions::positional_options_description appPosition;
    appPosition.add("app", -1);   // -1 says all positions can be app

    boostOptions::variables_map varMap;
    try {
        boostOptions::store(boostOptions::command_line_parser(argc, argv).
          options(argumentDescription).positional(appPosition).run(), varMap);
        boostOptions::notify(varMap);
    } catch (std::exception& e) {
        printError(e.what());
        printUsage();
        exit(1);
    }

    if (varMap.count("help")) {
        printUsage();
        exit(0);
    }

    // Check for required options, warn for unused options
    for (auto itr = argumentStatus.begin(); itr != argumentStatus.end(); itr++){
        std::string argument = itr->first;
        EpaxToolArgumentStatus status = itr->second;
        // If the argument is optional, no check
        if (status == EpaxToolArgumentStatus_optional)
            continue;
        // If argument is required, then make sure its there
        else if (status == EpaxToolArgumentStatus_required) {
            if (varMap.count(argument))
                continue;
            else {
                std::stringstream errorMessage;
                errorMessage << "Missing required argument, " << argument;
                printError(errorMessage.str());
                printUsage();
                exit(1);
            }
        // If argument is forbidden, then error if its there
        } else if ((status == EpaxToolArgumentStatus_forbidden) &&
          varMap.count(argument)) {
            std::stringstream errorMessage;
            errorMessage << "Argument " << argument << " was given but it "
              << "cannot be used with this tool.";
            printError(errorMessage.str());
            exit(1);
        // If argument is unused, then warn if its there
        } else if ((status == EpaxToolArgumentStatus_unused) &&
          varMap.count(argument)) {
            std::stringstream warning;
            warning << "Argument " << argument << " was given but it will "
              << "not be used by this tool.";
            printWarning(warning.str());
        }
    }

    if (varMap.count("svelen")) {
        std::string valueStr = varMap["svelen"].as<std::string>();
        try {
            int value = std::stoi(valueStr);
            if ((value < 128 && value != 0) || value > 2048 ||
                (value % 128 != 0)) {
                printError("Vector length must be a positive value between "
                  "128 and 2048 and be divisible by 128; Otherwise 0 to have "
                  "EPAX figure it out");
                  exit(1);
            }
            if (value == 0) {
                unsigned int newValue = svcntb();  // VL in bytes
                value = newValue * 8;   // convert to bits
                if (value < 128 || value > 2048 || value % 128 != 0) {
                    printError("EPAX could not determine svelen. Please set "
                      "it.");
                    exit(1);
                }
                std::stringstream infoStr;
                infoStr << "Setting svelen to " << std::dec << value << ".";
                printInfo(infoStr.str()); 
            }
            setSveLength(value);
        } catch (const std::exception& ex) {
            printError("Vector length must be an int\n");
            exit(1);
        }
    }

    if (varMap.count("lnc")) {
        libsToLink = varMap["lnc"].as<std::vector<std::string> >();
    }

    if (varMap.count("images"))
        setMainImage(false);    // Default is currently true

    if (varMap.count("threaded"))
        setThreaded();

    // Cannot have both an include list AND an exclude list (for now)
    if (varMap.count("excl") && varMap.count("incl")) {
        fprintf(stderr, "-%s- ERROR: Both exclude and include lists were "
          "provided. Currently, we cannot handle this. Please restart with "
          "only one\n", toolName.c_str());
        exit(1);
    }
        
}

void EpaxTool::printUsage(std::ostream& output) {
    checkToolExecutableNameSet();
    std::stringstream usageMessage;
    usageMessage << "Usage: " << toolExecutableName << " [OPTIONS]";
    print("", usageMessage.str(), output);
    usageMessage.str("");
    usageMessage << "  or   " << toolExecutableName << " APP [OPTIONS]";
    print("", usageMessage.str(), output);
    boostOptions::options_description helpDescription;
    helpDescription.add(argumentDescription);
    output << helpDescription << std::endl;
}

void EpaxTool::printError(std::string msg, std::ostream& output) {
    print("ERROR: ", msg, output);
}

void EpaxTool::printInfo(std::string msg, std::ostream& output) {
    #ifdef VERBOSE
    print("INFO: ", msg, output);
    #endif
}

void EpaxTool::printWarning(std::string msg, std::ostream& output) {
    print("WARNING: ", msg, output);
}


// Create an instrumented binary from the EPAX::BIN
void EpaxTool::generateInstrumentedBinary() {
    checkFileNameSet();
    // Create the name for this new binary
    std::string instBinName(fileName);
    instBinName.append(".");
    instBinName.append(extension);
    EPAX::BIN_setInstrumentedBinaryName(epaxBinary, instBinName.c_str());

    // Finalize instrumentation: Make the necessary changes to the binary
    // to instrument instrumentation points
    EPAX::BIN_finalizeInstrumentation(epaxBinary);

    // Double-check that our binary still makes sense
    if (!EPAX::BIN_sanityCheck(epaxBinary)) {
        std::stringstream errorMessage;
        errorMessage << "Something went wrong with the binary during "
          << "instrumentation. Exitting.";
        printError(errorMessage.str());
        exit(1);
    }
    EPAX::BIN_printBinToFile(epaxBinary);
}


// Look for MPI_Finalize or _fini and return the fini function
// If these functions do not exist, this will error out
// It should not be possible for it to return nullptr
EPAX::FUNC EpaxTool::getFiniFunction() {
    EPAX::FUNC finiFunc = nullptr;

    // If this app has MPI, then MPI_Finalize should exist
    if (EPAX::BIN_hasMPI(epaxBinary)) {
        finiFunc = EPAX::BIN_getFunction(epaxBinary, "mpi_finalize_");
        if (finiFunc == nullptr) {
            finiFunc = EPAX::BIN_getFunction(epaxBinary, "MPI_Finalize");
        }
        if (finiFunc == nullptr) {
            std::stringstream errorMessage;
            errorMessage << "Application has MPI, but there is no call to "
              << "MPI_Finalize";
            printError(errorMessage.str());
            exit(1);
        }
        // Should have a fini function now. Return it
        return finiFunc;
    }

    // If there was no MPI, return the _fini function
    finiFunc = EPAX::BIN_getFunction(epaxBinary, "_fini");
    if (finiFunc == nullptr) {
        printError("Could not find the _fini function");
        exit(1);
    }
    return finiFunc;
}

// Return a set of functions to be instrumented based on
// the include/exclude list
std::set<std::string> EpaxTool::getFunctionsToInstrument() { 
    bool useIncludeList = hasIncludelist();
    bool useExcludeList = hasExcludelist();
    std::set<std::string> includedFunctions;
    std::set<std::string> excludedFunctions;

    // Should have been verifed during argument parsing
    assert(!(useIncludeList && useExcludeList) && "Found both include and "
      "exclude lists. This should not be possible. Did you parse the "
      "arguments correctly?");

    // If we are using an exclude list, populate excludedFunctions
    if (useExcludeList) {
        checkFileExists(excludelistName);
        std::stringstream message;
        message << "Found exclude list:" << excludelistName;
        printInfo(message.str());
        std::ifstream excludeListFile(excludelistName.c_str());
        std::string func;
        while (std::getline(excludeListFile, func)) {
            excludedFunctions.insert(func);
        }
        excludeListFile.close();
    }

    // If we are using an include list, populate includedFunctions with only
    // the functions that are in the include list
    if (useIncludeList) {
        checkFileExists(includelistName);
        std::stringstream message;
        message << "Found include list:" << includelistName;
        printInfo(message.str());
        std::ifstream includeListFile(includelistName.c_str());
        std::string func;
        while (std::getline(includeListFile, func)) {
            EPAX::FUNC f = EPAX::BIN_getFunction(epaxBinary, func);
            if (f == nullptr) {
                std::stringstream message;
                message << func << " was provided by the include list but it "
                  << "is not a valid function. Skipping.";
                printWarning(message.str());
                continue;
            }
            includedFunctions.insert(func);
        }
        includeListFile.close();
    } else {
    // If no include list, populate includedFunctions with all functions
    // except those that are in the excludedFunctions
        for (EPAX::FUNC f = EPAX::BIN_firstFunc(epaxBinary); f != NULL;
          f = EPAX::BIN_nextFunc(epaxBinary, f)) {
            if (useExcludeList) {
                if (excludedFunctions.count(EPAX::FUNC_getName(f)) > 0) {
                    std::stringstream message;
                    message << EPAX::FUNC_getName(f) 
                      << " is in excludelist. Skipping.";
                    printInfo(message.str());
                    continue;
                }
            }
            includedFunctions.insert(EPAX::FUNC_getName(f));
        }
    }
    return includedFunctions;
}

// Create an EPAX BIN object with some error checking. Sets epaxBinary.
EPAX::BIN EpaxTool::initializeBinary() {
    checkFileNameSet();

    // Create a BIN
    epaxBinary = EPAX::BIN_create(fileName);

    // Check that the BIN is in a format EPAX understands
    assert(EPAX::BIN_isInstrumentable(epaxBinary) && "A binary is required\n");
    if (!EPAX::BIN_sanityCheck(epaxBinary)) {
        printError("There was a problem with this binary.");
        exit(1);
    }

    // If there are other libs to link, link them here
    if (hasLibsToLink()) {
        for (auto litr = libsToLink.begin(); litr != libsToLink.end(); litr++)
            EPAX::BIN_linkLibrary(epaxBinary, (*litr).c_str());
    }

    return epaxBinary;
}

// Set up instrumented binary with call to tool_image_fini
void EpaxTool::setUpFinalization(EPAX::VAR imageID) {
    EPAX::IFUNC imageFini = BIN_declareLibraryFunction(epaxBinary,
      "tool_image_fini");

    // Set up call to tool_image_fini
    EPAX::FUNC finiFunc = getFiniFunction();
    EPAX::FUNC_assignArgumentWithVariableAddress(finiFunc, 1, imageID);
    EPAX::FUNC_callLibraryFunction(finiFunc, imageFini);
}

// Set up instrumented binary with calls to tool_dynamic_init and
// tool_image_init. This function will handle multi-image instrumentation.
// The parameters to this function are the variables that you would pass to
// tool_image_init
void EpaxTool::setUpInitialization(EPAX::VAR args, EPAX::VAR imageID,
  EPAX::VAR threadData) {
    // Get the image ID for the dynamic instrumentation key
    uint64_t imageNum = BIN_getImageID(epaxBinary);

    // Add tool_image_init and tool_dynamic_init as library functions
    EPAX::IFUNC dynInit = BIN_declareLibraryFunction(epaxBinary,
      "tool_dynamic_init");
    EPAX::IFUNC imageInit = BIN_declareLibraryFunction(epaxBinary,
      "tool_image_init");

    EPAX::VAR dynCount;
    EPAX::VAR dynStart;
    EPAX::VAR threads;
    // Get dynamic variables that will be initialized EPAX
    EPAX::BIN_setUpDynamicInstrumentation(epaxBinary, dynCount, dynStart,
      threads, isThreaded());

    std::vector<EPAX::FUNC> instFunctions;
    // If this is the main image, then we only need to instrument the _start
    // function
    if (isMainImage()) {
        EPAX::FUNC startFunc = EPAX::BIN_getFunction(epaxBinary, "_start");
        instFunctions.push_back(startFunc);

    // If this is not the main image, then we have no idea where the
    // execution will enter it. Instrument every function. Initialization
    // is dynamic and should be removed by the instrumentation library after
    // it has been executed (if the runtime library is written correctly)
    } else {
        // Get the set of instrumented functions
        std::set<std::string> names = getFunctionsToInstrument();
        for (std::set<std::string>::iterator it = names.begin();
          it != names.end(); it++) {
            EPAX::FUNC f = EPAX::BIN_getFunction(epaxBinary, *it);
            instFunctions.push_back(f);
        }
    }

    // Set up dynamic instrumentation and image initialization at each function
    for (auto fItr = instFunctions.begin(); fItr != instFunctions.end();
      fItr++) {
        EPAX::FUNC f = (*fItr);

        // Set up call to dynamic_tool_init
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 1, dynCount, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 2, dynStart, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 3, threads, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_callLibraryFunction(f, dynInit, true, GENERATE_KEY(imageNum,
          PointType_inits));

        // Set up call to tool_image_init
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 1, args, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 2, imageID, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_assignArgumentWithVariableAddress(f, 3, threadData, true,
          GENERATE_KEY(imageNum, PointType_inits));
        EPAX::FUNC_callLibraryFunction(f, imageInit, true, GENERATE_KEY(
          imageNum, PointType_inits));
    }
}

// Set to call epa-inst-libs MPI_Init wrappers. Required for most tools that
// use epa-inst-libs. See TODO below
void EpaxTool::wrapMPIInit() {
    // TODO: These wrappers call PMPI_Init, so x0 and x1 must be the
    // original value. Emmet has developed code on the feature/DMETA
    // branch to do this restore before calling the wrapper function
    // This will be necessary if:
    //   - We change the store flags register back to x0 or x1
    //   - The user ever feels like instrumenting MPI_Init and decides to
    //     place that instrumentation before the wrapper. (In fact if it
    //     gets placed AFTER it won't even get executed so there's that).

    // Set variables for use later on
    bool alreadyDeclaredC = false;        // C MPI_Init wrapper
    bool alreadyDeclaredF = false;        // Fortran mpi_init_ wrapper
    bool alreadyDeclaredCThread = false;  // C MPI_Init_thread wrapper
    bool alreadyDeclaredFThread = false;  // Fortran mpi_init_thread_ wrapper
    // Go through each function. If we encounter an instance of MPI_Init
    // (in whatever form), then instrument with wrapper and return
    for (EPAX::FUNC f = EPAX::BIN_firstFunc(epaxBinary); f != NULL;
      f = EPAX::BIN_nextFunc(epaxBinary, f)) {
        if (EPAX::FUNC_hasName(f, "mpi_init_") || EPAX::FUNC_hasName(f,
          "MPI_INIT") || EPAX::FUNC_hasName(f, "pmpi_init_")) {
            assert(!alreadyDeclaredF && "This binary has at least two "
              "of the following: mpi_init_, MPI_INIT, pmpi_init_. "
              "Code needs to be rewritten to accommodate this.");
            EPAX::IFUNC wrapper = EPAX::BIN_declareLibraryFunction(epaxBinary,
              "mpi_init__pebil_wrapper");
            alreadyDeclaredF = true;
            EPAX::FUNC_callLibraryFunction(f, wrapper);
            EPAX::FUNC_instrumentEntryWithRet(f);
        } else if (EPAX::FUNC_hasName(f, "MPI_Init") || EPAX::FUNC_hasName(f,
          "PMPI_Init")) {
            assert(!alreadyDeclaredC && "This binary has both MPI_Init "
              "and PMPI_Init. Code needs to be rewritten to accommodate "
              "this.");
            EPAX::IFUNC wrapper = EPAX::BIN_declareLibraryFunction(epaxBinary,
              "MPI_Init_pebil_wrapper");
            alreadyDeclaredC = true;
            EPAX::FUNC_callLibraryFunction(f, wrapper);
            EPAX::FUNC_instrumentEntryWithRet(f);
        } else if (EPAX::FUNC_hasName(f, "MPI_Init_thread") ||
          EPAX::FUNC_hasName(f, "PMPI_Init_thread")) {
            assert(!alreadyDeclaredCThread && "This binary has both "
              "MPI_Init_thread and PMPI_Init_thread. Code needs to be "
              "rewritten to accommodate this.");
            EPAX::IFUNC wrapper = EPAX::BIN_declareLibraryFunction(epaxBinary,
              "MPI_Init_thread_pebil_wrapper");
            alreadyDeclaredCThread = true;
            EPAX::FUNC_callLibraryFunction(f, wrapper);
            EPAX::FUNC_instrumentEntryWithRet(f);
        } else if (EPAX::FUNC_hasName(f, "mpi_init_thread_") ||
          EPAX::FUNC_hasName(f, "MPI_INIT_THREAD")) {
            assert(!alreadyDeclaredFThread && "This binary has both "
              "mpi_init_thread and MPI_INIT_THREAD. Code needs to be "
              "rewritten to accommodate this.");
            EPAX::IFUNC wrapper = EPAX::BIN_declareLibraryFunction(epaxBinary,
              "mpi_init_thread__pebil_wrapper");
            alreadyDeclaredFThread = true;
            EPAX::FUNC_callLibraryFunction(f, wrapper);
            EPAX::FUNC_instrumentEntryWithRet(f);
        }
    } // For each function
}
