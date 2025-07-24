#
# Process this file with autoconf to produce a configure script.

AC_PREREQ([2.63])
AC_INIT([EPAX], [VERSION], [allysonc@epanalytics.com])
# the presence of install-sh is required to configure a subdirectory
# It doesn't actually do anything, but autoreconf is buggy 
AC_CONFIG_AUX_DIR([config])
AC_CONFIG_SRCDIR([include/EPAX.hpp])
AC_CONFIG_MACRO_DIR([m4])
m4_include([m4/ax_python.m4])
m4_include([m4/ax_cxx_compile_stdcxx_11.m4])

AC_LANG([C++])

AC_CONFIG_HEADERS([src/Config.h])

# Checks for programs.
AC_PROG_CC
AC_PROG_CXX
AC_PROG_CPP

# c++11, for unordered_map
AX_CXX_COMPILE_STDCXX_11([],[optional])
CXX11_DEFS=""
if test "$HAVE_CXX11" == "1"; then
   CXX11_DEFS="-DHAVE_CXX11"
fi
AC_SUBST(CXX11_DEFS)

# check for working python to collect line information
AC_ARG_WITH(lineinfo, [allow build without line information], allow_noline=yes, allow_noline=no)

AX_PYTHON()
PYTHON_FULL_PATH=$(which $PYTHON_BIN)
HAVE_LINEINFO=1
if test "$PYTHON_FULL_PATH" == ""; then
   AC_MSG_WARN($PYTHON_BIN cannot be resolved and line information will not be supported)
   if test "$allow_noline" == "no"; then
      AC_MSG_ERROR(Use --without-lineinfo to allow build to proceed)
   else
      AC_WARN([Building without line information support])
      HAVE_LINEINFO=0
   fi
else
   EPAX_CONFIG_CHECK=1 $PYTHON_FULL_PATH $(pwd)/etc/epax_lineinfo_lookup.py $(pwd)/external/pyelftools/
   pyres=$?
   if test "$pyres" != "0"; then
      AC_MSG_WARN(Your python does not support pyelftools)
      if test "$allow_noline" == "no"; then
         AC_MSG_ERROR(Use --without-lineinfo to allow build to proceed)
      else
         AC_WARN([Building without line information support])
         HAVE_LINEINFO=0
      fi
   fi
fi

AC_SUBST(PYTHON_FULL_PATH)
AC_SUBST(HAVE_LINEINFO)

# Checks for library functions.
#AC_FUNC_MALLOC
#AC_CHECK_FUNCS([bzero memset])

DISASM_INCLUDE=""
DISASM_LIBDIR=""
DISASM_LINK=""
DISASM_SOURCE=""
CAPSTONE_HOME=""
BUILD_CAPSTONE=""

# If user wants to set their own capstone
AC_ARG_WITH(capstone, [AS_HELP_STRING([--with-capstone=<path>],
  [path to capstone installation])], [capstone=$withval],)

# Check for disassembler. If none set, use default capstone
if test "$capstone" == ""; then
    capstone="$(pwd)/external/capstone"
fi

AC_CHECK_HEADER([$capstone/include/capstone/capstone.h],
  [DISASM_INCLUDE=-I$capstone/include/capstone DISASM_LIBDIR=$capstone
  DISASM_LINK="-L$capstone -lcapstone" DISASM_SOURCE=CAPSTONE
  CAPSTONE_HOME=$capstone BUILD_CAPSTONE=yes],
  [AC_MSG_ERROR($capstone/include/capstone/capstone.h not found)])
AC_CHECK_HEADER([$capstone/include/capstone/arm.h],,
  [AC_MSG_ERROR($capstone/include/capstone/arm.h not found)])
AC_CHECK_HEADER([$capstone/include/capstone/aarch64.h],,
  [AC_MSG_ERROR($capstone/include/capstone/aarch64.h not found)])

AC_SUBST(DISASM_INCLUDE)
AC_SUBST(DISASM_LIBDIR)
AC_SUBST(DISASM_LINK)
AC_SUBST(DISASM_SOURCE)
AC_SUBST(CAPSTONE_HOME)
AC_SUBST(BUILD_CAPSTONE)

# The Assembler
ASM_INCLUDE=""
ASM_LIBDIR=""
ASM_LINK=""
ASM_SOURCE=""
KEYSTONE_BUILD=""
BUILD_KEYSTONE=""

# Check if user sets keystone
AC_ARG_WITH(keystone, [AS_HELP_STRING([--with-keystone=<path>],
  [path to keystone installation])], [keystone=$withval  
  AC_CHECK_HEADER([$keystone/include/keystone/keystone.h],
  [ASM_INCLUDE=-I$keystone/include ASM_LIBDIR="$keystone/lib"
  ASM_LINK="-L$keystone/lib -lkeystone" ASM_SOURCE=KEYSTONE
  KEYSTONE_BUILD=$keystone BUILD_KEYSTONE=yes],
  [AC_MSG_ERROR($keystone/include/keystone/keystone.h not found)])],)

