CXX       ?= g++
STRIP     ?= strip
CXXFLAGS  ?= -std=c++20 -Wall -Wextra -Wpedantic -O2
CPPFLAGS  ?= -I$(CURDIR) -I$(CURDIR)/include
BUILD_DIR ?= $(CURDIR)/../build/kwasinit

ifeq ($(V),1)
Q :=
else
Q := @
endif

SRCS   := $(sort $(wildcard *.cpp))
HDRS   := $(wildcard *.hpp include/*.hpp)
OBJS   := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SRCS))
TARGET := $(BUILD_DIR)/init

all: $(TARGET)

$(TARGET): $(OBJS)
	$(Q)printf "  %-7s %s\n" "LD" "kwasinit/init"
	$(Q)$(CXX) $(CXXFLAGS) -o $@ $^
	$(Q)printf "  %-7s %s\n" "STRIP" "kwasinit/init"
	$(Q)$(STRIP) $@

$(BUILD_DIR)/%.o: %.cpp $(HDRS)
	$(Q)mkdir -p $(dir $@)
	$(Q)printf "  %-7s %s\n" "CXX" "kwasinit/$<"
	$(Q)$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

clean:
	$(Q)printf "  %-7s %s\n" "CLEAN" "kwasinit"
	$(Q)rm -rf $(BUILD_DIR)

.PHONY: all clean
