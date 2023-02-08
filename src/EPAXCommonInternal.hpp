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
    if (!(__stmt__)){ _backtraceSize = backtrace(_backtraceArray, BACKTRACE_LIMIT); _backtraceStrings = backtrace_symbols(_backtraceArray, _backtraceSize); \
        EPAXErr << "Assert failure: " << __PRETTY_FUNCTION__ << " at " << __FILE__ << ":" << DEC(__LINE__) << ENDL; \
        EPAXErr << __msg__ << ENDL;                                     \
        for (_arrayBacktraceIterator = 0; _arrayBacktraceIterator < _backtraceSize; _arrayBacktraceIterator++){ EPAXErr << TAB << _backtraceStrings[_arrayBacktraceIterator] << ENDL; } \
        free(_backtraceStrings);                                        \
        exit(1); }
#else // HAVE_EXECINFO_H
#define EPAXAssert(__stmt__, __msg__)                                 \
    if (!(__stmt__)){                                                   \
        EPAXErr << "Assert failure: " << __PRETTY_FUNCTION__ << " at " << __FILE__ << ":" << DEC(__LINE__) << ENDL; \
        EPAXErr << __msg__ << ENDL;                                   \
        exit(1); }
#endif // HAVE_EXECINFO_H


#define EPAXDie(__msg__) EPAXAssert(false, __msg__)
#define ShouldNotArrive EPAXDie("This function is not yet implemented")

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

typedef enum {
    EPAXRegister_x0 = 0,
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
    EPAXRegister_INVALID,
    EPAXRegister_total
} EPAXRegister;

#endif // __EPAX_EPAXCommonInternal_hpp__
