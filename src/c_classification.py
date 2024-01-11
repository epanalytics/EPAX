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

    inp = open(sys.argv[1], 'r')
    outp = open(sys.argv[2], 'w')

    # create a list of mnemonics for each column
    type_int = []
    type_fp = []
    type_poly = []
    reg_int = []
    reg_scalar = []
    reg_element = []
    reg_vector = []
    reg_predicate = []
    branch_conditional = []
    branch_unconditional = []
    branch_functionCall = []
    mem_load = []
    mem_store = []
    mem_prefetch = []
    mem_single = []
    mem_pair = []
    mem_multiple = []
    mem_hint = []
    mem_atomic = []
    alu_addSub = []
    alu_multiply = []
    alu_divide = []
    alu_compare = []
    alu_logic = []
    alu_minMax = []
    alu_sqrt = []
    alu_permute = []
    alu_reduction = []
    alu_other = []
    help_move = []
    help_bitLogic = []
    help_convert = []
    help_addrGen = []
    help_other = []
    aliases = []

    for line in inp:
        line = line.strip()
        toks = line.split(',')
        if len(toks) != 36:
            error_die("Code gen assumes that there are 35 columns in the "
              "classification.csv file. If you have added/removed columns "
              "you need to update the code generator.")
        # If the first line, unnecessary. Could potentially do some sanity
        # checking here
        if toks[0] == 'Mnemonic':
            continue
        if toks[1] != '':
            type_int.append(toks[0])
        if toks[2] != '':
            type_fp.append(toks[0])
        if toks[3] != '':
            type_poly.append(toks[0])
        if toks[4] != '':
            reg_int.append(toks[0])
        if toks[5] != '':
            reg_scalar.append(toks[0])
        if toks[6] != '':
            reg_element.append(toks[0])
        if toks[7] != '':
            reg_vector.append(toks[0])
        if toks[8] != '':
            reg_predicate.append(toks[0])
        if toks[9] != '':
            branch_conditional.append(toks[0])
        if toks[10] != '':
            branch_unconditional.append(toks[0])
        if toks[11] != '':
            branch_functionCall.append(toks[0])
        if toks[12] != '':
            mem_load.append(toks[0])
        if toks[13] != '':
            mem_store.append(toks[0])
        if toks[14] != '':
            mem_prefetch.append(toks[0])
        if toks[15] != '':
            mem_single.append(toks[0])
        if toks[16] != '':
            mem_pair.append(toks[0])
        if toks[17] != '':
            mem_multiple.append(toks[0])
        if toks[18] != '':
            mem_hint.append(toks[0])
        if toks[19] != '':
            mem_atomic.append(toks[0])
        if toks[20] != '':
            alu_addSub.append(toks[0])
        if toks[21] != '':
            alu_multiply.append(toks[0])
        if toks[22] != '':
            alu_divide.append(toks[0])
        if toks[23] != '':
            alu_compare.append(toks[0])
        if toks[24] != '':
            alu_logic.append(toks[0])
        if toks[25] != '':
            alu_minMax.append(toks[0])
        if toks[26] != '':
            alu_sqrt.append(toks[0])
        if toks[27] != '':
            alu_permute.append(toks[0])
        if toks[28] != '':
            alu_reduction.append(toks[0])
        if toks[29] != '':
            alu_other.append(toks[0])
        if toks[30] != '':
            help_move.append(toks[0])
        if toks[31] != '':
            help_bitLogic.append(toks[0])
        if toks[32] != '':
            help_convert.append(toks[0])
        if toks[33] != '':
            help_addrGen.append(toks[0])
        if toks[34] != '':
            help_other.append(toks[0])
        if toks[35] != '':
            aliases.append(toks[0])
        
    inp.close()

    # Next, write each part of the file
    printHeader(outp)

    outp.write('    EPAXInstruction CapstoneInstructionV8::getEPAXInstruction'
        + '(){\n')
    outp.write('        unsigned int id = info->id;\n')
    outp.write('        switch (id) {\n')
    outp.write('        case ARM64_INS_ABS:\n')
    outp.write('            return EPAXInstruction_abs;\n')
    outp.write('        case ARM64_INS_ADC:\n')
    outp.write('            return EPAXInstruction_adc;\n')
    outp.write('        case ARM64_INS_ADD:\n')
    outp.write('            return EPAXInstruction_add;\n')
    outp.write('        }\n')

    outp.write('        return EPAXInstruction_INVALID;\n')
    outp.write('    }\n\n')

    printV8HelperFunction(outp, type_fp, "isFPTypeHelper")
    printV8HelperFunction(outp, type_poly, "isPolyTypeHelper")

    printV8HelperFunction(outp, branch_conditional, "isConditionalBranchHelper")
    printV8HelperFunction(outp, branch_unconditional, 
      "isUnconditionalBranchHelper")
    printV8HelperFunction(outp, branch_functionCall, "isFunctionCallHelper")

    printV8HelperFunction(outp, mem_load, "isLoadHelper")
    printV8HelperFunction(outp, mem_store, "isStoreHelper")
    printV8HelperFunction(outp, mem_prefetch, "isPrefetchHelper")
    printV8HelperFunction(outp, mem_single, "isSingleMemopHelper")
    printV8HelperFunction(outp, mem_pair, "isPairMemopHelper")
    printV8HelperFunction(outp, mem_multiple, "isMultipleMemopHelper")
    printV8HelperFunction(outp, mem_hint, "isHintMemopHelper")
    printV8HelperFunction(outp, mem_atomic, "isAtomicMemopHelper")

    printV8HelperFunction(outp, alu_addSub, "isAddSubHelper")
    printV8HelperFunction(outp, alu_multiply, "isMultiplyHelper")
    printV8HelperFunction(outp, alu_divide, "isDivideHelper")
    printV8HelperFunction(outp, alu_compare, "isCompareHelper")
    printV8HelperFunction(outp, alu_logic, "isLogicHelper")
    printV8HelperFunction(outp, alu_minMax, "isMinMaxHelper")
    printV8HelperFunction(outp, alu_sqrt, "isSqrtHelper")
    printV8HelperFunction(outp, alu_permute, "isPermuteHelper")
    printV8HelperFunction(outp, alu_reduction, "isReductionHelper")
    printV8HelperFunction(outp, alu_other, "isOtherALUOpHelper")
    
    printV8HelperFunction(outp, help_move, "isMoveHelperOpHelper")
    printV8HelperFunction(outp, help_bitLogic, "isBitLogicHelperOpHelper")
    printV8HelperFunction(outp, help_convert, "isConversionHelperOpHelper")
    printV8HelperFunction(outp, help_addrGen, "isAddrGenHelperOpHelper")
    printV8HelperFunction(outp, help_other, "isOtherHelperOpHelper")

    printV8HelperFunction(outp, aliases, "isAliasHelper")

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
