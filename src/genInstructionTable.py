#!/usr/bin/env python
#/**
# * @file genInstructionTable.py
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

import getopt
import json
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
    print('usage: ' + str(sys.argv[0]) + ' <InsnDictionary.json>')
    error_die(msg)

def char_range(c1, c2):
    for c in xrange(ord(c1), ord(c2)+1):
        yield chr(c)

def main():
    if len(sys.argv) != 2:
        print_usage('exactly 1 argument required')

    # Read the json file
    if not file_exists(sys.argv[1]):
        print_usage('file cannot be found: ' + str(sys.argv[1]))
    jsonFile = sys.argv[1]
    inp = open(jsonFile, 'r')
    baseJson = json.loads(inp.read())

    # Create our auto-generated files
    headerFile = open("InstructionTable.hpp", 'w')
    tableFile = open("InstructionTable.cpp", 'w')
    capstoneFile = open("CapstoneClassification.cpp", 'w')

    # Next, write each file
    printCapstoneConversion(capstoneFile, "CapstoneClassification.cpp",
      baseJson)
    printHeaderFile(headerFile, "InstructionTable.hpp", baseJson)
    printTableFile(tableFile, "InstructionTable.cpp", baseJson)

    # Finish up
    headerFile.close()
    tableFile.close()
    capstoneFile.close()

def printHeaderFile(outp, fileName, insnDict):
    # Print first lines
    printAutoGen(outp)
    outp.write("#ifndef __EPAX_" + fileName.replace('.', '_') + "__\n")
    outp.write("#define __EPAX_" + fileName.replace('.', '_') + "__\n")
    outp.write("\n")

    # Next write out all the EPAX Instructions. There will be one for each
    # mnemonic. First one is special, since we set it to 0
    setZero = True
    outp.write("typedef enum EPAXInstruction_e : int {\n")
    for mnemonic in insnDict:
        m = mnemonic.lower().replace('.', '_')
        if setZero:
            outp.write("    EPAXInstruction_" + m + " = 0,\n")
            setZero = False
        else:
            outp.write("    EPAXInstruction_" + m + ",\n")
    outp.write("    EPAXInstruction_INVALID,\n")
    outp.write("    EPAXInstruction_total\n")
    outp.write("} EPAXInstruction;\n\n")

    # DataType enum
    outp.write("typedef enum EPAXDataType_e : int {\n")
    outp.write("    EPAXDataType_int = 0,\n")
    outp.write("    EPAXDataType_fp,\n")
    outp.write("    EPAXDataType_predicate,\n")
    outp.write("    EPAXDataType_polynomial,\n")
    outp.write("    EPAXDataType_INVALID\n")
    outp.write("} EPAXDataType;\n\n")

    # Predication enum
    outp.write("// Is the instruction predicated?\n")
    outp.write("typedef enum EPAX_PredicatedInstruction_e : int {\n")
    outp.write("    EPAX_PredicatedInstruction_never = 0,\n")
    outp.write("    EPAX_PredicatedInstruction_maybe,\n")
    outp.write("    EPAX_PredicatedInstruction_always\n")
    outp.write("} EPAX_PredicatedInstruction;\n\n")

    # The classification struct
    outp.write("typedef struct InstructionClassification_s {\n")
    outp.write("    EPAXInstruction mnemonic;\n")
    outp.write("    // Data Type\n")
    outp.write("    bool isConversion;\n")
    outp.write("    EPAXDataType endingType;\n")
    outp.write("    // -- For conversion only\n")
    outp.write("    EPAXDataType startingType;\n")
    outp.write("\n")
    outp.write("    // Insn Category\n")
    outp.write("    // -- ALU\n")
    outp.write("    bool isALU;\n")
    outp.write("    bool isCompare; // Often ALU; Loop analysis\n")
    outp.write("    // -- Branching -- Note: can only be one branch type\n")
    outp.write("    bool isConditionalJump;\n")
    outp.write("    bool isUnconditionalJump;\n")
    outp.write("    bool isCall;\n")
    outp.write("    bool isReturn;\n")
    outp.write("    // -- Memory\n")
    outp.write("    bool isLoad;\n")
    outp.write("    bool isStore;\n")
    outp.write("    // -- Other\n")
    outp.write("    bool isNop;\n")
    outp.write("\n")
    outp.write("    // Element size in bits\n")
    outp.write("    signed int memoryElementSize; // msize for SVE memops, -1 if N/A\n")
    outp.write("\n")
    outp.write("    // Number Of Elements\n")
    outp.write("    EPAX_PredicatedInstruction canBePredicated;\n")
    outp.write("    signed int predicateOperandIndex; // 0-index; -1 if N/A\n")
    outp.write("    // For Memory operations -- 0 if doesn't load/store\n")
    outp.write("    unsigned int numOperandsLoadedTo;  // e.g., LDP -- 2\n")
    outp.write("    unsigned int numOperandsStoredFrom;  // e.g., STP -- 2\n")
    outp.write("} InstructionClassification;\n\n")

    # Define the table
    outp.write("namespace EPAX {\n")
    outp.write("    extern InstructionClassification InstructionClassificationTable[\n")
    outp.write("      EPAXInstruction_total];\n")
    outp.write("};\n\n")

    # Close out #define
    outp.write("#endif // __EPAX_" + fileName.replace('.', '_') + "__\n")

