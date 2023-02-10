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
     *  Represents a file for writing
     */
    class OutputFile : public NameBase {
    private:
        /**
         * The output file handle
         */
        std::ofstream handle;

    public:
        /**
         * \brief Create an `OutputFile` for writing
         *
         * Opens file `fileName` for writing
         *
         * \param fileName  The name of the file
         */
        OutputFile(std::string fileName);
        virtual ~OutputFile();

        void putBool(uint64_t offset, bool data);
        /**
         * \brief Write to the `OutputFile`
         *
         * Write `size` bytes from the `buffer` to the output file
         * starting at offset `offset`
         *
         * \param offset  Where to start writing in the output file
         * \param size    The number of bytes to write
         * \param buffer  The bytes to write
         */
        void putBytes(uint64_t offset, uint64_t size, rawbyte_t* buffer);

        void putInt32(uint64_t offset, int32_t data);
        void putInt64(uint64_t offset, int64_t data);

        /**
         * \brief Makes the `OutputFile` an executable
         *
         * Sets the permissions for the `OutputFile` to executable for the user
         */
        void makeExecutable();

    }; // class BinaryOutputFile

} // namespace EPAX

#endif // __EPAX_OutputFile_hpp__
