# Compilers
CC       := gcc
CXX      := g++
FLEX     := flex

# Compiler flags
CFLAGS   := -O2 -Wall -Wextra
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra

# Project directories
ROOT_DIR      := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ENGINE_DIR    := $(ROOT_DIR)/engine
ENGINE_INC    := $(ENGINE_DIR)/include
ENGINE_SRC    := $(ENGINE_DIR)/src

BUILD_DIR     := $(ROOT_DIR)/build
TOOLS_DIR     := $(BUILD_DIR)/tools
GENERATED_DIR := $(BUILD_DIR)/generated
OBJ_DIR       := $(BUILD_DIR)/obj

# Table Extractor (Flex scanner)
TABLE_LEXER      := $(TOOLS_DIR)/table_lexer
TABLE_LEXER_SPEC := $(ENGINE_SRC)/scanner/extractor.l
TABLE_LEXER_SRC  := $(GENERATED_DIR)/extractor.c

# Engine sources
# Static TUs (independent of flex_table.hpp -> compiled once)
STATIC_SRCS := \
	$(ENGINE_SRC)/main.cpp \
	$(ENGINE_SRC)/optimizer.cpp \
	$(ENGINE_SRC)/serializer.cpp

STATIC_OBJS := $(patsubst $(ENGINE_SRC)/%.cpp,$(OBJ_DIR)/%.o,$(STATIC_SRCS))
STATIC_DEPS := $(STATIC_OBJS:.o=.d)

# Dynamic TU (depends on generated flex_table.hpp in TEMP_DIR)
ADAPTER_SRC := $(ENGINE_SRC)/flex_adapter.cpp

# Dynamic inputs supplied by Python
DFA_HEADER ?=
TEMP_DIR   ?=

# Installation support
PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin
VENV_PIP := $(ROOT_DIR)/.venv/bin/pip3

# Default target
.PHONY: all
all: table_lexer $(STATIC_OBJS)


# Table Extractor
.PHONY: table_lexer
table_lexer: $(TABLE_LEXER)

$(TABLE_LEXER): $(TABLE_LEXER_SRC) | $(TOOLS_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(TABLE_LEXER_SRC): $(TABLE_LEXER_SPEC) | $(GENERATED_DIR)
	$(FLEX) -o $@ $<


# Static Engine Object Files
$(OBJ_DIR)/%.o: $(ENGINE_SRC)/%.cpp | $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -MMD -MP -I$(ENGINE_INC) -c $< -o $@

-include $(STATIC_DEPS)


# Transition Table Generator
.PHONY: transition_table
transition_table: $(TEMP_DIR)/transition_table

$(TEMP_DIR)/flex_adapter.o: $(ADAPTER_SRC) $(DFA_HEADER) | $(TEMP_DIR)
	$(CXX) $(CXXFLAGS) -I$(TEMP_DIR) -I$(ENGINE_INC) -c $(ADAPTER_SRC) -o $@

$(TEMP_DIR)/transition_table: $(STATIC_OBJS) $(TEMP_DIR)/flex_adapter.o | $(TEMP_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@


# Directories
$(TOOLS_DIR) $(GENERATED_DIR) $(OBJ_DIR) $(TEMP_DIR):
	mkdir -p $@


# Cleanup
.PHONY: clean
clean:
	rm -rf "$(TOOLS_DIR)" "$(GENERATED_DIR)" "$(OBJ_DIR)"


.PHONY: setup
setup: all
	$(VENV_PIP) install --no-deps -e "$(ROOT_DIR)"

.PHONY: install
install:
	install -d "$(DESTDIR)$(BINDIR)"
	ln -sf "$(ROOT_DIR)/.venv/bin/dfatt" "$(DESTDIR)$(BINDIR)/dfatt"

.PHONY: uninstall
uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/dfatt"
