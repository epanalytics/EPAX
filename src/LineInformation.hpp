/**
 * @file LineInformation.hpp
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


#ifndef __EPAX_LineInformation_hpp__
#define __EPAX_LineInformation_hpp__

#include "BaseClass.hpp"

namespace EPAX {

    struct LineData {
        LineData(std::string s, uint32_t n, uint64_t l, uint64_t h)
            : filename(INVALID_PTR), lineno(n), lowaddr(l), highaddr(h)
        {
            filename = new std::string(s);
        }
        ~LineData(){
            if (IS_VALID_PTR(filename)){
                delete filename;
            }
        }
        void print(){
            EPAXOut << "LineData " << (*filename) << ":" << DEC(lineno) << " " << HEX(lowaddr) << " " << HEX(highaddr) << ENDL;
        }
        bool coversAddress(uint64_t addr){
            return (lowaddr <= addr && addr <= highaddr);
        }
        std::string* filename;
        uint32_t lineno;
        uint64_t lowaddr;
        uint64_t highaddr;
    };

    class LineInformation {
    private:
        std::map<uint64_t, LineData*> linedata;
        LineData* findLineData(uint64_t addr);

    public:
        LineInformation(BaseBinary* b);
        virtual ~LineInformation() {}

        bool hasInformation();
        uint32_t getLineNumber(uint64_t addr);
        std::string getLineFile(uint64_t addr);
    }; // class LineInformation

} // namespace EPAX

#endif // __EPAX_LineInformation_hpp__
