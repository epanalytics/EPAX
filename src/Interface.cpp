/**
 * @file Interface.cpp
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

#include "EPAXCommonInternal.hpp"
#include "Interface.hpp"
#include "Interface.h"

#include "BaseClass.hpp"
#include "BasicBlock.hpp"
#include "Binary.hpp"
#include "ControlFlow.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"
#include "Instruction.hpp"
#include "CapstoneInstruction.hpp"
#include "InstrumentationCommand.hpp"
#include "InstrumentationPoint.hpp"
#include "Loop.hpp"

// EPA Libs
#include "InstrumentationCommon.hpp"
#include "DataManager.hpp"
#include "Metasim.hpp"

#include <iostream>
#include <fstream>

extern "C" {
#include "capstone.h"
};

namespace EPAX {

    BIN BIN_create(std::string fileName){
        return new Binary(fileName, BinaryFormat_undefined);
    }

    void BIN_setUpDynamicInstrumentation(BIN bin, FUNC initFunction, bool
      threaded) {
        EPAXVerifyType(BIN, bin);
        EPAXVerifyType(FUNC, initFunction);

        // Add tool_dynamic_init as a library function
        IFUNC dynFunction = BIN_declareLibraryFunction(bin,
          "tool_dynamic_init");
        // Declare variables that will be passed to tool_dynamic_init
        // Note: FinalizeInstrumentation will initialize these variables
        VAR dynCount = BIN_declareVariable(bin, "_internal_EPAX_dynamicCount",
          sizeof(uint64_t), 1);
        VAR dynStart = BIN_declareVariable(bin, "_internal_EPAX_dynamicArray",
          sizeof(DynamicInst**), 1);
        VAR threads = BIN_declareVariableWithInt(bin,
          "_internal_EPAX_dynamicThreads", sizeof(bool), threaded);
        // Make the call
        FUNC_assignArgumentWithVariableAddress(initFunction, 1, dynCount);
        FUNC_assignArgumentWithVariableAddress(initFunction, 2, dynStart);
        FUNC_assignArgumentWithVariableAddress(initFunction, 3, threads);
        FUNC_callLibraryFunction(initFunction, dynFunction);
        // Let the binary know that we should expect dynamic inst points
        bin->setUpForDynamicInstrumentation();
    }

    void BIN_setUpImageFinalizationInstrumentation(BIN bin, FUNC finiFunction,
      VAR imageID) {
        EPAXVerifyType(BIN, bin);
        EPAXVerifyType(FUNC, finiFunction);
        EPAXVerifyType(VAR, imageID);

        // Add tool_image_fini as a library function
        IFUNC imageFini = BIN_declareLibraryFunction(bin, "tool_image_fini");

        // Make the call
        FUNC_assignArgumentWithVariableAddress(finiFunction, 1, imageID);
        FUNC_callLibraryFunction(finiFunction, imageFini);
    }

    void BIN_setUpImageInitializationInstrumentation(BIN bin, FUNC initFunction,
      VAR args, VAR imageID, VAR threadData) {
        EPAXVerifyType(BIN, bin);
        EPAXVerifyType(FUNC, initFunction);
        EPAXVerifyType(VAR, args);
        EPAXVerifyType(VAR, imageID);
        EPAXVerifyType(VAR, threadData);

        // Add tool_image_init as a library function
        IFUNC imageInit = BIN_declareLibraryFunction(bin, "tool_image_init");

        // Get the image ID for dynamic instrumentation key
        uint64_t imageNum = BIN_getImageID(bin);

        // Make the call
        FUNC_assignArgumentWithVariableAddress(initFunction, 1, args, true,
          GENERATE_KEY(imageNum, PointType_inits));
        FUNC_assignArgumentWithVariableAddress(initFunction, 2, imageID, true,
          GENERATE_KEY(imageNum, PointType_inits));
        FUNC_assignArgumentWithVariableAddress(initFunction, 3, threadData,
          true, GENERATE_KEY(imageNum, PointType_inits));
        FUNC_callLibraryFunction(initFunction, imageInit, true,
          GENERATE_KEY(imageNum, PointType_inits));
    }

    void BIN_setSVERegisterLength(BIN bin, int sveLength){
        EPAXVerifyType(BIN, bin);
        bin->setSVERegisterLength(sveLength);
    }

    uint64_t BIN_getImageID(BIN bin) {
        EPAXVerifyType(BIN, bin);
        return bin->getUniqueID();
    }

    uint32_t BIN_getSVELength(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->getSVELength();
    }

    VAR BIN_declareAbsoluteStringVariable(BIN bin, std::string varName, 
      std::string s) {
        EPAXVerifyType(BIN, bin);
        VAR stringVar = bin->createInstrumentationStringVariable(varName,
          s.size() + 1); // Make room for \0
        std::vector<char> initString;
        // Create vector of bytes to initialize var
        for (std::string::iterator it = s.begin(); it != s.end(); it++) {
            char c = (*it);
            initString.push_back(c);
        }
        stringVar->setInitialBytes(initString);
        return stringVar;
    }

    VAR BIN_declareStringVariable(BIN bin, std::string varName, std::string s) {
        EPAXVerifyType(BIN, bin);
        VAR stringVar = bin->createInstrumentationStringVariable(varName,
          s.size() + 1); // Make room for \0
        std::vector<char> initString;
        // Create vector of bytes to initialize var
        for (std::string::iterator it = s.begin(); it != s.end(); it++) {
            char c = (*it);
            initString.push_back(c);
        }
        initString.push_back('\0');
        stringVar->setInitialBytes(initString);
        return stringVar;
    }

    IFUNC BIN_declareLibraryFunction(BIN bin, std::string funcName) {
        EPAXVerifyType(BIN, bin);
        return bin->addInstrumentationFunction(funcName);
    }

    VAR BIN_declareVariable(BIN bin, std::string varName, uint64_t eSize, 
      uint64_t num) {
        EPAXVerifyType(BIN, bin);
        return bin->createInstrumentationVariable(varName, eSize, num);
    }

    VAR BIN_declareVariableWithInt(BIN bin, std::string varName, uint64_t eSize,
      int64_t initialValue) {
        EPAXVerifyType(BIN, bin);
        return bin->createInstrumentationVariable(varName, eSize, 1,
          initialValue);
    }

    VAR BIN_declareImageIDVariable(BIN bin) {
        EPAXVerifyType(BIN, bin);
        uint64_t imageID = BIN_getImageID(bin);
        return BIN_declareVariableWithInt(bin, "_internal_EPAX_imageID",
          sizeof(uint64_t), imageID);
    }

    VAR BIN_declareThreadDataTableVariable(BIN bin) {
        EPAXVerifyType(BIN, bin);
        return BIN_declareVariable(bin, "_internal_EPAX_threadData",
          sizeof(ThreadData), ThreadHashMod + 1);
    }

    void BIN_setInstrumentedBinaryName(BIN bin, std::string fileName) {
        EPAXVerifyType(BIN, bin);
        bin->createInstrumentedBinary(fileName);
    }

    void BIN_finalizeInstrumentation(BIN bin) {
        EPAXVerifyType(BIN, bin);
        bin->finalizeInstrumentation();
    }

    std::string BIN_getName(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->getName();
    }

    FUNC BIN_getFunction(BIN bin, std::string funcName) {
        EPAXVerifyType(BIN, bin);
        for (FUNC f = BIN_firstFunc(bin); f != NULL; f = BIN_nextFunc(bin, f)) {
            if (FUNC_hasName(f, funcName)) {
                return f;
            }
        }        
        return NULL;
    }

    VAR BIN_getVariable(BIN bin, std::string varName) {
        EPAXVerifyType(BIN, bin);
        return bin->getVariable(varName);
    }

    bool BIN_hasFunction(BIN bin, std::string funcName) {
        EPAXVerifyType(BIN, bin);
        for (FUNC f = BIN_firstFunc(bin); f != NULL; f = BIN_nextFunc(bin, f)) {
            if (FUNC_hasName(f, funcName)) {
                return true;
            }
        }        
        return false;
    }

    void BIN_linkLibrary(BIN bin, std::string libName) {
        EPAXVerifyType(BIN, bin);
        bin->addInstrumentationLibrary(libName);
    }

    void BIN_destroy(BIN bin){
        EPAXVerifyType(BIN, bin);

        delete bin;
        bin = NULL;
    }

    // does not return
    void BIN_run(BIN bin, int argc, char* argv[]){
        EPAXVerifyType(BIN, bin);

        EPAXAssert(BIN_isExecutable(bin), "This function only operates on "
          "executable binaries");
          bin->runBasic(argc, argv);

        ShouldNotArrive;
    }

    FUNC BIN_firstFunc(BIN bin){
        EPAXVerifyType(BIN, bin);

        if (bin->countFunctions() == 0){
            return NULL;
        }
        return bin->getFirstFunction();
    }

    FUNC BIN_nextFunc(BIN bin, FUNC func){
        EPAXVerifyType(BIN, bin);
        EPAXVerifyType(FUNC, func);

        if (bin->isLastFunction(func)){
            return NULL;
        }
        return bin->getNextFunction(func);
    }

    bool BIN_isLastFunc(BIN bin, FUNC func){
        EPAXVerifyType(BIN, bin);
        EPAXVerifyType(FUNC, func);
        return bin->isLastFunction(func);
    }

    uint32_t BIN_countFunc(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->countFunctions();
    }

    bool BIN_isExecutable(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->isExecutable();
    }

    uint32_t BIN_fileSize(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->getFileSize();
    }

    void BIN_printStaticFile(BIN bin, std::string fname){
        EPAXVerifyType(BIN, bin);

        EPAXOut("Printing static file to " << fname);

        std::filebuf fb;
        fb.open(fname.c_str(), std::ios::out);

        std::ostream staticfile(&fb);

        staticfile << "# appname        = " << BIN_getName(bin) << ENDL;
        staticfile << "# appsize        = " << BIN_fileSize(bin) << ENDL;

        uint32_t bbcount = 0, insncount = 0;
        for (FUNC f = BIN_firstFunc(bin); IS_VALID_PTR(f); f = BIN_nextFunc(bin, f)){
            bbcount += FUNC_countBbl(f);
            insncount += FUNC_countInsn(f);
        }

        // TODO: several fields to be filled in here
        staticfile << "# blocks         = " << DEC(bbcount) << ENDL;
        //staticfile << "# memops         = " << DEC(memcount) << ENDL;
        //staticfile << "# memopbyte      = " << DEC(membyte) << ENDL;
        staticfile << "# fpops          = " << "???" << ENDL;
        staticfile << "# insns          = " << DEC(insncount) << ENDL;
        //staticfile << "# sha1sum        = " << sha1str << ENDL;
        staticfile << "# <sequence> <vaddr> <funcname> <funcid> <bbid> <line>" << ENDL;
        staticfile << "# +str <mnemonic> [<and> <ops>]" << ENDL;
        staticfile << "# +isa <groups> <bytes>" << ENDL;
        staticfile << "# +prd <pred_condition>" << ENDL;
        staticfile << "# +flw <list> <of> <known> <control> <targets>" << ENDL;
        staticfile << "# +lpi <loopcnt> <loopid> <ldepth> <loop_head_addr> <loop_tail_addr>" << ENDL;
        staticfile << "# +lpc <parent_loop_head> <parent_loop_tail>" << ENDL;
        staticfile << "# +cnt <branch_op> <fp_op> <load_op> <store_op>" << ENDL;
        staticfile << "# +srg <bits>x<elements>:<fp>:<int>" << ENDL;
        //staticfile << "# +mem <total_mem_op> <total_mem_bytes> <bytes/op>" << ENDL;
        //staticfile << "# +dud <dudist1>:<duint1>:<dufp1> <dudist2>:<ducnt2>:<dufp2>..." << ENDL;
        //staticfile << "# +dxi <count_def_use_cross> <count_call>" << ENDL;
        // staticfile << "# +blk " << ENDL; // TODO: block-specific flags (e.g, reachability)
        staticfile << "# +ipa <call_target_addr> <call_target_name>" << ENDL << ENDL;

        uint32_t insnid = 0;
        uint32_t bblid = 0;
        uint32_t funcid = 0;
        uint32_t loopid = 0;

        for (FUNC func = BIN_firstFunc(bin); IS_VALID_PTR(func); 
          func = BIN_nextFunc(bin, func)){

            if (!FUNC_countBbl(func)){
                continue;
            }
            CFG cfg = FUNC_cfg(func);

            for (BBL bbl = FUNC_firstBbl(func); IS_VALID_PTR(bbl); 
              bbl = FUNC_nextBbl(func, bbl)){
                if (!BBL_countInsn(bbl)){
                    continue;
                }
                for (INSN insn = BBL_firstInsn(bbl); IS_VALID_PTR(insn); 
                  insn = BBL_nextInsn(bbl, insn)){

                    staticfile << DEC(insnid)
                               << TAB << HEX(INSN_addr(insn))
                               << TAB << FUNC_name(func)
                               << TAB << DEC(funcid)
                               << TAB << DEC(bblid)
                               << TAB << BIN_debugFileName(bin, INSN_addr(insn)) 
                               << ":" << BIN_debugLineNumber(bin, INSN_addr(insn))
                               << ENDL;

                    staticfile << TAB << "+str"
                               << TAB << INSN_string(insn)
                               << ENDL;

                    std::vector<std::string> groups;
                    INSN_groupNames(insn, groups);
                    staticfile << TAB << "+isa";
                    if (groups.size() == 0){
                        staticfile << TAB << NAME_UNKNOWN;
                    } else {
                        staticfile << TAB;
                        for (uint32_t i = 0; i < groups.size(); i++){
                            if (i > 0){
                                staticfile << ",";
                            }
                            staticfile << groups[i];
                        }
                    }
                    staticfile << TAB << INSN_size(insn)
                               << ENDL;

                    std::string condname = INSN_condName(insn);
                    if (condname.compare("INVALID") != 0){
                        staticfile << TAB << "+prd"
                                   << TAB << condname
                                   << ENDL;
                    }

                    std::vector<uint64_t> tlist;
                    INSN_targets(insn, tlist);
                    if (tlist.size() > 0){
                        staticfile << TAB << "+flw";
                        for (std::vector<uint64_t>::const_iterator it = tlist.begin(); 
                          it != tlist.end(); it++){

                            uint64_t addr = *it;
                            if (INVALID_ADDRESS == addr) continue;
                            staticfile << TAB << HEX(*it);
                        }
                        staticfile << ENDL;
                    }

                    CFG cfg = FUNC_cfg(func);
                    LOOP loop = CFG_findLoop(cfg, INSN_addr(insn));
                    if (loop){
                        staticfile << TAB << "+lpi"
                            << TAB << DEC(CFG_countLoop(cfg))
                            << TAB << DEC(LOOP_index(loop))
                            << TAB << DEC(LOOP_depth(loop))
                            << TAB << HEX(INSN_addr(BBL_head(LOOP_head(loop))))
                            << TAB << HEX(INSN_addr(BBL_tail(LOOP_tail(loop))))
                            << ENDL;

                        LOOP parent = LOOP_parent(loop);
                        if (parent){
                            staticfile << TAB << "+lpc"
                              << TAB << HEX(INSN_addr(BBL_head(LOOP_head(parent))))
                              << TAB << HEX(INSN_addr(BBL_tail(LOOP_tail(parent))))
                              << ENDL;
                        }
                    }

                    staticfile << TAB << "+cnt"
                      << TAB << DEC(INSN_isBranch(insn))
                      << TAB << DEC(INSN_isFpOp(insn))
                      << TAB << DEC(INSN_isLoad(insn))
                      << TAB << DEC(INSN_isStore(insn))
                      << ENDL;

                    uint32_t bitsInReg = INSN_sourceRegisterSizeInBits(insn);
                    uint32_t bitsInElem = INSN_sourceDatatypeSizeInBits(insn);

                    if(bitsInReg != 0 && bitsInElem != 0 && !INSN_isSveOp(insn)) {
                        staticfile << TAB << "+srg";
                        uint32_t isFp = INSN_isFpOp(insn);
                        uint32_t elemInReg = bitsInReg / bitsInElem;
                        staticfile << TAB << elemInReg << "x" << bitsInElem 
                          << ":" << isFp << ":" << !isFp;
                        staticfile << ENDL;
                    }

                    //+sve
                    // TODO for another time
                    // make sure this is only printing when we want it to
                    uint32_t sveLength = BIN_getSVELength(bin);
                    uint32_t numOfElems = INSN_sourceNumberOfElements(insn);

                    if (bitsInReg != 0 && bitsInElem != 0 && numOfElems != 0
                      && INSN_isALUOp(insn) && INSN_isSveOp(insn)) {

                        staticfile << TAB << "+sve";
                        uint32_t isFp = INSN_isFpOp(insn);
                        staticfile << TAB << numOfElems << "x" << bitsInElem 
                          << ":" << isFp << ":" << !isFp;
                        staticfile << ENDL;
                    }

                    uint64_t tgt = INSN_callTarget(insn);
                    if (tgt){
                        FUNC ftgt = BIN_findFuncAt(bin, tgt);
                        staticfile << TAB << "+ipa"
                          << TAB << HEX(tgt) << TAB 
                          << (IS_VALID_PTR(ftgt)? FUNC_name(ftgt):NAME_UNKNOWN)
                          << ENDL;
                    }
                    insnid++;
                }
                bblid++;
            }
            funcid++;
        }

        staticfile.flush();
        fb.close();

        return;

        // TODO: move the meat of this function down into the Binary class?
        bin->printStaticFile(fname);
    }

    FUNC BIN_findFuncAt(BIN bin, uint64_t addr){
        EPAXVerifyType(BIN, bin);
        return bin->findFunctionAt(addr);
    }

    bool BIN_hasDebugLineInfo(BIN bin){
        EPAXVerifyType(BIN, bin);
        return bin->hasDebugLineInfo();
    }

    bool BIN_hasMPI(BIN bin){
        EPAXVerifyType(BIN, bin);
        for (FUNC f = BIN_firstFunc(bin); f != NULL; 
          f = BIN_nextFunc(bin, f)) {
            if (f->isName("mpi_init_")) {
                return true;
            }
            if (f->isName("MPI_Init")) {
                return true;
            }
            if (f->isName("MPI_Init_thread")) {
                return true;
            }
        }
        return false;
    }

    uint32_t BIN_debugLineNumber(BIN bin, uint64_t addr){
        EPAXVerifyType(BIN, bin);
        return bin->getDebugLineNumber(addr);
    }

    std::string BIN_debugFileName(BIN bin, uint64_t addr){
        EPAXVerifyType(BIN, bin);
        return bin->getDebugLineFile(addr);
    }

    void BIN_printReadableBin(BIN bin) {
        EPAXVerifyType(BIN, bin);
        FUNC func = BIN_firstFunc(bin); 
        bin->printFunctions(std::cout);
    //    bin->printSections(std::cout);
    }

    void BIN_printBinToFile(BIN bin) {
        EPAXVerifyType(BIN, bin);
        FUNC func = BIN_firstFunc(bin); 
        bin->printBinaryToFile();
    }

    bool BIN_sanityCheck(BIN bin) {
        EPAXVerifyType(BIN, bin);
        FUNC func = BIN_firstFunc(bin); 
        return bin->sanityCheck();
    }

    void BIN_printInstrumentationPoints(BIN bin) {
        EPAXVerifyType(BIN, bin);
        FUNC func = BIN_firstFunc(bin); 

        std::cout << "Program Entry:" << ENDL;
        std::cout << ENDL;
        bin->printProgramEntry(std::cout);
        std::cout << ENDL;

        std::cout << "Program Exit:" << ENDL;
        std::cout << ENDL;
        bin->printProgramExit(std::cout);
        std::cout << ENDL;

        std::cout << "Function entries" << ENDL;
        std::cout << ENDL;
        for (FUNC func = BIN_firstFunc(bin); IS_VALID_PTR(func); 
          func = BIN_nextFunc(bin, func)){
            if (!FUNC_countBbl(func)){
                continue;
            }
            func->printFunctionEntry(std::cout);
        }
        std::cout << ENDL;

        std::cout << "Function exits" << ENDL;
        std::cout << ENDL;
        for (FUNC func = BIN_firstFunc(bin); IS_VALID_PTR(func); 
          func = BIN_nextFunc(bin, func)){
            if (!FUNC_countBbl(func)){
                continue;
            }
            func->printFunctionExits(std::cout);
        }
        std::cout << ENDL;
    }

    FUNC FUNC_create(uint8_t* bytes, uint32_t size){
        ShouldNotArrive; // TODO        
        return INVALID_PTR;
    }

    void FUNC_destroy(FUNC func){
        EPAXVerifyType(FUNC, func);
        ShouldNotArrive; // TODO
    }

    uint64_t FUNC_index(FUNC func) {
        EPAXVerifyType(FUNC, func);
        return func->getIndex();
    }

    void FUNC_print(FUNC func){
        EPAXVerifyType(FUNC, func);
        func->print();
    }

    std::string FUNC_name(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->getName();
    }

    uint32_t FUNC_size(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->getMemorySize(); // TODO: count up real bytes used in instructions?
    }

    uint64_t FUNC_addr(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->getMemoryAddress();
    }

    std::string FUNC_secName(FUNC func){
        EPAXVerifyType(FUNC, func);
        ShouldNotArrive; // TODO
    }

    BIN FUNC_bin(FUNC func){
        EPAXVerifyType(FUNC, func);
        ShouldNotArrive; // TODO
    }

    uint32_t FUNC_countBbl(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->countBasicBlocks();
    }

    BBL FUNC_findBbl(FUNC func, uint64_t addr){
        EPAXVerifyType(FUNC, func);
        return func->findBasicBlock(addr);
    }

    BBL FUNC_firstBbl(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->getBasicBlock(0);
    }

    BBL FUNC_nextBbl(FUNC func, BBL bbl){
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(BBL, bbl);
        return func->getBasicBlock(bbl->getIndex() + 1);
    }

    std::string FUNC_getName(FUNC func){
        EPAXVerifyType(FUNC, func);
        return (func->getName());
    }

    bool FUNC_hasName(FUNC func, std::string funcName){
        EPAXVerifyType(FUNC, func);
        return (func->isName(funcName));
    }

    bool FUNC_isFiniFunc(FUNC func){
        EPAXVerifyType(FUNC, func);
        return (func->isName("_fini"));
    }

    bool FUNC_isInitFunc(FUNC func){
        EPAXVerifyType(FUNC, func);
        return (func->isName("_init"));
    }

    bool FUNC_isPrintfFunc(FUNC func){
        EPAXVerifyType(FUNC, func);
        if (func->isName("printf")) {
            return true;
        }
        if (func->isName("__printf_chk")) {
            return true;
        }
        if (func->isName("__printf_chk@@GLIBC_2.17")) {
            return true;
        }
        return false;
    }

    bool FUNC_isStartFunc(FUNC func){
        EPAXVerifyType(FUNC, func);
        return (func->isName("_start"));
    }

    bool FUNC_isLastBbl(FUNC func, BBL bbl){
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(BBL, bbl);
        return (func->countBasicBlocks() == bbl->getIndex() - 1);
    }

    uint32_t FUNC_countInsn(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->countInstructions();
    }

    INSN FUNC_findInsn(FUNC func, uint64_t addr){
        EPAXVerifyType(FUNC, func);
        return (INSN)func->findInstruction(addr);
    }

    INSN FUNC_firstInsn(FUNC func){
        EPAXVerifyType(FUNC, func);
        return (INSN)func->getInstruction(0);
    }

    INSN FUNC_nextInsn(FUNC func, INSN insn){
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(INSN, insn);

        BBL bbl = INSN_bbl(insn);
        EPAXVerifyType(BBL, bbl);

        INSN nexti = BBL_nextInsn(bbl, insn);
        if (IS_VALID_PTR(nexti)){
            return (INSN)nexti;
        }

        BBL nextb = FUNC_nextBbl(func, bbl);
        if (!IS_VALID_PTR(nextb)){
            return INVALID_PTR;
        }

        return BBL_firstInsn(nextb);
    }

    bool FUNC_isLastInsn(FUNC func, INSN insn){
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(INSN, insn);

        BBL bbl = INSN_bbl(insn);
        EPAXVerifyType(BBL, bbl);

        INSN nexti = BBL_nextInsn(bbl, insn);
        BBL nextb = FUNC_nextBbl(func, bbl);
        if (!IS_VALID_PTR(nexti) && !IS_VALID_PTR(nextb)){
            return true;
        }

        return false;
    }

    CFG FUNC_cfg(FUNC func){
        EPAXVerifyType(FUNC, func);
        return func->getControlFlow();
    }

    uint32_t FUNC_countTargets(FUNC func){
        EPAXVerifyType(FUNC, func);
        ShouldNotArrive; // TODO
    }

    uint32_t FUNC_targets(FUNC func, std::vector<FUNC>& funcList){
        EPAXVerifyType(FUNC, func);
        ShouldNotArrive; // TODO
    }

    void FUNC_assignArgumentWithVariableAddress(FUNC func, uint64_t arg,
      VAR v, bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg, false);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_assignArgumentWithVariableAddressReturn(FUNC func, uint64_t arg, 
      VAR v, bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg, false);
        ((InstrumentedFunction*)func)->instrumentReturnsWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_assignArgumentWithVariableValue(FUNC func, uint64_t arg, VAR v,
      bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_assignArgumentWithVariableValueReturn(FUNC func, uint64_t arg, 
      VAR v, bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg);
        ((InstrumentedFunction*)func)->instrumentReturnsWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_callLibraryFunction(FUNC func, IFUNC ifunc, bool dynamic, uint64_t
      dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(INSTFUNC, ifunc);
        CallFunctionSnippet snippet = CallFunctionSnippet(ifunc);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_callLibraryFunctionReturn(FUNC func, IFUNC ifunc, bool dynamic,
      uint64_t dynamicKey) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(INSTFUNC, ifunc);
        CallFunctionSnippet snippet = CallFunctionSnippet(ifunc);
        ((InstrumentedFunction*)func)->instrumentReturnsWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void FUNC_closeFile(FUNC func, VAR fd) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, fd);
        CloseFileSnippet snippet = CloseFileSnippet(fd);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    bool FUNC_entryIsInstrumentable(FUNC func, bool after) {
        EPAXVerifyType(FUNC, func);
        if (after) {
          return ((InstrumentedFunction*)func)->entryIsInstrumentable(
            InsnPosition_after); 
        }
        return ((InstrumentedFunction*)func)->entryIsInstrumentable(
          InsnPosition_before); 
    }

    bool FUNC_returnsAreInstrumentable(FUNC func, bool after) {
        EPAXVerifyType(FUNC, func);
        if (after) {
          return ((InstrumentedFunction*)func)->returnsAreInstrumentable(
            InsnPosition_after); 
        }
        return ((InstrumentedFunction*)func)->returnsAreInstrumentable(
          InsnPosition_before); 
    }

    void FUNC_getRankNumber(FUNC func, FUNC commRank, VAR worldVar, VAR var,
      VAR errVar) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(FUNC, commRank);
        EPAXVerifyType(VAR, worldVar);
        EPAXVerifyType(VAR, var);
        EPAXVerifyType(VAR, errVar);
        CallMPICommRankSnippet snippet = CallMPICommRankSnippet(commRank,
          worldVar, var, errVar);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_initializeVariableAtOffsetWithAddress(FUNC func, VAR var, 
      VAR ptr, int64_t offset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, var); // dest
        EPAXVerifyType(VAR, ptr); // src
        InitializeFieldWithVariablePtrSnippet snippet =
          InitializeFieldWithVariablePtrSnippet(var, offset, ptr);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_initializeVariableAtOffsetWithInt(FUNC func, VAR var, 
      int64_t initValue, int64_t offset, int64_t intSize) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, var);
        InitializeFieldWithIntSnippet snippet =
          InitializeFieldWithIntSnippet(var, offset, initValue, intSize);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_initializeVariableWithInt(FUNC func, VAR var, int64_t initValue,
      int64_t intSize) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, var);
        InitializeFieldWithIntSnippet snippet =
          InitializeFieldWithIntSnippet(var, 0, initValue, intSize);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
        
    }

    void FUNC_initializeFieldWithField(FUNC func,
      VAR dest, int64_t destOffset, VAR src, int64_t srcOffset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, dest);
        EPAXVerifyType(VAR, src);
        InitializeFieldWithFieldSnippet snippet =
          InitializeFieldWithFieldSnippet(dest, destOffset, src, srcOffset);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_initializeVariableWithFieldPtr(FUNC func, VAR dest,
      VAR src, int64_t srcOffset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, dest);
        EPAXVerifyType(VAR, src);
        InitializeVariableWithFieldPtrSnippet snippet =
          InitializeVariableWithFieldPtrSnippet(dest, src, srcOffset);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithCounter(FUNC func, VAR counterVar, int64_t 
      offset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, counterVar);
        CounterSnippet snippet = CounterSnippet(counterVar, offset, true, true);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithThreadSafeCounter(FUNC func, VAR threadDataVar,
      int64_t offset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, threadDataVar);
        ThreadSafeCounterSnippet snippet = ThreadSafeCounterSnippet(
          threadDataVar, offset);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithNop(FUNC func) {
        EPAXVerifyType(FUNC, func);
        NopSnippet snippet = NopSnippet();
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentExitsWithNop(FUNC func) {
        EPAXVerifyType(FUNC, func);
        NopSnippet snippet = NopSnippet();
        ((InstrumentedFunction*)func)->instrumentExitsWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithRet(FUNC func) {
        EPAXVerifyType(FUNC, func);
        RetSnippet snippet = RetSnippet();
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithStateSquash(FUNC func) {
        EPAXVerifyType(FUNC, func);
        StateSquasherSnippet snippet = StateSquasherSnippet();
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentExitsWithStateSquash(FUNC func) {
        EPAXVerifyType(FUNC, func);
        StateSquasherSnippet snippet = StateSquasherSnippet();
        ((InstrumentedFunction*)func)->instrumentExitsWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithTauPrintEntry(FUNC func, FUNC entryFunc, 
      VAR funcNameVar) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(FUNC, entryFunc);
        EPAXVerifyType(VAR, funcNameVar);
        ((InstrumentedFunction*)func)->instrumentEntryWithTauPrintEntry(
          entryFunc, funcNameVar);
    }

    void FUNC_instrumentReturnsWithTauPrintExit(FUNC func, FUNC exitFunc, 
      VAR funcNameVar) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(FUNC, exitFunc);
        EPAXVerifyType(VAR, funcNameVar);
        ((InstrumentedFunction*)func)->instrumentReturnsWithTauPrintExit(
          exitFunc, funcNameVar);
    }

    void FUNC_instrumentEntryWithAssemblyTimer(FUNC func, VAR timerVar, int64_t 
      offset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, timerVar);
        AssemblyTimerSnippet snippet = AssemblyTimerSnippet(timerVar, offset);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentReturnsWithAssemblyTimer(FUNC func, VAR timerVar,
      int64_t offset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, timerVar);
        AssemblyTimerSnippet snippet = AssemblyTimerSnippet(timerVar, offset);
        ((InstrumentedFunction*)func)->instrumentReturnsWithSnippet(&snippet);
    }

    void FUNC_instrumentEntryWithTimeDiff(FUNC func, VAR start, VAR end, 
      VAR diff, int64_t diffOffset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, start);
        EPAXVerifyType(VAR, end);
        EPAXVerifyType(VAR, diff);
        TimespecDifferenceSnippet snippet = TimespecDifferenceSnippet(start, 0,
          end, 0, diff, diffOffset);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_instrumentReturnsWithTimeDiff(FUNC func, VAR start, VAR end, 
      VAR diff, int64_t diffOffset) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, start);
        EPAXVerifyType(VAR, end);
        EPAXVerifyType(VAR, diff);
        TimespecDifferenceSnippet snippet = TimespecDifferenceSnippet(start, 0,
          end, 0, diff, diffOffset);
        ((InstrumentedFunction*)func)->instrumentReturnsWithSnippet(&snippet);
    }

    void FUNC_openFileTrunc(FUNC func, VAR fileName, VAR fd) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, fileName);
        EPAXVerifyType(VAR, fd);
        OpenFileSnippet snippet = OpenFileSnippet(fileName, fd);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_openFileTruncMPI(FUNC func, VAR fileName, VAR fd, VAR rankAddr, 
      uint64_t byteToOverwrite) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, fileName);
        EPAXVerifyType(VAR, fd);
        EPAXVerifyType(VAR, rankAddr);
        OpenFileForMPISnippet snippet = OpenFileForMPISnippet(fileName, fd,
          rankAddr, byteToOverwrite);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_printNonStringVariable(FUNC func, FUNC printFunc, VAR formatStr, 
      VAR var) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(FUNC, printFunc);
        EPAXVerifyType(VAR, formatStr);
        EPAXVerifyType(VAR, var);
        PrintVariableSnippet snippet = PrintVariableSnippet(var, formatStr,
          printFunc);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_printStringVariable(FUNC func, FUNC printFunc, VAR formatStr, 
      VAR var) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(FUNC, printFunc);
        EPAXVerifyType(VAR, formatStr);
        EPAXVerifyType(VAR, var);
        PrintVariableSnippet snippet = PrintVariableSnippet(var, formatStr,
          printFunc, true);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_storeMPIWorldAddress(FUNC func, VAR worldVar) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, worldVar);
        StoreMPICommWorldSnippet snippet = StoreMPICommWorldSnippet(worldVar);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    void FUNC_writeVarToFile(FUNC func, VAR fd, VAR var) {
        EPAXVerifyType(FUNC, func);
        EPAXVerifyType(VAR, fd);
        EPAXVerifyType(VAR, var);
        WriteVariableToFileSnippet snippet = WriteVariableToFileSnippet(fd,
          var);
        ((InstrumentedFunction*)func)->instrumentEntryWithSnippet(&snippet);
    }

    uint32_t CFG_countLoop(CFG cfg){
        EPAXVerifyType(CFG, cfg);
        return cfg->countLoops();
    }

    LOOP CFG_findLoop(CFG cfg, uint64_t addr){
        EPAXVerifyType(CFG, cfg);
        return cfg->findLoop(addr);
    }

    LOOP CFG_firstLoop(CFG cfg){
        EPAXVerifyType(CFG, cfg);
        return cfg->getLoop(0);
    }

    LOOP CFG_nextLoop(CFG cfg, LOOP loop){
        EPAXVerifyType(CFG, cfg);
        EPAXVerifyType(LOOP, loop);
        return cfg->getLoop(loop->getIndex() + 1);
    }

    bool CFG_isLastLoop(CFG cfg, LOOP loop){
        EPAXVerifyType(CFG, cfg);
        EPAXVerifyType(LOOP, loop);
        return (cfg->countLoops() == loop->getIndex() - 1);
    }

    CFG LOOP_cfg(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->getControlFlow();
    }

    FUNC LOOP_func(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        ControlFlow* cfg = loop->getControlFlow();
        if (IS_VALID_PTR(cfg)){
            return cfg->getFunction();
        }
        return INVALID_PTR;
    }

    uint32_t LOOP_size(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->getSize();
    }

    uint32_t LOOP_countBbl(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->countBasicBlocks();
    }

    BBL LOOP_findBbl(LOOP loop, uint64_t addr){
        EPAXVerifyType(LOOP, loop);
        return loop->findBasicBlock(addr);
    }

    BBL LOOP_firstBbl(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return LOOP_head(loop);
    }

    BBL LOOP_nextBbl(LOOP loop, BBL bbl){
        EPAXVerifyType(LOOP, loop);
        EPAXVerifyType(BBL, bbl);
        return loop->getNextBasicBlock(bbl->getIndex());
    }

    bool LOOP_isLastBbl(LOOP loop, BBL bbl){
        EPAXVerifyType(LOOP, loop);
        EPAXVerifyType(BBL, bbl);
        return loop->isLastBasicBlock(bbl->getIndex());
    }

    uint32_t LOOP_countInsn(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->countInstructions();
    }

    INSN LOOP_findInsn(LOOP loop, uint64_t addr){
        EPAXVerifyType(LOOP, loop);
        return (INSN)loop->findInstruction(addr);
    }

    INSN LOOP_firstInsn(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        BasicBlock* bbl = loop->getBasicBlock(0);
        if (IS_VALID_PTR(bbl)){
            return (INSN)bbl->getInstruction(0);
        }
        return INVALID_PTR;
    }

    INSN LOOP_nextInsn(LOOP loop, INSN insn){
        EPAXVerifyType(LOOP, loop);
        BasicBlock* bbl = ((DetailedInstruction*)insn)->getBasicBlock();
        if (IS_VALID_PTR(bbl)){
            DetailedInstruction* tail = bbl->tail();
            if (IS_VALID_PTR(tail) && tail->getIndex() == insn->getIndex()){
                bbl = loop->getNextBasicBlock(bbl->getIndex());
                if (IS_VALID_PTR(bbl)){
                    return (INSN)bbl->head();
                } else {
                    return INVALID_PTR;
                }
            } else {
                return (INSN)bbl->getInstruction(insn->getIndex() + 1);
            }
        }
        return INVALID_PTR;
    }

    bool LOOP_isLastInsn(LOOP loop, INSN insn){
        EPAXVerifyType(LOOP, loop);
        BasicBlock* bbl = ((DetailedInstruction*)insn)->getBasicBlock();
        if (IS_VALID_PTR(bbl)){
            DetailedInstruction* tail = bbl->tail();
            if (loop->isLastBasicBlock(bbl->getIndex()) && tail->getIndex() == insn->getIndex()){
                return true;
            }
        }
        return false;
    }

    BBL LOOP_head(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->head();
    }

    BBL LOOP_tail(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->tail();
    }

    uint32_t LOOP_countExits(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        ShouldNotArrive; // TODO
    }

    uint32_t LOOP_exits(LOOP loop, std::vector<EPAX::INSN>& insnList){
        EPAXVerifyType(LOOP, loop);
        ShouldNotArrive; // TODO
    }

    bool LOOP_isInnerLoop(LOOP loop1, LOOP loop2){
        EPAXVerifyType(LOOP, loop2);
        ShouldNotArrive; // TODO
    }

    LOOP LOOP_parent(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        CFG cfg = LOOP_cfg(loop);
        return cfg->getParentOf(loop);
    }

    uint32_t LOOP_index(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->getIndex();
    }

    uint32_t LOOP_depth(LOOP loop){
        EPAXVerifyType(LOOP, loop);
        return loop->getDepth();
    }

    void BBL_assignArgumentWithVariableAddress(BBL bbl, uint64_t arg,
      VAR v, bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg, false);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void BBL_assignArgumentWithVariableValue(BBL bbl, uint64_t arg, VAR v,
      bool dynamic, uint64_t dynamicKey) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(v,
          arg);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    void BBL_callLibraryFunction(BBL bbl, IFUNC ifunc, bool dynamic, uint64_t
      dynamicKey) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(INSTFUNC, ifunc);
        CallFunctionSnippet snippet = CallFunctionSnippet(ifunc);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet,
          dynamic, dynamicKey);
    }

    bool BBL_entryIsInstrumentable(BBL bbl, bool after) {
        EPAXVerifyType(BBL, bbl);
        if (after) {
          return ((InstrumentedBasicBlock*)bbl)->entryIsInstrumentable(
            InsnPosition_after);
        }
        return ((InstrumentedBasicBlock*)bbl)->entryIsInstrumentable(
          InsnPosition_before);
    }

    bool BBL_exitIsInstrumentable(BBL bbl, bool after) {
        EPAXVerifyType(BBL, bbl);
        if (after) {
          return ((InstrumentedBasicBlock*)bbl)->entryIsInstrumentable(
            InsnPosition_after);
        }
        return ((InstrumentedBasicBlock*)bbl)->entryIsInstrumentable(
          InsnPosition_before);
    }

    void BBL_instrumentEntryWithCounter(BBL bbl, VAR counterVar,
      int64_t offset) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, counterVar);
        CounterSnippet snippet = CounterSnippet(counterVar, offset, true, true);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet);
    }

    void BBL_instrumentEntryWithThreadSafeCounter(BBL bbl, VAR threadDataVar,
      int64_t offset) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, threadDataVar);
        ThreadSafeCounterSnippet snippet = ThreadSafeCounterSnippet(
          threadDataVar, offset);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet);
    }

    void BBL_instrumentEntryWithCounterDecrement(BBL bbl, VAR counterVar,
      int64_t offset) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, counterVar);
        SubIntFromVarSnippet snippet = SubIntFromVarSnippet(counterVar, offset,
          1);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet);
    }

    void BBL_instrumentEntryWithThreadSafeCounterDecrement(BBL bbl, VAR
      threadDataVar, int64_t offset) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, threadDataVar);
        ThreadSafeSubIntFromVarSnippet snippet = ThreadSafeSubIntFromVarSnippet(
          threadDataVar, offset, 1);
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet);
    }

    void BBL_instrumentExitWithCounter(BBL bbl, VAR counterVar, int64_t offset){
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, counterVar);
        CounterSnippet snippet = CounterSnippet(counterVar, offset, true, true);
        ((InstrumentedBasicBlock*)bbl)->instrumentExitWithSnippet(&snippet);
    }

    void BBL_instrumentExitWithThreadSafeCounter(BBL bbl, VAR threadDataVar,
      int64_t offset) {
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(VAR, threadDataVar);
        ThreadSafeCounterSnippet snippet = ThreadSafeCounterSnippet(
          threadDataVar, offset);
        ((InstrumentedBasicBlock*)bbl)->instrumentExitWithSnippet(&snippet);
    }

    void BBL_instrumentEntryWithDeadRegSquash(BBL bbl) {
        EPAXVerifyType(BBL, bbl);
        DeadRegSquasherSnippet snippet = DeadRegSquasherSnippet();
        ((InstrumentedBasicBlock*)bbl)->instrumentEntryWithSnippet(&snippet);
    }

    bool BBL_isHead(BBL bbl, INSN insn){
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(INSN, insn);

        INSN head = BBL_head(bbl);
        BBL obbl = INSN_bbl(insn);
        if (!IS_VALID_PTR(obbl)){
            return false;
        }
        if (BBL_addr(bbl) != BBL_addr(obbl)){
            return false;
        }
        if (INSN_addr(head) != INSN_addr(insn)){
            return false;
        }
        return true;
    }

    bool BBL_isTail(BBL bbl, INSN insn){
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(INSN, insn);

        INSN tail = BBL_tail(bbl);
        BBL obbl = INSN_bbl(insn);
        if (!IS_VALID_PTR(obbl)){
            return false;
        }
        if (BBL_addr(bbl) != BBL_addr(obbl)){
            return false;
        }
        if (INSN_addr(tail) != INSN_addr(insn)){
            return false;
        }
        return true;
    }

    INSN BBL_head(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return (INSN)bbl->head();
    }

    INSN BBL_tail(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return (INSN)bbl->tail();
    }

    FUNC BBL_func(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->getFunction();
    }

    LOOP BBL_loop(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->getLoop();
    }

    uint32_t BBL_size(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->getMemorySize();
    }

    uint64_t BBL_addr(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->getMemoryAddress();
    }

    uint32_t BBL_countInsn(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->countInstructions();
    }

    INSN BBL_findInsn(BBL bbl, uint64_t addr){
        EPAXVerifyType(BBL, bbl);
        return (INSN)bbl->findInstruction(addr);
    }

    INSN BBL_firstInsn(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return (INSN)bbl->getInstruction(0);
    }

    uint32_t BBL_index(BBL bbl) {
        EPAXVerifyType(BBL, bbl);
        return bbl->getIndex();
    }

    INSN BBL_nextInsn(BBL bbl, INSN insn){
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(INSN, insn);
        return (INSN)bbl->getInstruction(insn->getIndex() + 1);
    }

    bool BBL_isLastInsn(BBL bbl, INSN insn){
        EPAXVerifyType(BBL, bbl);
        EPAXVerifyType(INSN, insn);
        return (bbl->countInstructions() == insn->getIndex() - 1);
    }    

    uint32_t BBL_countTargets(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->countTargets();
    }

    uint32_t BBL_countMemops(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->countMemops();
    }

    uint32_t BBL_targets(BBL bbl, std::vector<EPAX::BBL>& bblList){
        EPAXVerifyType(BBL, bbl);
        uint32_t c = bbl->countTargets();
        for (uint32_t i = 0; i < c; i++){
            bblList.push_back(bbl->getTarget(i));
        }
        return c;
    }

    bool BBL_hasFallthroughTarget(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->isFallThrough();
    }

    BBL BBL_fallthroughTarget(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        DetailedInstruction* tailInsn = (DetailedInstruction*)BBL_tail(bbl);
        if (!tailInsn->hasFallthrough())
            return INVALID_PTR;
        uint64_t fallthroughTargetAddr = tailInsn->fallthroughTarget();
        std::vector<BBL> bblsTargets;
        if (BBL_targets(bbl, bblsTargets) <= 0)
            return INVALID_PTR;
        for (auto itr = bblsTargets.begin(); itr != bblsTargets.end(); itr++) {
            BBL targetBBL = (*itr);
            INSN targetInsn = BBL_head(targetBBL);
            if (INSN_addr(targetInsn) == fallthroughTargetAddr)
                return targetBBL;
        } // for each of bbls targets
        // If never found a BBL with matching target, then return invalid
        return INVALID_PTR;
    }

    uint32_t BBL_countJumpTargets(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        ShouldNotArrive; // TODO        
    }

    uint32_t BBL_jumpTargets(BBL bbl, std::vector<EPAX::BBL>& bblList){
        EPAXVerifyType(BBL, bbl);
        ShouldNotArrive; // TODO
    }

    uint32_t BBL_countSources(BBL bbl){
        EPAXVerifyType(BBL, bbl);
        return bbl->countSources();
    }

    uint32_t BBL_sources(BBL bbl, std::vector<EPAX::BBL>& bblList){
        EPAXVerifyType(BBL, bbl);
        uint32_t c = bbl->countTargets();
        for (uint32_t i = 0; i < c; i++){
            bblList.push_back(bbl->getSource(i));
        }
        return c;
    }
/*
    void INSN_assembleDisassemble(INSN insn) {
        EPAXVerifyType(INSN, insn);
        std::string disassembly = INSN_string(insn);
        uint64_t insnAddr = INSN_addr(insn);
        std::vector<uint8_t> insnBytes;
        if (insn->isConditionalBranch() ||
            insn->generatesPCRelativeOffset()) {
            insn->getBytes(insnBytes); 
        } else {
            Instruction::assembleFromString(insnBytes, disassembly, insnAddr);
        }
        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t byteNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin(); 
          it != insnBytes.end(); it++) {
            uint8_t byte = (uint8_t)(*it);
            buf[byteNum] = byte;
            byteNum++;
        }
        insn->replaceInstruction(buf, insnBytes.size());
        delete buf;
    }
*/
    void INSN_assembleDisassemble(INSN insn) {
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        std::string disassembly = INSN_string(insn);
        uint64_t insnAddr = INSN_addr(insn);
        std::vector<uint8_t> insnBytes;
        if (dInsn->generatesPCRelativeOffset()) {
            disassembly = dInsn->stringForAssembly(insnAddr);
            //EPAXOut << "ALLYSONC (" << HEX(insnAddr) << "): "
            //  << disassembly << ENDL;
        }
        InstructionBase::assembleFromString(insnBytes, disassembly, insnAddr);
        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t byteNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin(); 
          it != insnBytes.end(); it++) {
            uint8_t byte = (uint8_t)(*it);
            buf[byteNum] = byte;
            byteNum++;
        }
        insn->replaceInstruction(buf, insnBytes.size());
        delete buf;
    }

    uint32_t INSN_targets(INSN insn, std::vector<uint64_t>& tlist){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        uint32_t s = tlist.size();
        dInsn->getControlTargets(tlist);
        return tlist.size() - s;
    }

    BBL INSN_bbl(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getBasicBlock();
    }

    FUNC INSN_func(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        BasicBlock* bbl = dInsn->getBasicBlock();
        if (IS_VALID_PTR(bbl)){
            return bbl->getFunction();
        }
        return INVALID_PTR;
    }

    // TODO: return a list of loops? inner loop?
    LOOP INSN_loop(INSN insn){
        EPAXVerifyType(INSN, insn);
        ShouldNotArrive; // TODO
    }

    uint64_t INSN_addr(INSN insn){
        EPAXVerifyType(INSN, insn);
        return insn->getMemoryAddress();
    }

    std::string INSN_string(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->stringRep();
    }

    uint64_t INSN_branchTarget(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;

        if (dInsn->isBranch()){
            uint64_t tgt = dInsn->getBranchTarget();
            if (INVALID_ADDRESS == tgt){
                return 0;
            }
            return tgt;
        }
        return 0;
    }

    uint64_t INSN_callTarget(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;

        if (dInsn->isCall()){
            uint64_t tgt = dInsn->getBranchTarget();
            if (INVALID_ADDRESS == tgt){
                return 0;
            }
            return tgt;
        }
        return 0;
    }

    bool INSN_isAlias(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isAlias();
    }

    bool INSN_isPredicated(INSN insn) {
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isPredicated();
    }

    // ALU ops
    bool INSN_isSveOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isSveOp();
    }

    bool INSN_isALUOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isALUOp();
    }

    bool INSN_isFpOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isFpOp();
    }

    bool INSN_isIntOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        return !(INSN_isFpOp(insn) || INSN_isPolyOp(insn));
    }

    bool INSN_isPolyOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isPolyOp();
    }

    bool INSN_isAddSubOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isAddSubOp();
    }

    bool INSN_isComparisonOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isComparisonOp();
    }

    bool INSN_isDivideOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isDivideOp();
    }

    bool INSN_isLogicOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isLogicOp();
    }

    bool INSN_isMinMaxOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isMinMaxOp();
    }

    bool INSN_isMultiplyOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isMultiplyOp();
    }

    bool INSN_isOtherALUOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isOtherALUOp();
    }

    bool INSN_isPermutationOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isPermutationOp();
    }

    bool INSN_isReductionOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isReductionOp();
    }

    bool INSN_isSqrtOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isSqrtOp();
    }

    // Helper
    bool INSN_isHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isHelperOp();
    }

    bool INSN_isAddrGenHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isAddrGenHelperOp();
    }

    bool INSN_isBitLogicHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isBitLogicHelperOp();
    }

    bool INSN_isConversionHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isConversionHelperOp();
    }

    bool INSN_isMoveHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isMoveHelperOp();
    }

    bool INSN_isOtherHelperOp(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isOtherHelperOp();
    }

    // Branches
    bool INSN_isBranch(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isBranch();
    }

    bool INSN_isConditionalBranch(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isConditionalBranch();
    }

    bool INSN_isUnconditionalBranch(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isUnconditionalBranch();
    }

    bool INSN_isFunctionCall(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isFunctionCall();
    }

    bool INSN_isReturn(INSN insn) {
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isReturn();
    }

    
    // Memops
    bool INSN_isAtomicMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isReturn();
    }


    bool INSN_isHintingMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isHintingMemop();
    }

    bool INSN_isMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isMemop();
    }

    bool INSN_isLoad(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isLoad();
    }

    bool INSN_isStore(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isStore();
    }

    bool INSN_isPrefetch(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isPrefetch();
    }

    bool INSN_isSingleMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isSingleMemop();
    }

    bool INSN_isPairMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isPairMemop();
    }

    bool INSN_isMultipleMemop(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->isMultipleMemop();
    }

    uint32_t INSN_size(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getMemorySize();        
    }

    std::string INSN_condName(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return std::string(dInsn->getConditionName());
    }

    bool INSN_fallsThrough(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->hasFallthrough();
    }

    uint32_t INSN_destinationRegisterSizeInBits(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getDestinationRegisterSizeInBits();
    }

    uint32_t INSN_destinationDatatypeSizeInBits(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getDestinationDatatypeSizeInBits();
    }

    uint32_t INSN_sourceRegisterSizeInBits(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getSourceRegisterSizeInBits();
    }

    uint32_t INSN_sourceDatatypeSizeInBits(INSN insn){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getSourceDatatypeSizeInBits();
    }

    uint32_t INSN_sourceNumberOfElements(INSN insn) {
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getSourceNumberOfElements();
    }

    uint32_t INSN_groupNames(INSN insn, std::vector<std::string>& groups){
        EPAXVerifyType(INSN, insn);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        return dInsn->getGroupNames(groups);
    }

    uint32_t INSN_groupCount(INSN insn){
        EPAXVerifyType(INSN, insn);
        std::vector<std::string> groups;
        uint32_t count = INSN_groupNames(insn, groups);
        return count;
    }

    uint32_t INSN_getWriteSize(INSN insn) {
        EPAXVerifyType(INSN, insn);
        // TODO verify insn is a memop?
        uint32_t count = (uint32_t) ((CapstoneInstruction*)insn)->getWriteSize();
        return count;
    }

    void INSN_instrumentWithCheckBufferForFlush(INSN insn, VAR threadDataVar,
      uint64_t numMemops, IFUNC flush, VAR imageID, uint64_t bbID,
      uint64_t dynamicKey) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, threadDataVar);
        EPAXVerifyType(INSTFUNC, flush);
        EPAXVerifyType(VAR, imageID);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        CheckBufferForFlushSnippet checkSnippet = CheckBufferForFlushSnippet(
          threadDataVar, numMemops, flush, imageID, bbID);
        dInsn->instrumentWithSnippet(&checkSnippet, true, dynamicKey);
    }

    void INSN_instrumentWithFillBufferEntry(INSN insn, VAR threadDataVar,
      int64_t memopIndex, bool isLoad, uint64_t imageID, uint64_t memseq,
      uint64_t vectorLength, uint64_t dynamicKey) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, threadDataVar);
        FillBufferEntrySnippet fillSnippet = FillBufferEntrySnippet(
          threadDataVar, memopIndex);
        fillSnippet.setPrefetch(0);    // Does not handle SWPrefetch atm
        fillSnippet.setIsLoad((uint8_t)isLoad);
        fillSnippet.setImageID(imageID);
        fillSnippet.setMemseq(memseq);
        fillSnippet.setVectorLength(vectorLength);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&fillSnippet, true, dynamicKey);
    }

    void INSN_assignArgumentWithVariableAddress(INSN insn, uint64_t arg, 
      VAR v) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, v);
        AssignFunctionArgumentSnippet snippet = AssignFunctionArgumentSnippet(
          v, arg, false);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_callLibraryFunction(INSN insn, IFUNC ifunc) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(INSTFUNC, ifunc);
        CallFunctionSnippet snippet = CallFunctionSnippet(ifunc);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_initializeFieldWithVariablePtr(INSN insn, VAR var, 
      VAR ptr, int64_t offset = 0) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, var);
        EPAXVerifyType(VAR, ptr);
        InitializeFieldWithVariablePtrSnippet snippet =
          InitializeFieldWithVariablePtrSnippet(var, offset, ptr);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_initializeFieldWithField(INSN insn, VAR dest,
      int64_t destOffset, VAR src, int64_t srcOffset) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, dest);
        EPAXVerifyType(VAR, src);
        InitializeFieldWithFieldSnippet snippet =
          InitializeFieldWithFieldSnippet(dest, destOffset, src, srcOffset);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_initializeFieldWithInt(INSN insn, VAR var, int64_t val,
      int64_t offset = 0) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, var);
        InitializeFieldWithIntSnippet snippet =
          InitializeFieldWithIntSnippet(var, offset, val, 0);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_initializeVariableWithVariableOffsetPtr(INSN insn, VAR dest, VAR
      src, VAR srcOffset, uint64_t elemSize) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, dest);
        EPAXVerifyType(VAR, srcOffset);
        InitializeVariableWithVariableOffsetPtrSnippet snippet = 
          InitializeVariableWithVariableOffsetPtrSnippet(dest, src, 
          srcOffset, elemSize);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&snippet);
    }

    void INSN_addIntToVar(INSN insn, VAR var, int64_t offset, uint32_t val) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, var);
        AddIntToVarSnippet avtiSnippet = AddIntToVarSnippet(var, offset, 
          val, true, false);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&avtiSnippet);
    } 

    void INSN_initializePtrFieldWithInt(INSN insn, VAR destPtr, 
      int64_t destOffset, int64_t srcVal, int64_t intSize) {
        EPAXVerifyType(INSN, insn);
        EPAXVerifyType(VAR, destPtr);
        StoreValAtPtrFieldSnippet svapfSnippet = StoreValAtPtrFieldSnippet(
          destPtr, destOffset, srcVal, intSize);
        DetailedInstruction* dInsn = (DetailedInstruction*)insn;
        dInsn->instrumentWithSnippet(&svapfSnippet);
    }

    void VAR_initializeAtOffsetWithAddress(VAR var, VAR ptr, int64_t offset) {
        EPAXVerifyType(VAR, var);
        EPAXVerifyType(VAR, ptr);
        var->initializeWithPointer(offset, ptr);
    }

    void VAR_initializeAtOffsetWithInt(VAR var, int64_t initValue, int64_t
      offset, int64_t intSize) {
        EPAXVerifyType(VAR, var);
        EPAXAssert(intSize <= sizeof(int64_t), "Cannot (currently) initialize "
          "variable " << var->getName() << " because the intSize, " << std::dec
          << intSize << ", is bigger than the max, " << sizeof(int64_t));
        if (intSize > 0)
            var->initialize(offset, initValue, intSize);
        else
            var->initialize(offset, initValue);
    }

    void VAR_initializeWithInt(VAR var, int64_t initValue, int64_t intSize) {
        VAR_initializeAtOffsetWithInt(var, initValue, 0, intSize);
    }

} // namespace EPAX

