# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

EPAX (ARM Binary Instrumentation Toolkit) is a comprehensive binary instrumentation toolkit for static analysis, dynamic instrumentation, and performance profiling with support for AArch64 and SVE (Scalable Vector Extension) instructions.

## Build System

The project uses GNU Autotools (autoconf/automake) for its build system.

### Essential Commands

```bash
# Configure the build system (first time)
./configure
# Common configure options:
#   --with-boost=/path/to/boost
#   --with-capstone=/path/to/capstone
#   --with-keystone=/path/to/keystone/build
#   --disable-sve-insns (build without SVE support)
#   --disable-mpi (not recommended)
# For SST integration:
#   --with-sst-core=/path/to/sst-core
#   --with-sst-elements=/path/to/sst-elements

# Build the project
source env/bashrc
make -j8

# Clean build artifacts
make clean

# Run unit tests (if available in external/epax-unittests)
cd external/epax-unittests
# Better to configure epax with googletest)
./configure --with-googletest=/path/to/googletest
make
make run
```

## Architecture

### Directory Structure

- `src/`: Core EPAX library source code
  - Base classes for binary analysis (Binary, Function, BasicBlock, Instruction)
  - Capstone/Keystone integration for disassembly/assembly
  - Control flow analysis and instrumentation infrastructure
- `tools/`: Tool implementations
  - `epax.cpp`: Static analyzer (produces .static files)
  - `epaxTool.cpp`: Base tool class for instrumentation
  - `arielTool.cpp`: SST-Ariel integration
  - `addressStreamTool.cpp`: Memory address stream collection
  - `memoryTool.cpp`: Memory analysis functionality
- `include/`: Public headers
  - `epaxTool.hpp`: Base class for creating instrumentation tools
- `external/`: Git submodules
  - `capstone`: Disassembler framework
  - `keystone`: Assembler framework
  - `pyelftools`: Python ELF parsing library
  - `epa-inst-libs`: Instrumentation runtime libraries
  - `epax-tools`: Extended analysis tools (private)
  - `epax-unittests`: Unit test suite (private)
- `lib/`: Build output for libraries
- `bin/`: Build output for tools

### Core Components

1. **Binary Analysis Framework** (`src/Binary.cpp`, `src/Function.cpp`, `src/BasicBlock.cpp`)
   - ELF binary parsing and manipulation
   - Control flow graph construction
   - Symbol and relocation handling

2. **Instruction Processing** (`src/CapstoneInstruction.cpp`, `src/KeystoneInstruction.cpp`)
   - AArch64 and SVE instruction disassembly/assembly
   - Instruction classification and analysis
   - Register and operand tracking

3. **Instrumentation Engine** (`src/Instrumentation.cpp`)
   - Dynamic code injection
   - Function wrapping and interception
   - Basic block and instruction-level instrumentation points

4. **Tool Framework** (`include/epaxTool.hpp`)
   - Base class for creating custom analysis tools
   - Common argument parsing and configuration
   - MPI and threading support

### Tool Development Pattern

Tools inherit from `EpaxTool` class and follow this pattern:
1. Parse command-line arguments specific to the tool
2. Load and analyze the target binary
3. Apply instrumentation based on tool's purpose
4. Generate instrumented binary with specific extension (e.g., `.jbbinst`, `.ftminst`)

## Key Features

- **AArch64 Support**: Full ARM 64-bit instruction set coverage
- **SVE Support**: Scalable Vector Extension instructions (configurable vector length)
- **MPI Support**: Instrumentation for parallel applications
- **SST Integration**: Works with SST simulation framework via Ariel component
- **Function Filtering**: Include/exclude lists for selective instrumentation
- **Thread Safety**: Support for multi-threaded applications

## Environment Variables

- `EPAX_ROOT`: Root directory of EPAX installation (set by `env/bashrc`)
- `PEBIL_OUTPUT_PREFIX`: Output file naming prefix for instrumentation data

## Tool Usage Pattern

```bash
# Static analysis (no instrumentation)
epax <binary>

# Instrumentation with specific tool
<tool> --app <binary> --svelen <vector_length> [--threaded] [--excl <excludelist>] [--incl <includelist>]
```

## Development Notes

- Use GCC for compilation (recommended compiler)
- Parallel make limited to 8 jobs to avoid build issues
- Always source `env/bashrc` before building or using tools
- Debug symbols (`-g`) required in target binaries for effective instrumentation
- Mangled C++ function names required for include/exclude lists
