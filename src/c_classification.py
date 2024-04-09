#!/usr/bin/env python
#/**
# * @file c_classification.py
# *
# * @section LICENSE
# * This file is part of the EPAX toolkit.
# * 
# * Copyright (c) 2013, EP Analytics, Inc.
# * All rights reserved.
# * 
# * This program is free software: you can redistribute it and/or modify
# * it under the terms of the GNU General Public License as published by
# * the Free Software Foundation, either version 3 of the License, or
# * (at your option) any later version.
# *
# * This program is distributed in the hope that it will be useful,
# * but WITHOUT ANY WARRANTY; without even the implied warranty of
# * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# * GNU General Public License for more details.
# *
# * You should have received a copy of the GNU General Public License
# * along with this program.  If not, see <http://www.gnu.org/licenses/>.
# *
# */
# If the classification.csv file is modified, this code generator will 
# need to be modified as well. Classification assumes 1s and 0s

import getopt
import sys
import os
import string

def file_exists(f):
    if os.path.isfile(f):
        return True
    return False

def error_die(msg=''):
    if msg != '':
        print('error: ' + str(msg))
    sys.exit(1)

def print_usage(msg=''):
    print('usage: ' + str(sys.argv[0]) + ' <Classification.csv> <EPAX_c++_Classification>')
    error_die(msg)

def char_range(c1, c2):
    for c in xrange(ord(c1), ord(c2)+1):
        yield chr(c)

def main():
    if len(sys.argv) != 3:
        print_usage('exactly 2 arguments required')

    if not file_exists(sys.argv[1]):
        print_usage('file cannot be found: ' + str(sys.argv[1]))

    outp = open(sys.argv[2], 'w')

    # Next, write each part of the file
    printHeader(outp)

    outp.write('    EPAXInstruction CapstoneInstructionV8::getEPAXInstruction'
        + '(){\n')
    outp.write('        unsigned int id = info->id;\n')
    outp.write('        switch (id) {\n')
    outp.write('        case ARM64_INS_ADD:\n')
    outp.write('            return EPAXInstruction_add;\n')
    outp.write('        case ARM64_INS_ADRP:\n')
    outp.write('            return EPAXInstruction_adrp;\n')
    outp.write('        case ARM64_INS_B:\n')
    outp.write('        {\n')
    outp.write('            PredCondition condition = CapstoneToPredCondition'
        + '(\n')
    outp.write('              info->detail->arm64.cc);\n')
    outp.write('            if (condition == PredCondition_AL ||\n')
    outp.write('              condition == PredCondition_INVALID)\n')
    outp.write('                return EPAXInstruction_b;\n')
    outp.write('            return EPAXInstruction_b_cond;\n')
    outp.write('        }\n')
    outp.write('        case ARM64_INS_BL:\n')
    outp.write('            return EPAXInstruction_bl;\n')
    outp.write('        case ARM64_INS_BLR:\n')
    outp.write('            return EPAXInstruction_blr;\n')
    outp.write('        case ARM64_INS_BR:\n')
    outp.write('            return EPAXInstruction_br;\n')
    outp.write('        case ARM64_INS_CBNZ:\n')
    outp.write('            return EPAXInstruction_cbnz;\n')
    outp.write('        case ARM64_INS_CBZ:\n')
    outp.write('            return EPAXInstruction_cbz;\n')
    outp.write('        case ARM64_INS_CMP:\n')
    outp.write('            return EPAXInstruction_cmp;\n')
    outp.write('        case ARM64_INS_FADD:\n')
    outp.write('            return EPAXInstruction_fadd;\n')
    outp.write('        case ARM64_INS_FCVTAS:\n')
    outp.write('            return EPAXInstruction_fcvtas;\n')
    outp.write('        case ARM64_INS_LD1D:\n')
    outp.write('            return EPAXInstruction_ld1d;\n')
    outp.write('        case ARM64_INS_LDR:\n')
    outp.write('            return EPAXInstruction_ldr;\n')
    outp.write('        case ARM64_INS_NOP:\n')
    outp.write('            return EPAXInstruction_nop;\n')
    outp.write('        case ARM64_INS_RET:\n')
    outp.write('            return EPAXInstruction_ret;\n')
    outp.write('        case ARM64_INS_ST1D:\n')
    outp.write('            return EPAXInstruction_st1d;\n')
    outp.write('        case ARM64_INS_ST2D:\n')
    outp.write('            return EPAXInstruction_st2d;\n')
    outp.write('        case ARM64_INS_TBNZ:\n')
    outp.write('            return EPAXInstruction_tbnz;\n')
    outp.write('        case ARM64_INS_TBZ:\n')
    outp.write('            return EPAXInstruction_tbz;\n')
    outp.write('        }\n')

    outp.write('        return EPAXInstruction_INVALID;\n')
    outp.write('    }\n\n')

    printEOF(outp)
    
    outp.close()