/* these C implementations are just a thin layer around the C++ implementations */
extern "C" {

    EPAX_bin EPAX_bin_create(const char* fileName){
        std::string s(fileName);
        return (EPAX_bin)EPAX::BIN_create(s);
    }

    void EPAX_bin_setSVERegisterLength(EPAX_bin bin, int sveLength){
        EPAX::BIN_setSVERegisterLength((EPAX::BIN)bin, sveLength);
    }

    uint32_t EPAX_bin_getSVELength(EPAX_bin bin){
        return EPAX::BIN_getSVELength((EPAX::BIN)bin);
    }

    const char* EPAX_bin_getName(EPAX_bin bin){
        std::string s(EPAX::BIN_getName((EPAX::BIN)bin));
        return s.c_str();
    }

    void EPAX_bin_destroy(EPAX_bin bin){
        EPAX::BIN_destroy((EPAX::BIN)bin);
    }

    void EPAX_bin_run(EPAX_bin bin, int argc, char** argv){
        EPAX::BIN_run((EPAX::BIN)bin, argc, argv);
    }

    EPAX_func EPAX_bin_firstFunc(EPAX_bin bin){
        return (EPAX_func)EPAX::BIN_firstFunc((EPAX::BIN)bin);
    }

    EPAX_func EPAX_bin_nextFunc(EPAX_bin bin, EPAX_func func){
        return (EPAX_func)EPAX::BIN_nextFunc((EPAX::BIN)bin, (EPAX::FUNC)func);
    }

    uint32_t EPAX_bin_isLastFunc(EPAX_bin bin, EPAX_func func){
        return (uint32_t)EPAX::BIN_isLastFunc((EPAX::BIN)bin, (EPAX::FUNC)func);
    }

    uint32_t EPAX_bin_countFunc(EPAX_bin bin){
        return EPAX::BIN_countFunc((EPAX::BIN)bin);
    }

    uint32_t EPAX_bin_isExecutable(EPAX_bin bin){
        return (uint32_t)EPAX::BIN_isExecutable((EPAX::BIN)bin);
    }

    uint32_t EPAX_bin_fileSize(EPAX_bin bin){
        return EPAX::BIN_fileSize((EPAX::BIN)bin);
    }

    void EPAX_bin_printStaticFile(EPAX_bin bin, const char* fname){
        std::string s(fname);
        EPAX::BIN_printStaticFile((EPAX::BIN)bin, s);
    }

    EPAX_func EPAX_bin_fundFunc(EPAX_bin bin, uint64_t addr){
        return (EPAX_func)EPAX::BIN_findFuncAt((EPAX::BIN)bin, addr);
    }

    EPAX_func EPAX_func_create(uint8_t* bytes, uint32_t size){
        return (EPAX_func)EPAX::FUNC_create(bytes, size);
    }

    void EPAX_func_destroy(EPAX_func func){
        EPAX::FUNC_destroy((EPAX::FUNC)func);
    }

    void EPAX_func_print(EPAX_func func){
        EPAX::FUNC_print((EPAX::FUNC)func);
    }

    const char* EPAX_func_name(EPAX_func func){
        std::string s = EPAX::FUNC_name((EPAX::FUNC)func);
        return s.c_str();
    }

    uint32_t EPAX_func_size(EPAX_func func){
        return EPAX::FUNC_size((EPAX::FUNC)func);
    }

    uint64_t EPAX_func_addr(EPAX_func func){
        return EPAX::FUNC_addr((EPAX::FUNC)func);
    }

    const char* EPAX_func_secName(EPAX_func func){
        std::string s = EPAX::FUNC_secName((EPAX::FUNC)func);
        return s.c_str();
    }

    EPAX_bin EPAX_func_bin(EPAX_func func){
        return (EPAX_bin)EPAX::FUNC_bin((EPAX::FUNC)func);
    }

    uint32_t EPAX_func_countBbl(EPAX_func func){
        return EPAX::FUNC_countBbl((EPAX::FUNC)func);
    }

    EPAX_bbl EPAX_func_findBbl(EPAX_func func, uint64_t addr){
        return (EPAX_bbl)EPAX::FUNC_findBbl((EPAX::FUNC)func, addr);
    }

    EPAX_bbl EPAX_func_firstBbl(EPAX_func func){
        return (EPAX_bbl)EPAX::FUNC_firstBbl((EPAX::FUNC)func);
    }

    EPAX_bbl EPAX_func_nextBbl(EPAX_func func, EPAX_bbl bbl){
        return (EPAX_bbl)EPAX::FUNC_nextBbl((EPAX::FUNC)func, (EPAX::BBL)bbl);
    }

    uint32_t EPAX_func_isLastBbl(EPAX_func func, EPAX_bbl bbl){
        return (uint32_t)EPAX::FUNC_isLastBbl((EPAX::FUNC)func, (EPAX::BBL)bbl);
    }

    uint32_t EPAX_func_countInsn(EPAX_func func){
        return EPAX::FUNC_countInsn((EPAX::FUNC)func);
    }

    EPAX_insn EPAX_func_findInsn(EPAX_func func, uint64_t addr){
        return (EPAX_insn)EPAX::FUNC_findInsn((EPAX::FUNC)func, addr);
    }

    EPAX_insn EPAX_func_firstInsn(EPAX_func func){
        return (EPAX_insn)EPAX::FUNC_firstInsn((EPAX::FUNC)func);
    }

    EPAX_insn EPAX_func_nextInsn(EPAX_func func, EPAX_insn insn){
        return (EPAX_insn)EPAX::FUNC_nextInsn((EPAX::FUNC)func, (EPAX::INSN)insn);
    }

    uint32_t EPAX_func_isLastInsn(EPAX_func func, EPAX_insn insn){
        return (uint32_t)EPAX::FUNC_isLastInsn((EPAX::FUNC)func, (EPAX::INSN)insn);
    }

    EPAX_cfg EPAX_func_cfg(EPAX_func func){
        return (EPAX_cfg)EPAX::FUNC_cfg((EPAX::FUNC)func);
    }

    uint32_t EPAX_func_countTargets(EPAX_func func){
        return EPAX::FUNC_countTargets((EPAX::FUNC)func);
    }

    uint32_t EPAX_func_targets(EPAX_func func, EPAX_func* funcList){
        EPAXAssert(IS_VALID_PTR(funcList), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<EPAX::FUNC> fv;
        uint32_t res = EPAX::FUNC_targets((EPAX::FUNC)func, fv);

        uint32_t cur = 0;
        for (std::vector<EPAX::FUNC>::const_iterator it = fv.begin(); it != fv.end(); it++, cur++){
            funcList[cur] = (*it);
        }
        return res;
    }

    uint32_t EPAX_cfg_countLoop(EPAX_cfg cfg){
        return EPAX::CFG_countLoop((EPAX::CFG)cfg);
    }

    EPAX_loop EPAX_cfg_findLoop(EPAX_cfg cfg, uint64_t addr){
        return (EPAX_loop)EPAX::CFG_findLoop((EPAX::CFG)cfg, addr);
    }

    EPAX_loop EPAX_cfg_firstLoop(EPAX_cfg cfg){
        return (EPAX_loop)EPAX::CFG_firstLoop((EPAX::CFG)cfg);
    }

    EPAX_loop EPAX_cfg_nextLoop(EPAX_cfg cfg, EPAX_loop loop){
        return (EPAX_loop)EPAX::CFG_nextLoop((EPAX::CFG)cfg, (EPAX::LOOP)loop);
    }

    uint32_t EPAX_cfg_isLastLoop(EPAX_cfg cfg, EPAX_loop loop){
        return (uint32_t)EPAX::CFG_isLastLoop((EPAX::CFG)cfg, (EPAX::LOOP)loop);
    }

    EPAX_cfg EPAX_loop_cfg(EPAX_loop loop){
        return (EPAX_cfg)EPAX::LOOP_cfg((EPAX::LOOP)loop);
    }

    EPAX_func EPAX_loop_func(EPAX_loop loop){
        return (EPAX_func)EPAX::LOOP_func((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_size(EPAX_loop loop){
        return EPAX::LOOP_size((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_countBbl(EPAX_loop loop){
        return EPAX::LOOP_countBbl((EPAX::LOOP)loop);
    }

    EPAX_bbl EPAX_loop_findBbl(EPAX_loop loop, uint64_t addr){
        return (EPAX_bbl)EPAX::LOOP_findBbl((EPAX::LOOP)loop, addr);
    }

    EPAX_bbl EPAX_loop_firstBbl(EPAX_loop loop){
        return (EPAX_bbl)EPAX::LOOP_firstBbl((EPAX::LOOP)loop);
    }

    EPAX_bbl EPAX_loop_nextBbl(EPAX_loop loop, EPAX_bbl bbl){
        return (EPAX_bbl)EPAX::LOOP_nextBbl((EPAX::LOOP)loop, (EPAX::BBL)bbl);
    }

    uint32_t EPAX_loop_isLastBbl(EPAX_loop loop, EPAX_bbl bbl){
        return (uint32_t)EPAX::LOOP_isLastBbl((EPAX::LOOP)loop, (EPAX::BBL)bbl);
    }

    uint32_t EPAX_loop_countInsn(EPAX_loop loop){
        return EPAX::LOOP_countInsn((EPAX::LOOP)loop);
    }

    EPAX_insn EPAX_loop_findInsn(EPAX_loop loop, uint64_t addr){
        return (EPAX_insn)EPAX::LOOP_findInsn((EPAX::LOOP)loop, addr);
    }

    EPAX_insn EPAX_loop_firstInsn(EPAX_loop loop){
        return (EPAX_insn)EPAX::LOOP_firstInsn((EPAX::LOOP)loop);
    }

    EPAX_insn EPAX_loop_nextInsn(EPAX_loop loop, EPAX_insn insn){
        return (EPAX_insn)EPAX::LOOP_nextInsn((EPAX::LOOP)loop, (EPAX::INSN)insn);
    }

    uint32_t EPAX_loop_isLastInsn(EPAX_loop loop, EPAX_insn insn){
        return (uint32_t)EPAX::LOOP_isLastInsn((EPAX::LOOP)loop, (EPAX::INSN)insn);
    }

    EPAX_bbl EPAX_loop_head(EPAX_loop loop){
        return (EPAX_bbl)EPAX::LOOP_head((EPAX::LOOP)loop);
    }

    EPAX_bbl EPAX_loop_tail(EPAX_loop loop){
        return (EPAX_bbl)EPAX::LOOP_tail((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_countExits(EPAX_loop loop){
        return EPAX::LOOP_countExits((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_exits(EPAX_loop loop, EPAX_insn* insnList){
        EPAXAssert(IS_VALID_PTR(insnList), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<EPAX::INSN> iv;
        uint32_t res = EPAX::LOOP_exits((EPAX::LOOP)loop, iv);

        uint32_t cur = 0;
        for (std::vector<EPAX::INSN>::const_iterator it = iv.begin(); it != iv.end(); it++, cur++){
            insnList[cur] = (*it);
        }
        return res;
    }

    uint32_t EPAX_loop_isInnerLoop(EPAX_loop loop1, EPAX_loop loop2){
        return (uint32_t)EPAX::LOOP_isInnerLoop((EPAX::LOOP)loop1, (EPAX::LOOP)loop2);
    }

    EPAX_loop EPAX_loop_parent(EPAX_loop loop){
        return (EPAX_loop)EPAX::LOOP_parent((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_index(EPAX_loop loop){
        return EPAX::LOOP_index((EPAX::LOOP)loop);
    }

    uint32_t EPAX_loop_depth(EPAX_loop loop){
        return EPAX::LOOP_depth((EPAX::LOOP)loop);
    }

    uint32_t EPAX_bbl_isHead(EPAX_bbl bbl, EPAX_insn insn){
        return (uint32_t)EPAX::BBL_isHead((EPAX::BBL)bbl, (EPAX::INSN)insn);
    }

    uint32_t EPAX_bbl_isTail(EPAX_bbl bbl, EPAX_insn insn){
        return (uint32_t)EPAX::BBL_isTail((EPAX::BBL)bbl, (EPAX::INSN)insn);
    }

    EPAX_insn EPAX_bbl_head(EPAX_bbl bbl){
        return (EPAX_insn)EPAX::BBL_head((EPAX::BBL)bbl);
    }

    EPAX_insn EPAX_bbl_tail(EPAX_bbl bbl){
        return (EPAX_insn)EPAX::BBL_tail((EPAX::BBL)bbl);
    }

    EPAX_func EPAX_bbl_func(EPAX_bbl bbl){
        return (EPAX_func)EPAX::BBL_func((EPAX::BBL)bbl);
    }

    EPAX_loop EPAX_bbl_loop(EPAX_bbl bbl){
        return (EPAX_loop)EPAX::BBL_loop((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_size(EPAX_bbl bbl){
        return EPAX::BBL_size((EPAX::BBL)bbl);
    }

    uint64_t EPAX_bbl_addr(EPAX_bbl bbl){
        return EPAX::BBL_addr((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_countInsn(EPAX_bbl bbl){
        return EPAX::BBL_countInsn((EPAX::BBL)bbl);
    }

    EPAX_insn EPAX_bbl_findInsn(EPAX_bbl bbl, uint64_t addr){
        return (EPAX_insn)EPAX::BBL_findInsn((EPAX::BBL)bbl, addr);
    }

    EPAX_insn EPAX_bbl_firstInsn(EPAX_bbl bbl){
        return (EPAX_insn)EPAX::BBL_firstInsn((EPAX::BBL)bbl);
    }

    EPAX_insn EPAX_bbl_nextInsn(EPAX_bbl bbl, EPAX_insn insn){
        return (EPAX_insn)EPAX::BBL_nextInsn((EPAX::BBL)bbl, (EPAX::INSN)insn);
    }

    uint32_t EPAX_bbl_isLastInsn(EPAX_bbl bbl, EPAX_insn insn){
        return (uint32_t)EPAX::BBL_isLastInsn((EPAX::BBL)bbl, (EPAX::INSN)insn);
    }

    uint32_t EPAX_bbl_countTargets(EPAX_bbl bbl){
        return EPAX::BBL_countTargets((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_targets(EPAX_bbl bbl, EPAX_bbl* bblList){
        EPAXAssert(IS_VALID_PTR(bblList), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<EPAX::BBL> bv;
        uint32_t res = EPAX::BBL_targets((EPAX::BBL)bbl, bv);

        uint32_t cur = 0;
        for (std::vector<EPAX::BBL>::const_iterator it = bv.begin(); it != bv.end(); it++, cur++){
            bblList[cur] = (*it);
        }
        return res;
    }

    uint32_t EPAX_bbl_hasFallthroughTarget(EPAX_bbl bbl){
        return (uint32_t)EPAX::BBL_hasFallthroughTarget((EPAX::BBL)bbl);
    }

    EPAX_bbl EPAX_bbl_fallthroughTarget(EPAX_bbl bbl){
        return (EPAX_bbl)EPAX::BBL_fallthroughTarget((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_countJumpTargets(EPAX_bbl bbl){
        return EPAX::BBL_countJumpTargets((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_jumpTargets(EPAX_bbl bbl, EPAX_bbl* bblList){
        EPAXAssert(IS_VALID_PTR(bblList), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<EPAX::BBL> bv;
        uint32_t res = EPAX::BBL_jumpTargets((EPAX::BBL)bbl, bv);

        uint32_t cur = 0;
        for (std::vector<EPAX::BBL>::const_iterator it = bv.begin(); it != bv.end(); it++, cur++){
            bblList[cur] = (*it);
        }
        return res;
    }

    uint32_t EPAX_bbl_countSources(EPAX_bbl bbl){
        return EPAX::BBL_countSources((EPAX::BBL)bbl);
    }

    uint32_t EPAX_bbl_sources(EPAX_bbl bbl, EPAX_bbl* bblList){
        EPAXAssert(IS_VALID_PTR(bblList), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<EPAX::BBL> bv;
        uint32_t res = EPAX::BBL_sources((EPAX::BBL)bbl, bv);

        uint32_t cur = 0;
        for (std::vector<EPAX::BBL>::const_iterator it = bv.begin(); it != bv.end(); it++, cur++){
            bblList[cur] = (*it);
        }
        return res;
    }

    uint32_t EPAX_insn_targets(EPAX_insn insn, uint64_t* tlist){
        EPAXAssert(IS_VALID_PTR(tlist), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<uint64_t> tv;
        uint32_t res = EPAX::INSN_targets((EPAX::INSN)insn, tv);

        uint32_t cur = 0;
        for (std::vector<uint64_t>::const_iterator it = tv.begin(); it != tv.end(); it++, cur++){
            tlist[cur] = (*it);
        }
        return res;
    }

    EPAX_bbl EPAX_insn_bbl(EPAX_insn insn){
        return (EPAX_bbl)EPAX::INSN_bbl((EPAX::INSN)insn);
    }

    EPAX_func EPAX_insn_func(EPAX_insn insn){
        return (EPAX_func)EPAX::INSN_func((EPAX::INSN)insn);
    }

    EPAX_loop EPAX_insn_loop(EPAX_insn insn){
        return (EPAX_loop)EPAX::INSN_loop((EPAX::INSN)insn);
    }

    uint64_t EPAX_insn_addr(EPAX_insn insn){
        return EPAX::INSN_addr((EPAX::INSN)insn);
    }

    const char* EPAX_insn_string(EPAX_insn insn){
        std::string s = EPAX::INSN_string((EPAX::INSN)insn);
        return s.c_str();
    }

    uint64_t EPAX_insn_callTarget(EPAX_insn insn){
        return EPAX::INSN_callTarget((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_isBranch(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_isBranch((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_isFpop(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_isFpOp((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_isMemop(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_isMemop((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_isLoad(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_isLoad((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_isStore(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_isStore((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_size(EPAX_insn insn){
        return EPAX::INSN_size((EPAX::INSN)insn);
    }

    const char* EPAX_insn_condName(EPAX_insn insn){
        std::string s(EPAX::INSN_condName((EPAX::INSN)insn));
        return s.c_str();
    }

    uint32_t EPAX_insn_fallsThrough(EPAX_insn insn){
        return (uint32_t)EPAX::INSN_fallsThrough((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_sourceRegisterSizeInBits(EPAX_insn insn){
        return EPAX::INSN_sourceRegisterSizeInBits((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_sourceDatatypeSizeInBits(EPAX_insn insn){
        return EPAX::INSN_sourceDatatypeSizeInBits((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_sourceNumberOfElements(EPAX_insn insn) {
        return EPAX::INSN_sourceNumberOfElements((EPAX::INSN)insn);
    }

    uint32_t EPAX_insn_groupNames(EPAX_insn insn, char** groups){
        EPAXAssert(IS_VALID_PTR(groups), "NULL pointer cannot be passed for "
          "output parameter");
        std::vector<std::string> grps;
        EPAX::INSN_groupNames((EPAX::INSN)insn, grps);

        for (uint32_t i = 0; i < grps.size(); i++){
            char* name = (char*)(grps[i].c_str());
            groups[i] = name;
        }
        return grps.size();
    }

    uint32_t EPAX_insn_groupCount(EPAX_insn insn){
        std::vector<std::string> grps;
        EPAX::INSN_groupNames((EPAX::INSN)insn, grps);

        return grps.size();
    }

    void EPAX_var_initializeAtOffsetWithInt(EPAX_var var, int64_t initValue,
      int64_t offset, int64_t intSize) {
        EPAX::VAR_initializeAtOffsetWithInt((EPAX::VAR)var, initValue, offset,
          intSize);
    }

    void EPAX_var_initializeWithInt(EPAX_var var, int64_t initValue, int64_t
      intSize) {
        EPAX::VAR_initializeWithInt((EPAX::VAR)var, initValue, intSize);
    }
}

