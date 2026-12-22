#pragma once

#include "dfa.hpp"
#include "flex_parser.hpp"

// Extracts the raw transition table and accepting states from parsed Flex tables.
DFA extract_raw_dfa(const FlexTables& tables, OptLevel opt);
