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

    // setting the size of the buffer to 5 megabytes; this could be tuned.
    const size_t BUFFER_SIZE = 1024*1024*5; 
    OutputFile::OutputFile(std::string fileName)
        : NameBase(fileName), currentOffset(0)
    {
        // Currently assume that we are overwriting file
        handle.open(getName().c_str(), std::ios::out | std::ios::binary 
          | std::ios::trunc);

        EPAXAssert(handle.is_open(), getName() << " is not a valid file.");
        // reserve the buffer
        buffer.reserve(BUFFER_SIZE);
    }

    OutputFile::~OutputFile() {
        // flush the buffer
        flushBufferToFile();
        makeExecutable();
        // checking if the file is open before closing
        if (handle.is_open()) {
            handle.close();
        }
    }

    // function to flush the buffer to the file
    void OutputFile::flushBufferToFile() {
        if (!buffer.empty()) {
            handle.write(buffer.data(), buffer.size());
            EPAXAssert(!handle.fail(), "Cannot write buffered data to " << getName());
            buffer.clear();
        }
    }

    void OutputFile::writeBytes(uint64_t offset, rawbyte_t* data, uint64_t size) {
        // check if a buffer flush is required before writing the bytes to the buffer
        //    1. check if the new offset is different from the current position
        //    2. or the buffer can hold the new data
        if (offset != currentOffset || buffer.size() + size > BUFFER_SIZE) {
            flushBufferToFile();
            handle.seekp(offset);
            EPAXAssert(!handle.fail(), "Cannot seek to position " << offset << " in " << getName());
            currentOffset = offset;
        }
        // add the data to the buffer
        buffer.insert(buffer.end(), data, data + size);
        currentOffset += size;
        
        // just another check; might not be necessary.
        if (buffer.size() >= BUFFER_SIZE) {
            flushBufferToFile();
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

    void OutputFile::putBytes(uint64_t offset, uint64_t size, rawbyte_t* data) {
        writeBytes(offset, data, size);
    }

    void OutputFile::putInt32(uint64_t offset, int32_t data) {
        writeBytes(offset, static_cast<char*>(static_cast<void*>(&data)), sizeof(int32_t));
    }

    void OutputFile::putInt64(uint64_t offset, int64_t data) {
        writeBytes(offset, static_cast<char*>(static_cast<void*>(&data)), sizeof(int64_t));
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