# If no assembler set, use the default keystone
if test "$keystone" == ""; then
  keystone="$(pwd)/external/keystone/build"
  # If using default, then keystone is probably not built yet, so 
  # use the general include
  AC_CHECK_HEADER([$keystone/../include/keystone/keystone.h],
    [ASM_INCLUDE=-I$keystone/include ASM_LIBDIR="$keystone/lib"
    ASM_LINK="-L$keystone/lib -lkeystone" ASM_SOURCE=KEYSTONE
    KEYSTONE_BUILD=$keystone BUILD_KEYSTONE=yes],
  [AC_MSG_ERROR($keystone/../include/keystone/keystone.h not found)])
fi

AC_SUBST(ASM_INCLUDE)
AC_SUBST(ASM_LIBDIR)
AC_SUBST(ASM_LINK)
AC_SUBST(ASM_SOURCE)
AC_SUBST(KEYSTONE_BUILD)
AC_SUBST(BUILD_KEYSTONE)

# Boost is required for the epaxtool library
AC_ARG_WITH(boost, [AS_HELP_STRING([--with-boost=<path>],
  [path to boost installation])], [boost=$withval],)

# If boost not set, then check for it in default places
if test "$boost" == ""; then
    AC_CHECK_HEADER([boost/program_options.hpp],
      [BOOST_INCLUDE=" " BOOST_LINK=" -l boost_program_options "],
      [AC_MSG_ERROR(boost/program_options.hpp not found)])
else
    # If boost is set, then temporarily update flags to do check
    BOOST_INCLUDE=" -I$boost/include "
    BOOST_LINK=" -L$boost/lib -l boost_program_options "

    SAVED_CPPFLAGS="$CPPFLAGS"
    CPPFLAGS="$CPPFLAGS $BOOST_INCLUDE"
    AC_CHECK_HEADER([$boost/include/boost/program_options.hpp], [],
      [AC_MSG_ERROR($boost/include/boost/program_options.hpp not found)])
    # Restore flags
    CPPFLAGS="$SAVED_CPPFLAGS"
fi

AC_SUBST(BOOST_INCLUDE)
AC_SUBST(BOOST_LINK)

AC_ARG_WITH(epax_tools, [AS_HELP_STRING([--with-epax-tools=<path>],
  [specify path to epax tools])], [epax_tools=$withval], [epax_tools=default])

if test "x$epax_tools" == "xdefault"; then
    AC_MSG_CHECKING([for epax-tools submodule])
    if test -f "external/epax-tools/src/vecMeterTool.cpp"; then
        AC_MSG_RESULT([found])
    else
        AC_MSG_RESULT([not found])
        epax_tools="no"
        AC_MSG_NOTICE([Could not find the epax-tools submodule. Continuing without it])
    fi
fi

# If user has epax_tools, we will check if they have disabled pebil repos.
# Epax-tools will be in charge of configuring, building, etc, but it will 
# be helpful for the environment if epax knows about it
AC_ARG_ENABLE(pebil_libs, [AC_HELP_STRING([--disable-pebil-libs],
  [do not use/compile EPA instrumentation libraries or EP Analytics PEBIL tools
  (if epax-tools enabled) @<:@default=yes@:>@])], [pebil_libs_ok=$enableval], 
  [pebil_libs_ok=yes])
EPAX_PEBIL_AVAILABLE="no"
EPA_PEBIL_TOOLS_PATH=""
EPA_INST_LIBS_PATH=""
EPA_INST_LIBS_INCLUDE=""
if test "x$pebil_libs_ok" != "xno"; then
    EPAX_PEBIL_AVAILABLE="yes"
    EPA_PEBIL_TOOLS_PATH="$(pwd)/external/epa-pebil-tools"
    EPA_INST_LIBS_PATH="$(pwd)/external/epa-inst-libs"
    EPA_INST_LIBS_INCLUDE="-DHAVE_EPA_INST_LIBS -I\${INST_LIBS_ROOT}"
fi

# Set where to place bins and libs produced by epa-inst-libs
INST_LIBS_LIBDIR="\$(EPAX_ROOT)/lib"
INST_LIBS_BINDIR="\$(EPAX_ROOT)/bin"

# Set that our instrumentation tool is EPAX
INST_TOOL_FLAGS="-DEPAX_INST_TOOL"

EPAX_TOOLS_INCLUDE=""
if test "x$epax_tools" != "xno"; then
    if test "x$epax_tools" == "xdefault"; then
        BUILD_EPAX_TOOLS="yes"
        EPAX_TOOLS_HOME="$(pwd)/external/epax-tools"
        AC_CONFIG_SUBDIRS([external/epax-tools])
        EPAX_TOOLS_INCLUDE="-DHAVE_EPAX_TOOLS -I$EPAX_TOOLS_HOME/src" 
    else
        BUILD_EPAX_TOOLS="no"
        EPAX_TOOLS_HOME="$epax-tools"
        EPAX_TOOLS_INCLUDE="-DHAVE_EPAX_TOOLS -I$EPAX_TOOLS_HOME/src"
    fi
