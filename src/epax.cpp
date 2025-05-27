/**
 * @file EPAX.cpp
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

#include "EPAX.hpp"
#include <stdlib.h>
#include <assert.h>
#include <iostream>
#include <fstream>

void error_out(char* prg, const char* msg){
    std::cerr << "error: " << msg << std::endl << std::endl;
    std::cerr << "usage: " << prg << " <path_to_executable> [<arg1> [<arg2>] "
      <<  "...]" << std::endl;
    exit(1);
}

int main(int argc, char** argv){

    const char* fname;
    
    if (argc != 2){
        error_out(argv[0], "exactly one argument (a path to an executable/"
          "library) is required");
    } else {
        fname = argv[1];
    }

    // create a BIN
    EPAX::BIN myBin = EPAX::BIN_create(fname);

    // print out static analysis of the BIN to a file
    std::string sfname(fname);
    sfname.append(".static");

    std::cout << "Printing static file to " << sfname << std::endl;

    std::filebuf fb;
    fb.open(sfname.c_str(), std::ios::out);
    std::ostream staticFile(&fb);

    staticFile << "# appname      = " << EPAX::BIN_getName(myBin) << std::endl;
    staticFile << "# appsize      = " << EPAX::BIN_fileSize(myBin) << std::endl;

    uint32_t bbcount = 0, insncount = 0;
    for (EPAX::FUNC f = EPAX::BIN_firstFunc(myBin); f != nullptr;
      f = EPAX::BIN_nextFunc(myBin, f)) {
        bbcount += EPAX::FUNC_countBbl(f);
        insncount += EPAX::FUNC_countInsn(f);
    }

    staticFile << "# blocks         = " << std::dec << bbcount << std::endl;
    staticFile << "# insns          = " << std::dec << insncount << std::endl;
    staticFile << "# <sequence> <vaddr> <funcname> <funcid> <bbid> <line> ";
    staticFile << std::endl;
    staticFile << "# +str <mnemonic> [<and> <ops>]" << std::endl;
    staticFile << "# +isa <groups> <bytes>" << std::endl;
    staticFile << "# +prd <pred_condition>" << std::endl;
    staticFile << "# +flw <list> <of> <known> <control> <targets>" << std::endl;
    staticFile << "# +lpi <loopcnt> <loopid> <ldepth> <loop_head_addr> ";
    staticFile << "<loop_tail_addr>" << std::endl;
    staticFile << "# +lpc <parent_loop_head> <parent_loop_tail>" << std::endl;
    staticFile << "# +cnt <branch_op> <fp_op> <load_op> <store_op>" <<std::endl;
    staticFile << "# +ipa <call_target_addr> <call_target_name>" << std::endl;
    staticFile << std::endl;

    uint32_t insnid = 0;
    uint32_t bblid = 0;
    uint32_t funcid = 0;
    uint32_t loopid = 0;
    for (EPAX::FUNC func = EPAX::BIN_firstFunc(myBin); func != nullptr;
      func = EPAX::BIN_nextFunc(myBin, func)) {
        if (!EPAX::FUNC_countBbl(func))
            continue;
        EPAX::CFG cfg = EPAX::FUNC_cfg(func);
        for (EPAX::BBL bbl = EPAX::FUNC_firstBbl(func); bbl != nullptr;
          bbl = EPAX::FUNC_nextBbl(func, bbl)) {
            if (!EPAX::BBL_countInsn(bbl))
                continue;
            for (EPAX::INSN insn = EPAX::BBL_firstInsn(bbl); insn != nullptr;
              insn = EPAX::BBL_nextInsn(bbl, insn)) {
                // <sequence> <vaddr> <funcname> <funcid> <bbid> <line>
                staticFile << std::dec << insnid
                           << "\t" << std::hex << "0x" << EPAX::INSN_addr(insn)
                           << "\t" << EPAX::FUNC_name(func)
                           << "\t" << std::dec << funcid
                           << "\t" << std::dec << bblid
                           << "\t" << EPAX::BIN_debugFileName(myBin,
                            EPAX::INSN_addr(insn)) << ":" <<
                            EPAX::BIN_debugLineNumber(myBin,
                            EPAX::INSN_addr(insn))
                           << std::endl;

                // +str <mnemonic> [<and> <ops>]
                staticFile << "\t" << "+str"
                           << "\t" << EPAX::INSN_string(insn)
                           << std::endl;

                std::vector<std::string> groups;
                EPAX::INSN_groupNames(insn, groups);
                // +isa <groups> <bytes>
                staticFile << "\t" << "+isa";
                if (groups.size() == 0)
                    staticFile << "\t" << "__unknown__";
                else {
                    staticFile << "\t";
                    for (uint32_t i = 0; i < groups.size(); i++) {
                        if (i > 0)
                            staticFile << ",";
                        staticFile << groups[i];
                    }
                }
                staticFile << "\t" << EPAX::INSN_size(insn) << std::endl;
                
                std::string condname = EPAX::INSN_condName(insn);
                // +prd <pred_condition>
                if (condname.compare("INVALID") != 0) {
                    staticFile << "\t" << "+prd"
                               << "\t" << condname
                               << std::endl;
                }

                std::vector<uint64_t> tlist;
                EPAX::INSN_targets(insn, tlist);
                // +flw <list> <of> <known> <control> <targets>
                if (tlist.size() > 0) {
                    staticFile << "\t" << "+flw";
                    for (auto it = tlist.begin(); it != tlist.end(); it++) {
                        uint64_t addr = *it;
                        if (addr == 0) continue;
                        staticFile << "\t" << "0x" << std::hex << *it;
                    }
                    staticFile << std::endl;
                }

                EPAX::CFG cfg = EPAX::FUNC_cfg(func);
                EPAX::LOOP loop= EPAX::CFG_findLoop(cfg, EPAX::INSN_addr(insn));
                if (loop) {
                    // +lpi <loopcnt> <loopid> <ldepth> <loop_head_addr>
                    //      <loop_tail_addr>
                    staticFile << "\t" << "+lpi"
                               << "\t" << std::dec << EPAX::CFG_countLoop(cfg)
                               << "\t" << std::dec << EPAX::LOOP_index(loop)
                               << "\t" << std::dec << EPAX::LOOP_depth(loop)
                               << "\t" << "0x" << std::hex <<
                                  EPAX::INSN_addr(EPAX::BBL_head(
                                  EPAX::LOOP_head(loop)))
                               << "\t" << "0x" << std::hex <<
                                  EPAX::INSN_addr(EPAX::BBL_tail(
                                  EPAX::LOOP_tail(loop)))
                               << std::endl;
                
                    EPAX::LOOP parent = EPAX::LOOP_parent(loop);
                    // +lpc <parent_loop_head> <parent_loop_tail>
                    if (parent) {
                        staticFile << "\t" << "+lpc"
                                   << "\t" << "0x" << std::hex <<
                                      EPAX::INSN_addr(EPAX::BBL_head(
                                      EPAX::LOOP_head(parent)))
                                   << "\t" << "0x" << std::hex <<
                                      EPAX::INSN_addr(EPAX::BBL_tail(
                                      EPAX::LOOP_tail(parent)))
                                   << std::endl;
                    }
                }

                // +cnt <branch_op> <fp_op> <load_op> <store_op>
                staticFile << "\t" << "+cnt"
                           << "\t" << std::dec << EPAX::INSN_isBranch(insn)
                           << "\t" << std::dec << EPAX::INSN_isResultFP(insn)
                           << "\t" << std::dec << EPAX::INSN_isLoad(insn)
                           << "\t" << std::dec << EPAX::INSN_isStore(insn)
                           << std::endl;

                uint64_t tgt = INSN_callTarget(insn);
                // +ipa <call_target_addr> <call_target_name>
                if (tgt) {
                    EPAX::FUNC ftgt = EPAX::BIN_findFuncAt(myBin, tgt);
                    staticFile << "\t" << "+ipa"
                               << "\t" << "0x" << std::hex << tgt
                               << "\t" << ( ftgt != nullptr ?
                                  EPAX::FUNC_name(ftgt) : "__unknown__")
                               << std::endl;
                } // if target
                insnid++;
            } // for each instruction
            bblid++;
        } // for each bb
        funcid++;
    } // for each function

    staticFile.flush();
    fb.close();

    // destroy the BIN
    EPAX::BIN_destroy(myBin);
}
