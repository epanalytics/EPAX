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
    inp.close()

    # Make a copy of the json file
    copyFile = jsonFile + ".bak"
    if (file_exists(copyFile)):
        os.remove(copyFile)
    print("Making copy of file in " + copyFile)
    os.system("cp " + jsonFile + " " + copyFile)

    verifyJson(baseJson)

    # Remove the old json file since we will just rewrite it
    os.remove(jsonFile)    

    outp = open(jsonFile, 'w')
    outp.write(json.dumps(baseJson, indent = 4))
    outp.write("\n")
    outp.close()


# Check that all the keys of the given dictionary are allowed
def checkKeys(keys, mnemonic, allowedKeys):
    for k in keys:
        if (k not in allowedKeys):
            error_die(mnemonic + " has improper key " + k)

# Make all the keys of the given dictionary lowercase
def makeKeysLower(keys, mnemonic):
    keysToLower = []
    for k in keys:
        if (not k.islower()):
            keysToLower.append(k)

    for k in keysToLower:
        # If this key is not lower case, first make sure there is not 
        # a lowercase version of this key in the dictionary
        newKey = k.lower()
        if (newKey in keys):
            error_die(mnemonic + " has " + k + " and " + newKey +
              ". Please fix it.")
        # Set the data to the new key and delete the old key
        keys[newKey] = keys[k]
        del keys[k]

# Turn the given entry into a bool. The following are true:
# numbers != 0
# bool = True
# these strings: "True", "yes", "y", "always", "1"
def makeBool(dic, key, mnemonic):
    # Bools are good, just return
    if (isinstance(dic[key], bool)):
        return

    # Check ints != 0
    if (isinstance(dic[key], int)):
        if (dic[key] == 0):
            dic[key] = False
        else:
            dic[key] = True
        return

    # Check strings
    if (isinstance(dic[key], str)):
        trueStrs = ["true", "yes", "y", "always", "1"]
        falseStrs = ["false", "no", "n", "never", "0"]
        if (dic[key].lower() in trueStrs):
            dic[key] = True
            return
        if (dic[key].lower() in falseStrs):
            dic[key] = False
            return
    # Can't convert this
    error_die(mnemonic + " has invalid data for key " + key)

# Turn the given entry into an int.
# Turn False/True into 0/1
# Turn strings into ints
def makeInt(dic, key, mnemonic):
    # Ints are good, just return
    if (isinstance(dic[key], int)):
        return

    # Bools: Turn true to 1, false to 0
    if (isinstance(dic[key], bool)):
        if (dic[key]):
            dic[key] = 1
        else:
            dic[key] = 0
        return

    # Check strings
    if (isinstance(dic[key], str)):
        if (dic[key].lstrip('-+').isdigit()):
            dic[key] = int(dic[key])
            return

    # Can't convert this
    error_die(mnemonic + " has invalid data for key " + key)

# Turn the given entry into one of the possible strings:
# always, maybe, or never
# Bools: true = always; false = never
def makeAlwaysMaybeNever(dic, key, mnemonic):
    # Convert true/false to always/never
    if (isinstance(dic[key], bool)):
        if (dic[key]):
            dic[key] = "always"
        else:
            dic[key] = "never"
        return

    # Check strings
    if (isinstance(dic[key], str)):
        allowedStrings = ["always", "maybe", "never"]
        if (dic[key].lower() in allowedStrings):
            dic[key] = dic[key].lower()
            return

    # Can't convert this
    error_die(mnemonic + " has invalid data for key " + key)

