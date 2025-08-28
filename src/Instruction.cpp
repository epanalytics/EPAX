/**
 * @file Instruction.cpp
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
#include "Binary.hpp"
#include "Instruction.hpp"
#include "InstructionTable.hpp"
#include "InstrumentationCommand.hpp"
#include "Link.hpp"
#include "Section.hpp"
#include "Symbol.hpp"
#include "Function.hpp"

#include <keystone/keystone.h>

namespace EPAX {
    const char* PredConditionNames[PredCondition_total] = {
        "EQ",
        "NE",
        "HS",
        "LO",
        "MI",
        "PL",
        "VS",
        "VC",
        "HI",
        "LS",
        "GE",
        "LT",
        "GT",
        "LE",
        "AL",
        "INVALID"
    };

    /**********************************************************************
     *
     * InstructionBase
     *
     *********************************************************************/

    // Create an instruction from a rawbyte_t array
    InstructionBase::InstructionBase(const uint64_t a, const rawbyte_t* r)
         : MemoryBase(a, 0),
           IndexBase(0),
           EPAXExport(EPAXExportClass_INSN),
           linkTo(INVALID_PTR)
    {
        if (IS_VALID_PTR(r)) {
            memcpy(instructionBytes, r, 4);
            setMemorySize(4);
        // If not passed bytes to copy, then set the bytes to 0
        // Assume a size of 0 until the bytes are set
        } else
            memset(instructionBytes, 0, 4);

        linkedBy.reserve(0);
    }

    // Create an instruction from vector of bytes
    InstructionBase::InstructionBase(const uint64_t a, std::vector<uint8_t>&
      insnBytes)
        : MemoryBase(a, 0),
          IndexBase(0),
          EPAXExport(EPAXExportClass_INSN),
          linkTo(INVALID_PTR)
    {
        // ARM64 instructions are always 4 bytes - ensure we don't exceed
        // instructionBytes array size
        EPAXAssert(insnBytes.size() <= 4, "Instruction bytes vector cannot "
          "exceed 4 bytes for ARM64 instructions");

        rawbyte_t* buf = new rawbyte_t[insnBytes.size()];
        uint32_t bytesNum = 0;
        for (std::vector<uint8_t>::const_iterator it = insnBytes.begin();
          it != insnBytes.end(); it++) {

            uint8_t byte = (uint8_t)(*it);
            buf[bytesNum] = byte;
            bytesNum++;
        }
        memcpy(instructionBytes, buf, bytesNum);
        setMemorySize(bytesNum);
        delete[] buf;
    }

    InstructionBase::~InstructionBase() {
        if (IS_VALID_PTR(linkTo))
            delete linkTo;
    }

    uint32_t InstructionBase::getBytes(std::vector<uint8_t>& bytes) {
        for (uint32_t i = 0; i < getMemorySize(); i++) {
            bytes.push_back(instructionBytes[i]);
        }
        return bytes.size();
    }

    void InstructionBase::replaceBytes(std::vector<uint8_t>& bytes) {
        EPAXAssert(bytes.size() == 4, "Attempting to replace an instruction "
          "that is not made up of 4 bytes.");
        rawbyte_t buf[4];
        for (uint32_t idx = 0; idx < 4; idx++)
            buf[idx] = bytes[idx];

        InstructionBase::replaceInstruction(buf, 4);
    }

    void InstructionBase::replaceInstruction(std::vector<uint8_t>& bytes) {
        EPAXAssert(bytes.size() == 4, "Attempting to replace an instruction "
          "that is not made up of 4 bytes.");
        rawbyte_t buf[4];
        for (uint32_t idx = 0; idx < 4; idx++)
            buf[idx] = bytes[idx];

        replaceInstruction(buf, 4);
    }

    void InstructionBase::replaceInstruction(rawbyte_t* insnBuf, const uint32_t
      size) {
        EPAXAssert(size == 4, "Basic instructions should only be made up of "
          "4 bytes.");
        memcpy(instructionBytes, insnBuf, size);
    }

    // this function checks that b.<cond> is one of the appropriate 16 cond
    inline bool checkValidCondition(const std::string& insnString) {
        if (insnString.length() < 4)
            return false;
        char cond1 = std::tolower(insnString[2]);
        char cond2 = std::tolower(insnString[3]);
        if (cond1 == 'e' && cond2 == 'q')
            return true;
        else if (cond1 == 'n' && cond2 == 'e')
            return true;
        else if (cond1 == 'c' && cond2 == 's')
            return true;
        else if (cond1 == 'h' && cond2 == 's')  // HS (higher or same) == CS
            return true;
        else if (cond1 == 'c' && cond2 == 'c')
            return true;
        else if (cond1 == 'l' && cond2 == 'o')  // LO (lower) == CC
            return true;
        else if (cond1 == 'm' && cond2 == 'i')
            return true;
        else if (cond1 == 'p' && cond2 == 'l')
            return true;
        else if (cond1 == 'v' && cond2 == 's')
            return true;
        else if (cond1 == 'v' && cond2 == 'c')
            return true;
        else if (cond1 == 'h' && cond2 == 'i')
            return true;
        else if (cond1 == 'l' && cond2 == 's')
            return true;
        else if (cond1 == 'g' && cond2 == 'e')
            return true;
        else if (cond1 == 'l' && cond2 == 't')
            return true;
        else if (cond1 == 'g' && cond2 == 't')
            return true;
        else if (cond1 == 'l' && cond2 == 'e')
            return true;
        else if (cond1 == 'a' && cond2 == 'l')
            return true;
        else if (cond1 == 'n' && cond2 == 'v')
            return true;
        else {
            return false;
        }

    }

    // this function checks for whether we are dealing with "cbz" or 
    // "cbnz" instructions
    //  STATIC-TODO: Name works for now. When merging static code, should
    //  rename or use all branch enums instead
    inline bool isCondBranInsn(const std::string& insnString) {
        // 2 first leters should be checked by this point
        // double check min length reqs
        int len = insnString.length();
        if (len < 4) return false;

        // check 3rd letter
        bool isZ = std::tolower(insnString[2]) == 'z'; 
        bool isN = std::tolower(insnString[2]) == 'n';
        // we want cbz or cbnz
        if (!(isZ || isN)) return false;

        char toCheck;
        if (isZ) {
            toCheck = std::tolower(insnString[3]);
            if (toCheck == ' ') return true;
        }
        // isN is true at this point
        // double check len assumptions
        if (len < 5) return false;
        toCheck = std::tolower(insnString[4]);
        if (toCheck == ' ')
            return true;
        else
            return false;
    }

    // this function checks for whether we are dealing with "b" or
    //  "bl" instructions or "cbz" or "cbnz".
    //  STATIC-TODO: Name works for now. When merging static code, should
    //  rename or use all branch enums instead
    inline bool isBranchInstruction(const std::string& insnString) {
        // try to return from this function as soon as possible.
        const size_t len = insnString.length();
        if (len < 2) return false;
        if (insnString.find('\n') != std::string::npos) return false;

        // check the first character (in case insensitive manner)
        bool isB = std::tolower(insnString[0]) == 'b';
        bool isC = std::tolower(insnString[0]) == 'c';
        bool isCB = std::tolower(insnString[1]) == 'b';
        isCB = isC && isCB;
        bool isDot = insnString[1] == '.';
        // we want our string to start with either b or cb
        //if (!isB && !isCB) {
        if (!(isB || isCB || isDot)) {
            return false;
        }

        if (isB && isDot) return checkValidCondition(insnString);

        if (isCondBranInsn(insnString)) return true;
        // else check if is bl

        // check the second character (for bl)
        char secondChar = std::tolower(insnString[1]);
        if (secondChar == ' ') return true;
        if (secondChar == 'l' && len > 2 && insnString[2] == ' ') return true;

        return false;
    }

    // this function checks for whether the string "adrp <rest of string>" has
    // been passed
    inline bool isADRPInstruction(const std::string& insnString) {
        // If the passed string is formatted correctly, there is no way for 
        // there to be a buffer overflow here. If the passed string is not 
        // formatted correctly (e.g., it just contains the mnemonic adrp and 
        // nothing else), then it will be easier to debug if it seg faults here.
        if (std::tolower(insnString[0]) != 'a') return false;
        if (std::tolower(insnString[1]) != 'd') return false;
        if (std::tolower(insnString[2]) != 'r') return false;
        if (std::tolower(insnString[3]) != 'p') return false;
        if (std::tolower(insnString[4]) != ' ') return false;
        if (insnString.find('\n') != std::string::npos) return false;

        return true;
    }

    // Emmet's function for encoding the b and bl
    // TODO: Consider moving encoding to string creation rather than assembly
    inline uint32_t getBranchBytes(uint64_t start, uint64_t target, bool isLink)
    {
        // space saving is used hence the >> 2
        int32_t imm26 = (target - start) >> 2;
        // if imm26 is negative, we need to set the MSB to 1 to indicate so
        if (target < start) {
            imm26 = imm26 | 0x2000000;
        }
        // only want the lower 26 bits
        imm26 = imm26 & 0x3ffffff;
        uint32_t retBytes;
        if (isLink) {
            retBytes = 0x94000000;
        } else {
            retBytes = 0x14000000;
        }
        retBytes = retBytes | imm26;
        return retBytes;
    }

    // idx should already be pointing to the first numerical digit of the reg
    // num string. String should look like <...> x5, <...> where idx points at
    // '5'
    inline uint8_t convertRegNumber(int idx, std::string& insnString) {
        // registers are numbered 0-31, so two digits at max
        // working with 1 digit logic
        uint8_t regNum;
        // lr is register 30
        if (std::tolower(insnString[idx]) == 'r') {
            if (std::tolower(insnString[idx-1]) == 'l') {
                return 30;
            } else {
                EPAXAssert(false, "Invalid String of " << insnString 
                  << std::endl);
            }
        }
        // fp is register 29
        if (std::tolower(insnString[idx]) == 'p') {
            if (std::tolower(insnString[idx-1]) == 'f') {
                return 29;
            } else {
                EPAXAssert(false, "Invalid String of " << insnString 
                  << std::endl);
            }
        }
        // xzr is register 31, though I don't expect this to ever be hit.
        if (std::tolower(insnString[idx]) == 'z') {
            if (std::tolower(insnString[idx-1]) == 'x' &&
                std::tolower(insnString[idx+1]) == 'r') {
                return 31;
            } else {
                EPAXAssert(false, "Invalid String of " << insnString 
                  << std::endl);
            }
        }

        if ( std::tolower(insnString[idx+1]) == ',') {
            // char '0' (zero) is 48 so we convert to its true value from 
            // its ascii value
            regNum = ((uint8_t)insnString[idx]) - 48; 
        // working with 2 digits logic
        } else {
            uint8_t temp = ((uint8_t)insnString[idx]) - 48;
            temp = temp * 10;
            regNum = ((uint8_t)insnString[idx+1]) - 48; 
            regNum += temp;
        }
        EPAXAssert(regNum <= 31, "Somehow got invalid register number of "
          << std::dec << regNum << std::endl);
        return regNum;
    }

    // function for encoding the insns cbz and cbnz
    // TODO: Consider moving encoding to string creation rather than assembly
    inline uint32_t getCondZeroBranchBytes(uint64_t start, uint64_t target, 
      std::string& insnString) {
        // space saving is used hence the >> 2
        int32_t imm19 = target >> 2;

        // if imm19 is negative, we need to set the MSB to 1 to indicate so
        if (target >= 0x80000000) {
            imm19 = imm19 | 0x40000;
        }
        // only want the lower 19 bits
        imm19 = imm19 & 0x7ffff;
        // save 5 bits of space for register number 
        uint32_t retBytes = 0x34000000 | (imm19 << 5);
        //uint32_t retBytes = 0x3400,0000 | (imm19 << 4);
        bool isNot = std::tolower(insnString[2]) == 'n';
        if (isNot) {
            retBytes = retBytes | 0x1000000;
        }

        //figure out what reg we are working with
        int len = insnString.length();
        int idx = 0;
        while (idx < len) {
            char curChar = std::tolower(insnString[idx]);
            if (curChar == ' ') {
                idx++;
                break;
            }
            idx++;
        }
        bool isXReg = std::tolower(insnString[idx]) == 'x';
        if (isXReg)
            retBytes = retBytes | 0x80000000;
            //retBytes = retBytes | 0x8000,0000;
        idx++; // now pointing at first digit
        uint8_t regNum = convertRegNumber(idx, insnString);
        retBytes = retBytes | regNum;
        return retBytes;
    }

    // function for encoding the adrp insn
    // TODO: Consider moving encoding to string creation rather than assembly
    inline uint32_t getADRPBytes(uint64_t start, uint64_t target,
      std::string& insnString) {
        // target is is increments of 4096 so we shift right by 12
        uint32_t imm = target >> 12;
        // lower two bits
        uint32_t immLo = imm & 0x3;
        // upper 19 bytes
        uint32_t immHi = imm & 0x1ffffc;
        if (target > 0x80000000) immHi | 0x100000;
        immHi = immHi >> 2;

        uint32_t retBytes = 0x90000000 | (immLo << 29) | (immHi << 5);
        // string should be exactly 'adrp x<num>, <const>' which means the first
        // digit will always be at index 6 with the comma either at index 7 or 8
        // depending on the register number.
        uint8_t regNum = convertRegNumber(6, insnString);

        retBytes = retBytes | regNum;
        return retBytes;
    }

    // function for encoding the insns cbz and cbnz
    // TODO: Consider moving encoding to string creation rather than assembly
    inline uint32_t getCondBranchBytes(uint64_t start, uint64_t target, 
      std::string& insnString) {

        // space saving is used hence the >> 2
        uint32_t imm19 = target >> 2;

        // if imm19 is negative, we need to set the MSB to 1 to indicate so
        if (target >= 0x80000000) {
            imm19 = imm19 | 0x40000;
        }
        // only want the lower 19 bits
        imm19 = imm19 & 0x7ffff;
        // save 4 bits of space for cond type
        uint32_t retBytes = 0x54000000 | (imm19 << 5);

        char cond1 = std::tolower(insnString[2]);
        char cond2 = std::tolower(insnString[3]);
        uint32_t condBytes = 0;

        // UGLY UGLY not sure how to make better...
        bool checkFlag = true;
        if (cond1 == 'e' && cond2 == 'q')
            condBytes = 0x0;
        else if (cond1 == 'n' && cond2 == 'e')
            condBytes = 0x1;
        else if (cond1 == 'c' && cond2 == 's')
            condBytes = 0x2;
        else if (cond1 == 'h' && cond2 == 's')  // HS (higher or same) == CS
            condBytes = 0x2;
        else if (cond1 == 'c' && cond2 == 'c')
            condBytes = 0x3;
        else if (cond1 == 'l' && cond2 == 'o')  // LO (lower) == CC  
            condBytes = 0x3;
        else if (cond1 == 'm' && cond2 == 'i')
            condBytes = 0x4;
        else if (cond1 == 'p' && cond2 == 'l')
            condBytes = 0x5;
        else if (cond1 == 'v' && cond2 == 's')
            condBytes = 0x6;
        else if (cond1 == 'v' && cond2 == 'c')
            condBytes = 0x7;
        else if (cond1 == 'h' && cond2 == 'i')
            condBytes = 0x8;
        else if (cond1 == 'l' && cond2 == 's')
            condBytes = 0x9;
        else if (cond1 == 'g' && cond2 == 'e')
            condBytes = 0xa;
        else if (cond1 == 'l' && cond2 == 't')
            condBytes = 0xb;
        else if (cond1 == 'g' && cond2 == 't')
            condBytes = 0xc;
        else if (cond1 == 'l' && cond2 == 'e')
            condBytes = 0xd;
        else if (cond1 == 'a' && cond2 == 'l')
            condBytes = 0xe;
        else if (cond1 == 'n' && cond2 == 'v')
            condBytes = 0xf;
        else {
            fprintf(stderr, "EEO\t something went wrong at address: %#llx\n",
              start);
            fprintf(stderr, "\t string: %s\n", insnString.c_str());
            EPAXAssert(false, "Assert failing\n");
        }
        retBytes = retBytes | condBytes;           

        return retBytes;
    }

    // given "b[l] <ADDR>" or "cb[n]z <reg>, <ADDR>, extract ADDR
    inline uint64_t parseTargetAddress(const std::string& insnString) {
        size_t pos = insnString.find_last_of(" #");

        if (pos == std::string::npos) return 0;

        const char* start = insnString.c_str() + pos + 1;
        if (*start == '0' && *(start + 1) == 'x') start += 2;
        return strtoull(start, nullptr, 16);
    }

    // Take the given insn(s) and turn them into a series of bytes. Returns
    // the number of bytes. Needs a starting address
    // NOTE: Please see docs/keystoneAssemblerNotes for a guide on creating
    //       assembly strings
    // NOTE: Unconditional jumps need to be an offset, not an address in 
    //       the instruction string
    //
    // static "cache" that is declared in InstructionBase
    std::map<std::string, InstructionBase::AssemblerCacheEntry>
      InstructionBase::assemblerCache;
    uint32_t InstructionBase::assembleFromString(std::vector<uint8_t>& bytes, 
      std::string insnString, uint64_t startAddr) {

        // Handle empty string gracefully - don't cache or process
        if (insnString.empty()) {
            bytes.clear();
            return 0;
        }

        // Check whether our assembler cache has (validated) assembly for the
        // given string. If it is validated, set the bytes and skip assembly
        AssemblerCacheEntry& entry = assemblerCache[insnString];
        if (entry.isBytecodeValidated) {
            bytes = entry.bytecode;
            return bytes.size();
        }

        // check for b/bl and generate encoding
        // STATIC-TODO: when merging with static code, update this to maybe
        // take an enum
        if (isBranchInstruction(insnString)) {
            uint64_t targetAddr = parseTargetAddress(insnString);
            if (targetAddr == 0)
            {
                EPAXAssert(false, "Branch instruction missing target address: '" + insnString + "'");
            }

            bool isLink = insnString[1] == 'l';
            bool isCondZero = std::tolower(insnString[0]) == 'c';
            bool isCond = insnString[1] == '.';
            uint32_t encodedInsn;
            if (isCondZero) {
                encodedInsn = getCondZeroBranchBytes(startAddr, targetAddr,
                  insnString);
            } else if (isCond) {
                encodedInsn = getCondBranchBytes(startAddr, targetAddr,
                  insnString);
            } else {
                encodedInsn = getBranchBytes(startAddr, targetAddr,
                  isLink);
            }
            bytes.resize(4);
            
            // assuming little endian
            bytes[0] = static_cast<uint8_t>(encodedInsn & 0xFF);
            bytes[1] = static_cast<uint8_t>((encodedInsn >> 8) & 0xFF);
            bytes[2] = static_cast<uint8_t>((encodedInsn >> 16) & 0xFF);
            bytes[3] = static_cast<uint8_t>((encodedInsn >> 24) & 0xFF);
            
            return bytes.size();
        } else if (isADRPInstruction(insnString)) {
            uint64_t targetAddr = parseTargetAddress(insnString);
            uint32_t encodedInsn = getADRPBytes(startAddr, targetAddr,
              insnString);

            bytes.resize(4);
            
            // assuming little endian
            bytes[0] = static_cast<uint8_t>(encodedInsn & 0xFF);
            bytes[1] = static_cast<uint8_t>((encodedInsn >> 8) & 0xFF);
            bytes[2] = static_cast<uint8_t>((encodedInsn >> 16) & 0xFF);
            bytes[3] = static_cast<uint8_t>((encodedInsn >> 24) & 0xFF);
            
            return bytes.size();
        }

        // If we did not find a validated assembly, and we are not dealing with
        // b/bl instructions, assemble with Keystone

        // Using keystone
        ks_engine *ks;
        ks_err err;
        size_t count;
        unsigned char* encoding;
        size_t size;
        ks_arch arch = KS_ARCH_ARM64;
        int mode = KS_MODE_LITTLE_ENDIAN;
        // TODO: Keep a static Keystone Engine?
        err = ks_open(arch, mode, &ks);
        EPAXAssert(err == KS_ERR_OK, "Failed to open Keystone.");
        bool passed = !(ks_asm(ks, insnString.c_str(), startAddr, &encoding, 
          &size, &count)); 
        EPAXAssert(passed, "Failed to assemble " << insnString << " at "
          << std::hex << startAddr);
        for (uint32_t i = 0; i < size; i++) {
            bytes.push_back(encoding[i]);
        }
        ks_free(encoding);
        ks_close(ks);

        // Add this assembly to our cache
        bool isNewStartAddress = entry.startAddresses.insert(startAddr).second;
        bool isBytecodeEmpty = entry.bytecode.empty();
        bool isBytecodeEqual = (entry.bytecode == bytes);

        // We can validate bytes for the string if:
        //    - We have seen this string before
        //    - We haven't seen this address before
        //    - The assembly was the same
        if (isNewStartAddress) {
            // If this is the first time seeing this string, set the bytes
            if (isBytecodeEmpty) {
                entry.bytecode = bytes;
            // If we have seen this string and assembly was the same, validate!
            } else if (isBytecodeEqual && entry.startAddresses.size() > 1) {
                entry.isBytecodeValidated = true;
            // If we've seen this string but assembly not the same, invalidate
            } else if (!isBytecodeEqual) {
                entry.bytecode = bytes;
                entry.isBytecodeValidated = false;
            }
        } else if (!isBytecodeEqual) {
            entry.isBytecodeValidated = false;
        }
        
        return bytes.size();
    }

    /**********************************************************************
     *
     * DetailedInstruction
     *
     *********************************************************************/

    // Analyze either the result (destination) or input (source) of this
    // instruction and set the given shape
    void DetailedInstruction::analyzeDataShape(DataShape& shape, bool
      useResult) {
        // Double-check that we have set the classification!
        EPAXAssert(IS_VALID_PTR(classification), "Classification not set yet.");

        // Clear the shape
        shape.elementSize = -1;
        shape.numElements = EPAXNumElements_INVALID;
        shape.isVector = false;

        // Are we analyzing result (dest) or input (source)
        EPAXOperands operandType = EPAXOperands_SourceNoPredicate;
        EPAXNumElements activeNumElements =
          classification->activeStartingNumElements;
        if (useResult) {
            operandType = EPAXOperands_DestinationNoPredicate;
            activeNumElements = classification->activeEndingNumElements;
        }

        // Check for presence of vector registers
        bool hasARegister = doCheckForAnyRegister(operandType);
        bool hasVRegister = hasARegister && doCheckForVRegister(operandType);
        bool hasZRegister = hasARegister && doCheckForZRegister(operandType);
        // To check for predicate registers, just check for the predicate
        // type. If this is not a conversion, use the result type. If it is
        // a conversion, use useResult to determine which type to check
        bool hasPredicateRegister = hasARegister && isResultPredicate();
        if (classification->isConversion && hasARegister)
            hasPredicateRegister = ((useResult && isResultPredicate()) ||
              (!useResult && isInputPredicate()));

        // If it is a vector, get the element size
        if (hasVRegister) {
            shape.elementSize = getSIMDElementSizeInBits(operandType);
            shape.isVector = true;
        } else if (hasZRegister) {
            if (hasFixedElementSize())
                shape.elementSize = getFixedElementSize();
            else
                shape.elementSize = getSVEElementSizeInBits(operandType);
            shape.isVector = true;
        } else if (hasPredicateRegister) {
            shape.elementSize = 1;
            shape.isVector = true;
        // If not a vector but still a register, get register length
        } else if (hasARegister) {
            shape.elementSize = getRegisterLengthInBits(operandType);
        // If just an immediate, call the size 64 bits
        } else
            shape.elementSize = 64;

        EPAXAssert(shape.elementSize != -1, "Something went wrong "
          "calculating element size");

        // If vector operands are indexed, then this isn't actually a vector
        bool operandsAreIndexed = false;
        if ((hasVRegister || hasZRegister) && registersAreIndexed(operandType))
            shape.isVector = false;

        // If the number of elements is scalable, use the given EPAXNumElements
        // in classification, or use the element size to create the enum
        if (hasZRegister) {
            if ((activeNumElements != EPAXNumElements_INVALID)
              && (activeNumElements != EPAXNumElements_BY_BIGGEST)
              && (activeNumElements != EPAXNumElements_BY_HALF))
                shape.numElements = activeNumElements;
            else
                shape.numElements = getEPAXNumElements(shape.elementSize, true);
        } else if (hasPredicateRegister) {
            if ((activeNumElements != EPAXNumElements_INVALID)
              && (activeNumElements != EPAXNumElements_BY_BIGGEST)
              && (activeNumElements != EPAXNumElements_BY_HALF))
                shape.numElements = activeNumElements;
            else
                shape.numElements = getEPAXNumElements(getSVEElementSizeInBits(
                  operandType), true);
        } else if (shape.isVector) {
            EPAXAssert(hasVRegister, "Only SIMD registers should "
              "statically have multiple elements");
            shape.numElements = getNumberOfSIMDElements(operandType);
        // If this is not a vector then there is only one element
        } else
            shape.numElements = EPAXNumElements_1;

        // If it should be half, then subtract 1 from the numElements. This should
        // bring it to the EPAXNumElements enum valued at half the original
        if (activeNumElements == EPAXNumElements_BY_HALF)
            shape.numElements = (EPAXNumElements)((int)(shape.numElements) - 1);

        // If there is only one element, this is not a vector
        if (shape.numElements == EPAXNumElements_1)
            shape.isVector = false;

        EPAXAssert(shape.numElements != EPAXNumElements_INVALID,
          "Something went wrong calculating num elements");
    }

    // Set hasPredication:
    // Is this instruction predicated? i.e., is there a predicate register
    // that predicates (or masks) the execution of this instruction?
    bool DetailedInstruction::getHasPredication() {
        // If we have already done this check, return the result
        if (checkedForPredication)
            return hasPredication;

        // Otherwise, set the bool and return it
        switch (classification->canBePredicated) {
        case EPAX_PredicatedInstruction_never:
            hasPredication = false;
            break;
        case EPAX_PredicatedInstruction_maybe:
            hasPredication = doCheckForPredicateRegister(
              EPAXOperands_Predicate);
            break;
        case EPAX_PredicatedInstruction_always:
            hasPredication = true;
            break;
        default:
            ShouldNotArrive;
        }
        checkedForPredication = true;
        return hasPredication;
    }

    // Set the datatype
    // Analyze the instruction and fill out the datatype information
    // Heuristic:
    //   1. If both dest and src can be analyzed, we will analyze them
    //      separately. If this is not an insn that can convert, then the
    //      analyses must match. If it can convert, then they can be different.
    //   2. If the destination/src can be analyzed, but not the other, then
    //      we will analyze the one we can, and set them both to that. This only
    //      works if this insn does not convert. If it does convert, we may
    //      be missing information
    //   3. If neither can be analyzed, we may be missing information
    void DetailedInstruction::setDatatype() {
        EPAXAssert(!datatypeSet, "Why is setDatatype getting called again?");

        // Set the bool that says we have set the datatype!
        datatypeSet = true;

        // First, check to see which if either the input (src) or the result
        // (dst) have registers we can analyze
        bool canAnalyzeResult =
          doCheckForAnyRegister(EPAXOperands_DestinationNoPredicate) ||
          doCheckForImmediate(EPAXOperands_DestinationNoPredicate);
        bool inputIsRegister = doCheckForAnyRegister(
          EPAXOperands_SourceNoPredicate);
        bool canAnalyzeInput = inputIsRegister ||
          doCheckForImmediate(EPAXOperands_SourceNoPredicate);

        // Check some things
        // Stores will result in memory operands. They should not be
        // analyzable? Some load/store combos have analyzable results
        EPAXAssert(!(isStore() && canAnalyzeResult && !isLoad()),
          "Found a store with analyzable result. Is this really right?");
        // Neither can be analyzed? What do we do?
        if (!canAnalyzeResult && !canAnalyzeInput) {
            if (isNop())
                return;
        }

        // HACK: The unpredicated movprfx instruction is an exception to SVE
        // instruction formats in that it doesn't have a VAS. Rather than
        // try to find a workaround in the classification table for this one
        // version of one instruction, we are just going to hardcode that it
        // has the shape Dx64 (not right but not really wrong either).
        if (isUnpredicatedMovprfx()) {
            DataShape hackShape{64, EPAXNumElements_VL_BY_64, true};
            inputDataShape = hackShape;
            resultDataShape = hackShape;
            return;
        }

        if (isReturn()) {
            DataShape hackShape{64, EPAXNumElements_1, false};
            inputDataShape = hackShape;
            resultDataShape = hackShape;
            return;
        }

        EPAXAssert(canAnalyzeResult || canAnalyzeInput, "Found an instruction @ "
          << HEX(getMemoryAddress()) << " where nothing is analyzable. Need more information.");

        // We'll set the values here and make checks before setting the class
        // members
        DataShape tempInput{-1, EPAXNumElements_INVALID, false};
        DataShape tempResult{-1, EPAXNumElements_INVALID, false};

        // Get the datatype from the result (destination)
        if (canAnalyzeResult)
            analyzeDataShape(tempResult, true);

        // Get the datatype from the input (source)
        if (canAnalyzeInput)
            analyzeDataShape(tempInput, false);

        // If the analysis of the input came from an immediate, then
        // update the size of the immediate to match the size of the result
        // or the memory element size if there is one
        if (!inputIsRegister && canAnalyzeResult) {
            tempInput.elementSize = (isLoad() && hasMemoryElementSize()) ?
              getMemoryElementSize() : tempResult.elementSize;
        }

        // If could analyze both, let's check to see if they were the same
        if (canAnalyzeInput && canAnalyzeResult) {
            // Differing element sizes is okay in certain situations
            // (e.g. mov v3.b[0], w4 -- w4 is a 32-bit register but the data
            // acted upon is only 8 bits)
            if ((tempInput.elementSize != tempResult.elementSize) &&
              !classification->isConversion)
                EPAXWarn("Found a non-conversion instruction with different "
                  << "element sizes in input and result");
            // If only input is an immediate, it does not need to convert
            // Differing # elements is okay in certain situations (e.g., tbl)
            if ((tempInput.numElements != tempResult.numElements) &&
              !classification->isConversion && inputIsRegister)
                EPAXWarn("Found a non-conversion instruction with different # "
                  << "elements in input and result");
            if (tempInput.isVector != tempResult.isVector)
                // If only input is an immediate, it does not need to convert
                EPAXAssert(classification->isConversion || !inputIsRegister,
                  "Found a non-conversion instruction "
                  "with different vector analysis in input and result");
        // If could only analyze result, set the datatypes to be the same
        // Also check that the datatype matches the memory element size?
        } else if (canAnalyzeResult) {
            tempInput = tempResult;
            // If this was a load that has a set number of elements but only
            // the result was analyzable, then the active number of elements
            // would not have been set during analyzeDataShape. Set it here.
            if (isLoad() && classification->activeStartingNumElements <
              EPAXNumElements_BY_BIGGEST) {
                tempInput.numElements =
                  classification->activeStartingNumElements;
                // If there is only one element, make sure this isn't a vector
                if (tempInput.numElements == EPAXNumElements_1)
                    tempInput.isVector = false;
             }
            // For converting loads that have a memory element size set, then
            // set the input element size to that
            if (isLoad() && classification->isConversion &&
              hasMemoryElementSize())
                tempInput.elementSize = getMemoryElementSize();
        // If the input is analyzable but the result isn't, then this is either
        // a store or an uncommon instruction type (e.g., msr)
        } else if (canAnalyzeInput) {
            tempResult = tempInput;
            // If this was a store that has a set number of elements but only
            // the input was analyzable, then the active number of elements
            // would not have been set during analyzeDataShape. Set it here.
            if (isStore() && classification->activeEndingNumElements <
              EPAXNumElements_BY_BIGGEST) {
                tempResult.numElements =
                  classification->activeEndingNumElements;
                // If there is only one element, make sure this isn't a vector
                if (tempResult.numElements == EPAXNumElements_1)
                    tempResult.isVector = false;
             }
            // For converting stores that have a memory element size set, then
            // set the result element size to that
            if (isStore() && classification->isConversion &&
              hasMemoryElementSize())
                tempResult.elementSize = getMemoryElementSize();
        }

        // If numElements is dependent on the input/result
        if (canAnalyzeInput && canAnalyzeResult) {
            // If need to pick the number of elements based on element size
            if ((classification->activeStartingNumElements ==
              EPAXNumElements_BY_BIGGEST) || (EPAXNumElements_BY_BIGGEST ==
              classification->activeEndingNumElements)) {
                tempInput.numElements = (tempInput.elementSize >=
                  tempResult.elementSize) ? tempInput.numElements :
                  tempResult.numElements;
                tempResult.numElements = tempInput.numElements;
            }
        }

        // Okay! Set the datatypes!
        inputDataShape = tempInput;
        resultDataShape = tempResult;
    }

    DetailedInstruction::DetailedInstruction(const uint64_t a, const rawbyte_t*
      r, Function* func)
         : InstructionBase(a, r),
           classification(INVALID_PTR),
           basicblock(INVALID_PTR),
           function(func),
           useDefRegsSet(false),
           datatypeSet(false),
           inputDataShape({-1, EPAXNumElements_INVALID, false}),
           resultDataShape({-1, EPAXNumElements_INVALID, false}),
           checkedForPredication(false),
           hasPredication(false)
    {}

    void DetailedInstruction::cleanLiveness() {
        useDefRegsSet = false;
        usedRegs.clear();
        defdRegs.clear();
    }

    // Copy over dead registers from a set of dead registers
    void DetailedInstruction::copyDeadRegs(std::set<EPAXRegister>& deadRegs,
      bool in) {
        std::set<EPAXRegister>* toFill;
        if (in) {
            toFill = &deadInRegs;
        } else {
            toFill = &deadOutRegs;
        }
        toFill->insert(deadRegs.begin(), deadRegs.end());
    }

    std::string DetailedInstruction::getDeadGPR(bool in) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);
        // If there are no dead registers, return ""
        if (deadRegs.empty())
            return "";

        std::string regName(EPAXRegisterString[*(deadRegs.begin())]);
        return regName;
    }

    void DetailedInstruction::getDeadGPRs(std::queue<EPAXRegister>& regs,
      bool in, uint32_t numRegs) {
        std::set<EPAXRegister> deadRegs;
        getDeadGPRs(deadRegs, in);

        // If there are no dead registers, return
        // Otherwise, use the lowest dead registers (trying to
        // avoid x29 and x30 (fp and lr) since they are more likely
        // to cause huge problems if there was an error in analysis
        // (x29 and x30 are now labeled higher)
        if (deadRegs.empty())
            return;

        auto it = deadRegs.begin();
        uint32_t numDeadRegs = deadRegs.size();
        // Why were we grabbing cs_handle right here???
        //csh csHandle = getFunction()->getCapstoneHandle();
        for (auto i = 0; i < numRegs && i < numDeadRegs; i++) {
            regs.push(*it);
            it++;
        }
    }

    void DetailedInstruction::getDeadGPRs(std::set<EPAXRegister>& regs, bool
      in) {
        std::set<EPAXRegister> deadRegs;
        if (in)
            deadRegs = deadInRegs;
        else
            deadRegs = deadOutRegs;
        regs.insert(deadRegs.begin(), deadRegs.end());
    }

    void DetailedInstruction::getDefinedRegs(std::set<EPAXRegister>& regs) {
        EPAXAssert(useDefRegsSet, "setUseDefRegs should have been called when "
          "instruction was created");
        regs.insert(defdRegs.begin(), defdRegs.end());
    }

    void DetailedInstruction::getUsedRegs(std::set<EPAXRegister>& regs) {
        EPAXAssert(useDefRegsSet, "setUseDefRegs should have been called when "
          "instruction was created");
        regs.insert(usedRegs.begin(), usedRegs.end());
    }

    // Set dead registers based on live ones
    void DetailedInstruction::setDeadRegs(std::set<EPAXRegister>& liveRegs,
      bool in) {
        std::set<EPAXRegister>* deadRegs;
        if (in) {
            deadRegs = &deadInRegs;
        } else {
            deadRegs = &deadOutRegs;
        }

        for (auto i = 0; i <= 30; i++) {
            // If Wi is live, then it's not dead. Continue
            EPAXRegister wReg = EPAX_W_REG(i);
            if (liveRegs.find(wReg) != liveRegs.end())
                continue;
            // If Xi is live, then not dead. Add it.
            EPAXRegister xReg;
            xReg = EPAX_X_REG(i);
            if (liveRegs.find(xReg) == liveRegs.end())
                deadRegs->insert(xReg);
        }
    }

    uint64_t DetailedInstruction::fallthroughTarget() {
        EPAXAssert(hasFallthrough(), "Cannot call this on an instruction w/o "
          "fallthrough");
        return getMemoryAddress() + getMemorySize();
    }

    const char* const DetailedInstruction::getConditionName() {
        return PredConditionNames[getCondition()];
    }

    uint32_t DetailedInstruction::getControlTargets(std::vector<uint64_t>&
      tgts) {
        if (hasFallthrough()) {
            tgts.push_back(fallthroughTarget());
        }
        if (isBranch()) {
            tgts.push_back(getBranchTarget());
        }
        if (!isReturn()) {
            EPAXAssert(tgts.size() > 0, "This instruction appears to have no "
              "control targets");
        }
        return tgts.size();
    }

    bool DetailedInstruction::hasFallthrough() {
        // Returns don't fall through
        if (isReturn())
            return false;

        // Unconditional jumps don't fall through
        if (isUnconditionalJump())
            return false;

        // Everything else has a fall through:
        //   - non-branches fallthrough (by definition)
        //   - conditional jumps may fall through, so they have a fallthrough
        //   - function calls are special cases. Currently we use this
        //     routine for instrumentation purposes, where we need to know
        //     which instruction will be the next one executed. In this
        //     case, function calls will have a fallthrough
        return true;
    }

    Link* DetailedInstruction::generateLinkTo() {
        EPAXAssert(!(IS_VALID_PTR(linkTo)), "Already generated a link for this "
          "instruction");
        if (isBranch()) {
            uint64_t addr = getBranchTarget();
            if (addr != 0) {
                linkTo = new BranchLink(0);
                linkTo->setParent(getMemoryAddress(), this);
                linkTo->setLinkAddress(addr);
            }
        }
        return linkTo;
    }

    // See Use Of The PC in ARM reference manual
    // The only instructions that can read the PC are those that generate
    // PC relative address:
    //   * ADR and ADRP
    //   * The Load register (literal) instruction class
    //   * Direct branches that use an immediate offset
    //   * The unconditional branch with link instructions, BL and BLR,
    //     that use the PC to create the return link address
    // NOTE: SVE version of ADR does not generate PC relative address
    // TODO: This function works as is for now, but it may not be complete
    bool DetailedInstruction::generatesPCRelativeOffset() {
        switch (classification->mnemonic) {
          case EPAXInstruction_adr:
              // SVE version does not generate PC relative offset
              return (!isResultNumberOfElementsScalable());
              break;
          case EPAXInstruction_adrp:
          case EPAXInstruction_b_cond:
          case EPAXInstruction_cbnz:
          case EPAXInstruction_cbz:
          case EPAXInstruction_tbnz:
          case EPAXInstruction_tbz:
            return true;
            break;
        }
        return false;
    }

    // STATIC-TODO: Delete this
    bool DetailedInstruction::isValid() {
        return (classification->mnemonic != EPAXInstruction_INVALID);
    }

    bool DetailedInstruction::isALUOp() {
        return classification->isALU;
    }

    bool DetailedInstruction::isBitALUOp() {
        return classification->isOnlyBitwise;
    }

    // Any branch (jump, call, return)
    bool DetailedInstruction::isBranch() {
        return (isConditionalJump() || isUnconditionalBranch()); 
    }

    bool DetailedInstruction::isCall(){
        return classification->isCall;
    }

    bool DetailedInstruction::isConditionalJump() {
        return classification->isConditionalJump;
    }

    bool DetailedInstruction::isConditionalStore() {
        // For now, there are not enough conditional stores to
        // warrant adding them to the classification table. Just
        // check the mnemonic here:
        switch (classification->mnemonic) {
          case EPAXInstruction_cas:
          case EPAXInstruction_casa:
          case EPAXInstruction_casal:
          case EPAXInstruction_casl:
          case EPAXInstruction_casb:
          case EPAXInstruction_casab:
          case EPAXInstruction_casalb:
          case EPAXInstruction_caslb:
          case EPAXInstruction_cash:
          case EPAXInstruction_casah:
          case EPAXInstruction_casalh:
          case EPAXInstruction_caslh:
          case EPAXInstruction_casp:
          case EPAXInstruction_caspa:
          case EPAXInstruction_caspal:
          case EPAXInstruction_caspl:
            return true;
            break;
        }
        return false;
    }

    // Only jumps (no calls or returns)
    bool DetailedInstruction::isJump() {
        return (isConditionalJump() || isUnconditionalJump()); 
    }

    bool DetailedInstruction::isLoad() {
        return classification->isLoad;
    }

    bool DetailedInstruction::isReturn(){
        return classification->isReturn;
    }

    bool DetailedInstruction::isStore() {
        return classification->isStore;
    }

    bool DetailedInstruction::isSynchronization() {
        return classification->isSynchronization;
    }

    bool DetailedInstruction::isUnconditionalBranch() {
        return (classification->isUnconditionalJump || classification->isCall
          || classification->isReturn);
    }

    bool DetailedInstruction::isUnconditionalJump() {
        return classification->isUnconditionalJump;
    }

    bool DetailedInstruction::isADRP() {
        return (classification->mnemonic == EPAXInstruction_adrp);
    }

    bool DetailedInstruction::isNop() {
        return (classification->isNop);
    }

    // Immediate is an offset from the beginning of the page
    bool DetailedInstruction::isOffsetFromPage() {
        return isADRP();
    }

    bool DetailedInstruction::isPredicated() {
        return getHasPredication();
    }

    bool DetailedInstruction::isSpecial() {
        return classification->isSpecial;
    }

    bool DetailedInstruction::isUnpredicatedMovprfx() {
        return ((classification->mnemonic == EPAXInstruction_movprfx) &&
          !isPredicated());
    }

    // Workaround for insns that are not in the assembler yet
    bool DetailedInstruction::isAssemblable() {
        // STATIC-TODO: Used to return false for SVE instructions
        // STATIC-TODO: Add these to classification table
        //if (classification->mnemonic == EPAXInstruction_ldaddal ||
        //  classification->mnemonic == EPAXInstruction_casal)
        //    return false;
        return true;
    }


    // Check if this instruction can be relocated
    bool DetailedInstruction::isRelocatable() {
        // adr/l instructions cannot be relocated that load an immediate
        // 0x425ec0: ...
        // .
        // .
        // .
        // 0x425ec4: put data ref in register x2 (via adr)
        // 0x425ec8: load value from [x2 + index] (index unknown)
        // 0x425ecc: x0 <-- 0x425ed8
        // 0x425ed0: x2 <-- x0 + x2  (0x425ec0)
        // 0x425ed4: br x2
        // 0x425ed8: nop
        // ...
        // return false if ADR/L instruction that has an immediate
        return (classification->mnemonic == EPAXInstruction_adr &&
          hasImmediate()) ? false : true;
    }

    bool DetailedInstruction::isConversion() {
        // If cannot convert, return false
        if (!classification->isConversion)
            return false;
        // If can convert, check if input is different from result
        if (classification->startingType != classification->endingType)
            return true;
        if (isInputVector() != isResultVector())
            return true;
        if (getInputElementSize() != getResultElementSize())
            return true;
        if (getInputNumberOfElements() != getResultNumberOfElements())
            return true;

        // If still here, then it must not convert
        return false;
    }

    bool DetailedInstruction::isInputFP() {
        EPAXAssert(isConversion(), "isInputFP can only be used on conversion "
          "instructions");
        return (classification->startingType == EPAXDataType_fp);
    }

    bool DetailedInstruction::isInputInt() {
        EPAXAssert(isConversion(), "isInputInt can only be used on conversion "
          "instructions");
        return (classification->startingType == EPAXDataType_int);
    }

    bool DetailedInstruction::isInputPolynomial() {
        EPAXAssert(isConversion(), "isInputPolynomial can only be used on "
          "conversion instructions");
        return (classification->startingType == EPAXDataType_polynomial);
    }

    bool DetailedInstruction::isInputPredicate() {
        return (classification->startingType == EPAXDataType_predicate);
    }

    bool DetailedInstruction::isInputVector() {
        if (!datatypeSet)
            setDatatype();

        return inputDataShape.isVector;
    }

    bool DetailedInstruction::isResultFP() {
        return (classification->endingType == EPAXDataType_fp);
    }

    bool DetailedInstruction::isResultInt() {
        return (classification->endingType == EPAXDataType_int);
    }

    bool DetailedInstruction::isResultPolynomial() {
        return (classification->endingType == EPAXDataType_polynomial);
    }

    bool DetailedInstruction::isResultPredicate() {
        return (classification->endingType == EPAXDataType_predicate);
    }

    bool DetailedInstruction::isResultVector() {
        if (!datatypeSet)
            setDatatype();

        return resultDataShape.isVector;
    }

    // Get esize -- size of the element being loaded/stored (in the register)
    int64_t DetailedInstruction::getFixedElementSize() {
        EPAXAssert(hasFixedElementSize(), "Fixed element size was not set by "
          "classification.");
        return classification->fixedElementSize;
    }

    // Get the size of the elements in the source operands
    int64_t DetailedInstruction::getInputElementSize() {
        if (!datatypeSet)
            setDatatype();

        return inputDataShape.elementSize;
    }

    // Get the size of the elements in the destination operands
    int64_t DetailedInstruction::getResultElementSize() {
        if (!datatypeSet)
            setDatatype();

        return resultDataShape.elementSize;
    }

    // Get msize -- size of the element being loaded/stored (in memory)
    int64_t DetailedInstruction::getMemoryElementSize() {
        EPAXAssert(hasMemoryElementSize(), "Memory element size was not set by "
          "classification.");
        return classification->memoryElementSize;
    }

    bool DetailedInstruction::hasFixedElementSize() {
        return (classification->fixedElementSize > 0);
    }

    bool DetailedInstruction::hasMemoryElementSize() {
        return (classification->memoryElementSize > 0);
    }

    // Convert an int into the EPAXNumElements enum
    EPAXNumElements DetailedInstruction::getEPAXNumElements(int64_t
      numElements, bool isSVE) {
        if (isSVE) {
            switch (numElements) {
              case 1:   // 1 is for predicates
              case 8:
                return EPAXNumElements_VL_BY_8;
              case 16:
                return EPAXNumElements_VL_BY_16;
              case 32:
                return EPAXNumElements_VL_BY_32;
              case 64:
                return EPAXNumElements_VL_BY_64;
              case 128:
                return EPAXNumElements_VL_BY_128;
              default:
                ShouldNotArrive;
            }

        }
        switch (numElements) {
          case 1:
            return EPAXNumElements_1;
          case 2:
            return EPAXNumElements_2;
          case 4:
            return EPAXNumElements_4;
          case 8:
            return EPAXNumElements_8;
          case 16:
            return EPAXNumElements_16;
          case 32:
            return EPAXNumElements_32;
          case 64:
            return EPAXNumElements_64;
          default:
            ShouldNotArrive;
        }
        return EPAXNumElements_INVALID;
    }

    // Convert an EPAXNumElements enum into an int
    // Meant more for use by instrumentation with an assumption of the sve
    // length
    uint32_t DetailedInstruction::getEPAXNumElements(EPAXNumElements
      numElements, uint32_t sveLength) {
        switch (numElements) {
          case EPAXNumElements_VL_BY_128:
            return sveLength/128;
          case EPAXNumElements_VL_BY_64:
            return sveLength/64;
          case EPAXNumElements_VL_BY_32:
            return sveLength/32;
          case EPAXNumElements_VL_BY_16:
            return sveLength/16;
          case EPAXNumElements_VL_BY_8:
            return sveLength/8;
          case EPAXNumElements_1:
            return 1;
          case EPAXNumElements_2:
            return 2;
          case EPAXNumElements_4:
            return 4;
          case EPAXNumElements_8:
            return 8;
          case EPAXNumElements_16:
            return 16;
          case EPAXNumElements_32:
            return 32;
          case EPAXNumElements_64:
            return 64;
          default:
            ShouldNotArrive;
        }
        return 0;
    }

    uint32_t DetailedInstruction::getNumberOfOperandsLoadedTo() {
        // If no operands, then 0
        if (classification->numOperandsLoadedTo <= 0)
            return 0;
        return classification->numOperandsLoadedTo;
    }

    uint32_t DetailedInstruction::getNumberOfOperandsStoredFrom() {
        // If no operands, then 0
        if (classification->numOperandsStoredFrom <= 0)
            return 0;
        return classification->numOperandsStoredFrom;
    }

    EPAXNumElements DetailedInstruction::getInputNumberOfElements() {
        if (!datatypeSet)
            setDatatype();

        return inputDataShape.numElements;
    }

    EPAXNumElements DetailedInstruction::getResultNumberOfElements() {
        if (!datatypeSet)
            setDatatype();

        return resultDataShape.numElements;
    }

    uint32_t DetailedInstruction::getInputNumberOfElements(uint64_t sveLength) {
        return getEPAXNumElements(getInputNumberOfElements(), sveLength);
    }

    uint32_t DetailedInstruction::getResultNumberOfElements(uint64_t sveLength){
        return getEPAXNumElements(getResultNumberOfElements(), sveLength);
    }

    // Does the number of elements in the source scale depending on system?
    bool DetailedInstruction::isInputNumberOfElementsScalable() {
        // if source is Z or P register
        if (isInputPredicate())
            return true;
        if (getInputNumberOfElements() < EPAXNumElements_1)
            return true;
        return false;
    }

    // Does the number of elements in the destination scale depending on system?
    bool DetailedInstruction::isResultNumberOfElementsScalable() {
        // if destination is Z or P register
        if (isResultPredicate())
            return true;
        if (getResultNumberOfElements() < EPAXNumElements_1)
            return true;
        return false;
    }

    bool DetailedInstruction::isMemOperandScalarImm() {
        return (getAddressingMode() == EPAXAddressingMode_Imm);
    }

    bool DetailedInstruction::isMemOperandScalarScalar() {
        return (getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Scalar);
    }

    bool DetailedInstruction::isMemOperandScalarVector() {
        return (getAddressingMode() ==
          EPAXAddressingMode_SVE_Scalar_Plus_Vector);
    }

    bool DetailedInstruction::isMemOperandVectorImm() {
        return (getAddressingMode() == EPAXAddressingMode_SVE_Vector_Plus_Imm);
    }

    // Does this memory instruction load/store a scalable number of elements?
    // i.e., does this load to/store from a Z register?
    bool DetailedInstruction::isScalableMemop() {

        // If this is a load, check if the instruction ends with scalable
        // elements
        if (isLoad())
            return isResultNumberOfElementsScalable();

        // If this is a store, check if the instruction begins with scalable
        // elements
        if (isStore())
            return isInputNumberOfElementsScalable();

        ShouldNotArrive;
        return false;
    }

    void DetailedInstruction::instrumentWithSnippet(InstrumentationSnippet*
      snippet, bool makeDynamic, uint64_t dynamicKey) {
        //sanity check?
        InstrumentationPoint* instPt = getFunction()->getBinary()->
          instrumentInstruction(this, InsnPosition_after, makeDynamic,
          dynamicKey);
        if (!IS_VALID_PTR(instPt)) {
            EPAXOut("Didn't find inst point for " << getMemoryAddress()
              << ". Returning.");
            return;
        }
        snippet->insertInstructions(instPt);
    }

    /**********************************************************************
     *
     * InstrumentationInstruction
     *
     *********************************************************************/

    // Create Instrumentation Instruction from raw bytes
    InstrumentationInstruction::InstrumentationInstruction(const uint64_t a,
      const rawbyte_t* r, InstrumentationPoint* instPt)
        : InstructionBase(a, r),
          instrumentationPoint(instPt),
          relocatedInstruction(INVALID_PTR)
    {}

    // Create Instrumentation Instruction from vector of bytes
    InstrumentationInstruction::InstrumentationInstruction(const uint64_t a,
      std::vector<uint8_t>& insnBytes, InstrumentationPoint* instPt)
        : InstructionBase(a, insnBytes),
          instrumentationPoint(instPt),
          relocatedInstruction(INVALID_PTR)
    {}

    // Create an instrumentation insn from assembly
    InstrumentationInstruction* InstrumentationInstruction::
      createInstrumentationInstruction(std::string insnString, uint64_t
      insnAddr, InstrumentationPoint* instPt) {

        std::vector<uint8_t> insnBytes;
        if (insnString.rfind("0x", 0) == 0) {
            // parse string which should be in format:
            // 0xb1b2b3b4 where b1 is the first byte and so on
            insnBytes.push_back(stoi(insnString.substr(2,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(4,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(6,2), nullptr, 16));
            insnBytes.push_back(stoi(insnString.substr(8,2), nullptr, 16));
        } else {
            InstructionBase::assembleFromString(insnBytes, insnString,
              insnAddr);
        }

        return new InstrumentationInstruction(insnAddr, insnBytes, instPt);
    }

    // Create an instrumentation insn from a single instruction
    // For certain instruction types, we can just copy bytes over.
    // For other instruction types, we will have to regenerate assembly and
    // create the instruction from that.
    InstrumentationInstruction* InstrumentationInstruction::
      createInstrumentationInstruction(DetailedInstruction* insn, uint64_t
      insnAddr, InstrumentationPoint* instPt) {
        EPAXAssert(IS_VALID_PTR(insn), "Can't create instruction from another "
          "instruction if not given one.");

        // First, see if we can just copy the bytes over (or if we *have to* --
        // we currently cannot assemble SVE instructions).
        std::vector<uint8_t> insnBytes;

        // If the instruction cannot be assembled then we have to just copy the
        // bytes over
        if (!insn->isAssemblable()) {
            uint64_t tempAddr = insn->getMemoryAddress();
            // Maybe check for relative loads and stores too?
            // if we need to generate PCRelativeOffset, copying the raw bytes
            // wont work
            if (insn->generatesPCRelativeOffset()) {
                EPAXWarn("insn->addr: " << HEX(tempAddr))
                EPAXWarn("Have an SVE instruction that needs to be "
                  << "recreated with an offset from the PC, Keystone can't "
                  << "handle this at the moment, exiting");
                EPAXDie("createInstrumentationInstruction, sveop generates"
                  " PCRelative offset, dieing");
            } else {
                insn->getBytes(insnBytes);
            }
        } else if (!insn->generatesPCRelativeOffset() && !insn->isBranch())
            insn->getBytes(insnBytes);

        // If we copied bytes over, then create the instrumentation instruction
        // from that
        if (!insnBytes.empty()) {
            InstrumentationInstruction* newInsn = new 
              InstrumentationInstruction(insnAddr, insnBytes, instPt);
            newInsn->setRelocatedInstruction(insn);
            return newInsn;
        }

        // If we are still in this function, then we have to generate a string
        // and create the instruction from that string
        std::string insnString;
        if (insn->generatesPCRelativeOffset()) {
            insnString = insn->stringForAssembly(insnAddr);
        } else {
            insnString = insn->stringForAssembly(insn->getMemoryAddress());
        }
        // LDR and STR only allows a label within 0x100000
        if (insn->isLoad() || insn->isStore()) {
            if (insn->hasMemImmediate()) {
                int32_t opImm = insn->getMemOperandImmediate();
                if (insnAddr - opImm >= 0x100000) {
                    EPAXErr << "Loads and stores that "
                      " use a label can only access immediates within 12 bits "
                      " (4095). Trying to create an inst insn from a load/store " 
                      " immediate but the new location is greater than 12 bits "
                      " away. Need to implement a way around this?" << ENDL; 
                    EPAXErr << "New location = " << HEX(insnAddr) << ENDL;
                    EPAXErr << "Immediate = " << HEX(opImm) << ENDL;
                    EPAXErr << "Original instruction:" << ENDL;
                    insn->print();
                    EPAXDie("Can't create equivalent insn. Aborting.")
                }
            }
        }
        InstrumentationInstruction* newInsn = InstrumentationInstruction::
          createInstrumentationInstruction(insnString, insnAddr, instPt);
        newInsn->setRelocatedInstruction(insn);
        return newInsn;
    }

    DetailedInstruction* InstrumentationInstruction::getDetailedInstruction() {
        if (!isDetailed())
            ShouldNotArrive;
        return relocatedInstruction;
    }
}; // namespace EPAX
