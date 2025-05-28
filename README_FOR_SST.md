# README for SST Users

## About
This document contains the requirements for building and using the 
EPAX binary instrumentation package for use with SST's Ariel component.

EPAX can be used to instrument and run binaries on arm-based systems. For
x86-based systems, check out EP Analytic's PEBIL toolkit.

Direct any questions or comments to allysonc@epanalytics.com

## Build

### System Requirements

    Operating System          Linux
    Architecture              aarch64
    Binary Format             ELF

### Set Up

1. Clone EPAX from https://github.com/epanalytics/EPAX

2. Checkout the `feature/sst` branch.

3. Initialize the following submodules like so:

  ```
      git submodule init external/capstone
      git submodule init external/keystone
      git submodule init external/pyelftools
      git submodule init external/epa-inst-libs
      git submodule update
  ```

  Note: `external/epax-tools`, `external/epax-unittests`, and
        `external/epa-pebil-tools` are private submodules. github users will
        not be able to access these submodules, and will encounter errors if 
        initializing submodules without specifying a submodule above. These
        submodules are not necessary to use EPAX. 

### Configure

EPAX uses an autoconf configure script to generate Makefiles. To build for 
use with SST, you must include `--with-sst-core` and `--with-sst-elements`:

  ```
      ./configure --with-sst-core=${SST_CORE_HOME}
                  --with-sst-elements=${SST_ELEMENTS_HOME}
  ```

Here are configure options to consider:

  * `--with-sst-core=/path/to/sst-core` : To build SST-related instrumentation
      tools. Must also use `--with-sst-elements`.
  * `--with-sst-elements=/path/to/sst-elements` : To build SST-related
      instrumentation. Must also use `--with-sst-core`.
  * `--with-boost=/path/to/boost` : To use a custom boost installation (see
      below)
  * `--disable-mpi` : To build and instrument applications without MPI (not
                      recommended)

Note that the configure expects an MPI compiler.

It is best practice to use the same C/C++/MPI compilers that you use to build 
your executable. If there are multiple compilers in your environment or the 
configure script is not picking up the compilers, set them with:

  * `CC=<C compiler>` : Specify the C compiler
  * `CXX=<C++ compiler>` : Specify the C++ compiler
  * `FC=<Fortran compiler>` : Specify the fortran compiler
  * `MPICC=<MPI C compiler>` : Specify the MPI wrapper for the C compiler
  * `MPICXX=<MPI C++ compiler>` : Specify the MPI wrapper for the C++ compiler
  * `MPIFC=<MPI Fortran compiler>` : Specify the MPI wrapper for the fortran
      compiler

#### Custom Boost Installation

The EPAX Ariel tool uses boost's `program_options` for parsing. To use it:

```
      wget https://archives.boost.io/release/1.88.0/source/boost_1_88_0.tar.gz
      tar -zxvf boost_1_88_0.tar.gz 
      cd boost_1_88_0/
      ./bootstrap.sh --with-libraries=program_options --prefix=$HOME/boost_install
      ./b2 install
      ...
      cd /path/to/epax; ./configure --with-boost=$HOME/boost_install
```

### Make

Bring EPAX into your environment and build:

  ```
      cd /path/to/EPAX
      source env/bashrc
      make
  ```

Verify that the following tools/libraries built:
  1. /path/to/EPAX/bin/ariel
  2. /path/to/EPAX/lib/libepax.so
  3. /path/to/EPAX/lib/libepaxtool.so
  4. /path/to/EPAX/lib/libaddressstream.so

## Using EPAX for SST

### Source EPAX

If EPAX isn't already in your environment, do that with

  ```
      source /path/to/EPAX/env/bashrc
  ```

### Instrument the Application

In order to use the EPA Ariel frontend, the application must be instrumented. 
EPAX will create a copy of the compiled binary and insert snippets of 
assembly to collect the address stream at runtime and pass it to SST. Do this
with:

  ```
      ariel --app <YourApplication> --svelen <VL> [--threaded]
           [--excl <ExclFuncList>] [--incl <InclFuncList>]
  ```

This will produce an instrumented binary called `<YourApplication>.arielinst`.

Explanation:

    --app <YourApp>         The binary to instrument for simulation
    --svelen                The length of the SVE registers in bits (e.g., 512)
                              Use 0 to have EPAX determine the length
                              (see below)
    --threaded              Required for OpenMP applications
    --excl <ExclFuncList>   A file listing specific functions to exclude
                              during instrumentattion (see below)
    --incl <InclFuncList>   A file listing specific functions to include
                              during instrumentattion (see below)

#### Getting the SVE vector length

EPAX needs to know the SVE length to know how to read predicate values. This 
value is required at instrumentation-time because the system that is used 
for instrumentation might not be the same system that is used for running 
(the runtime system might have a different SVE length that the instrumentation
system).

If the system settings are the same (or you are instrumenting on the same 
system that you are running on), then use `--svelen 0` to have EPAX figure 
out the SVE length.

If the system settings are not the same, run the following code on the runtime
system to get the SVE length in bits. Note: you will need to compile the code 
with `-march=arm8.8-a` or similar to get the correct value:

```
#include <stdio.h>
#include <arm_sve.h>

int main() {
    unsigned int vl = svcntb();
    printf("SVE vector length in bits: %u\n", vl * 8);
    return 0;
}
```

### Setting up your SST script

Minor changes to your SST script are required to the Ariel Component to use 
the EPA frontend:
  1. Point your script to run the instrumented executable instead of the 
     original:
     ```
        "executable"   :  "<YourApplication>.arielinst"
     ```
  2. Specify the epa frontend:
     ```
        "frontend"     :  "ariel.frontend.epa"
     ```
  3. RECOMMENDED: set or add environment variables to adjust how to collect
     the address stream (see below). By default, the simulation will use a 
     10% sampling rate of the main application (no shared libraries).

### Tweaking Instrumentation

EPAX offers a number of ways to change which memory operations are collected 
and how often they are collected.

#### Excluding and Including Functions (the --excl and --incl options)

These options are the easiest way to start instrumenting a selection of the 
application as it does not require any modifications to the source code and 
thus does not necessitate recompiling.

**Exclude List**:
If you have a list of functions that you are not interested in (or they are 
causing an issue with instrumentation), you can add them to an exclude list.
EPAX will collect the memory address stream for all functions that are not 
on this list. Create a file with the functions to exclude, one on each line:

             function1
             function2
             function3
             ...

Note that for C++ applications, the function name should be the mangled name.

**Include List**:
Similar to the exclude list you can specify functions that you *only* want to
simulate. This can greatly reduce simulation time. This can also be helpful to
reduce the size of the instrumented binary by listing only user defined 
functions that are utilized for a given input. Create a file with the fuctions
to include, one on each line::

             function1
             function2
             function3
             ...

Note that for C++ applications, the function name should be the mangled name.

**Mangled Names/Fortran/OpenMP**:
EPAX uses the function name as it is defined in the application symbol table. 
For C++, this usually means a mangled name. If you uncertain what the mangled 
name is, you can use `nm` to find it. For example, if you are hoping add
a specific copy function to your list, look for it with:

  ```
      nm omp-stream | grep "copy"
      0000000000401ea0 W _ZN9OMPStreamIfE4copyEv
      0000000000401a50 t _ZN9OMPStreamIfE4copyEv._omp_fn.0
      00000000004066f0 W _ZSt16__do_uninit_copyIPKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEPS5_ET0_T_SA_S9_
  ```

You can verify the mangled name with `c++filt`:

  ```
      c++filt _ZN9OMPStreamIfE4copyEv
      OMPStream<float>::copy()
  ```

Fortran function names often end in an underscore, so be sure to verify 
them with `nm`:
  ```
      nm gsnap | grep "translv"
      0000000000412e50 T translv_
      0000000000411840 t translv_._omp_fn.0
      0000000000410d40 t translv_._omp_fn.1
  ```

Lastly, your compiler may generate separate functions for parallel regions. 
In the examples above, the gnu compiler created extra functions, labeled with
`_omp_fn`, to handle the OpenMP regions. Be sure to include these names in 
your include/exclude lists to instrument the entire function.

**Include + Exclude**
At this time, there is no way to use both an include list and an exclude list.

#### Specifying Blocks (Like PEBIL's --inp option)

This has not been implemented yet.

#### Source Code Modifications

The EPA frontend will observe the `ariel_enable` and `ariel_disable` functions 
in source code and turn instrumentation on/off accordingly. See the SST 
documentation for more information on this.

#### Sampling the Address Stream

Collecting and simulating every single address in the address stream can take 
a long time. EPAX offers some runtime sampling options to help manage this.

To sample the address stream, decide how many addresses you want to collect at 
a time (C) and how many you would like to skip at a time (S). Then set these 
values in your SST script with the following environment variables:
  ```
      METASIM_SAMPLE_ON=C
      METASIM_SAMPLE_OFF=S
  ```
where C and S are positive integers.

By *default*, these values are set to a 10% sampling rate, collecting one
million addresses and then skipping 10 million addresses:
  ```
      METASIM_SAMPLE_ON=1000000
      METASIM_SAMPLE_OFF=10000000
  ```

To turn sampling **off** (i.e. use a sampling rate of 100%):
  ```
      METASIM_SAMPLE_OFF=0
  ```

We recommend selecting large numbers for C and S (at least in the millions) 
so that SST can get a good view of the shape of the address stream. 
Additionally, EPAX cannot turn sampling on/off after the exact number of 
addresses (but it will be close). Using large numbers will ensure that you 
collect what you are expecting to collect.

#### Shutting off Collection

Another option to help manage simulation overhead is to use collection 
shutoff. Once a memory operation has been simulated some maximum number of 
times (M), EPAX will turn off address stream collection for that memory 
operation. This happens at the block granularity (i.e. EPAX will turn off 
memory operations that always get executed together). Other memory operations 
that have not been executed M times will continue to send addresses to SST.
  ```
      METASIM_SAMPLE_MAX=M
  ```

This option is best used for applications with timesteps where the shape of 
the address stream is similar in each timestep. When M is set to a very low 
number (like 100), this can be a very useful tool for making sure the 
instrumented binary works as expected and your SST script is set up correctly.