def printTableFile(outp, fileName, insnDict):
    # Print start of file
    printAutoGen(outp)
    printCopyright(outp, fileName)

    # Include the header file
    outp.write("#include \"" + fileName.replace(".cpp", ".hpp") + "\"\n\n")

    # Start the namespace
    outp.write("namespace EPAX {\n\n")

    # Start the table
    outp.write("    InstructionClassification InstructionClassificationTable[")
    outp.write("\n")
    outp.write("      EPAXInstruction_total] = {\n")

    # Write out each entry
    for mnemonic in insnDict:
        m = mnemonic.lower().replace('.', '_')
        classification = insnDict[mnemonic]

        # Start entry
        outp.write("        {EPAXInstruction_" + m + ", ")

        # Datatype
        if ("datatype" not in classification):
            outp.write("false, EPAXDataType_INVALID, EPAXDataType_INVALID,\n")
            print("ERROR: " + mnemonic + " does not have datatype defined")
        else:
            datatype = classification["datatype"]
            isConversion = False
            if ("canConvert" in datatype and datatype["canConvert"] != 0):
                isConversion = True
            allowedTypes = ["int", "fp"]
            # If conversion, print true and both types
            if (isConversion):
                outp.write("true, ")
                finalType = datatype["resultType"]
                startType = datatype["inputType"]
                if (finalType.lower() not in allowedTypes):
                    print("ERROR: " + mnemonic + " has illegal type " +
                      finalType)
                if (startType.lower() not in allowedTypes):
                    print("ERROR: " + mnemonic + " has illegal type " +
                      finalType)
                outp.write("EPAXDataType_" + finalType.lower() + ", ")
                outp.write("EPAXDataType_" + startType.lower() + ",\n")
            # If not conversion, print false and type
            else:
                outp.write("false, ")
                theType = ""
                if ("type" in datatype):
                    theType = datatype["type"]
                else:
                    theType = datatype["resultType"]
                if (theType.lower() not in allowedTypes):
                    print("ERROR: " + mnemonic + " has illegal type " +
                      theType)
                outp.write("EPAXDataType_" + theType.lower() + ", ")
                outp.write("EPAXDataType_INVALID,\n")

        # Instruction category
        outp.write("          ")
        # ALU op
        if ("ALU" in classification):
            outp.write("true, ")
            alu = classification["ALU"]
            if ("isCompare" in alu and alu["isCompare"] != 0):
                outp.write("true, ")
            else:
                outp.write("false, ")
        # Not ALU op
        else:
            outp.write("false, false, ")

        # Branches
        if ("branch" in classification):
            br = classification["branch"]
            brTypes = ["isConditionalJump", "isUnconditionalJump", "isCall",
              "isReturn"]
            for t in brTypes:
                if (t in br and br[t] != 0):
                    outp.write("true, ")
                else:
                    outp.write("false, ")
        else:
            outp.write("false, false, false, false, ")
        outp.write("\n")

        # Memory Ops
        msize = -1
        loadOperands = 0
        storeOperands = 0
        outp.write("          ")
        if ("memory" in classification):
            mem = classification["memory"]
            doesLoad = False
            doesStore = False
            if ("isLoad" in mem and mem["isLoad"] != 0):
                doesLoad = True
                if ("numLoads" in mem):
                    loadOperands = mem["numLoads"]
                else:
                    print("ERROR: " + mnemonic + " does a load but does not "
                      + "have the number of load operands")
            if ("isStore" in mem and mem["isStore"] != 0):
                doesStore = True
                if ("numStores" in mem):
                    storeOperands = mem["numStores"]
                else:
                    print("ERROR: " + mnemonic + " does a store but does not "
                      + "have the number of store operands")
            if ("msize" in mem):
                msize = mem["msize"]
            if (doesLoad):
                outp.write("true, ")
            else:
                outp.write("false, ")
            if (doesStore):
                outp.write("true, ")
            else:
                outp.write("false, ")
        else:
            outp.write("false, false, ")

        # Other Ops
        if ("isNop" in classification and classification["isNop"] != 0):
            outp.write("true, \n")
        else:
            outp.write("false, \n")

        # Element size
        outp.write("          ")
        outp.write(str(msize) + ",\n")

        # Predication
        outp.write("          ")
        if ("predication" in classification):
            predication = classification["predication"]
            predOptions = ["never", "maybe", "always"]
            # Can be predicated
            if ("isPredicated" in predication):
                option = predication["isPredicated"]
                if (option.lower() not in predOptions):
                    print("ERROR: " + mnemonic + " has illegal predication type"
                      + option)
                outp.write("EPAX_PredicatedInstruction_" + option.lower())
                outp.write(", ")
                if ("register" in predication):
                    outp.write(str(predication["register"]) + ", ")
                else:
                    print("ERROR: " + mnemonic + " is predicated by predication"
                      + " register is not available")
            else:
                outp.write("EPAX_PredicatedInstruction_never, -1, ")
        else:
            outp.write("EPAX_PredicatedInstruction_never, -1, ")

        # More memory operand stuff
        outp.write(str(loadOperands) + ", " + str(storeOperands))

        # Close out the entry
        outp.write("},\n")

    # Write out one last entry for INVALID
    outp.write("        {EPAXInstruction_INVALID, false}\n")

    # Close out the table
    outp.write("    }; // InstructionClassificationTable\n\n")

    # Close out the namespace
    outp.write("} // namespace EPAX\n\n")

