
# Compilers
CC       := gcc
CXX      := g++
FLEX     := flex

# Compiler flags
CFLAGS   := -O2
CXXFLAGS := -std=c++11 -O2 

# Project directories
ROOT_DIR  := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
BUILD_DIR := $(ROOT_DIR)/build
TOOLS_DIR := $(BUILD_DIR)/tools

# Native executables
TABLE_LEXER := $(TOOLS_DIR)/table_lexer
TABLE_LEXER_SPEC := $(ROOT_DIR)/src/table_lexer.l
TABLE_LEXER_SRC := $(BUILD_DIR)/generated/table_lexer.c
GENERATED_DIR := $(BUILD_DIR)/generated
MAIN_SRC := $(ROOT_DIR)/src/main.cpp

# Dynamic inputs supplied by Python
DFA_HEADER ?=
TEMP_DIR ?=

# Default target
.PHONY: all
all: table_lexer


# Table Lexer

.PHONY: table_lexer

table_lexer: $(TABLE_LEXER)

$(TABLE_LEXER): $(TABLE_LEXER_SRC) | $(TOOLS_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(TABLE_LEXER_SRC): $(TABLE_LEXER_SPEC) | $(GENERATED_DIR)
	$(FLEX) -o $@ $<

$(TOOLS_DIR):
	mkdir -p $@

$(GENERATED_DIR):
	mkdir -p $@


# Transition Table Generation

.PHONY: transition_table

transition_table: $(TEMP_DIR)/transition_table

$(TEMP_DIR)/transition_table: $(MAIN_SRC) $(DFA_HEADER) | $(TEMP_DIR)
	$(CXX) $(CXXFLAGS) -I$(TEMP_DIR) -I$(ROOT_DIR)/include $(MAIN_SRC) -o $@

$(TEMP_DIR):
	mkdir -p $@

# Cleanup

.PHONY: clean

clean:
	rm -rf "$(TOOLS_DIR)" "$(GENERATED_DIR)"

