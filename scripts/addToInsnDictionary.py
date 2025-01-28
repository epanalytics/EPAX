#!/usr/bin/env python
#/**
# * @file cleanInsnDictionary.py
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

# Check the given json file for errors and clean up for easier parsing

import getopt
import json
import sys
import os
import string

def file_exists(f):
    if os.path.isfile(f):
        return True
    return False

def print_usage(msg=''):
    print('usage: ' + str(sys.argv[0]) + ' <InsnDictionary.json>')
    sys.exit(0)

# Error! Undo the latest change and write the file
# Pass the dictionary and mnemonic so we can remove that latest entry
# Pass the file name so we can write it
def error_die(msg, jsonFile, insnDict, mnemonic):
    if msg != '':
        print('error: ' + str(msg))

    if (mnemonic in insnDict):
        print("Undoing " + mnemonic)
        del insnDict[mnemonic]

    dumpJson(jsonFile, insnDict)
    sys.exit(1)

# Collect input from the user. If passed "stop", undo the most
# recent changes to the dictionary, and dump the updates to the
# given file
def getInput(msg, jsonFile, insnDict, mnemonic):
    res = input(msg)
    if (res.lower() == "stop"):
        print("Stopping.")
        if (mnemonic in insnDict):
            print("Undoing " + mnemonic)
            del insnDict[mnemonic]

        dumpJson(jsonFile, insnDict)
        sys.exit(0)
    return res;

def dumpJson(jsonFile, insnDict):
    # Sort the dictionary
    sortedDict = dict(sorted(insnDict.items()))

    # Remove the old json file since we will just rewrite it
    os.remove(jsonFile)    
    
    print("Dumping all new entries to " + jsonFile)
    outp = open(jsonFile, 'w')
    outp.write(json.dumps(sortedDict, indent = 4))
    outp.write("\n")
    outp.close()

def main():
    if len(sys.argv) != 2:
        print_usage('exactly 1 argument required')

    # Read the json file
    if not file_exists(sys.argv[1]):
        print_usage('file cannot be found: ' + str(sys.argv[1]))
    jsonFile = sys.argv[1]

    # Make a copy of the json file
    copyFile = jsonFile + ".bak"
    if (file_exists(copyFile)):
        os.remove(copyFile)
    print("Making copy of file in " + copyFile)
    os.system("cp " + jsonFile + " " + copyFile)
 
    interact(jsonFile)

def getInt(msg, jsonFile, insnDict, mnemonic):
    msg = msg + ":\n"
    res = getInput(msg, jsonFile, insnDict, mnemonic)
    if (not res.lstrip('+-').isdigit()):
        print("error: " + res + " is an invalid response. Try again.")
        res = getInput(msg, jsonFile, insnDict, mnemonic)
        if (not res.lstrip('+-').isdigit()):
            error_die(res + " is an invalid response. Dying.", jsonFile,
              insnDict, mnemonic)

    return int(res)

def getString(msg, allowedStrings, jsonFile, insnDict, mnemonic):
    msg = msg + " " + str(allowedStrings) + ":\n"
    res = getInput(msg, jsonFile, insnDict, mnemonic)
    if (res.lower() not in allowedStrings):
        print("error: " + res + " is an invalid response. Try again.")
        res = getInput(msg, jsonFile, insnDict, mnemonic)
        if (res.lower() not in allowedStrings):
            error_die(res + " is an invalid response. Dying.", jsonFile,
              insnDict, mnemonic)

    return res.lower()

def getYesNo(msg, jsonFile, insnDict, mnemonic):
    msg = msg + " [y/n]:\n"
    trueStrings = ["y", "yes"]
    falseStrings = ["n", "no"]
    okayStrings = trueStrings + falseStrings
    res = getInput(msg, jsonFile, insnDict, mnemonic)
    if (res.lower() not in okayStrings):
        print("error: " + res + " is an invalid response. Try again.")
        res = getInput(msg, jsonFile, insnDict, mnemonic)
        if (res.lower() not in okayStrings):
            error_die(res + " is an invalid response. Dying.", jsonFile,
              insnDict, mnemonic)

    res = res.lower()
    if (res in trueStrings):
        return True
    if (res in falseStrings):
        return False
    error_die("What to do with " + res + "?", jsonFile, insnDict, mnemonic)