def printHeader(outp):
    outp.write('/* automatically generated via `' + ' '.join(sys.argv) + '\' */\n\n\n')
    outp.write('/**\n')
    outp.write(' * @file CapstoneClassification.cpp\n')
    outp.write(' *\n')
    outp.write(' * @section LICENSE\n')
    outp.write(' * This file is part of the EPAX toolkit.\n')
    outp.write(' * \n')
    outp.write(' * Copyright (c) 2013, EP Analytics, Inc.\n')
    outp.write(' * All rights reserved.\n')
    outp.write(' * \n')
    outp.write(' * This program is free software: you can redistribute it and/or modify\n')
    outp.write(' * it under the terms of the GNU General Public License as published by\n')
    outp.write(' * the Free Software Foundation, either version 3 of the License, or\n')
    outp.write(' * (at your option) any later version.\n')
    outp.write(' *\n')
    outp.write(' * This program is distributed in the hope that it will be useful,\n')
    outp.write(' * but WITHOUT ANY WARRANTY; without even the implied warranty of\n')
    outp.write(' * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the\n')
    outp.write(' * GNU General Public License for more details.\n')
    outp.write(' *\n')
    outp.write(' * You should have received a copy of the GNU General Public License\n')
    outp.write(' * along with this program.  If not, see <http://www.gnu.org/licenses/>.\n')
    outp.write(' *\n')
    outp.write(' */\n\n')
    outp.write('#if HAVE_CAPSTONE\n\n')
    outp.write('#include \"EPAXCommonInternal.hpp\"\n')
    outp.write('#include \"BaseClass.hpp\"\n')
    outp.write('#include \"Instruction.hpp\"\n')
    outp.write('#include \"CapstoneInstruction.hpp\"\n')
    outp.write('#include \"InstructionTable.hpp\"\n')
    outp.write('#include \"Section.hpp\"\n')
    outp.write('#include \"Symbol.hpp\"\n')
    outp.write('#include \"Function.hpp\"\n')
    outp.write('\nextern \"C\" {\n')
    outp.write('#include \"capstone.h\"\n')
    outp.write('};\n\n')
    outp.write('namespace EPAX {\n\n')

def printEOF(outp):
    outp.write('\n\n} // namespace EPAX\n\n')
    outp.write('#endif')

def printV8HelperFunction(outp, mnemonics, funcName):
    outp.write('    bool CapstoneInstructionV8::' + funcName + '(){\n')
    if len(mnemonics) > 0:
        outp.write('        unsigned int id = info->id;\n')
        outp.write('        switch (id) {\n')
        for mnemonic in mnemonics:
            outp.write('        case ARM64_INS_' + mnemonic + ':\n')
        outp.write('            return true;\n')
        outp.write('        }\n')

    outp.write('        return false;\n')
    outp.write('    }\n\n')

if __name__ == '__main__':
    main()
