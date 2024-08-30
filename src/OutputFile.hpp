/**
 * @file OutputFile.hpp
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

#ifndef __EPAX_OutputFile_hpp__
#define __EPAX_OutputFile_hpp__

namespace EPAX {
    /**
     *  Represents a file for buffered file writing
     */
    class OutputFile : public NameBase {
    private:
        /**
         * Buffer of bytes to write to the file
         */
        std::vector<rawbyte_t> buffer;

        /**
         * Size of the buffer (capacity)
         */
        static const size_t BUFFER_SIZE;

        /**
         * The next offset in the file to be written to
         * Used for keeping track of non-sequential writes that cannot
         * (currently) be handled by our buffer
         */
        uint64_t currentOffset;

        /**
         * The output file handle
         */
        std::ofstream handle;

        /**
        * \brief Flush the buffer to the `OutputFile`
        *
        * Write any buffered data to the output file and clear the buffer
        *
        */ 
        void flushBufferToFile();

    public:
        /**
         * \brief Create an `OutputFile` for writing
         *
         * Opens file `fileName` for writing and initializes the buffer
         *
         * \param fileName  The name of the file
         */
        OutputFile(std::string fileName);
        virtual ~OutputFile();

        /**
         * \brief Makes the `OutputFile` an executable
         *
         * Sets the permissions for the `OutputFile` to executable for the user
         */
        void makeExecutable();

        /**
         * \brief Write a bool to the `OutputFile`
         *
         * Write a given boolean starting at offset `offset`
         *
         * \param offset  Where to start writing in the output file
         * \param data  The boolean to write
         */
        void putBool(uint64_t offset, bool data);

        /**
         * \brief Write to the `OutputFile`
         *
         * Write `size` bytes to the output file starting at offset `offset`
         * Uses buffering to optimize the I/O operations.
         *
         * \param offset  Where to start writing in the output file
         * \param size    The number of bytes to write
         * \param buffer  The bytes to write
         */
        void putBytes(uint64_t offset, uint64_t size, rawbyte_t* buffer);

        /**
         * \brief Write a 32-bit int to the `OutputFile`
         *
         * Write a given 32-bit integer starting at offset `offset`
         *
         * \param offset  Where to start writing in the output file
         * \param data  The integer to write
         */
        void putInt32(uint64_t offset, int32_t data);

        /**
         * \brief Write a 64-bit int to the `OutputFile`
         *
         * Write a given 64-bit integer starting at offset `offset`
         *
         * \param offset  Where to start writing in the output file
         * \param data  The integer to write
         */
        void putInt64(uint64_t offset, int64_t data);

        /**
         * \brief Write zeros to the `OutputFile`
         *
         * Fill a space of size `size` with zeros, starting at offset `offset`
         *
         * \param offset  Where to start writing in the output file
         * \param size  The amount of data to write
         */
        void putZeros(uint64_t offset, uint64_t size);

    }; // class BinaryOutputFile

} // namespace EPAX

#endif // __EPAX_OutputFile_hpp__
