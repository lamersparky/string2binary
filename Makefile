CXX ?= g++
CPPFLAGS ?=
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror
LDFLAGS ?=
TARGET := build/string2binary
SOURCES := main.cpp

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SOURCES)
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) $(LDFLAGS) -o $@

clean:
	rm -f $(TARGET)

test: $(TARGET)
	bash tests/test_cli.sh ./$(TARGET)
