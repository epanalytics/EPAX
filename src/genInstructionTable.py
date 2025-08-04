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
    printCopyright(outp, fileName)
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
    outp.write("    bool isOnlyBitwise;\n")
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
    outp.write("    bool isSynchronization;\n")
    outp.write("    bool isSpecial; // Undocumented; research later\n")
    outp.write("\n")
    outp.write("    // Element size in bits\n")
    outp.write("    signed int fixedElementSize; // esize for SVE memops (if fixed), -1 if N/A\n")
    outp.write("    signed int memoryElementSize; // msize for SVE memops, -1 if N/A\n")
    outp.write("\n")
    outp.write("    // Number Of Elements\n")
    outp.write("    EPAX_PredicatedInstruction canBePredicated;\n")
    outp.write("    signed int predicateOperandIndex; // 0-index; -1 if N/A\n")
    outp.write("    // For SVE insns where the number of elements does not fill out the entire\n")
    outp.write("    // length of the register\n")
    outp.write("    // Example: if even-numbered 8-bit elements are used, then active num\n")
    outp.write("    // elements is EPAXNumElements_VL_BY_16 (num elements = VL/16, not VL/8)\n")
    outp.write("    EPAXNumElements activeEndingNumElements; // INVALID if N/A\n")
    outp.write("    EPAXNumElements activeStartingNumElements; // INVALID if N/A\n")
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
    outp.write("#include \"EPAXCommonInternal.hpp\"\n")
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
        else:
            datatype = classification["datatype"]
            isConversion = datatype["canconvert"]
            # If conversion, print true and both types
            if (isConversion):
                outp.write("true, ")
                finalType = datatype["resulttype"]
                startType = datatype["inputtype"]
                outp.write("EPAXDataType_" + finalType + ", ")
                outp.write("EPAXDataType_" + startType + ",\n")
            # If not conversion, print false and type
            else:
                outp.write("false, ")
                theType = datatype["resulttype"]
                outp.write("EPAXDataType_" + theType + ", ")
                outp.write("EPAXDataType_INVALID,\n")

        # Instruction category
        outp.write("          ")
        # ALU op
        if ("alu" in classification):
            outp.write("true, ")
            alu = classification["alu"]
            if ("onlybitwise" in alu and alu["onlybitwise"]):
                outp.write("true, ")
            else:
                outp.write("false, ")
        # Not ALU op
        else:
            outp.write("false, false, ")

        # Branches
        if ("branch" in classification):
            br = classification["branch"]
            brTypes = ["isconditionaljump", "isunconditionaljump", "iscall",
              "isreturn"]
            for t in brTypes:
                if (t in br and br[t]):
                    outp.write("true, ")
                else:
                    outp.write("false, ")
        else:
            outp.write("false, false, false, false, ")
        outp.write("\n")

        # Memory Ops
        esize = -1
        msize = -1
        loadOperands = 0
        storeOperands = 0
        outp.write("          ")
        if ("memory" in classification):
            mem = classification["memory"]
            doesLoad = mem["isload"]
            doesStore = mem["isstore"]
            if (doesLoad):
                loadOperands = mem["numloads"]
            else:
                loadOperands = 0
            if (doesStore):
                storeOperands = mem["numstores"]
            else:
                storeOperands = 0
            if ("msize" in mem):
                msize = mem["msize"]
            if ("esize" in mem):
                esize = mem["esize"]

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
        if ("isnop" in classification and classification["isnop"]):
            outp.write("true, ")
        else:
            outp.write("false, ")
        if ("issync" in classification and classification["issync"]):
            outp.write("true, ")
        else:
            outp.write("false, ")
        if ("isspecial" in classification and classification["isspecial"]):
            outp.write("true, \n")
        else:
            outp.write("false, \n")

        # Element size
        outp.write("          ")
        outp.write(str(esize) + ", " + str(msize) + ",\n")

        # Predication
        outp.write("          ")
        if ("predication" in classification):
            predication = classification["predication"]
            # Can be predicated
            if ("ispredicated" in predication):
                option = predication["ispredicated"]
                outp.write("EPAX_PredicatedInstruction_" + option.lower())
                outp.write(", ")
                outp.write(str(predication["register"]) + ", ")
            else:
                outp.write("EPAX_PredicatedInstruction_never, -1, ")
        else:
            outp.write("EPAX_PredicatedInstruction_never, -1, ")

        # Adjustments to number of elements
        if ("adjustedelementnumber" in classification):
            elementNumDict = classification["adjustedelementnumber"]
            if ("ending" in elementNumDict):
                newNum = elementNumDict["ending"]
                if (newNum == "-1"):
                    outp.write("EPAXNumElements_INVALID, ")
                elif (newNum[0] == "v"): # if "vl/8" --> VL_BY_8
                    outp.write("EPAXNumElements_VL_BY_" + newNum.split("/")[1]
                      + ", ")
                elif (newNum[0] == "b"): # if "biggest" --> BY_BIGGEST
                    outp.write("EPAXNumElements_BY_BIGGEST, ")
                elif (newNum[0] == "h"): # if "half" --> BY_HALF
                    outp.write("EPAXNumElements_BY_HALF, ")
                else:
                    outp.write("EPAXNumElements_" + newNum + ", ")
            else:
                outp.write("EPAXNumElements_INVALID, ")
            if ("starting" in elementNumDict):
                newNum = elementNumDict["starting"]
                if (newNum == "-1"):
                    outp.write("EPAXNumElements_INVALID,\n")
                elif (newNum[0] == "v"): # if "vl/8" --> VL_BY_8
                    outp.write("EPAXNumElements_VL_BY_" + newNum.split("/")[1]
                      + ",\n")
                elif (newNum[0] == "b"): # if "biggest" --> BY_BIGGEST
                    outp.write("EPAXNumElements_BY_BIGGEST,\n")
                elif (newNum[0] == "h"): # if "half" --> BY_HALF
                    outp.write("EPAXNumElements_BY_HALF, ")
                else:
                    outp.write("EPAXNumElements_" + newNum + ",\n")
            else:
                outp.write("EPAXNumElements_INVALID,\n")
        else:
            outp.write("EPAXNumElements_INVALID, EPAXNumElements_INVALID,\n")

        # More memory operand stuff
        outp.write("          ")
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
        # and.pred is our name for and (predicates)
        if (mnemonic.upper() == "AND.PRED"):
            continue;
        # ands.pred is our name for ands (predicates)
        if (mnemonic.upper() == "ANDS.PRED"):
            continue;
        # bic.pred is our name for bic (predicates)
        if (mnemonic.upper() == "BIC.PRED"):
            continue;
        # bics.pred is our name for bics (predicates)
        if (mnemonic.upper() == "BICS.PRED"):
            continue;
        # eor.pred is our name for eor (predicates)
        if (mnemonic.upper() == "EOR.PRED"):
            continue;
        # facge.pred is our name for facge (sve)
        if (mnemonic.upper() == "FACGE.PRED"):
            continue;
        # facgt.pred is our name for facgt (sve)
        if (mnemonic.upper() == "FACGT.PRED"):
            continue;
        # faddp.scalar is our name for faddp (scalar)
        if (mnemonic.upper() == "FADDP.SCALAR"):
            continue;
        # fcmeq.pred is our name for fcmeq (sve)
        if (mnemonic.upper() == "FCMEQ.PRED"):
            continue;
        # fcmge.pred is our name for fcmge (sve)
        if (mnemonic.upper() == "FCMGE.PRED"):
            continue;
        # fcmgt.pred is our name for fcmgt (sve)
        if (mnemonic.upper() == "FCMGT.PRED"):
            continue;
        # fcmle.pred is our name for fcmle (sve)
        if (mnemonic.upper() == "FCMLE.PRED"):
            continue;
        # fcmlt.pred is our name for fcmlt (sve)
        if (mnemonic.upper() == "FCMLT.PRED"):
            continue;
        # fmov.ftoi is our name for fmov (general, fp to int)
        if (mnemonic.upper() == "FMOV.FTOI"):
            continue;
        # fmov.itof is our name for fmov (general, int to fp)
        if (mnemonic.upper() == "FMOV.ITOF"):
            continue;
        # ld1.2ops is our name for ld1 with 2 load operands
        if (mnemonic.upper() == "LD1.2OPS"):
            continue;
        # ld1.3ops is our name for ld1 with 3 load operands
        if (mnemonic.upper() == "LD1.3OPS"):
            continue;
        # ld1.4ops is our name for ld1 with 4 load operands
        if (mnemonic.upper() == "LD1.4OPS"):
            continue;
        # ldr.pred is our name for ldr (predicate)
        if (mnemonic.upper() == "LDR.PRED"):
            continue;
        # ldr.vector is our name for ldr (vector)
        if (mnemonic.upper() == "LDR.VECTOR"):
            continue;
        # mov.pred is our name for mov (predicated predicates)
        if (mnemonic.upper() == "MOV.PRED"):
            continue;
        # not.pred is our name for not (predicates)
        if (mnemonic.upper() == "NOT.PRED"):
            continue;
        # orn.pred is our name for orn (predicates)
        if (mnemonic.upper() == "ORN.PRED"):
            continue;
        # orr.unpred.pred is our name for orr (unpredicated predicates) (mov)
        if (mnemonic.upper() == "ORR.UNPRED.PRED"):
            continue;
        # orr.pred is our name for orr (predicates)
        if (mnemonic.upper() == "ORR.PRED"):
            continue;
        # rev.pred is our name for rev (predicate)
        if (mnemonic.upper() == "REV.PRED"):
            continue;
        # sel.pred is our name for sel (predicates)
        if (mnemonic.upper() == "SEL.PRED"):
            continue;
        # st1.2ops is our name for st1 with 2 load operands
        if (mnemonic.upper() == "ST1.2OPS"):
            continue;
        # st1.3ops is our name for st1 with 3 load operands
        if (mnemonic.upper() == "ST1.3OPS"):
            continue;
        # st1.4ops is our name for st1 with 4 load operands
        if (mnemonic.upper() == "ST1.4OPS"):
            continue;
        # str.pred is our name for str (predicate)
        if (mnemonic.upper() == "STR.PRED"):
            continue;
        # str.vector is our name for str (vector)
        if (mnemonic.upper() == "STR.VECTOR"):
            continue;
        # trn1.pred is our name for trn1 (predicate)
        if (mnemonic.upper() == "TRN1.PRED"):
            continue;
        # trn2.pred is our name for trn2 (predicate)
        if (mnemonic.upper() == "TRN2.PRED"):
            continue;
        # uzp1.pred is our name for uzp1 (predicate)
        if (mnemonic.upper() == "UZP1.PRED"):
            continue;
        # uzp2.pred is our name for uzp2 (predicate)
        if (mnemonic.upper() == "UZP2.PRED"):
            continue;
        # zip1.pred is our name for zip1 (predicate)
        if (mnemonic.upper() == "ZIP1.PRED"):
            continue;
        # zip2.pred is our name for zip2 (predicate)
        if (mnemonic.upper() == "ZIP2.PRED"):
            continue;

        # Write out the capstone enum, which usually looks like
        # AARCH64_INS_MNEMONIC
        capEnum = "AARCH64_INS_" + mnemonic.upper()
        # But some are aliases
        if (mnemonic.upper() == "NOP"):
            capEnum = "AARCH64_INS_HINT"
        if (mnemonic.upper() == "AT"):
            capEnum = "AARCH64_INS_SYS"
        if (mnemonic.upper() == "BC.COND"):
            capEnum = "AARCH64_INS_BC"
        # STATIC-TODO: Is this really how we want to handle this?
        if (mnemonic.upper() == "AUTIA1716"):
            continue
        if (mnemonic.upper() == "AUTIASP"):
            continue
        if (mnemonic.upper() == "AUTIAZ"):
            continue
        if (mnemonic.upper() == "AUTIB1716"):
            continue
        if (mnemonic.upper() == "AUTIBSP"):
            continue
        if (mnemonic.upper() == "AUTIBZ"):
            continue
        if (mnemonic.upper() == "BFC"):
            continue
        if (mnemonic.upper() == "BFI"):
            continue
        if (mnemonic.upper() == "BFXIL"):
            continue
        if (mnemonic.upper() == "BTI"):
            continue
        if (mnemonic.upper() == "CFP"):
            continue
        if (mnemonic.upper() == "CINC"):
            continue
        if (mnemonic.upper() == "CINV"):
            continue
        if (mnemonic.upper() == "CLRBHB"):
            continue
        if (mnemonic.upper() == "CMN"):
            continue
        if (mnemonic.upper() == "CMP"):
            continue
        if (mnemonic.upper() == "CNEG"):
            continue
        if (mnemonic.upper() == "COSP"):
            continue
        if (mnemonic.upper() == "CPP"):
            continue
        if (mnemonic.upper() == "CSDB"):
            continue
        if (mnemonic.upper() == "CSET"):
            continue
        if (mnemonic.upper() == "CSETM"):
            continue
        if (mnemonic.upper() == "DC"):
            continue
        if (mnemonic.upper() == "DGH"):
            continue
        if (mnemonic.upper() == "DVP"):
            continue
        # FEAT_CPA instructions not in Capstone yet (May 2024)
        if (mnemonic.upper() == "ADDPT"):
            continue
        # Insns not in Capstone (May 2024)
        if (mnemonic.upper() == "ASRV"):
            continue
        if (mnemonic.upper() == "AUTIA171615"):
            continue
        if (mnemonic.upper() == "AUTIASPPC"):
            continue
        if (mnemonic.upper() == "AUTIB171615"):
            continue
        if (mnemonic.upper() == "AUTIBSPPC"):
            continue
        if (mnemonic.upper() == "BF1CVT"):
            continue
        if (mnemonic.upper() == "BF1CVTL"):
            continue
        if (mnemonic.upper() == "BF1CVTL2"):
            continue
        if (mnemonic.upper() == "BF1CVTLT"):
            continue
        if (mnemonic.upper() == "BF2CVT"):
            continue
        if (mnemonic.upper() == "BF2CVTL"):
            continue
        if (mnemonic.upper() == "BF2CVTL2"):
            continue
        if (mnemonic.upper() == "BF2CVTLT"):
            continue
        if (mnemonic.upper() == "CHKFEAT"):
            continue
        if (mnemonic.upper() == "CMPP"):
            continue
 
        outp.write("        case " + capEnum + ":\n")

        # b is a special case
        if (mnemonic.upper() == "B"):
            outp.write("        {\n")
            outp.write("            PredCondition condition = ")
            outp.write("CapstoneToPredCondition(\n")
            outp.write("              info->detail->aarch64.cc);\n")
            outp.write("            if (condition == PredCondition_AL ||\n")
            outp.write("              condition == PredCondition_INVALID)\n")
            outp.write("                return EPAXInstruction_b;\n")
            outp.write("            return EPAXInstruction_b_cond;\n")
            outp.write("        }\n")
        # distinguish predicate versions of and and ands
        elif (mnemonic.upper() == "AND"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_and_pred;\n")
            outp.write("            return EPAXInstruction_and;\n")
            outp.write("        }\n")
        elif (mnemonic.upper() == "ANDS"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_ands_pred;\n")
            outp.write("            return EPAXInstruction_ands;\n")
            outp.write("        }\n")
        # distinguish predicate versions of bic and bics
        elif (mnemonic.upper() == "BIC"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_bic_pred;\n")
            outp.write("            return EPAXInstruction_bic;\n")
            outp.write("        }\n")
        elif (mnemonic.upper() == "BICS"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_bics_pred;\n")
            outp.write("            return EPAXInstruction_bics;\n")
            outp.write("        }\n")
        # distinguish predicate versions of eor
        elif (mnemonic.upper() == "EOR"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_eor_pred;\n")
            outp.write("            return EPAXInstruction_eor;\n")
            outp.write("        }\n")
        # distinguish predicate versions of facge
        elif (mnemonic.upper() == "FACGE"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_facge_pred;\n")
            outp.write("            return EPAXInstruction_facge;\n")
            outp.write("        }\n")
        # distinguish predicate versions of facgt
        elif (mnemonic.upper() == "FACGT"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_facgt_pred;\n")
            outp.write("            return EPAXInstruction_facgt;\n")
            outp.write("        }\n")
        # distinguish scalar v vector versions of faddp
        elif (mnemonic.upper() == "FADDP"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandVRegister() || \n")
            outp.write("               isFirstOperandZRegister())\n")
            outp.write("                return EPAXInstruction_faddp;\n")
            outp.write("            return EPAXInstruction_faddp_scalar;\n")
            outp.write("        }\n")
        # distinguish predicate versions of fcmeq
        elif (mnemonic.upper() == "FCMEQ"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_fcmeq_pred;\n")
            outp.write("            return EPAXInstruction_fcmeq;\n")
            outp.write("        }\n")
        # distinguish predicate versions of fcmge
        elif (mnemonic.upper() == "FCMGE"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_fcmge_pred;\n")
            outp.write("            return EPAXInstruction_fcmge;\n")
            outp.write("        }\n")
        # distinguish predicate versions of fcmgt
        elif (mnemonic.upper() == "FCMGT"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_fcmgt_pred;\n")
            outp.write("            return EPAXInstruction_fcmgt;\n")
            outp.write("        }\n")
        # distinguish predicate versions of fcmle
        elif (mnemonic.upper() == "FCMLE"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_fcmle_pred;\n")
            outp.write("            return EPAXInstruction_fcmle;\n")
            outp.write("        }\n")
        # distinguish predicate versions of fcmlt
        elif (mnemonic.upper() == "FCMLT"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_fcmlt_pred;\n")
            outp.write("            return EPAXInstruction_fcmlt;\n")
            outp.write("        }\n")
        # distinguish versions of fmov
        elif (mnemonic.upper() == "FMOV"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandIntRegister())\n")
            outp.write("                return EPAXInstruction_fmov_ftoi;\n")
            outp.write("            if(isSecondOperandIntRegister())\n")
            outp.write("                return EPAXInstruction_fmov_itof;\n")
            outp.write("            return EPAXInstruction_fmov;\n")
            outp.write("        }\n")
        # distinguish versions of ld1
        elif (mnemonic.upper() == "LD1"):
            outp.write("        {\n")
            outp.write("            if(isFourthOperandVRegister())\n")
            outp.write("                return EPAXInstruction_ld1_4ops;\n")
            outp.write("            if(isThirdOperandVRegister())\n")
            outp.write("                return EPAXInstruction_ld1_3ops;\n")
            outp.write("            if(isSecondOperandVRegister())\n")
            outp.write("                return EPAXInstruction_ld1_2ops;\n")
            outp.write("            return EPAXInstruction_ld1;\n")
            outp.write("        }\n")
        # distinguish versions of ldr
        elif (mnemonic.upper() == "LDR"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_ldr_pred;\n")
            outp.write("            if(isFirstOperandZRegister())\n")
            outp.write("                return EPAXInstruction_ldr_vector;\n")
            outp.write("            return EPAXInstruction_ldr;\n")
            outp.write("        }\n")
        # distinguish predicate versions of mov
        elif (mnemonic.upper() == "MOV"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_mov_pred;\n")
            outp.write("            return EPAXInstruction_mov;\n")
            outp.write("        }\n")
        # distinguish versions of not
        elif (mnemonic.upper() == "NOT"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_not_pred;\n")
            outp.write("            return EPAXInstruction_not;\n")
            outp.write("        }\n")
        # distinguish versions of orn
        elif (mnemonic.upper() == "ORN"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_orn_pred;\n")
            outp.write("            return EPAXInstruction_orn;\n")
            outp.write("        }\n")
        # distinguish versions of orr
        elif (mnemonic.upper() == "ORR"):
            outp.write("        {\n")
            outp.write("            if(isThirdOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_orr_pred;\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_orr_unpred_pred;\n")
            outp.write("            return EPAXInstruction_orr;\n")
            outp.write("        }\n")
        # distinguish versions of rev
        elif (mnemonic.upper() == "REV"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_rev_pred;\n")
            outp.write("            return EPAXInstruction_rev;\n")
            outp.write("        }\n")
        # distinguish versions of sel
        elif (mnemonic.upper() == "SEL"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_sel_pred;\n")
            outp.write("            return EPAXInstruction_sel;\n")
            outp.write("        }\n")
        # distinguish versions of st1
        elif (mnemonic.upper() == "ST1"):
            outp.write("        {\n")
            outp.write("            if(isFourthOperandVRegister())\n")
            outp.write("                return EPAXInstruction_st1_4ops;\n")
            outp.write("            if(isThirdOperandVRegister())\n")
            outp.write("                return EPAXInstruction_st1_3ops;\n")
            outp.write("            if(isSecondOperandVRegister())\n")
            outp.write("                return EPAXInstruction_st1_2ops;\n")
            outp.write("            return EPAXInstruction_st1;\n")
            outp.write("        }\n")
        # distinguish versions of str
        elif (mnemonic.upper() == "STR"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_str_pred;\n")
            outp.write("            if(isFirstOperandZRegister())\n")
            outp.write("                return EPAXInstruction_str_vector;\n")
            outp.write("            return EPAXInstruction_str;\n")
            outp.write("        }\n")
        # distinguish versions of trn1
        elif (mnemonic.upper() == "TRN1"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_trn1_pred;\n")
            outp.write("            return EPAXInstruction_trn1;\n")
            outp.write("        }\n")
        # distinguish versions of trn2
        elif (mnemonic.upper() == "TRN2"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_trn2_pred;\n")
            outp.write("            return EPAXInstruction_trn2;\n")
            outp.write("        }\n")
        # distinguish versions of uzp1
        elif (mnemonic.upper() == "UZP1"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_uzp1_pred;\n")
            outp.write("            return EPAXInstruction_uzp1;\n")
            outp.write("        }\n")
        # distinguish versions of uzp2
        elif (mnemonic.upper() == "UZP2"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_uzp2_pred;\n")
            outp.write("            return EPAXInstruction_uzp2;\n")
            outp.write("        }\n")
        # distinguish versions of zip1
        elif (mnemonic.upper() == "ZIP1"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_zip1_pred;\n")
            outp.write("            return EPAXInstruction_zip1;\n")
            outp.write("        }\n")
        # distinguish versions of zip2
        elif (mnemonic.upper() == "ZIP2"):
            outp.write("        {\n")
            outp.write("            if(isFirstOperandPredicateRegister())\n")
            outp.write("                return EPAXInstruction_zip2_pred;\n")
            outp.write("            return EPAXInstruction_zip2;\n")
            outp.write("        }\n")
        else:
            epaxEnum = "EPAXInstruction_" + (mnemonic.lower()).replace(".", "_")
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
