CXX       ?= g++
STRIP     ?= strip
CXXFLAGS  ?= -std=c++20 -Wall -Wextra -Wpedantic -O2
CPPFLAGS  ?= -I$(CURDIR)
BUILD_DIR ?= $(CURDIR)/../build/corekwas

ifeq ($(V),1)
Q :=
else
Q := @
endif

SRCS   := $(sort $(wildcard *.cpp dirs/*.cpp files/*.cpp out/*.cpp read/*.cpp))
OBJS   := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SRCS))
TARGET := $(BUILD_DIR)/corekwas

all: $(TARGET)

$(TARGET): $(OBJS)
	$(Q)printf "  %-7s %s\n" "LD" "corekwas/corekwas"
	$(Q)$(CXX) $(CXXFLAGS) -o $@ $^
	$(Q)printf "  %-7s %s\n" "STRIP" "corekwas/corekwas"
	$(Q)$(STRIP) $@

$(BUILD_DIR)/%.o: %.cpp
	$(Q)mkdir -p $(dir $@)
	$(Q)printf "  %-7s %s\n" "CXX" "corekwas/$<"
	$(Q)$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

clean:
	$(Q)printf "  %-7s %s\n" "CLEAN" "corekwas"
	$(Q)rm -rf $(BUILD_DIR)

.PHONY: all clean
