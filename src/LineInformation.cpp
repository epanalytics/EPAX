/**
 * @file LineInformation.cpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2015, EP Analytics, Inc.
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
#include "BaseClass.hpp"

#include "LineInformation.hpp"

#include <sstream>

namespace EPAX {

    bool file_exists_test(const std::string& name){
        std::ifstream f(name.c_str());
        if (f.good()) {
            f.close();
            return true;
        } else {
            f.close();
            return false;
        }
    }

    LineInformation::LineInformation(BaseBinary* b){
#if HAVE_LINEINFO == 1
        char* cmd = new char[MAX_STRING_SIZE];
        char* tmplt = new char[MAX_STRING_SIZE];

        std::string pyscript(EPAX_LINEINFO_SCRIPT);
        std::string elftools(EPAX_PYELFTOOLS);
        sprintf(tmplt, EPAX_TMP_TEMPLATE);
        int filedes = mkstemp(tmplt);
	unlink(tmplt);

        sprintf(cmd, "%s %s %s %s %s", EPAX_PYTHON_BIN, pyscript.c_str(), elftools.c_str(), b->getName().c_str(), tmplt);

        if (file_exists_test(pyscript)){
  	    int status = system(cmd);

            std::ifstream infile(tmplt);
            std::string line;
            while (std::getline(infile, line)){
                std::istringstream iss(line);
                std::string lfile;
                long lineno, addrlow, addrhigh;
                // TODO: handle this error in a more reasonable way
                if (!(iss >> lfile >> lineno >> addrlow >> addrhigh)) { break; }

                LineData* ld = new LineData(lfile, lineno, addrlow, addrhigh);
                // Check that we aren't overwriting something?
                // TODO: We are overwriting Line Data here. Not sure which
                // is the right one.
                if (IS_VALID_PTR(linedata[addrlow])) {
                    delete linedata[addrlow];
                }
                linedata[addrlow] = ld;
            }
        }

        std::remove(tmplt);

        delete[] cmd;
        delete[] tmplt;
#endif // HAVE_LINEINFO
    }

    LineInformation::~LineInformation(){
        for (std::map<uint64_t, LineData*>::const_iterator it = 
          linedata.begin(); it != linedata.end(); it++) {
            LineData *ld = it->second;
            if (IS_VALID_PTR(ld)) {
                delete ld;
            }
        }
    }

    LineData* LineInformation::findLineData(uint64_t addr){
        std::map<uint64_t, LineData*>::const_iterator lb = linedata.lower_bound(addr);
        if (lb != linedata.end()){
            LineData* next = lb->second;
            if (IS_VALID_PTR(next)){
                if (next->coversAddress(addr)){
                    return next;
                }
            }

            if (lb != linedata.begin()){
                lb--;
                LineData* prev = lb->second;
                if (IS_VALID_PTR(prev)){
                    if (prev->coversAddress(addr)){
                        return prev;
                    }
                }
            }
        }

        return INVALID_PTR;
    }

    bool LineInformation::hasInformation(){
        return (linedata.size() > 0);
    }

    uint32_t LineInformation::getLineNumber(uint64_t addr){
        LineData* ld = findLineData(addr);
        if (IS_VALID_PTR(ld)){
            return ld->lineno;
        }
        return 0;
    }

    std::string LineInformation::getLineFile(uint64_t addr){
        LineData* ld = findLineData(addr);
        if (IS_VALID_PTR(ld)){
            return *(ld->filename);
        }
        return NAME_UNKNOWN;
    }

} // namespace EPAX