def printCapstoneConversion(outp, fileName, insnDict):
    # Start the file
    printAutoGen(outp)
    printCopyright(outp, fileName)
    outp.write("\n")
    outp.write("#if HAVE_CAPSTONE\n")
    outp.write("#include \"EPAXCommonInternal.hpp\"\n\n")
    outp.write("#include \"BaseClass.hpp\"\n\n")
    outp.write("#include \"Instruction.hpp\"\n\n")
    outp.write("#include \"CapstoneInstruction.hpp\"\n\n")
    outp.write("#include \"InstructionTable.hpp\"\n\n")
    outp.write("extern \"C\" {\n")
    outp.write("#include \"capstone.h\"\n")
    outp.write("};\n\n")
    outp.write("namespace EPAX {\n\n")

    # Print out the getEPAXInstruction function
    outp.write("    EPAXInstruction CapstoneInstructionV8::getEPAXInstruction")
    outp.write("() {\n")
    outp.write("        unsigned int id = info->id;\n")
    outp.write("        switch (id) {\n")
    for mnemonic in insnDict:
        # b.cond is not in capstone
        if (mnemonic.upper() == "B.COND"):
            continue;
        capEnum = "ARM64_INS_" + mnemonic.upper()
        outp.write("        case " + capEnum + ":\n")

        # b is a special case
        if (mnemonic.upper() == "B"):
            outp.write("        {\n")
            outp.write("            PredCondition condition = ")
            outp.write("CapstoneToPredCondition(\n")
            outp.write("              info->detail->arm64.cc);\n")
            outp.write("            if (condition == PredCondition_AL ||\n")
            outp.write("              condition == PredCondition_INVALID)\n")
            outp.write("                return EPAXInstruction_b;\n")
            outp.write("            return EPAXInstruction_b_cond;\n")
            outp.write("        }\n")
        else:
            epaxEnum = "EPAXInstruction_" + mnemonic.lower()
            outp.write("            return " + epaxEnum + ";\n")

    # Close the case
    outp.write("        }\n")
    outp.write("        return EPAXInstruction_INVALID;\n")
    outp.write("    }\n\n")

    # Close out the file
    outp.write("} // namespace EPAX\n\n")
    outp.write("#endif\n")

def printAutoGen(outp):
    outp.write('/* automatically generated via `' + ' '.join(sys.argv) + '\' */\n\n\n')

def printCopyright(outp, fileName):
    outp.write('/**\n')
    outp.write(' * @file ' + fileName + '\n')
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

if __name__ == '__main__':
    main()
