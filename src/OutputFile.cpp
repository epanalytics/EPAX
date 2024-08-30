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

    // Flush the buffer to the file
    void OutputFile::flushBufferToFile() {
        if (!buffer.empty()) {
            handle.write(buffer.data(), buffer.size());
            EPAXAssert(!handle.fail(),
              "Cannot write buffered data to " << getName());
            buffer.clear();
        }
    }

    // Setting the size of the buffer to 5 megabytes; this could be tuned.
    const size_t OutputFile::BUFFER_SIZE = 1024*1024*5; 
    OutputFile::OutputFile(std::string fileName)
        : NameBase(fileName), currentOffset(0)
    {
        // reserve the buffer
        buffer.reserve(BUFFER_SIZE);

        // Currently assume that we are overwriting file
        handle.open(getName().c_str(), std::ios::out | std::ios::binary 
          | std::ios::trunc);

        EPAXAssert(handle.is_open(), getName() << " is not a valid file.");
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

    // Set file permissions to executable
    void OutputFile::makeExecutable() {
        chmod(getName().c_str(), 0740);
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

    // Write to the OutputFile.
    // We are using buffered file writing so:
    //   1. Check if the given data is to be written directly after the previous
    //      invocation of putBytes. If not, then we need to flush the buffer
    //      and restart the buffer. Check this by comparing the given offset to
    //      currentOffset
    //   2. Check that there is room for the given data in our buffer. If not,
    //      then we need to flush the buffer first
    // Add the given data to the buffer, then update currentOffset
    void OutputFile::putBytes(uint64_t offset, uint64_t size, rawbyte_t* data) {
        // Check if a buffer flush is required (see above)
        // Note: If the given offset is not 0 and this is the first invocation
        //   of putButes (so currentOffset would be 0), then this if will
        //   succeed even though there is nothing in the buffer.
        //   flushBufferToFile currently double-checks that there is something
        //   to flush before writing so this is okay
        if (offset != currentOffset || buffer.size() + size > BUFFER_SIZE) {
            flushBufferToFile();
            handle.seekp(offset);
            EPAXAssert(!handle.fail(),
              "Cannot seek to position " << offset << " in " << getName());
            currentOffset = offset;
        }

        // Add the data to the buffer
        buffer.insert(buffer.end(), data, data + size);
        currentOffset += size;
        //// just another check; might not be necessary.
        //if (buffer.size() >= BUFFER_SIZE) {
        //    flushBufferToFile();
        //}
    }

    void OutputFile::putInt32(uint64_t offset, int32_t data) {
        putBytes(offset, sizeof(int32_t), 
          static_cast<char*>(static_cast<void*>(&data)));
    }

    void OutputFile::putInt64(uint64_t offset, int64_t data) {
        putBytes(offset, sizeof(int64_t), 
          static_cast<char*>(static_cast<void*>(&data)));
    }

    // Write the given number of zeros to the file
    // Note: In practice, the given size can be very large and can explode
    //   memory usage. Rather than attempt to hold all that memory at once,
    //   we use a temporary buffer (not the same as our OutputFile buffer!)
    //   to write a smaller number of 0s at a time
    void OutputFile::putZeros(uint64_t offset, uint64_t size) {
        rawbyte_t tmp_buffer[64];
        memset(tmp_buffer, 0, sizeof(rawbyte_t) * 64);
        uint64_t sizeDone = 0;
        for (sizeDone = 0; sizeDone + 64 < size; sizeDone += 64, offset += 64)
            putBytes(offset, 64, tmp_buffer);
        uint64_t remainder = size - sizeDone;
        if (remainder > 0)
            putBytes(offset, remainder, tmp_buffer);
    }

} // namespace EPAX
