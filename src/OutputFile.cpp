/**
 * @file OutputFile.cpp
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
#include "OutputFile.hpp"

namespace EPAX {

    OutputFile::OutputFile(std::string n)
        : NameBase(n)
    {
        // Currently assume that we are overwriting file
        // TODO: Warn that a file is being overwritten if it already exists
        handle.open(getName().c_str(), std::ios::out | std::ios::binary 
          | std::ios::trunc);

        EPAXAssert(handle.is_open(), getName() << " is not a valid file.");
    }

    OutputFile::~OutputFile(){
        makeExecutable();
        if (handle.is_open()){
            handle.close();
        }
    }

    void OutputFile::putBytes(uint64_t offset, uint64_t size, rawbyte_t* buffer)    {
        std::streampos pos(offset);
        if (handle.tellp() != pos){
            handle.seekp(offset);
        }
        handle.write(buffer, size);
        EPAXAssert(!handle.fail(), "Cannot write byte range [" << std::dec 
          << offset << "," << (offset + size) << ") in " << getName() << ".");
    }

    void OutputFile::putBytes(uint64_t offset, uint64_t size, uint64_t* uint) {
        EPAXAssert(size == sizeof(uint64_t), "putBytes with uint64_t* should "
          "have size of uint64_t");

        uint64_t numBytes = size/sizeof(rawbyte_t);
        rawbyte_t* bytes = (rawbyte_t*)malloc(sizeof(rawbyte_t) * numBytes);
        memcpy(bytes, uint, size);
        putBytes(offset, size, bytes);
        free(bytes);
    }

    void OutputFile::makeExecutable()
    {
      chmod(getName().c_str(),0750);
    }

} // namespace EPAX
