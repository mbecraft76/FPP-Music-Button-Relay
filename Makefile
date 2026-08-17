SRCDIR ?= /opt/fpp/src
include ${SRCDIR}/makefiles/common/setup.mk
include $(SRCDIR)/makefiles/platform/*.mk

all: libfpp-plugin-RelayButton.$(SHLIB_EXT)
debug: all

OBJECTS_fpp_RelayButton_so += src/RelayButtonPlugin.o
LIBS_fpp_RelayButton_so += -L${SRCDIR} -lfpp -ljsoncpp
CXXFLAGS_src/RelayButtonPlugin.o += -I${SRCDIR}

%.o: %.cpp Makefile
	$(CCACHE) $(CC) $(CFLAGS) $(CXXFLAGS) $(CXXFLAGS_$@) -c $< -o $@

libfpp-plugin-RelayButton.$(SHLIB_EXT): $(OBJECTS_fpp_RelayButton_so) ${SRCDIR}/libfpp.$(SHLIB_EXT)
	$(CCACHE) $(CC) -shared $(CFLAGS_$@) $(OBJECTS_fpp_RelayButton_so) $(LIBS_fpp_RelayButton_so) $(LDFLAGS) -o $@

clean:
	rm -f libfpp-plugin-RelayButton.so $(OBJECTS_fpp_RelayButton_so)
