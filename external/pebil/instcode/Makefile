STATIC_INST_LIB = no
ADAMANT_LIBS_BUILD = no
EPA_TOOLS_AVAILABLE = no
EPA_TOOLS_PATH = 
PEBIL_PAPI_BUILD = no
PAPI_PATH = 
PEBIL_LIBS = 
ifeq ($(STATIC_INST_LIB),yes)
    PEBIL_LIBS = libtimer.a libclassifier.a libpfreq.a libtautrace.a libcounter.a libAddressRange.so
	ifeq ($(PEBIL_PAPI_BUILD),yes)
		PEBIL_LIBS += libpapiinst.a libpapifunc.a
	endif
else
	PEBIL_LIBS = libaddressstream.so
	ifeq ($(PEBIL_PAPI_BUILD),yes)
		PEBIL_LIBS += libpapiinst.so libpapifunc.so
	endif
endif
	#(14)PEBIL_LIBS = libpebilruntime.so libaddressstream.so libAddressRange.so

LIBDIR = ../lib
BINDIR = ../bin

LIB_TARGETS = $(foreach pebil_lib,$(PEBIL_LIBS),$(LIBDIR)/$(pebil_lib))
MPICC = mpicc
MPICXX = mpicxx
CFLAGS = -g -O2 -DHAVE_MPI -DINFORM -w
CXXFLAGS = -g -O2 -std=gnu++0x -DHAVE_UNORDERED_MAP -std=gnu++0x -DHAVE_UNORDERED_MAP -DHAVE_MPI -DINFORM -w

ALL_TARGETS = $(LIB_TARGETS)

SHARED_OPT = -fPIC 
EXTRA_FLAGS = $(SHARED_OPT)
SHARED_LIB = -shared
AR = ar rcs

REUSE_LIBS = -L../external/ReuseDistance -lReuseDistance
EXTRA_INC = -I../instcode -I../external/ReuseDistance

COMMON_OBJS = $(LIBDIR)/InstrumentationCommon.o
SHARED_COMMON_OBJS = $(LIBDIR)/InstrumentationCommon.O $(LIBDIR)/ThreadedCommon.O $(LIBDIR)/DynamicInstrumentation.O

ASL_OBJS = $(LIBDIR)/AddressStreamBase.O $(LIBDIR)/AddressRange.O $(LIBDIR)/CacheSimulation.O $(LIBDIR)/ReuseDistanceASI.O $(LIBDIR)/ScatterGatherLength.O $(LIBDIR)/SpatialLocality.O $(LIBDIR)/AddressStreamDriver.O

# openmpi does not automatically link fortran mpi
ifeq ($(MPICC), mpicc)
  MPITYPE := "$(shell mpirun --version 2>&1 | grep "Open MPI")"
  # if using openmpi
  ifneq ($(MPITYPE), "")
	  EXTRA_LIBS += -lmpi_mpifh
  endif
endif

all: $(ALL_TARGETS)

$(LIBDIR)/%.o: %.c
	$(MPICC) $(CFLAGS) $(EXTRA_FLAGS) $(EXTRA_DEF) $(EXTRA_INC) -c -o $@ $< $(SHARED_OPT)
$(LIBDIR)/%.O: %.cpp
	$(MPICXX) $(CXXFLAGS) $(EXTRA_FLAGS) $(EXTRA_DEF) $(EXTRA_INC) -c -o $@ $< $(SHARED_OPT)

$(LIBDIR)/libAddressRange.so: $(LIBDIR)/AddressRange.O
	$(MPICXX) $(CXXFLAGS) -shared $< -o $@

$(LIBDIR)/libpebilruntime.so : $(SHARED_COMMON_OBJS)
	$(MPICXX) $(SHARED_LIB) -o $@ $^ $(EXTRA_LIBS) $(CXXFLAGS)

$(LIBDIR)/libaddressstream.so : $(LIBDIR)/AddressStreamLibrary.O $(ASL_OBJS) $(SHARED_COMMON_OBJS)
	$(MPICXX) $(SHARED_LIB) -o $@ $^ $(EXTRA_LIBS) $(REUSE_LIBS) $(CXXFLAGS)

#$(LIBDIR)/libtimer.so : $(LIBDIR)/TimerFunctions.O $(SHARED_COMMON_OBJS)
#	$(MPICXX) $(SHARED_LIB) -o $@ $^ $(EXTRA_LIBS) $(CXXFLAGS)
#$(LIBDIR)/libtimer.a : $(LIBDIR)/TimerFunctions.o $(COMMON_OBJS)
#	$(AR) $@ $(LIBDIR)/TimerFunctions.o $(COMMON_OBJS)

#$(LIBDIR)/libclassifier.so : $(LIBDIR)/ClassifierFunctions.o $(COMMON_OBJS) 
#	$(MPICC) $(SHARED_LIB) -o $@ $(LIBDIR)/ClassifierFunctions.o $(COMMON_OBJS) $(EXTRA_LIBS) $(CFLAGS)
#$(LIBDIR)/libclassifier.a : $(LIBDIR)/ClassifierFunctions.o 
#	$(AR) $@ $(LIBDIR)/ClassifierFunctions.o 

clean:
	rm -f $(LIBDIR)/*.o $(LIBDIR)/*.O $(LIBDIR)/*.i $(LIBDIR)/*.s $(LIBDIR)/*.ii $(ALL_TARGETS)

install:
	echo "Nothing to install in instcode"
