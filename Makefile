
# Compilers
CC       := gcc
CXX      := g++

# Compiler flags
CFLAGS   := -O2 -Wall -Wextra
CXXFLAGS := -std=c++11 -O2 

# Project directories
ROOT_DIR  := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
BUILD_DIR := $(ROOT_DIR)/build
TOOLS_DIR := $(BUILD_DIR)/tools

# Native executables
TABLE_LEXER := $(TOOLS_DIR)/table_lexer
TABLE_LEXER_SRC := $(ROOT_DIR)/src/table_lexer.c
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

$(TOOLS_DIR):
	mkdir -p $@


# Transition Table Generation

.PHONY: transition_table

transition_table: $(TEMP_DIR)/transition_table

$(TEMP_DIR)/transition_table: $(ROOT_DIR)/src/main.cpp $(DFA_HEADER) | $(TEMP_DIR)
	$(CXX) $(CXXFLAGS) \
		-I$(ROOT_DIR)/include \
		-I$(dir $(DFA_HEADER)) \
		$(ROOT_DIR)/src/main.cpp \
		-o $@

$(TEMP_DIR):
	mkdir -p $@

# --------------------------------------------------
# 3. Cleanup
# --------------------------------------------------

.PHONY: clean

clean:
	rm -rf "$(TOOLS_DIR)"

