/**
 * @file InputFile.hpp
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

#ifndef __EPAX_InputFile_hpp__
#define __EPAX_InputFile_hpp__

#include "BaseClass.hpp"

namespace EPAX {
    /**
     *  Represents a file for reading
     */
    class InputFile : public NameBase {
    private:
        /**
         * The input file handle
         */ 
        std::ifstream handle;

    public:
        /**
         * \brief Create an `InputFile` for reading
         *
         *  Opens file `fileName` for reading. 
         *
         * \param fileName  The name of the file
         */
        InputFile(std::string fileName);
        virtual ~InputFile();

        /**
         * \brief Read from the InputFile
         *
         * Read `size` bytes from the input file starting at offset 
         * `offset` and put the bytes in `buffer`.
         *
         * \param offset  Where to start reading from
         * \param size    The number of bytes to read
         * \param buffer  The read bytes (returned array)
         * \return        The # of bytes read
         */
        uint64_t getBytes(uint64_t offset, uint64_t size, rawbyte_t* buffer);

        /**
         * Get the size of the file in bytes
         *
         * \return  The size of the file in bytes
         */
        uint64_t getFileSize();
    }; // class InputFile

} // namespace EPAX

#endif // __EPAX_InputFile_hpp__
