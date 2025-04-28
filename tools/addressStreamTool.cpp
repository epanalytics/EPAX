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
#include "memoryTool.hpp"

// PEBIL libs
#include "Metasim.hpp"
#include "AddressStreamStats.hpp"

#define BUFFER_ENTRIES 0x10000

#ifdef HAVE_ARMV8_NATIVE
int main(int argc, char** argv){

    // Create the addressStreamTool
    AddressStreamTool addressStreamTool;
    addressStreamTool.parseArguments(argc, argv);
    addressStreamTool.instrument();
    return 0;
}

#else // HAVE_ARMV8_NATIVE

int main(int argc, char** argv){
  assert(false && "ARMv8 native support not enabled... this tool is not "
    "operational");
  return -1;
}

#endif // HAVE_ARMV8_NATIVE
