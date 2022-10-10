TGT = ReuseDistance

LINKSHARED = -lpthread -shared
BUILDSHARED = -fPIC
INCLUDE = -I .
INSTALLTO = /usr/local

CXX = g++
CXXFLAGS = -g -O2 -std=c++0x -DHAVE_UNORDERED_MAP -g -I.

DYNTGT = lib$(TGT).so
STATGT = lib$(TGT).a

.PHONY: all install clean

all: $(DYNTGT)

dynamic: $(DYNTGT)
static: $(STATGT)

$(DYNTGT): $(TGT).o
	$(CXX) $(CXXFLAGS) $(LINKSHARED) -o $@ $<

$(STATGT): $(TGT).o
	$(AR) cru $@ $<

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -I ./ $(BUILDSHARED) -c -o $@ $<
	#$(CXX) $(CXXFLAGS) $(INCLUDE) $(BUILDSHARED) -c -o $@ $<

%.o: %.c
	$(CXX) $(CXXFLAGS) $(INCLUDE) $(BUILDSHARED) -c -o $@ $<

clean:
	rm -rf $(TGT).o $(DYNTGT) $(STATGT) *.ii *.s

install: all
	test -d $(INSTALLTO) || mkdir $(INSTALLTO)

	test -d $(INSTALLTO)/lib || mkdir $(INSTALLTO)/lib
	cp $(DYNTGT) $(INSTALLTO)/lib
	chmod +rx $(INSTALLTO)/lib/$(DYNTGT)

	! test -f $(STATGT) || cp $(STATGT) $(INSTALLTO)/lib
	! test -f $(STATGT) || chmod +rx $(INSTALLTO)/lib/$(STATGT)

	test -d $(INSTALLTO)/include || mkdir $(INSTALLTO)/include
	cp $(TGT).hpp $(INSTALLTO)/include
	chmod +r $(INSTALLTO)/include/$(TGT).hpp

	test -d $(INSTALLTO)/man || mkdir $(INSTALLTO)/man
	test -d $(INSTALLTO)/man/man3 || mkdir $(INSTALLTO)/man/man3
	cp docs/man/man3/* $(INSTALLTO)/man/man3
