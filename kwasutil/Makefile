CXX       ?= g++
STRIP     ?= strip
CXXFLAGS  ?= -std=c++20 -Wall -Wextra -Wpedantic -O2
CPPFLAGS  ?= -I$(CURDIR)
LDLIBS    ?= -lmbedtls -lmbedx509 -lmbedcrypto
BUILD_DIR ?= $(CURDIR)/../build/kwasutil

ifeq ($(V),1)
Q :=
else
Q := @
endif

SRCS   := $(sort $(wildcard *.cpp fs/*.cpp kern/*.cpp mem/*.cpp mod/*.cpp net/*.cpp power/*.cpp process/*.cpp utils/*.cpp))
HDRS   := $(wildcard *.hpp)
OBJS   := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SRCS))
TARGET := $(BUILD_DIR)/kwasutil

all: $(TARGET)

$(TARGET): $(OBJS)
	$(Q)printf "  %-7s %s\n" "LD" "kwasutil/kwasutil"
	$(Q)$(CXX) $(CXXFLAGS) -o $@ $^ $(LDLIBS)
	$(Q)printf "  %-7s %s\n" "STRIP" "kwasutil/kwasutil"
	$(Q)$(STRIP) $@

$(BUILD_DIR)/%.o: %.cpp $(HDRS)
	$(Q)mkdir -p $(dir $@)
	$(Q)printf "  %-7s %s\n" "CXX" "kwasutil/$<"
	$(Q)$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

clean:
	$(Q)printf "  %-7s %s\n" "CLEAN" "kwasutil"
	$(Q)rm -rf $(BUILD_DIR)

.PHONY: all clean
