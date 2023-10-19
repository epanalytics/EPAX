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
#include "BaseClass.hpp"
#include "OutputFile.hpp"

namespace EPAX {

    OutputFile::OutputFile(std::string fileName)
        : NameBase(fileName)
    {
        // Currently assume that we are overwriting file
        handle.open(getName().c_str(), std::ios::out | std::ios::binary 
          | std::ios::trunc);

        EPAXAssert(handle.is_open(), getName() << " is not a valid file.");
    }

    OutputFile::~OutputFile() {
        makeExecutable();
        if (handle.is_open()) {
            handle.close();
        }
    }

    void OutputFile::putBool(uint64_t offset, bool data) {
        switch (sizeof(bool)) {
            case sizeof(int64_t):
                putInt64(offset, (int64_t)data);
                break;
            case sizeof(int32_t):
                putInt32(offset, (int32_t)data);
                break;
            case sizeof(rawbyte_t):
                putBytes(offset, 1, (rawbyte_t*)(&data));
                break;
            default:
                EPAXAssert(false, "Could not write bool\n");
        }
    }

    // Write to the output file
    // Note: Be careful with the size! ofstream.write will write as much as
    // possible from the buffer you give it, even if the buffer is smaller
    // than the given size. Since we are using pointers, there is no way
    // for us to double-check that the buffer being read from is big enough
    // to accommodate the requested size
    void OutputFile::putBytes(uint64_t offset, uint64_t size, rawbyte_t*
      buffer) {
        std::streampos pos(offset);
        if (handle.tellp() != pos) {
            handle.seekp(offset);
        }
        handle.write(buffer, size);
        EPAXAssert(!handle.fail(), "Cannot write byte range [" << std::dec 
          << offset << "," << (offset + size) << ") in " << getName() << ".");
    }

    void OutputFile::putInt32(uint64_t offset, int32_t data) {
        std::streampos pos(offset);
        if (handle.tellp() != pos) {
            handle.seekp(offset);
        }
        handle.write(static_cast<char*>(static_cast<void*>(&data)),
          sizeof(int32_t));
    }

    void OutputFile::putInt64(uint64_t offset, int64_t data) {
        std::streampos pos(offset);
        if (handle.tellp() != pos) {
            handle.seekp(offset);
        }
        handle.write(static_cast<char*>(static_cast<void*>(&data)),
          sizeof(int64_t));
    }

    void OutputFile::putZeros(uint64_t offset, uint64_t size) {
        rawbyte_t buffer[64];
        memset(buffer, 0, sizeof(rawbyte_t) * 64);
        uint64_t sizeDone = 0;
        for (sizeDone = 0; sizeDone + 64 < size; sizeDone += 64, offset += 64)
            putBytes(offset, 64, buffer);
        uint64_t remainder = size - sizeDone;
        if (remainder > 0)
            putBytes(offset, remainder, buffer);
    }

    // Set file permissions to executable
    void OutputFile::makeExecutable() {
        chmod(getName().c_str(), 0740);
    }

} // namespace EPAX