def verifyJson(insnDict):
    # Check each entry
    for mnemonic in insnDict:
        classification = insnDict[mnemonic]

        # For each section, make sure everything is lowercase
        makeKeysLower(classification, mnemonic)
        # Check that we understand all the given keys
        checkKeys(classification, mnemonic, ["mnemonic", "isnop", "isspecial",
          "issync", "datatype", "alu", "branch", "memory", "predication",
          "adjustedelementnumber"])

        # Start with isnop and isspecial since they are the most basic
        # instruction and only requires one key
        if ("isnop" not in classification):
            classification["isnop"] = False
        makeBool(classification, "isnop", mnemonic)
        isNop = classification["isnop"]
        if ("isspecial" not in classification):
            classification["isspecial"] = False
        makeBool(classification, "isspecial", mnemonic)
        isSpecial = classification["isspecial"]

        # If this is not a sync, then remove it
        if ("issync" not in classification):
            classification["issync"] = False
        makeBool(classification, "issync", mnemonic)
        if (not classification["issync"]):
            del classification["issync"]
        
        # Pretty much everything should have a datatype. Currently, only
        # nops or special insns can not have one
        if ("datatype" not in classification and not (isNop or isSpecial)):
            error_die(mnemonic + " does not have a datatype defined")
        if ("datatype" in classification):
            datatype = classification["datatype"]
            makeKeysLower(datatype, mnemonic)
            checkKeys(datatype, mnemonic, ["canconvert", "type", "resulttype",
              "inputtype"])

            # Conversion information. If canconvert is not there, then this
            # is not a conversion instruction
            if ("canconvert" not in datatype):
                datatype["canconvert"] = False
            makeBool(datatype, "canconvert", mnemonic)
            isConversion = datatype["canconvert"]

            # If "type" is there, turn it into "resulttype" (unless there is
            # a different result type)
            if ("type" in datatype and "resulttype" in datatype):
                if (datatype["type"] != datatype["resulttype"]):
                    error_die(mnemonic + " has both a type and a result type."
                       + " Unsure what to do since they are not the same")
                del datatype["type"]
            if ("type" in datatype):
                datatype["resulttype"] = datatype["type"]
                del datatype["type"]

            # There needs to be a type (resulttype)
            allowedTypes = ["int", "fp", "predicate"]
            if ("resulttype" not in datatype):
                error_die(mnemonic + " does not name a datatype.")
            # Check that the type is one of our options
            datatype["resulttype"] = datatype["resulttype"].lower()
            if (datatype["resulttype"] not in allowedTypes):
                error_die(mnemonic + " has an illegal type " +
                  datatype["resulttype"])
            
            # If conversion, check for an inputtype
            if (isConversion):
                if ("inputtype" not in datatype):
                    error_die(mnemonic + " is a conversion but does not have "
                      + "an input type")
                datatype["inputtype"] = datatype["inputtype"].lower()
                if (datatype["inputtype"] not in allowedTypes):
                    error_die(mnemonic + " has an illegal type " +
                    datatype["inputtype"])

        # Instruction categories
        # ALU op
        if ("alu" in classification):
            alu = classification["alu"]
            makeKeysLower(alu, mnemonic)
            aluKeys = ["isalu", "isadd", "iscompare", "onlybitwise"]
            checkKeys(alu, mnemonic, aluKeys)

            # Remove "isadd" and "iscompare" -- We aren't using these anymore
            if ("isadd" in alu):
                del alu["isadd"]
            if ("iscompare" in alu):
                del alu["iscompare"]

            # Check if onlybitwise is there; add it if it isn't
            if ("onlybitwise" not in alu):
                alu["onlybitwise"] = False
            makeBool(alu, "onlybitwise", mnemonic)

            # If there is no alu op, then just remove alu from classification
            if (not alu["isalu"]):
                del classification["alu"]
                

        # Branches
        if ("branch" in classification):
            br = classification["branch"]
            makeKeysLower(br, mnemonic)
            brKeys = ["isconditionaljump", "isunconditionaljump", "iscall",
              "isreturn"]
            checkKeys(br, mnemonic, brKeys)

            # Go through the possible keys and turn them into bools
            # Default to false if not there
            # There can only be one set
            hasBrOp = False
            for k in brKeys:
                if (k not in br):
                    br[k] = False
                makeBool(br, k, mnemonic)

                if (hasBrOp and br[k]):
                    error_die(mnemonic + " has more than one type of branch "
                      + "op. This is not allowed!")
                hasBrOp = (hasBrOp or br[k])

            # If there is no branch op, just remove it from classification
            if (not hasBrOp):
                del classification["branch"]

        # Memory Ops
        if ("memory" in classification):
            mem = classification["memory"]
            makeKeysLower(mem, mnemonic)
            memBoolKeys = ["isload", "isstore"]
            memIntKeys = ["numloads", "numstores", "msize", "esize"]
            checkKeys(mem, mnemonic, memBoolKeys + memIntKeys)

            # Go through possible memops and turn them into bools
            hasMemOp = False
            for k in memBoolKeys:
                if (k not in mem):
                    mem[k] = False
                makeBool(mem, k, mnemonic)
                hasMemOp = (hasMemOp or mem[k])

            # If there is no mem op, just remove it from classification
            if (not hasMemOp):
                del classification["memory"]
            # Otherwise check other members
            else:
                doesLoad = mem["isload"]
                doesStore = mem["isstore"]
                if ("numloads" not in mem):
                    mem["numloads"] = 0
                makeInt(mem, "numloads", mnemonic)
                if ("numstores" not in mem):
                    mem["numstores"] = 0
                makeInt(mem, "numstores", mnemonic)
                if ("msize" not in mem):
                    mem["msize"] = -1
                makeInt(mem, "msize", mnemonic)
                if ("esize" not in mem):
                    mem["esize"] = -1
                makeInt(mem, "esize", mnemonic)

                if (mem["numloads"] != 0 and not doesLoad):
                    error_die(mnemonic + " does not load but has a non-zero "
                      + "value for numloads")
                if (mem["numloads"] == 0 and doesLoad):
                    error_die(mnemonic + " does a load but has a zero "
                      + "value for numloads")
                if (mem["numstores"] != 0 and not doesStore):
                    error_die(mnemonic + " does not load but has a non-zero "
                      + "value for numstores")
                if (mem["numstores"] == 0 and doesStore):
                    error_die(mnemonic + " does a load but has a zero "
                      + "value for numstores")

        # Predication
        if ("predication" in classification):
            predication = classification["predication"]
            makeKeysLower(predication, mnemonic)
            predicationKeys = ["ispredicated", "register"]
            checkKeys(predication, mnemonic, predicationKeys)

            if ("ispredicated" not in predication):
                predication["ispredicated"] = "never"
            makeAlwaysMaybeNever(predication, "ispredicated", mnemonic)

            # If can't be predicated, just delete it from classification
            if (predication["ispredicated"] == "never"):
                del classification["predication"]
            else:
                # Error if no register is defined
                if ("register" not in predication):
                    error_die(mnemonic + " can be predicated but no register "
                      + "is given")
                else:
                    makeInt(predication, "register", mnemonic)
                    if (predication["register"] < 0):
                        error_die(mnemonic + " has invalide register position")

        # Some SVE insns do not use all elements in the vector. Use an
        # adjusted element number to get the actual number of elements used
        if ("adjustedelementnumber" in classification):
            activeDict = classification["adjustedelementnumber"]
            allowedNums = ["vl/8", "vl/16", "vl/32", "vl/64", "vl/128",
              "1", "2", "4", "8", "16", "32", "64", "biggest", "half", "-1"]
            # Update this if it this has the old format (just a string). Assume
            # that the adjustedelementnumber is the same for both the start and
            # end of the instruction
            if not isinstance(activeDict, dict):
                # Just delete it from classification if it is not N/A (-1)
                if (activeDict == "-1"):
                    del classification["adjustedelementnumber"]
                else:
                    # Should be one of these values:
                    if (activeDict not in allowedNums):
                        error_die(mnemonic + " has an invalid adjusted element "
                          + "number")
                    classification["adjustedelementnumber"] = {
                        "ending" : str(activeDict),
                        "starting" : str(activeDict)
                    }
            # If this is the new format (a dictionary), make sure it is
            # formatted correctly. There can be two keys (ending and starting).
            # They should be the allowed nums
            else:
                makeKeysLower(activeDict, mnemonic)
                activeKeys = ["ending", "starting"]
                checkKeys(activeDict, mnemonic, activeKeys)

                # Get the reported starting and ending elements
                hasEndNum = False
                hasStartNum = False
                if ("ending" in activeDict):
                    endNum = activeDict["ending"]
                    if (endNum not in allowedNums):
                        error_die(mnemonic + " has an invalid adjusted element "
                          + "number for the end")
                    # Just delete it if it is -1
                    if (endNum == "-1"):
                        del activeDict["ending"]
                    else:
                        hasEndNum = True
                if ("starting" in activeDict):
                    startNum = activeDict["starting"]
                    if (startNum not in allowedNums):
                        error_die(mnemonic + " has an invalid adjusted element "
                          + "number for the start")
                    # Just delete it if it is -1
                    if (startNum == "-1"):
                        del activeDict["starting"]
                    else:
                        hasStartNum = True

                # If we didn't find a start or end number, then delete it
                if ( not hasEndNum and not hasStartNum):
                    del classification["adjustedelementnumber"]


if __name__ == '__main__':
    main()
