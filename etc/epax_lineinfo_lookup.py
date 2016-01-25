#!/usr/bin/env python

#-------------------------------------------------------------------------------
# elftools example: dwarf_decode_address.py
#
# Decode all addresses in an ELF file, printing out the results in an easily-parsable form
#
# Eli Bendersky (eliben@gmail.com), Modified by Michael Laurenzano (michael.laurenzano@gmail.com)
#-------------------------------------------------------------------------------
from __future__ import print_function
import sys
import os

g_bytes2str = None
g_ELFFile = None

def load_modules(pathadd):
    global g_maxint, g_bytes2str, g_ELFFile
    sys.path[0:0] = [pathadd]
    from elftools.common.py3compat import bytes2str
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
    with open(filename, 'rb') as f:
        elffile = g_ELFFile(f)

        if not elffile.has_dwarf_info():
            return

        # get_dwarf_info returns a DWARFInfo context object, which is the
        # starting point for all DWARF-based processing in pyelftools.
        dwarfinfo = elffile.get_dwarf_info()

        #decode_funcname(dwarfinfo)
        decode_file_line(dwarfinfo, outfile)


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


def decode_file_line(dwarfinfo, outfile):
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
    if os.environ.has_key('EPAX_CONFIG_CHECK'):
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
