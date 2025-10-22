#!/usr/bin/env python3

#-------------------------------------------------------------------------------
# elftools example: dwarf_decode_address.py
#
# Decode all addresses in an ELF file, printing out the results in an easily-parsable form
#
# Eli Bendersky (eliben@gmail.com), Modified by Michael Laurenzano (michael.laurenzano@gmail.com) and Ananta Tiwari (ananta.tiwari@epanalytics.com)
#-------------------------------------------------------------------------------
from __future__ import print_function
import sys
import os
import multiprocessing

from functools import partial
from contextlib import contextmanager

# for parallel execution
@contextmanager
def poolcontext(*args, **kwargs):
    pool = multiprocessing.Pool(*args, **kwargs)
    yield pool
    pool.terminate()

g_bytes2str = None
g_ELFFile = None

def load_modules(pathadd):
    global g_maxint, g_bytes2str, g_ELFFile
    sys.path[0:0] = [pathadd]
    from elftools.common.utils import bytes2str
    from elftools.elf.elffile import ELFFile
    g_bytes2str, g_ELFFile = bytes2str, ELFFile

def file_exists(filename):
    if os.path.isfile(filename):
        return True
    return False

def check_elf_tools():
    if g_bytes2str == None or g_ELFFile == None:
        return False
    return True

def process_file(filename, outfile):
    # to facilitate parallel processing, declare dwarfinfo as global
    global dwarfinfo
    with open(filename, 'rb') as f:
        elffile = g_ELFFile(f)

        if not elffile.has_dwarf_info():
            return

        # get_dwarf_info returns a DWARFInfo context object, which is the
        # starting point for all DWARF-based processing in pyelftools.
        dwarfinfo = elffile.get_dwarf_info()

        #decode_funcname(dwarfinfo)
        decode_file_line(outfile)


def decode_funcname(dwarfinfo):
    for CU in dwarfinfo.iter_CUs():
        for DIE in CU.iter_DIEs():
            try:
                if DIE.tag == 'DW_TAG_subprogram':
                    lowpc = DIE.attributes['DW_AT_low_pc'].value
                    highpc = DIE.attributes['DW_AT_high_pc'].value
                    print('FUNC_RANGE %s %#x %#x' % (g_bytes2str(DIE.attributes['DW_AT_name'].value), lowpc, highpc-1))
            except KeyError:
                continue

def decode_file_line_helper(CUindex, return_dict):
    # looking up the CU for this process
    thisindex=0
    for CU in dwarfinfo.iter_CUs():
        if thisindex == CUindex:
            break
        thisindex=thisindex+1

    lineprog = dwarfinfo.line_program_for_CU(CU)
    prevstate = None
    file_entry = lineprog['file_entry']
    returnstring=[]
    for entry in lineprog.get_entries():
        # We're interested in those entries where a new state is assigned
        if entry.state is None or entry.state.end_sequence:
            continue
        if prevstate:
            filename = file_entry[prevstate.file - 1].name
            line = prevstate.line
            returnstring.append('%s %d %d %d' % (g_bytes2str(filename), line, prevstate.address, entry.state.address-1))
        prevstate = entry.state
    return_dict[CUindex]=returnstring

def decode_file_line(outfile):
    # this is bit convoluted way of doing this, but multiprocessing has requirements
    #  in terms of object serialization/pickling; so just counting the compile units and then
    #  parallelizing over the number of compile units.
    CUcount=0
    for CU in dwarfinfo.iter_CUs():
        CUcount=CUcount+1

    # to keep track of all the return values from the different processes
    manager = multiprocessing.Manager()
    return_dict = manager.dict()

    # launcing total cpu cores - 2 number of processes
    procsavail = multiprocessing.cpu_count()
    numprocesses = (procsavail - 2) if (procsavail > 2) else 1
    with poolcontext(processes=numprocesses) as pool:
      results = pool.map(partial(decode_file_line_helper, return_dict=return_dict), range(0,CUcount))

    # dump to the file based on sorted indices for CUs
    for key in sorted(return_dict.keys()):
        values=return_dict[key]
        for val in values:
            outfile.write(val.strip()+"\n")

def decode_file_line_serial(dwarfinfo, outfile):
    for CU in dwarfinfo.iter_CUs():
        ## TODO: internals here are pretty slow, perhaps optimize
        lineprog = dwarfinfo.line_program_for_CU(CU)
        prevstate = None
        file_entry = lineprog['file_entry']
        for entry in lineprog.get_entries():
            # We're interested in those entries where a new state is assigned
            if entry.state is None or entry.state.end_sequence:
                continue

            if prevstate:
                filename = file_entry[prevstate.file - 1].name
                line = prevstate.line
                outfile.write('%s %d %d %d\n' % (g_bytes2str(filename), line, prevstate.address, entry.state.address-1))
            prevstate = entry.state


if __name__ == '__main__':
    do_run = True
    # changing this so that we are compatible with python3 as well
    #if os.environ.has_key('EPAX_CONFIG_CHECK'):
    if 'EPAX_CONFIG_CHECK' in os.environ:
        load_modules(sys.argv[1])
        if check_elf_tools():
            sys.exit(0)
        else:
            sys.exit(4)
    else:
        if len(sys.argv) != 4:
            sys.exit(1)
        if not file_exists(sys.argv[2]):
            sys.exit(2)
        if file_exists(sys.argv[3]):
            sys.exit(3)

        load_modules(sys.argv[1])
        outfile = open(sys.argv[3], 'w')
        process_file(sys.argv[2], outfile)
        outfile.close()

    sys.exit(0)
