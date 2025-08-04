/**
 * @file EPAXCommonInternal.hpp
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

#ifndef __EPAX_EPAXCommonInternal_hpp__
#define __EPAX_EPAXCommonInternal_hpp__

#ifdef HAVE_CONFIG_H
#include "Config.h"
#else
#error "Cannot continue without Config.h"
#endif

#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#ifdef HAVE_ARMV7_NATIVE
#include <sys/ptrace.h>
#include <sys/user.h>
#endif
#ifdef HAVE_ARMV8_NATIVE
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <linux/uio.h>
#endif
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>
#include <map>
#include <bitset>
#include <stack>
#include <set>
#include <algorithm>

#ifdef HAVE_CXX11
#include <unordered_map>
template<typename K, typename V> struct fastmap { typedef std::unordered_map<K, V> map; };
#else
template<typename K, typename V> struct fastmap { typedef std::map<K, V> map; };
#endif

#include "EPAXDefs.hpp"

#define INVALID_PTR (NULL)
#define IS_VALID_PTR(__p__) ((__p__ != INVALID_PTR))
#define MAX_STRING_SIZE (1024)
#define NAME_UNKNOWN "__unknown__"

#define EPAX_PREFACE "-EPAX- "
#define ENDL "\n"
#define TAB "\t"
#define DEC(__n__) std::dec << (__n__)
#define HEX(__n__) std::hex << "0x" << (__n__)

#define BACKTRACE_LIMIT 64
static void* _backtraceArray[BACKTRACE_LIMIT];
static size_t _backtraceSize;
static char** _backtraceStrings;
static int _arrayBacktraceIterator;

#define EPAXErr std::cerr << EPAX_PREFACE
#ifdef VERBOSE
#define EPAXOut(__msg__) std::cout << EPAX_PREFACE << __msg__ << ENDL;
#define EPAXWarn(__msg__) EPAXErr << " warning: " << __msg__ << ENDL;
#else
#define EPAXOut(__msg__)
#define EPAXWarn(__msg__)
#endif

#ifdef HAVE_EXECINFO_H
#include <execinfo.h>
#define EPAXAssert(__stmt__, __msg__)                                   \
    if (!(__stmt__)) { \
        _backtraceSize = backtrace(_backtraceArray, BACKTRACE_LIMIT); \
        _backtraceStrings = backtrace_symbols(_backtraceArray, _backtraceSize); \
        EPAXErr << "Assert failure: " << __PRETTY_FUNCTION__ << " at " \
        << __FILE__ << ":" << DEC(__LINE__) << ENDL; \
        EPAXErr << __msg__ << ENDL;                                     \
        for (_arrayBacktraceIterator = 0; _arrayBacktraceIterator < _backtraceSize; \
          _arrayBacktraceIterator++){ \
            EPAXErr << TAB << _backtraceStrings[_arrayBacktraceIterator] << ENDL; } \
        free(_backtraceStrings); \
        exit(1); }
#else // HAVE_EXECINFO_H
#define EPAXAssert(__stmt__, __msg__)                                   \
    if (!(__stmt__)){                                                   \
        EPAXErr << "Assert failure: " << __PRETTY_FUNCTION__ << " at "  \
        << __FILE__ << ":" << DEC(__LINE__) << ENDL;                    \
        EPAXErr << __msg__ << ENDL;                                     \
        exit(1); }
#endif // HAVE_EXECINFO_H


#define EPAXDie(__msg__) EPAXAssert(false, __msg__)
#define ShouldNotArrive EPAXDie("This function is not yet implemented")

#ifndef EPAX_VERSION
#define EPAX_VERSION "Version Not Found"
#endif

typedef enum {
    EPAXExportClass_undefined = 0,
    EPAXExportClass_BBL,
    EPAXExportClass_BIN,
    EPAXExportClass_CFG,
    EPAXExportClass_FLOW,
    EPAXExportClass_FUNC,
    EPAXExportClass_INSN,
    EPAXExportClass_INSTPT,
    EPAXExportClass_INSTFUNC,
    EPAXExportClass_LOOP,
    EPAXExportClass_REL,
    EPAXExportClass_SECT,
    EPAXExportClass_SYM,
    EPAXExportClass_VAR,
    EPAXExportClass_total
} EPAXExportClass;

class EPAXExport {
protected:
    EPAXExportClass expclass;
public:
    EPAXExport(EPAXExportClass cls) { expclass = cls; }
    virtual ~EPAXExport() {}

    EPAXExportClass getClass() { return expclass; }
}; // class EPAXExport

#define EPAXVerifyType(__type__, __obj__)\
    EPAXAssert(IS_VALID_PTR(__obj__), "invalid object (NULL) found instead of " # __type__);\
    EPAXAssert(__obj__->getClass() == EPAXExportClass_ ## __type__, "Non-" # __type__ << " object found");

#define __do_not_call__ EPAXAssert(false, "This function cannot be called.")
#define ALIGN_PWR2(__addr, __exp) (__addr & ~((1 << __exp) - 1))

typedef char rawbyte_t;

#define INVALID_ADDRESS (0x0)
#define ADDRESS_IS_THUMB(__a) ((__a & 0x1) == 1)

typedef enum InsnPosition_e : short {
    InsnPosition_before = 0,  // Execute insn before instrumentation
    InsnPosition_after,   // Execute insn after instrumentation
    InsnPosition_INVLD, // Invalid position
    InsnPosition_total    // # possible positions
} InsnPosition; // Where to position instrumented insn

// Notes on ordering:
// * In Instruction.cpp, we use < that BY_BIGGEST to imply a number of elements that
//   does not need to be "calculated" after the fact
// * In Instruction.cpp, we calculate BY HALF by subtracting 1 from the enum. This
//   should work as long as the elements are listed in increasing order
typedef enum EPAXNumElements_e : int {  // VL = SVE Vector Length
    EPAXNumElements_VL_BY_128 = 0, // numElements = VL/128
    EPAXNumElements_VL_BY_64,      // numElements = VL/64
    EPAXNumElements_VL_BY_32,      // numElements = VL/32
    EPAXNumElements_VL_BY_16,      // numElements = VL/16
    EPAXNumElements_VL_BY_8,       // numElements = VL/8
    EPAXNumElements_1,             // numElements = 1
    EPAXNumElements_2,             // numElements = 2
    EPAXNumElements_4,             // numElements = 4
    EPAXNumElements_8,             // numElements = 8
    EPAXNumElements_16,            // numElements = 16
    EPAXNumElements_32,            // numElements = 32
    EPAXNumElements_64,            // numElements = 64
    EPAXNumElements_BY_BIGGEST,    // numElements = Length/Biggest element size
    EPAXNumElements_BY_HALF,       // numElements = VAS/s (so for .d, it would be S)
    EPAXNumElements_INVALID,       // Invalid numElements
    EPAXNumElements_total
} EPAXNumElements; // Number of elements

typedef enum {
    EPAXRegister_xzr = 0,
    EPAXRegister_x0,
    EPAXRegister_x1,
    EPAXRegister_x2,
    EPAXRegister_x3,
    EPAXRegister_x4,
    EPAXRegister_x5,
    EPAXRegister_x6,
    EPAXRegister_x7,
    EPAXRegister_x8,
    EPAXRegister_x9,
    EPAXRegister_x10,
    EPAXRegister_x11,
    EPAXRegister_x12,
    EPAXRegister_x13,
    EPAXRegister_x14,
    EPAXRegister_x15,
    EPAXRegister_x16,
    EPAXRegister_x17,
    EPAXRegister_x18,
    EPAXRegister_x19,
    EPAXRegister_x20,
    EPAXRegister_x21,
    EPAXRegister_x22,
    EPAXRegister_x23,
    EPAXRegister_x24,
    EPAXRegister_x25,
    EPAXRegister_x26,
    EPAXRegister_x27,
    EPAXRegister_x28,
    EPAXRegister_x29,
    EPAXRegister_x30,
    EPAXRegister_sp,
    EPAXRegister_wzr,
    EPAXRegister_w0,   // 34
    EPAXRegister_w1,
    EPAXRegister_w2,
    EPAXRegister_w3,
    EPAXRegister_w4,
    EPAXRegister_w5,
    EPAXRegister_w6,
    EPAXRegister_w7,
    EPAXRegister_w8,
    EPAXRegister_w9,
    EPAXRegister_w10,
    EPAXRegister_w11,
    EPAXRegister_w12,
    EPAXRegister_w13,
    EPAXRegister_w14,
    EPAXRegister_w15,
    EPAXRegister_w16,
    EPAXRegister_w17,
    EPAXRegister_w18,
    EPAXRegister_w19,
    EPAXRegister_w20,
    EPAXRegister_w21,
    EPAXRegister_w22,
    EPAXRegister_w23,
    EPAXRegister_w24,
    EPAXRegister_w25,
    EPAXRegister_w26,
    EPAXRegister_w27,
    EPAXRegister_w28,
    EPAXRegister_w29,
    EPAXRegister_w30,  // 64
    EPAXRegister_wsp,  // 65
    EPAXRegister_p0,   // 66
    EPAXRegister_p1,
    EPAXRegister_p2,
    EPAXRegister_p3,
    EPAXRegister_p4,
    EPAXRegister_p5,
    EPAXRegister_p6,
    EPAXRegister_p7,
    EPAXRegister_p8,
    EPAXRegister_p9,
    EPAXRegister_p10,
    EPAXRegister_p11,
    EPAXRegister_p12,
    EPAXRegister_p13,
    EPAXRegister_p14,
    EPAXRegister_p15,   // 81
    EPAXRegister_z0,    // 82
    EPAXRegister_z1,
    EPAXRegister_z2,
    EPAXRegister_z3,
    EPAXRegister_z4,
    EPAXRegister_z5,
    EPAXRegister_z6,
    EPAXRegister_z7,
    EPAXRegister_z8,
    EPAXRegister_z9,
    EPAXRegister_z10,
    EPAXRegister_z11,
    EPAXRegister_z12,
    EPAXRegister_z13,
    EPAXRegister_z14,
    EPAXRegister_z15,
    EPAXRegister_z16,
    EPAXRegister_z17,
    EPAXRegister_z18,
    EPAXRegister_z19,
    EPAXRegister_z20,
    EPAXRegister_z21,
    EPAXRegister_z22,
    EPAXRegister_z23,
    EPAXRegister_z24,
    EPAXRegister_z25,
    EPAXRegister_z26,
    EPAXRegister_z27,
    EPAXRegister_z28,
    EPAXRegister_z29,
    EPAXRegister_z30,
    EPAXRegister_z31,       // 113
    EPAXRegister_INVALID,   // 114
    EPAXRegister_total
} EPAXRegister;

#define X_MAX EPAXRegister_x30
#define W_MAX EPAXRegister_w30
#define P_MAX EPAXRegister_p15
#define Z_MAX EPAXRegister_z31
#define IS_X_REG(__reg) (EPAXRegister_xzr <= __reg && __reg <= X_MAX)
#define IS_X_OR_SP_REG(__reg) (IS_X_REG(__reg) || __reg == EPAXRegister_sp)
#define IS_W_REG(__reg) (EPAXRegister_wzr <= __reg && __reg <= W_MAX)
#define IS_P_REG(__reg) (EPAXRegister_p0 <= __reg && __reg <= P_MAX)
#define IS_Z_REG(__reg) (EPAXRegister_z0 <= __reg && __reg <= Z_MAX)
#define IS_VALID_REG(__reg) (__reg != EPAXRegister_INVALID)
#define EPAX_X_REG(__num) ((EPAXRegister) (EPAXRegister_x0 + __num))
#define EPAX_W_REG(__num) ((EPAXRegister) (EPAXRegister_w0 + __num))
#define EPAX_P_REG(__num) ((EPAXRegister) (EPAXRegister_p0 + __num))
#define EPAX_Z_REG(__num) ((EPAXRegister) (EPAXRegister_z0 + __num))
#define GET_X_REG_NUM(__reg) (__reg - EPAXRegister_x0)
#define GET_W_REG_NUM(__reg) (__reg - EPAXRegister_w0)
#define GET_P_REG_NUM(__reg) (__reg - EPAXRegister_p0)
#define GET_Z_REG_NUM(__reg) (__reg - EPAXRegister_z0)

namespace EPAX {
    extern const char* EPAXNumElementsString[EPAXNumElements_total];
    extern const char* EPAXRegisterString[EPAXRegister_total];
    char* EPAXGetGitVersion();
};

#endif // __EPAX_EPAXCommonInternal_hpp__