else
    BUILD_EPAX_TOOLS="no"
    EPAX_TOOLS_HOME=""
fi
AC_SUBST(BUILD_EPAX_TOOLS)
AC_SUBST(EPAX_TOOLS_HOME)
AC_SUBST(EPAX_TOOLS_INCLUDE)
AC_SUBST(EPAX_PEBIL_AVAILABLE)
AC_SUBST(EPA_PEBIL_TOOLS_PATH)
AC_SUBST(EPA_INST_LIBS_PATH)
AC_SUBST(EPA_INST_LIBS_INCLUDE)

# Assume SVE instructions
AC_ARG_ENABLE(sve-insns, [AS_HELP_STRING([--disable-sve-insns], 
  [Do not instrument with sve instructions (Default: assumes sve insns!)])])

AS_IF([test "x$enable_sve_insns" == "xno"], 
  [CXXFLAGS="${CXXFLAGS} -DASSUME_NOT_SVE"])

# Assume verbose mode
AC_ARG_ENABLE(verbose, [AS_HELP_STRING([--disable-verbose], 
  [Turn off verbose mode])])

AS_IF([test "x$enable_verbose" != "xno"], 
  [CXXFLAGS="${CXXFLAGS} -DVERBOSE"])

# Assume release build
AC_ARG_ENABLE(debug, [AS_HELP_STRING([--enable-debug],
  [Turn on debug mode])])

AS_IF([test "x$enable_debug" == "xyes"],
  [CXXFLAGS="${CXXFLAGS} -DDEBUG"])

# Assume regular address stream
SLIM_STATS=""
AC_ARG_ENABLE(memtrace, [AS_HELP_STRING([--enable-memtrace],
  [Switch to mem trace mode])])

AS_IF([test "x$enable_memtrace" == "xyes"],
  [SLIM_STATS="-DSLIMSTATS"])
AC_SUBST(SLIM_STATS)

# Configure unittests by default
AC_ARG_ENABLE(unittests, [AS_HELP_STRING([--disable-unittests], 
  [Do not configure unittests (in external/epax-unittests)])],
  [unittests=$enableval], [unittests=yes])

if test "x$unittests" == "xyes"; then
    AC_CONFIG_SUBDIRS([external/epax-unittests])
fi

# for Elf
AC_CHECK_HEADERS([elf.h])

# for all platforms
AC_CHECK_HEADERS([execinfo.h])
AC_CHECK_HEADERS([stdint.h stdlib.h stddef.h string.h sys/ptrace.h sys/user.h errno.h sys/types.h sys/wait.h unistd.h],,AC_ERROR("required C header file missing"))
AC_CHECK_HEADERS([iostream iomanip fstream string vector map],,AC_ERROR("required C++ header file missing"))

AC_MSG_CHECKING([sys/user.h has struct user_regs])
AC_TRY_RUN([
#include <sys/user.h>
struct user_regs u;
int main() { return 0; }
],[AC_MSG_RESULT([yes])
CXXFLAGS="${CXXFLAGS} -DHAVE_ARMV7_NATIVE"],
[AC_MSG_RESULT([no])
AC_WARN([sys/user.h lacks struct user_regs. we are assuming you are not on an ARMv7 platform and will disable runtime functionality])])

AC_MSG_CHECKING([asm/ptrace.h has struct user_pt_regs])
AC_TRY_RUN([
#include <sys/ptrace.h>
#include <asm/ptrace.h>
#include <linux/uio.h>
struct iovec i;
struct user_pt_regs u;
int main() { return 0; }
],[AC_MSG_RESULT([yes])
CXXFLAGS="${CXXFLAGS} -DHAVE_ARMV8_NATIVE"],
[AC_MSG_RESULT([no])
AC_WARN([asm/ptrace.h lacks struct user_pt_regs. we are assuming you are not on an ARMv8 platform and will disable runtime functionality])])

# Export flags to subprojects
export ASM_INCLUDE
export ASM_LINK
export ASM_SOURCE
export BOOST_INCLUDE
export BOOST_LINK
export DISASM_INCLUDE
export DISASM_LINK
export DISASM_SOURCE
export INST_LIBS_BINDIR
export INST_LIBS_LIBDIR
export INST_TOOL_FLAGS
export SLIM_STATS

# Checks for typedefs, structures, and compiler characteristics.
AC_HEADER_STDBOOL
AC_C_INLINE
AC_TYPE_INT8_T
AC_TYPE_INT16_T
AC_TYPE_INT32_T
AC_TYPE_INT64_T
AC_TYPE_SIZE_T
AC_TYPE_UINT8_T
AC_TYPE_UINT16_T
AC_TYPE_UINT32_T
AC_TYPE_UINT64_T

AC_CONFIG_FILES([Makefile
                 src/Makefile
                 tools/Makefile
                 examples/Makefile
                 env/bashrc
                 env/cshrc
                 src/EPAXDefs.hpp])
AC_OUTPUT
chmod +x etc/epax_lineinfo_lookup.py
