CXX       ?= g++
STRIP     ?= strip
CXXFLAGS  ?= -std=c++20 -Wall -Wextra -Wpedantic -O2
CPPFLAGS  ?= -I$(CURDIR)
BUILD_DIR ?= $(CURDIR)/../build/kvi

ifeq ($(V),1)
Q :=
else
Q := @
endif

SRCS   := $(sort $(wildcard *.cpp))
OBJS   := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SRCS))
TARGET := $(BUILD_DIR)/kvi

all: $(TARGET)

$(TARGET): $(OBJS)
	$(Q)printf "  %-7s %s\n" "LD" "kvi/kvi"
	$(Q)$(CXX) $(CXXFLAGS) -o $@ $^
	$(Q)printf "  %-7s %s\n" "STRIP" "kvi/kvi"
	$(Q)$(STRIP) $@

$(BUILD_DIR)/%.o: %.cpp kvi.hpp
	$(Q)mkdir -p $(BUILD_DIR)
	$(Q)printf "  %-7s %s\n" "CXX" "kvi/$<"
	$(Q)$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

clean:
	$(Q)printf "  %-7s %s\n" "CLEAN" "kvi"
	$(Q)rm -rf $(BUILD_DIR)

.PHONY: all clean