def startNewEntry(jsonFile, insnDict):
    return getInput("Mnemonic to add [stop to end]:\n", jsonFile, insnDict, "")

def interact(jsonFile):
    # Read in the current data
    inp = open(jsonFile, 'r')
    insnDict = json.loads(inp.read())
    inp.close()

    # Start interactive mode
    print("Starting interactive addition to json file!")
    print("If you want to stop the script at any time, enter \"stop\"")
    print("")

    # Add new entries until user says "stop"
    while(True):
        mnemonic = startNewEntry(jsonFile, insnDict).upper()

        # If this entry already exists, error:
        if (mnemonic in insnDict):
            print("error: " + mnemonic + " already exists")
            continue

        # Create new entry
        insnDict[mnemonic] = {}
        classification = insnDict[mnemonic]

        # Add the mnemonic:
        classification["mnemonic"] = mnemonic

        # Nop/special?
        isNopOrSpecial = getYesNo("Is " + mnemonic + " a nop or special "
          + "(undocumented) instruction?", jsonFile, insnDict, mnemonic)
        if (isNopOrSpecial):
            isNop = getYesNo("Is " + mnemonic + " a nop?", jsonFile, insnDict,
              mnemonic)
            if (isNop):
                classification["isnop"] = True
                classification["isspecial"] = False
            else:
                classification["isnop"] = False
                classification["isspecial"] = True

            print("Added new entry:")
            print(json.dumps(insnDict[mnemonic], indent = 4))
            continue
        else:
            classification["isnop"] = False
            classification["isspecial"] = False

        # Set datatype
        classification["datatype"] = {}
        datatype = classification["datatype"]
        doesConvert = getYesNo("DATATYPE: Does " + mnemonic + " convert?",
          jsonFile, insnDict, mnemonic)
        datatype["canconvert"] = doesConvert
        allowedTypes = ["int", "fp", "predicate"]
        if (doesConvert):
            datatype["inputtype"] = getString("DATATYPE: What is the INPUT "
              + "type?", allowedTypes, jsonFile, insnDict, mnemonic)
        datatype["resulttype"] = getString("DATATYPE: What is the RESULT type?",
          allowedTypes, jsonFile, insnDict, mnemonic)

        # Set instruction category
        # ALU
        doesAlu = getYesNo("Does " + mnemonic + " touch the alu?", jsonFile,
          insnDict, mnemonic)
        if (doesAlu):
            classification["alu"] = {}
            alu = classification["alu"]
            alu["isalu"] = True
            doesOnlyBitwise = getYesNo("Does " + mnemonic + " only do bitwise "
              "operations?", jsonFile, insnDict, mnemonic)
            alu["onlybitwise"] = doesOnlyBitwise
        # Branch
        doesBranch = getYesNo("Does " + mnemonic + " do a branch?", jsonFile,
          insnDict, mnemonic)
        if (doesBranch):
            classification["branch"] = {}
            br = classification["branch"]
            branchType = getString("BRANCH: What kind of branch is " + mnemonic
              + "?", ["cjump", "ujump", "ret", "call"], jsonFile, insnDict,
              mnemonic)
            br["isconditionaljump"] = (branchType == "cjump")
            br["isunconditionaljump"] = (branchType == "ujump")
            br["iscall"] = (branchType == "call")
            br["isreturn"] = (branchType == "ret")
        # Memory Ops
        doesMem = getYesNo("Does " + mnemonic + " do a memory operation?",
          jsonFile, insnDict, mnemonic)
        if (doesMem):
            classification["memory"] = {}
            mem = classification["memory"]
            doesLoad = getYesNo("Does " + mnemonic + " do a load?", jsonFile,
              insnDict, mnemonic)
            mem["isload"] = doesLoad
            if (doesLoad):
                mem["numloads"] = getInt("How many OPERANDS does it load to?",
                  jsonFile, insnDict, mnemonic)
                if (mem["numloads"] <= 0):
                    print("error: How can a load have < 1 operands? Try again.")
                    mem["numloads"] = getInt("How many OPERANDS does it load "
                      + "to?", jsonFile, insnDict, mnemonic)
            doesStore = getYesNo("Does " + mnemonic + " do a store?", jsonFile,
              insnDict, mnemonic)
            mem["isstore"] = doesStore
            if (doesStore):
                mem["numstores"] = getInt("How many OPERANDS does it store "
                  + "from?", jsonFile, insnDict, mnemonic)
                if (mem["numstores"] <= 0):
                    print("error: How can a store have < 1 operands? Try again")
                    mem["numstores"] = getInt("How many OPERANDS does it store "
                      + "from?", jsonFile, insnDict, mnemonic)
            mem["esize"] = getInt("Is there a fixed element size (esize)? "
              + "This is generally for SVE ops, where the esize does not "
              + "change. Use -1 if this does not apply.", jsonFile, insnDict,
              mnemonic)
            mem["msize"] = getInt("What is the memory element size (msize)? "
              + "This is generally for SVE ops. Use -1 if it is the same as "
              + "the register element size.", jsonFile, insnDict, mnemonic)
            
        # Predication
        isPredicated = getString("Can " + mnemonic + " be predicated?",
          ["always", "never", "maybe"], jsonFile, insnDict, mnemonic)
        if (isPredicated != "never"):
            classification["predication"] = {}
            predication = classification["predication"]
            predication["ispredicated"] = isPredicated
            predication["register"] = getInt("Which operand is the predication"
              + " register (0 is the first operand)?", jsonFile, insnDict,
              mnemonic)
            if (predication["register"] < 0):
                print("error: The predication operand must be > 0. Try again.")
                predication["register"] = getInt("Which operand is the "
                  + "predication register (0 is the first operand)?", jsonFile,
                  insnDict, mnemonic)

        # Adjusting the number of elements
        adjustNum = getYesNo("Does " + mnemonic + " use something OTHER than "
          + "all the elements in the vector (if vector insn)? For example, "
          + "converting even-numbered elements. No if not vector insn",
          jsonFile, insnDict, mnemonic)
        if (adjustNum):
            classification["adjustedelementnumber"] = {}
            adjustDict = classification["adjustedelementnumber"]
            allowedNums = ["vl/8", "vl/16", "vl/32", "vl/64", "vl/128", "1", 
              "2", "4", "8", "16", "32", "64", "biggest", "half", "-1"]
            adjustDict["ending"] = getString("What should "
              + "the adjusted number of elements be for the END of the "
              + "instruction? For example, converting "
              + "even-numbered 32-bit elements would mean an adjusted element "
              + "number of vl/64, since the number of elements would be the "
              + "SVE vector length divided by 64. -1 for none for the end. "
              + "Options: ", allowedNums, jsonFile, insnDict, mnemonic)
            adjustDict["starting"] = getString("What should "
              + "the adjusted number of elements be for the START of the "
              + "instruction? For example, converting "
              + "even-numbered 32-bit elements would mean an adjusted element "
              + "number of vl/64, since the number of elements would be the "
              + "SVE vector length divided by 64. -1 for none for the end. "
              + "Options: ", allowedNums, jsonFile, insnDict, mnemonic)
            if (adjustDict["ending"] == "-1" and
              adjustDict["starting"] == "-1"):
                error_die("Either the ending or starting number of elements must be valid.", jsonFile, insnDict, mnemonic)

        # Show added entry
        print("Added new entry:")
        print(json.dumps(insnDict[mnemonic], indent = 4))

    print("Done!") 

if __name__ == '__main__':
    main()
